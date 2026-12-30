/**
 * @file icaruscode/TPC/NuGraph/ICARUSNuGraphInferenceSonicTriton_module.cc
 * @brief Version 1 – per-slice loop, one Triton call per slice.
 *
 * "NuSonic multi-slice" implementation for ICARUS.
 *
 * Design notes
 * ------------
 * The Triton Python backend (model.py) accepts the raw flat hit/spacepoint
 * tables and performs Delaunay graph construction server-side using PyG.
 * Therefore NO local graph construction is needed in this module; we simply
 * forward the NuGraphInput vectors produced by the LoaderTool directly to
 * Triton, one slice at a time.
 *
 * Differences from NuGraphInferenceSonicTriton_module.cc (single-slice):
 *  - Reads recob::Slice collection and iterates over slices.
 *  - Calls _loaderTool->loadData() once per slice (passing only that
 *    slice's hits), rather than once for the whole event.
 *  - Accumulates per-slice idsmap and infer_output across the loop,
 *    matching the behaviour of ICARUSNuGraphInference_module.cc.
 *  - Skips slices with an empty plane (matches libtorch multi-slice logic).
 *  - Writes outputs once after all slices have been processed.
 *
 * For Version 2 (single batched Triton call) see
 * ICARUSNuGraphInferenceSonicTritonBatched_module.cc.
 *
 * @author Adapted from NuGraphInferenceSonicTriton_module.cc (G. Cerati)
 *         and ICARUSNuGraphInference_module.cc (L. Lena, G. Cerati)
 */

#include "art/Framework/Core/EDProducer.h"
#include "art/Framework/Core/ModuleMacros.h"
#include "art/Framework/Principal/Event.h"
#include "art/Utilities/make_tool.h"
#include "canvas/Persistency/Common/FindManyP.h"
#include "canvas/Persistency/Common/Ptr.h"
#include "canvas/Utilities/InputTag.h"
#include "fhiclcpp/ParameterSet.h"
#include "messagefacility/MessageLogger/MessageLogger.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "lardataobj/AnalysisBase/MVAOutput.h"
#include "lardataobj/RecoBase/Hit.h"
#include "lardataobj/RecoBase/Slice.h"
#include "lardataobj/RecoBase/Vertex.h"

#include "larrecodnn/ImagePatternAlgs/NuSonic/Triton/TritonClient.h"
#include "larrecodnn/ImagePatternAlgs/NuSonic/Triton/TritonData.h"
#include "larrecodnn/NuGraph/Tools/DecoderToolBase.h"
#include "larrecodnn/NuGraph/Tools/LoaderToolBase.h"

using recob::Hit;
using recob::Slice;
using std::vector;

// ---------------------------------------------------------------------------

class ICARUSNuGraphInferenceSonicTriton : public art::EDProducer {
public:
  explicit ICARUSNuGraphInferenceSonicTriton(fhicl::ParameterSet const& p);

  ICARUSNuGraphInferenceSonicTriton(ICARUSNuGraphInferenceSonicTriton const&) = delete;
  ICARUSNuGraphInferenceSonicTriton(ICARUSNuGraphInferenceSonicTriton&&)      = delete;
  ICARUSNuGraphInferenceSonicTriton& operator=(ICARUSNuGraphInferenceSonicTriton const&) = delete;
  ICARUSNuGraphInferenceSonicTriton& operator=(ICARUSNuGraphInferenceSonicTriton&&)      = delete;

  void produce(art::Event& e) override;

private:
  // --- configuration --------------------------------------------------------
  art::InputTag fSlicesLabel;
  art::InputTag fHitLabel;
  size_t        fMinHits;
  bool          fDebug;
  vector<std::string> fPlanes;

  // --- Triton ---------------------------------------------------------------
  fhicl::ParameterSet                    fTritonPset;
  std::unique_ptr<lartriton::TritonClient> fTritonClient;

  // --- tools ----------------------------------------------------------------
  std::unique_ptr<LoaderToolBase>              fLoaderTool;
  std::vector<std::unique_ptr<DecoderToolBase>> fDecoderToolsVec;

  // --- helpers --------------------------------------------------------------
  template <class T>
  void setShapeAndToServer(lartriton::TritonData<triton::client::InferInput>& triton_input,
                           vector<T>& vec,
                           size_t batchSize)
  {
    triton_input.setShape({static_cast<long int>(vec.size())});
    triton_input.toServer(
      std::make_shared<lartriton::TritonInput<T>>(lartriton::TritonInput<T>(batchSize, vec)));
  }
};

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

ICARUSNuGraphInferenceSonicTriton::ICARUSNuGraphInferenceSonicTriton(
  fhicl::ParameterSet const& p)
  : EDProducer{p}
  , fSlicesLabel(p.get<art::InputTag>("SlicesLabel", "NCCSlicesCryoE"))
  , fHitLabel(p.get<art::InputTag>("HitLabel",   "pandoraGausCryoE"))
  , fMinHits(p.get<size_t>("minHits"))
  , fDebug(p.get<bool>("debug", false))
  , fPlanes(p.get<vector<std::string>>("planes"))
  , fTritonPset(p.get<fhicl::ParameterSet>("TritonConfig"))
{
  if (fDebug) std::cout << "TritonConfig: " << fTritonPset.to_string() << std::endl;
  fTritonClient = std::make_unique<lartriton::TritonClient>(fTritonPset);

  fLoaderTool = art::make_tool<LoaderToolBase>(p.get<fhicl::ParameterSet>("LoaderTool"));
  fLoaderTool->setDebugAndPlanes(fDebug, fPlanes);

  auto const tool_psets = p.get<fhicl::ParameterSet>("DecoderTools");
  for (auto const& label : tool_psets.get_pset_names()) {
    if (fDebug) std::cout << "decoder label: " << label << std::endl;
    auto const tool_pset = tool_psets.get<fhicl::ParameterSet>(label);
    fDecoderToolsVec.push_back(art::make_tool<DecoderToolBase>(tool_pset));
    fDecoderToolsVec.back()->setDebugAndPlanes(fDebug, fPlanes);
    fDecoderToolsVec.back()->declareProducts(producesCollector());
  }
}

// ---------------------------------------------------------------------------
// produce
// ---------------------------------------------------------------------------

void ICARUSNuGraphInferenceSonicTriton::produce(art::Event& e)
{
  // Accumulated outputs across all slices
  vector<vector<size_t>> idsmap(fPlanes.size(), vector<size_t>());
  vector<NuGraphOutput>  infer_output;

  // Fetch slices and hit associations
  const auto& slices = e.getProduct<vector<art::Ptr<Slice>>>(fSlicesLabel);
  art::FindManyP<Hit> hitsFromSlice(slices, e, fHitLabel);

  auto t_event_start = std::chrono::high_resolution_clock::now();

  for (size_t sliceIdx = 0; sliceIdx < slices.size(); ++sliceIdx) {
    if (fDebug)
      std::cout << "===== BEGIN SLICE " << sliceIdx + 1 << "/" << slices.size() << " =====" << std::endl;

    // ---- load per-slice data ------------------------------------------------
    vector<art::Ptr<Hit>>  hitsInSlice = hitsFromSlice.at(sliceIdx);
    vector<NuGraphInput>   graphinputs;
    vector<vector<size_t>> singleIdsmap(fPlanes.size(), vector<size_t>());

    fLoaderTool->loadData(e, hitsInSlice, graphinputs, singleIdsmap);

    if (fDebug) std::cout << "Slice hits=" << hitsInSlice.size() << std::endl;

    // ---- skip slices with too few hits or an empty plane -------------------
    if (hitsInSlice.size() < fMinHits) {
      if (fDebug) std::cout << "Slice below minHits threshold. Skipping." << std::endl;
      continue;
    }

    bool emptyPlane = false;
    for (size_t p = 0; p < singleIdsmap.size(); ++p) {
      if (singleIdsmap[p].empty()) { emptyPlane = true; break; }
    }
    if (emptyPlane) {
      if (fDebug) std::cout << "Slice has at least one empty plane. Skipping." << std::endl;
      continue;
    }

    // Accumulate idsmap
    //for (size_t p = 0; p < fPlanes.size(); ++p)
    //  idsmap[p].insert(idsmap[p].end(), singleIdsmap[p].begin(), singleIdsmap[p].end());
    // Accumulate idsmap with sequential offsets
    for (size_t p = 0; p < fPlanes.size(); ++p) {
        size_t offset = idsmap[p].size();
        for (size_t ih = 0; ih < singleIdsmap[p].size(); ++ih)
            idsmap[p].push_back(offset + ih);
    }
    // ---- send to Triton -----------------------------------------------------
    auto t_slice_start = std::chrono::high_resolution_clock::now();

    fTritonClient->reset();
    const size_t batchSize = 1;
    fTritonClient->setBatchSize(batchSize);

    auto& inputs = fTritonClient->input();
    for (auto& [key, triton_input] : inputs) {
      for (auto& gi : graphinputs) {
        if (key != gi.input_name) continue;
        if (gi.isInt)
          setShapeAndToServer(triton_input, gi.input_int32_vec, batchSize);
        else
          setShapeAndToServer(triton_input, gi.input_float_vec, batchSize);
      }
    }

    fTritonClient->dispatch();

    auto t_slice_end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed_slice = t_slice_end - t_slice_start;
    if (fDebug)
      std::cout << "Triton call for slice " << sliceIdx << ": "
                << elapsed_slice.count() << " s" << std::endl;

    // ---- unpack results and accumulate -------------------------------------
    const auto& result = fTritonClient->output();
    for (const auto& [name, data] : result) {
      const auto& prob = data.fromServer<float>();
      std::vector<float> out_data(prob[0].begin(), prob[0].end());

      // Append to existing output entry, or create a new one
      auto it = std::find_if(infer_output.begin(), infer_output.end(),
                             [&name](const NuGraphOutput& o){ return o.output_name == name; });
      if (it == infer_output.end())
        infer_output.emplace_back(name, std::move(out_data));
      else
        it->output_vec.insert(it->output_vec.end(), out_data.begin(), out_data.end());
    }
  } // end slice loop

  auto t_event_end = std::chrono::high_resolution_clock::now();
  std::chrono::duration<double> elapsed_event = t_event_end - t_event_start;
  std::cout << "[ICARUSNuGraphInferenceSonicTriton] Total inference time (all slices): "
            << elapsed_event.count() << " s" << std::endl;

  // ---- write outputs -------------------------------------------------------
  size_t idsmapEntries = 0;
  for (const auto& v : idsmap) idsmapEntries += v.size();

  if (fDebug) {
    std::cout << "idsmap total entries: " << idsmapEntries << std::endl;
    for (const auto& o : infer_output)
      std::cout << "  " << o.output_name << " size=" << o.output_vec.size() << std::endl;
  }

  if (idsmapEntries == 0) {
    for (auto& tool : fDecoderToolsVec)
      tool->writeEmptyToEvent(e, idsmap);
  }
  else {
    for (auto& tool : fDecoderToolsVec)
      tool->writeToEvent(e, idsmap, infer_output);
  }

  if (fDebug) std::cout << "INFERENCE COMPLETE" << std::endl;
}

DEFINE_ART_MODULE(ICARUSNuGraphInferenceSonicTriton)

/**
 * @file icaruscode/TPC/NuGraph/ICARUSNuGraphInferenceSonicTritonBatched_module.cc
 * @brief Version 2 – all slices concatenated into a single Triton call.
 *
 * "NuSonic multi-slice batched" implementation for ICARUS.
 *
 * Design notes
 * ------------
 * The Triton Python backend (model.py) accepts raw flat hit/spacepoint tables
 * and performs Delaunay graph construction server-side.  By concatenating the
 * flat tables of all slices into a single request we pay only one gRPC
 * round-trip per event instead of one per slice, reducing network overhead
 * significantly when events contain many slices.
 *
 * Batching strategy
 * -----------------
 * Because hit_id and spacepoint_id are indices used by the server to build
 * nexus edges, they must remain unique across the concatenated tables.
 * We therefore apply per-slice offsets:
 *
 *   hit_id_offset[s]         = sum of hit counts of slices 0..s-1
 *   spacepoint_id_offset[s]  = sum of spacepoint counts of slices 0..s-1
 *
 * hit_table_hit_id and all spacepoint_table_hit_id_{u,v,y} entries are
 * shifted by hit_id_offset[s] (negative sentinel values -1 are left
 * unchanged).  spacepoint_table_spacepoint_id is shifted by
 * spacepoint_id_offset[s].
 *
 * The server's HitGraphProducer.create_graph() then operates on the
 * merged tables exactly as it would for a single large slice, producing
 * one graph whose outputs are returned in one response.  We split the
 * output vectors back to per-slice segments using the per-slice hit
 * counts recorded before sending.
 *
 * Server-side config note
 * -----------------------
 * No changes to config.pbtxt are required: we send one request (not a
 * Triton dynamic batch), so the existing per-request input/output
 * declarations with dims [-1] are sufficient.
 *
 * Stress-test comparison
 * ----------------------
 * Compare wall time, peak RSS, and Triton server GPU utilisation against
 * ICARUSNuGraphInferenceSonicTriton_module.cc (Version 1) under identical
 * input conditions.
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

#include <algorithm>
#include <chrono>
#include <memory>
#include <numeric>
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

class ICARUSNuGraphInferenceSonicTritonBatched : public art::EDProducer {
public:
  explicit ICARUSNuGraphInferenceSonicTritonBatched(fhicl::ParameterSet const& p);

  ICARUSNuGraphInferenceSonicTritonBatched(ICARUSNuGraphInferenceSonicTritonBatched const&) = delete;
  ICARUSNuGraphInferenceSonicTritonBatched(ICARUSNuGraphInferenceSonicTritonBatched&&)      = delete;
  ICARUSNuGraphInferenceSonicTritonBatched& operator=(ICARUSNuGraphInferenceSonicTritonBatched const&) = delete;
  ICARUSNuGraphInferenceSonicTritonBatched& operator=(ICARUSNuGraphInferenceSonicTritonBatched&&)      = delete;

  void produce(art::Event& e) override;

private:
  // --- configuration --------------------------------------------------------
  art::InputTag       fSlicesLabel;
  art::InputTag       fHitLabel;
  size_t              fMinHits;
  bool                fDebug;
  vector<std::string> fPlanes;

  // --- Triton ---------------------------------------------------------------
  fhicl::ParameterSet                      fTritonPset;
  std::unique_ptr<lartriton::TritonClient> fTritonClient;

  // --- tools ----------------------------------------------------------------
  std::unique_ptr<LoaderToolBase>               fLoaderTool;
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

  // Sentinel value used by spacepoint_table_hit_id_{u,v,y} for missing hits
  static constexpr int32_t kMissingHit = -1;
};

// ---------------------------------------------------------------------------
// Constructor
// ---------------------------------------------------------------------------

ICARUSNuGraphInferenceSonicTritonBatched::ICARUSNuGraphInferenceSonicTritonBatched(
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

void ICARUSNuGraphInferenceSonicTritonBatched::produce(art::Event& e)
{
  // Accumulated idsmap across accepted slices
  vector<vector<size_t>> idsmap(fPlanes.size(), vector<size_t>());
  vector<NuGraphOutput>  infer_output;

  // Fetch slices and hit associations
  const auto& slices = e.getProduct<vector<art::Ptr<Slice>>>(fSlicesLabel);
  art::FindManyP<Hit> hitsFromSlice(slices, e, fHitLabel);

  // ---- Pass 1: load and validate each slice --------------------------------
  // We store validated per-slice graphinputs and idsmaps before concatenating.

  struct SliceData {
    vector<NuGraphInput>   graphinputs;
    vector<vector<size_t>> singleIdsmap;
    size_t                 nHits;        // hit_table rows
    size_t                 nSpacepoints; // spacepoint_table rows
  };
  vector<SliceData> accepted;

  for (size_t sliceIdx = 0; sliceIdx < slices.size(); ++sliceIdx) {
    if (fDebug)
      std::cout << "===== LOADING SLICE " << sliceIdx + 1
                << "/" << slices.size() << " =====" << std::endl;

    vector<art::Ptr<Hit>>  hitsInSlice = hitsFromSlice.at(sliceIdx);
    SliceData              sd;
    sd.singleIdsmap.assign(fPlanes.size(), vector<size_t>());

    fLoaderTool->loadData(e, hitsInSlice, sd.graphinputs, sd.singleIdsmap);

    if (hitsInSlice.size() < fMinHits) {
      if (fDebug) std::cout << "Slice below minHits. Skipping." << std::endl;
      continue;
    }

    bool emptyPlane = false;
    for (size_t p = 0; p < sd.singleIdsmap.size(); ++p) {
      if (sd.singleIdsmap[p].empty()) { emptyPlane = true; break; }
    }
    if (emptyPlane) {
      if (fDebug) std::cout << "Empty plane in slice. Skipping." << std::endl;
      continue;
    }

    // Record hit and spacepoint counts for offset arithmetic
    sd.nHits = 0;
    sd.nSpacepoints = 0;
    for (const auto& gi : sd.graphinputs) {
      if (gi.input_name == "hit_table_hit_id")
        sd.nHits = gi.input_int32_vec.size();
      if (gi.input_name == "spacepoint_table_spacepoint_id")
        sd.nSpacepoints = gi.input_int32_vec.size();
    }

    // Accumulate idsmap
    //for (size_t p = 0; p < fPlanes.size(); ++p)
    //  idsmap[p].insert(idsmap[p].end(),
    //                   sd.singleIdsmap[p].begin(), sd.singleIdsmap[p].end());

    for (size_t p = 0; p < fPlanes.size(); ++p) {
        size_t offset = idsmap[p].size();
        for (size_t ih = 0; ih < sd.singleIdsmap[p].size(); ++ih)
            idsmap[p].push_back(offset + ih);
    }

    accepted.push_back(std::move(sd));
  }

  if (accepted.empty()) {
    if (fDebug) std::cout << "No accepted slices. Writing empty outputs." << std::endl;
    for (auto& tool : fDecoderToolsVec)
      tool->writeEmptyToEvent(e, idsmap);
    return;
  }

  // ---- Pass 2: concatenate with offsets ------------------------------------

  // Compute cumulative offsets
  vector<int32_t> hitOffset(accepted.size(), 0);
  vector<int32_t> spOffset(accepted.size(), 0);
  for (size_t s = 1; s < accepted.size(); ++s) {
    hitOffset[s] = hitOffset[s-1] + static_cast<int32_t>(accepted[s-1].nHits);
    spOffset[s]  = spOffset[s-1]  + static_cast<int32_t>(accepted[s-1].nSpacepoints);
  }

  // Names of fields that carry hit_id references in the spacepoint table
  // (must be offset-corrected, but sentinels -1 are left unchanged)
  const std::vector<std::string> kSpHitIdFields = {
    "spacepoint_table_hit_id_u",
    "spacepoint_table_hit_id_v",
    "spacepoint_table_hit_id_y"
  };

  // Merged input map: name -> merged vector (int32 or float)
  std::map<std::string, vector<int32_t>> mergedInt;
  std::map<std::string, vector<float>>   mergedFloat;
  std::map<std::string, bool>            isIntMap;

  // Initialise maps from first slice's graphinputs
  for (const auto& gi : accepted[0].graphinputs) {
    isIntMap[gi.input_name] = gi.isInt;
    if (gi.isInt)  mergedInt[gi.input_name]   = {};
    else           mergedFloat[gi.input_name] = {};
  }

  // Per-plane output size (number of hit nodes) per accepted slice, needed
  // for splitting the response later.  Key: output tensor name.
  // We derive this from hit_table_local_plane counts per slice.
  vector<std::map<std::string, size_t>> sliceOutputSizes(accepted.size());

  for (size_t s = 0; s < accepted.size(); ++s) {
    const int32_t hOff = hitOffset[s];
    const int32_t sOff = spOffset[s];

    for (const auto& gi : accepted[s].graphinputs) {
      if (gi.isInt) {
        vector<int32_t> shifted = gi.input_int32_vec;

        if (gi.input_name == "hit_table_hit_id") {
          for (auto& v : shifted) v += hOff;
        }
        else if (gi.input_name == "spacepoint_table_spacepoint_id") {
          for (auto& v : shifted) v += sOff;
        }
        else if (std::find(kSpHitIdFields.begin(), kSpHitIdFields.end(),
                           gi.input_name) != kSpHitIdFields.end()) {
          // shift hit references, leave sentinels alone
          for (auto& v : shifted)
            if (v != kMissingHit) v += hOff;
        }
        auto& dst = mergedInt[gi.input_name];
        dst.insert(dst.end(), shifted.begin(), shifted.end());
      }
      else {
        auto& dst = mergedFloat[gi.input_name];
        dst.insert(dst.end(),
                   gi.input_float_vec.begin(), gi.input_float_vec.end());
      }
    }

    // Count per-plane hits for this slice (used to split outputs later)
    const vector<int32_t>* localPlane = nullptr;
    for (const auto& gi : accepted[s].graphinputs)
      if (gi.input_name == "hit_table_local_plane") { localPlane = &gi.input_int32_vec; break; }

    if (localPlane) {
      for (size_t p = 0; p < fPlanes.size(); ++p) {
        size_t cnt = std::count(localPlane->begin(), localPlane->end(),
                                static_cast<int32_t>(p));
        // Output tensor names follow the pattern x_semantic_{plane} / x_filter_{plane}
        sliceOutputSizes[s]["x_semantic_" + fPlanes[p]] = cnt; // [N,5] flattened → cnt*5
        sliceOutputSizes[s]["x_filter_"   + fPlanes[p]] = cnt; // [N]
      }
    }
  }

  if (fDebug) {
    std::cout << "Merged hit count:        " << mergedInt["hit_table_hit_id"].size() << std::endl;
    std::cout << "Merged spacepoint count: "
              << mergedInt["spacepoint_table_spacepoint_id"].size() << std::endl;
  }

  // ---- Pass 3: single Triton call ------------------------------------------
  auto t_start = std::chrono::high_resolution_clock::now();

  fTritonClient->reset();
  const size_t batchSize = 1;
  fTritonClient->setBatchSize(batchSize);

  auto& inputs = fTritonClient->input();
  for (auto& [key, triton_input] : inputs) {
    auto itI = mergedInt.find(key);
    auto itF = mergedFloat.find(key);
    if (itI != mergedInt.end())
      setShapeAndToServer(triton_input, itI->second, batchSize);
    else if (itF != mergedFloat.end())
      setShapeAndToServer(triton_input, itF->second, batchSize);
    else
      mf::LogWarning("ICARUSNuGraphInferenceSonicTritonBatched")
        << "No merged data found for Triton input key: " << key;
  }

  fTritonClient->dispatch();

  auto t_end = std::chrono::high_resolution_clock::now();
  std::chrono::duration<double> elapsed = t_end - t_start;
  std::cout << "[ICARUSNuGraphInferenceSonicTritonBatched] Triton call time: "
            << elapsed.count() << " s  (" << accepted.size() << " slices batched)" << std::endl;

  // ---- Pass 4: unpack and split response per slice -------------------------
  const auto& result = fTritonClient->output();

  for (const auto& [name, data] : result) {
    const auto& prob = data.fromServer<float>();
    // prob[0] is the full merged output for this tensor
    std::vector<float> fullVec(prob[0].begin(), prob[0].end());

    // Determine per-element width: semantic outputs are [N,5], filter are [N]
    size_t width = 1;
    if (name.find("x_semantic_") != std::string::npos) width = 5;

    size_t offset = 0;
    for (size_t s = 0; s < accepted.size(); ++s) {
      auto it = sliceOutputSizes[s].find(name);
      if (it == sliceOutputSizes[s].end()) continue;

      size_t nNodes   = it->second; // number of hit-nodes for this plane in this slice
      size_t nElems   = nNodes * width;

      std::vector<float> sliceVec(fullVec.begin() + offset,
                                  fullVec.begin() + offset + nElems);
      offset += nElems;

      auto oit = std::find_if(infer_output.begin(), infer_output.end(),
                              [&name](const NuGraphOutput& o){ return o.output_name == name; });
      if (oit == infer_output.end())
        infer_output.emplace_back(name, std::move(sliceVec));
      else
        oit->output_vec.insert(oit->output_vec.end(), sliceVec.begin(), sliceVec.end());
    }
  }

  // ---- Write outputs -------------------------------------------------------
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

DEFINE_ART_MODULE(ICARUSNuGraphInferenceSonicTritonBatched)

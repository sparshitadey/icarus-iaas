# NuGraph2 C++ Changes (ICARUS)

> The C++ that was added or changed in the ICARUS dev area to run NuGraph2 through Triton, with the diff against the release for everything else. 🧩

---

The dev area was built on icaruscode `v10_06_00_01p01`. Everything below lives under `icaruscode/TPC/NuGraph/` there, apart from the dictionary files.

## What Is Here

| File | What it is |
|---|---|
| `icaruscode/TPC/NuGraph/ICARUSNuGraphInferenceSonicTriton_module.cc` | Version 1. Per-slice loop: one Triton call per slice, outputs accumulated and written once per event. The server builds the graph from the flat hit and spacepoint tables, so no graph is built in the module. |
| `icaruscode/TPC/NuGraph/ICARUSNuGraphInferenceSonicTritonBatched_module.cc` | Version 2. All slices of an event are concatenated into a single Triton call, with per-slice offsets on the hit and spacepoint ids so they stay unique. The output is split back per slice using the recorded hit counts. As the module header describes, the server then builds one graph from the merged tables; this is not the same as batching separate graphs, so compare it with Version 1 rather than assuming equal output. |
| `ng2_icaruscode.diff` | `git diff` of the tracked files changed in the dev area (see below). Apply from `srcs/icaruscode` with `git apply`. It also carries the fcl and dictionary edits that are stored separately in `fcl/nugraph/` and `dictionaries/`. |

## What the Diff Changes

| File | Change |
|---|---|
| `icaruscode/TPC/NuGraph/CMakeLists.txt` | Adds `cet_build_plugin` entries for the two Sonic modules (linking `lardataobj::RecoBase`, `larrecodnn::NuGraphBaseTools` and `larrecodnn::ImagePatternAlgs_NuSonic_Triton`). |
| `icaruscode/TPC/NuGraph/ICARUSNuGraphInference_module.cc` | In the multi-slice loop, the per-slice id map is no longer concatenated as it is. Each plane's entries are rebuilt from a running offset, so the index into the concatenated plane stays unique across slices (without this, `FilterDecoder::writeToEvent` can corrupt the heap). The old lines are kept as a comment. |
| `icaruscode/IcarusObj/classes.h`, `classes_def.xml` | Dictionary entries for the NuGraph associations and the `std::vector<art::Ptr<...>>` products (the same content as `dictionaries/`). |
| `icaruscode/TPC/NuGraph/nugraph_icarus.fcl` | Comment marking the libtorch preset and the Triton alternative. |
| `icaruscode/TPC/NuGraph/testinference_slice_icarus.fcl` | Typo fix in a comment (`setup_tritonserver-nugraph-v0.sh`). |

The Triton model these modules talk to is `nugraph2_icarus_mpvmprbnb` (`server/README.md`, `docs/12`), and the fcls that select the modules are in `fcl/nugraph/` (see the multi-slice table in `fcl/nugraph/README.md`).

## Build Notes

- After adding the modules, rebuild with `mrb i` (`mrb i -j20` on icarusbuild02) so the new plugins and dictionaries are built.
- The modules are not stand-alone: they depend on the NuGraph loader and decoder tools and on the NuSonic Triton client in `larrecodnn`, which are linked rather than copied here.

## Status

Both Sonic modules are implemented and were validated end to end against a local Apptainer Triton server and the EAF endpoint. Next: grid submission of the multi-slice configuration (a fresh tarball from the dev area, the grid XML pointed at the multi-slice fcl), then a Version 1 against Version 2 comparison; no timing comparison is recorded in this repository yet.

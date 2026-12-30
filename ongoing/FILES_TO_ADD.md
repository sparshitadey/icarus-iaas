# Files to Add -- Artefact Status

> A compact manifest of what is already real, what lives elsewhere, and what still needs to be added.

Legend: ✅ **Done** = real file in repo; ⏳ **Deferred** = waiting on a file or on testing; 📝 **Optional** = useful reference material.

---

## 1. FCLs -> `fcl/`   ✅ [DONE]

- `fcl/nugraph/`: all six real fcls are in (dev-path in a comment placeholdered as `<USER>`/`<DEV_AREA>`).
- `fcl/dnnroi/`: Stage0 fcls for EAF, local and NERSC (and the per-node localhost variant), plus the reference fcl. WireCell jsonnets are in `wirecell/icarus/`.
- ✅ The five fcls match the versions in the dev area (`icaruscode-v10_24_00_tar/srcs/icaruscode/fcl/reco/Stage0/data/`), including the per-node localhost one.

## 2. Triton Server Side -> `server/`

- ✅ [DONE] `setup_tritonserver-nugraph-v0.sh` (interactive local launch)
- ✅ [DONE] `setup_tritonserver-nugraph-v0_grid.sh` (grid launch: port-find + URL inject)
- ✅ [DONE] `server/dnnroi/`: `dnnroi-icarus-plane0/config.pbtxt` and `build_run_apptainer_triton.sh`.
- ⏳ [TO ADD] `dnnroi-icarus-plane1/config.pbtxt`, the `cvn` `config.pbtxt`, and `triton.def` (builds `triton.sif`).
- ⏳ [DEFERRED -- on RustFS] `nugraph2_icarus_mpvmprbnb/config.pbtxt` and `nugraph2_icarus_mpvmprbnb/1/model.py`, from `triton-models/nugraph2_icarus_mpvmprbnb` in the RustFS console (<https://s3-eaf.fnal.gov/rustfs/console/auth/login/>; permission needed). Replaces `config_templates/config.pbtxt.template` (the WCT example, not NuGraph).
- [OPTIONAL] `model_io_contract.json` -- save `curl -s localhost:8000/v2/models/<model>`.

## 3. Grid -> `grid/`   ✅ [DONE]

- `testsubmit.xml` and `extractLogs.sh` (NuGraph).
- `grid/dnnroi/`: CPU, EAF and NERSC XMLs as run, `submit_waves.sh`, `summarise_triton_run.sh`.
- [OPTIONAL, reference] Giuseppe's `testnuml-new.xml` (`/exp/icarus/app/users/cerati/icaruscode-v10/srcs/testnuml-new.xml`) and Riccardo's full gen->CAF example (`/exp/icarus/app/users/rtriozzi/productions/NuGraph/.../Gridjob_..._moreStats.xml`).
- [OPTIONAL] a small sample `fileLists/files_clean.list` (de-duplicated).

## 4. ROOT Dictionaries -> `dictionaries/`   ✅ [DONE]

Full real `classes.h` and `classes_def.xml` are in. NuGraph additions marked `<!--New Add -->`.

## 5. Analysis -> `analysis/`

- ✅ [DONE] `analysis/dnnroi/`: `iaas_extract.py`, `iaas_analysis_v2.ipynb`, `configs_template.txt` (the shared template).
- ⏳ [TO ADD] `transfer_time.ipynb` and `fig_transfer_time.png` (input transfer times; export recipe in `docs/14`), from `IaaS-TritonEAF/analysis/`.
- ⏳ [TO ADD, OPTIONAL] `iaas_memcheck.py` and `plot_gen.py` from the same folder; `triton_metrics_summary.py` (per-minute throughput, queue and compute times from a wrapper metrics log) and the per-node `triton_wrapper.sh`.
- ⏳ [DEFERRED] NuGraph runtime/throughput plotting notebook and the batch `log.tar` failure-scan notebook.

## 6. Inference Module .cc   ⏳ [TO ADD]

- NuGraph2 modules to add from the dev area: `ICARUSNuGraphInferenceSonicTriton_module.cc` (V1, per-slice loop), `ICARUSNuGraphInferenceSonicTritonBatched_module.cc` (V2, one concatenated call), the `ICARUSNuGraphMultiLoader` index-map change, and any `CMakeLists.txt` edit that registers them (a `git diff` of the dev area is enough).
- Linked, not vendored: `larrecodnn/NuGraph/NuGraphInference_module.cc`, `larrecodnn/NuGraph/NuGraphInferenceSonicTriton_module.cc`, `icaruscode/TPC/NuGraph/ICARUSNuGraphInference_module.cc`, and the WCT Triton client for DNN ROI (`wire-cell-toolkit/pytorch/src/{DNNROIFinding,TorchService}.cxx`).

## 7. Multi-slice / Multi-batch   ⏳ [PRESENT but Not Wired]

The multi-slice presets (`NCCSlices*`, `NGMultiSlice*`, `ICARUSNuGraphMultiLoader`, `ngfilteredhits*`) already exist in the real fcls, commented out of the paths. The "coming soon" work is enabling and testing them (and the multi-batch config). Add the finalised versions and any new fcls here when tested, and say whether `nugraph_icarus.fcl` holds the 2D normalisation constants.

## 8. Failure Modes   ⏳ [COMING SOON]

A write-up of the known DNN ROI failure modes (for example the `DaqDecoderICARUSPMT` missing board configuration) once the workaround has been tried.

## 9. Context -> `docs/reference/`   [OPTIONAL]

- reference slide links/PDFs where appropriate (keep external WCT/DNN ROI IaaS material linked rather than embedded; figures can live in `assets/`)
- one example server log + one client log, trimmed

## 10. Cheat Sheets -> `docs/`   ✅ [DONE]

- `docs/09_grep_cheatsheet.md` - common grep patterns for grid logs, fcls, and Triton output.
- `docs/10_job_submission_cheatsheet.md` - `project.py` and `jobsub`, including the EL9 submission sequence and log backup.
- `docs/11_triton_eaf_model_store_cheatsheet.md` - EAF, the RustFS model store, model locations, and Triton logs.
- `docs/12_dnnroi_triton.md`, `docs/13_dnnroi_results.md`, `docs/14_transfer_time_opensearch.md` - DNN ROI guide, results, and transfer-time export.

## 11. Repo Hygiene -> `.gitignore`   ✅ [DONE]

Avoids committing ROOT files, logs, tarballs, model weights, containers (`*.sif`), local environments, tokens, and generated outputs.

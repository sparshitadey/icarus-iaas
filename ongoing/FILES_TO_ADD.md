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
- ✅ [DONE] `server/models/`: plane 0, plane 1 and `cvn` `config.pbtxt`; `server/local_triton/`: `build_run_apptainer_triton.sh`.
- ✅ [DONE] `triton.def` (builds `triton.sif`).
- ⏳ [DEFERRED -- on RustFS] `nugraph2_icarus_mpvmprbnb/config.pbtxt` and `nugraph2_icarus_mpvmprbnb/1/model.py`, from `triton-models/nugraph2_icarus_mpvmprbnb` in the RustFS console (<https://s3-eaf.fnal.gov/rustfs/console/auth/login/>; permission needed). Drop them under `server/models/nugraph2_icarus_mpvmprbnb/` (folder and README already in place). Replaces `config_templates/config.pbtxt.template` (the WCT example, not NuGraph).
- [OPTIONAL] `model_io_contract.json` -- save `curl -s localhost:8000/v2/models/<model>`.

## 3. Grid -> `grid/`   ✅ [DONE]

- `testsubmit.xml` and `extractLogs.sh` (NuGraph).
- `grid/dnnroi/`: CPU, EAF and NERSC XMLs as run, `submit_waves.sh`, `summarise_triton_run.sh`.
- [OPTIONAL, reference] Giuseppe's `testnuml-new.xml` (`/exp/icarus/app/users/cerati/icaruscode-v10/srcs/testnuml-new.xml`) and Riccardo's full gen->CAF example (`/exp/icarus/app/users/rtriozzi/productions/NuGraph/.../Gridjob_..._moreStats.xml`).
- [OPTIONAL] a small sample `fileLists/files_clean.list` (de-duplicated).

## 4. ROOT Dictionaries -> `dictionaries/`   ✅ [DONE]

Full real `classes.h` and `classes_def.xml` are in. NuGraph additions marked `<!--New Add -->`.

## 5. Analysis -> `analysis/`

- ✅ [DONE] `analysis/notebooks/dnnroi/`: `iaas_extract.py`, `iaas_analysis_v2.ipynb`, `configs_template.txt` (the shared template), `iaas_memcheck.py`, `plot_gen.py`, `transfer_time.ipynb`.
- ✅ [DONE] `transfer_time.ipynb` (input transfer times; export recipe in `docs/14`), in `analysis/notebooks/dnnroi/`.
- ✅ [DONE] `iaas_memcheck.py` and `plot_gen.py`.
- ⏳ [OPTIONAL, location not found yet] `triton_metrics_summary.py` (per-minute throughput, queue and compute times from a wrapper metrics log) and the per-node `triton_wrapper.sh`.
- ⏳ [DEFERRED] NuGraph runtime/throughput plotting notebook and the batch `log.tar` failure-scan notebook.

## 6. Inference Module .cc -> `cpp/`   ✅ [DONE]

- `cpp/icaruscode/TPC/NuGraph/`: the two Sonic Triton modules (V1 per-slice loop, V2 single concatenated call).
- `cpp/ng2_icaruscode.diff`: the dev-area diff (`CMakeLists.txt`, the multi-slice id-offset change in `ICARUSNuGraphInference_module.cc`, dictionaries, small fcl edits).
- Linked, not vendored: `larrecodnn/NuGraph/NuGraphInference_module.cc`, `larrecodnn/NuGraph/NuGraphInferenceSonicTriton_module.cc`, `icaruscode/TPC/NuGraph/ICARUSNuGraphInference_module.cc`, and the WCT Triton client for DNN ROI (`wire-cell-toolkit/pytorch/src/{DNNROIFinding,TorchService}.cxx`).

## 7. Multi-slice / Multi-batch   ✅ [IMPLEMENTED, FILES IN]

The seven multi-slice and batched fcls are in `fcl/nugraph/` (table in `fcl/nugraph/README.md`). Validated end to end against local Triton and EAF. Still to do: grid submission of the multi-slice configuration, and a V1 against V2 comparison.

## 8. Failure Modes   ⏳ [COMING SOON]

A write-up of the known DNN ROI failure modes (for example the `DaqDecoderICARUSPMT` missing board configuration) once the workaround has been tried.

## 9. Context -> `docs/reference/`   [OPTIONAL]

- reference slide links/PDFs where appropriate (keep external WCT/DNN ROI IaaS material linked rather than embedded; figures can live in `assets/`)
- one example server log + one client log, trimmed

## 10. Cheat Sheets -> `docs/`   ✅ [DONE]

- `docs/09_grep_cheatsheet.md` - common grep patterns for grid logs, fcls, and Triton output.
- `docs/10_job_submission_cheatsheet.md` - `project.py` and `jobsub`, including the EL9 submission sequence, building and inspecting the code tarball, making the input file list, and log backup.
- `docs/11_triton_eaf_model_store_cheatsheet.md` - EAF, the RustFS model store, model locations, and Triton logs.
- `docs/12_dnnroi_triton.md`, `docs/13_dnnroi_results.md`, `docs/14_transfer_time_opensearch.md` - DNN ROI guide, results, and transfer-time export.

## 11. AI Assistant Support -> `ai-assistant/`   ✅ [DONE]

- `ai-assistant/context.md`, `prompts.md` and four playbooks (replicate DNN ROI, analyse a run, debug a failure, port a model).
- `AGENTS.md`, `CLAUDE.md` and `.claude/skills/icarus-iaas/` as short entry points. When a gap in `context.md` is closed, update it and the matching playbook in the same commit.

## 12. Repo Hygiene -> `.gitignore`   ✅ [DONE]

Avoids committing ROOT files, logs, tarballs, model weights (apart from those in `server/models/`), containers (`*.sif`), local environments, tokens, and generated outputs.

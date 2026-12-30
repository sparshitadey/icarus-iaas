# Repository Context for AI Assistants

> What an assistant needs to know before it touches anything. Read this, then the playbook for the task. 🧭

---

This repository documents Inference as a Service (IaaS) for ICARUS: running ICARUS reconstruction networks on NVIDIA Triton servers instead of inside each grid job. The two worked examples are NuGraph2 (graph network, C++ modules in `cpp/`) and DNN ROI (hosted in WireCell, client configured in a jsonnet). The person you are helping is probably replicating one of them, or adapting the recipe to another model or experiment (for example SBND).

## Where Things Are

| Need | Look in |
|---|---|
| Orientation, status, repo map | `README.md` |
| Accounts and access checklist | `docs/00_before_you_start.md`, `docs/01_environment_setup.md` |
| Concepts, pipeline, local and EAF Triton | `docs/00_concepts.md`, `docs/02` to `docs/04` |
| Grid submission, stress tests, troubleshooting | `docs/05` to `docs/07`, `docs/09`, `docs/10` |
| Porting a new model | `docs/08_porting_a_new_model.md` |
| DNN ROI through Triton (wiring, endpoints, failures) | `docs/12_dnnroi_triton.md`; results in `docs/13` |
| Model store (RustFS), EAF access | `docs/11_triton_eaf_model_store_cheatsheet.md` |
| Transfer times from OpenSearch | `docs/14_transfer_time_opensearch.md` |
| Model configs and files, one folder per model | `server/models/<model>/` (`config.pbtxt`, then `1/` with the model file) |
| Local server image and launcher | `server/local_triton/` |
| DNN ROI and NuGraph fcls | `fcl/dnnroi/`, `fcl/nugraph/` |
| WireCell jsonnets | `wirecell/icarus/` |
| NuGraph2 modules and dev-area diff | `cpp/` |
| Grid XMLs and scripts | `grid/`, `grid/dnnroi/` |
| Log analysis kit | `analysis/notebooks/dnnroi/` (`analysis/README.md`) |
| Open work and follow-ups | `ongoing/FILES_TO_ADD.md`, `ongoing/TODO.md` |

## Working Rules

- Use only what this repository, the user's own files and logs, and the sources it links actually say. Do not invent numbers, paths, endpoints or version names. If something is not documented, say so and ask for the file or log.
- Hedge anything unconfirmed, and keep confirmed facts apart from hypotheses, as the docs do.
- Paths and names are per user. Use `<USER>`, `<DEV_AREA>` and the `&user;` entity in the XMLs as placeholders and ask for the real values.
- Never ask for, store or commit tokens, credentials, tarballs, ROOT files, logs or model weights outside `server/models/`. `.gitignore` already blocks most of these.
- Make small, logically split commits with plain commit messages. Do not push, force-push, delete remote branches, submit grid jobs, or change a model store unless the user explicitly asks for that exact step.
- Match the style of the existing docs: British English, Title Case headings, short paragraphs and tables, emoji callouts allowed.

## Facts That Are Easy to Get Wrong

- **DNN ROI is not an art module.** The Triton client is a `TritonService` node in the WireCell jsonnet (`wirecell/icarus/`), chosen through the fcl's `wcls_main.configs`. A jsonnet change only takes effect after `mrb i`.
- **Endpoints** (`docs/12`): local `localhost:8001` (no TLS); EAF `triton.fnal.gov:443` (TLS); AmSC/NERSC `triton-cluster-svc.ml4phys.com:443` (TLS); per-node Perlmutter `localhost:8001` on the job's node.
- **gRPC-only proxies:** a plain `curl` health check gives a meaningless `grpc-status: 2`. Use `grpcurl` with the Triton protos (`docs/12`).
- **A failed inference call does not fail the job.** The DNN ROI step carries on without output and the job exits 0, so scan logs for `Infer() failed` rather than trusting `project.py --check`.
- **Data and MC fcls differ:** `stage0_run2_wcdnn_icarus.fcl` is for data; the `_mc` variant is for MC only.
- **Releases:** DNN ROI work used icaruscode `v10_24_00` (the `OmnibusSigProc::restore_baseline` "empty waveform" bug of `v10_20_09p01` is not seen there). NuGraph used `v10_06_00_01p01`.
- **EAF model store:** moved from MinIO to RustFS (`s3-eaf.fnal.gov`) on 28 Sep 2026. Only the file store location changed; fcls, endpoints and model names are unchanged. Permission is needed to view, edit or upload models (message or email the EAF contact).
- **Grid:** build the code tarball in the SL7 container from the top of the dev area (`docs/10`, "Build the Code Tarball"), then submit from native EL9 with the setup in `docs/10`; export `EXPERIMENT=icarus`; `jobsub_rm` needs `-G icarus`; for Perlmutter use `--site=NERSC-Perlmutter-CPU` without `--offsite`; the fcl must sit in `srcs/icaruscode/fcl/reco/Stage0/data/` to be packaged in the tarball.
- **Batched NuGraph (V2)** concatenates all slices into one call with per-slice id offsets; it is not PyG mini-batching.
- **Model layout on the server:** `<model>/config.pbtxt` and `<model>/1/<model file>`. The DNN ROI planes use `model.pt` (libtorch), `cvn` uses `model.graphdef`.

## Known Gaps (Say So Rather Than Guess)

- The per-node NERSC run depended on a glidein wrapper script (`triton_wrapper.sh`) that is not in this repository. The fcl and jsonnet for it are, but the server start-up is not documented.
- The input file lists used by the grid XMLs are not included. How to generate `inputfiles.list` and convert it with `pnfsToXRootD` is in `docs/10` ("Make the Input File List"); the user chooses the dataset. `make_tarball.sh` is documented in `docs/10` ("Build the Code Tarball"), but where the script itself is installed from is not.
- The NuGraph `config.pbtxt` and `model.py` (on RustFS) are not in the repository yet.
- The failure-modes write-up is not written. Known signatures are in `docs/12`. The `DaqDecoderICARUSPMT` missing board configuration failure is listed there; a candidate override (`RequireBoardConfig: false`) was noted but has not been applied or tested.
- The effect of a failed (skipped) DNN ROI call on the physics output has not been established.

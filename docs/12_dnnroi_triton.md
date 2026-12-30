# 12 -- DNN ROI Through Triton

> The second worked model in this repository: the WireCell DNN ROI network in ICARUS Stage0, served by Triton locally, on EAF, and at NERSC. Unlike NuGraph2 there is no new C++ module; the change is a jsonnet, an fcl and a server-side model.

---

NuGraph2 is called from an art module (`docs/02`, `docs/08`). DNN ROI is different: it runs inside the WireCell Toolkit job that `decon2droi*` modules launch, so the client is a WireCell `TritonService` node rather than a NuSonic module. The ICARUS side therefore consists of WireCell jsonnet, Stage0 fcl and grid XML files. This follows the Triton/EAF DNN ROI scalability study for WireCell by T. Kundu.

## What Changes Relative to the Torch Job

| Piece | Torch (in-job) | Triton |
|---|---|---|
| jsonnet | `wcls-decode-to-sig-twofaced-dnnroi.jsonnet` (`TorchService`) | `wcls-decode-to-sig-twofaced-dnnroi-triton<local\|eaf\|nersc>.jsonnet` (`TritonService`) |
| Stage0 fcl | upstream `stage0_run2_wcdnn_icarus.fcl` | `fcl/dnnroi/stage0-dnnroi-triton<local\|eaf\|nersc>.fcl` |
| Plugins | as upstream | adds `WireCellPytorch` and `WireCellTriton` to `wcls_main.plugins` |
| Models | weights inside the job | `dnnroi-icarus-plane0` and `dnnroi-icarus-plane1` on the server |

The three jsonnets differ only in the `TritonService` blocks for the two induction-plane networks (`dnnroi_u` -> model `dnnroi-icarus-plane0`, `dnnroi_v` -> model `dnnroi-icarus-plane1`):

| Variant | `url` | `use_ssl` |
|---|---|---|
| local | `localhost:8001` | `false` |
| EAF | `triton.fnal.gov:443` | `true` |
| NERSC | `triton-cluster-svc.ml4phys.com:443` | `true` |
| NERSC per-node (`...-tritonnersc-localhost`) | `localhost:8001` | `false` |

The NERSC endpoint is the AmSC/NERSC route (the facility-level platform is AmSC; NERSC is one facility behind it). The jsonnets are in `wirecell/icarus/`. The per-node variant points at a Triton server started on the same Perlmutter node as the job; its contents are currently the same as the local jsonnet.

## Endpoints and Dashboards

| Where | Client endpoint | Server-side view |
|---|---|---|
| Local GPVM | `localhost:8001` (gRPC), 8000 HTTP, 8002 metrics | `curl localhost:8002/metrics` |
| EAF | `triton.fnal.gov:443`, TLS | [EAF Triton Inference Server dashboard](https://landscape.fnal.gov/monitor/d/wCbOi6D4k/triton-inference-server?orgId=1&var-namespace=triton) (the throughput panel below was added there) |
| AmSC/NERSC shared service | `triton-cluster-svc.ml4phys.com:443`, TLS | [Triton Inference Server](https://amsc-d3.ml4phys.com/grafana/d/slEY4dsZk/triton-inference-server?orgId=1) (per-pod request counts, success and failure), [Triton Instance Diagnostics](https://amsc-d3.ml4phys.com/grafana/d/dfuwo27pm3gg0b/triton-instance-diagnostics?orgId=1&var-model=dnnroi-icarus-plane0) (per model), [Envoy proxy monitoring, gRPC](https://amsc-d3.ml4phys.com/grafana/d/beidja4ourr40f/envoy-proxy-monitoring-grpc?orgId=1&var-cluster=triton-inference-service) (request rates and upstream timings at the proxy) |
| Perlmutter per-node | `localhost:8001` on the job's node | No dashboard; the wrapper saves the Triton `/metrics` page to a log every 60 s |

Client-side job monitoring for every grid run is the [FIFE batch dashboard](https://fifemon.fnal.gov/monitor/d/000000116/user-batch-details?orgId=1&var-cluster=fifebatch&var-user=<USER>). It shows jobs, not Triton: use it with the server dashboards above, not instead of them. Set the model variable on the Triton dashboards to the DNN ROI models (`dnnroi-icarus-plane0`, `dnnroi-icarus-plane1`). The AmSC dashboards need AmSC access (`docs/00_before_you_start.md`).

## Where the Files Go in the Dev Area

```text
srcs/icaruscode/icaruscode/TPC/ICARUSWireCell/icarus/*.jsonnet     <- the Triton jsonnets (from wirecell/icarus/)
srcs/icaruscode/fcl/reco/Stage0/data/stage0-dnnroi-triton*.fcl     <- the fcls (from fcl/dnnroi/)
```

Both directories install their contents with a glob or `install_fhicl()`. Run `mrb i` after changing a jsonnet: `WIRECELL_PATH` points at the installed copy in `localProducts`, so an edit in `srcs/` alone has no effect.

> 📝 **Tarball note:** the fcl must live in the source tree to be packaged in the grid tarball. A loose copy beside the dev area works for a local `lar` test but is not shipped with the job.

## Data and MC Variants

Use `stage0_run2_wcdnn_icarus.fcl` (the data variant, as in `fcl/dnnroi/`) for real data. The `_mc` variant fails on data with a missing `raw::OpDetWaveform 'shifted'` product, and the data variant fails on MC detsim files with a `TriggerConfigurationExtraction` error. Both are expected mismatches.

## Local Triton Server

Launch from a plain host shell on the GPVM, not from inside the SL7 container. `server/local_triton/build_run_apptainer_triton.sh` builds `triton.sif` from `server/local_triton/triton.def` (the `tritonserver:24.05-py3` image) and starts the server. Once the image exists, the run step on its own is:

```bash
cd <TRITON_PROJECT>        # contains models/ and triton.sif
apptainer run --nv -B $(pwd)/models:/models triton.sif --log-verbose=1 --log-error=1
```

Defaults are HTTP 8000, gRPC 8001, metrics 8002, model repository `/models`. Expected layout:

```text
models/
  dnnroi-icarus-plane0/{config.pbtxt,1/model.pt}
  dnnroi-icarus-plane1/{config.pbtxt,1/model.pt}
  cvn/{config.pbtxt,1/model.graphdef}
```

The `cvn` model (TensorFlow graphdef) is served from the same local repository. The model files are kept in the repository next to their configs, in `server/models/<model>/1/` (`model.pt` for the two DNN ROI planes, `model.graphdef` for `cvn`); `triton.sif` is not stored.

The configs are in `server/models/`: plane 0 (`max_batch_size: 1`, input `INPUT__0` `[3,1056,1024]`, output `OUTPUT__0` `[1,1056,1024]`), plane 1 (the same with `[3,1400,1024]` and `[1,1400,1024]`) and `cvn`. If "port already in use" appears, look for a stale server with `lsof -i :8001`. If `--nv` finds no GPU files on a node, the models run on CPU instances.

## Readiness Check Over a gRPC-only Endpoint

EAF and the NERSC endpoint sit behind a gRPC-only Envoy proxy, so a plain `curl` to the HTTP health route gives a meaningless `grpc-status: 2`. Use `grpcurl` with the Triton protos instead:

```bash
grpcurl -insecure -proto grpc_service.proto -d '{"name": "dnnroi-icarus-plane0"}' \
  triton.fnal.gov:443 inference.GRPCInferenceService/ModelReady
```

> ⚠️ **Plain `curl` will mislead you here:** a gRPC-only proxy answers HTTP health routes with `grpc-status: 2`.

`{"ready": true}` means the model is loaded. An empty `{}` means the server does not currently have that model loaded; in one case this cleared after the server was restarted so it reloaded from the model store (MinIO at the time). `-d` must precede the host, and `grpc_service.proto` plus `model_config.proto` must be passed or found, because the proxy does not offer reflection.

## Test One File

```bash
lar -c stage0-dnnroi-tritoneaf.fcl -S inputfiles.list --process-name redo --no-output -n 1
```

A good run logs `Connected to Triton at <host>:<port> (TLS=on|off)` and ends with `Events total = 1 passed = 1 failed = 0`. Pick a real data file; MC inputs will not work with the data fcl.

## Analysing the Logs

The extraction script and notebook for the grid logs are in `analysis/notebooks/dnnroi/` (`analysis/README.md`).

## Grid Submission

The XMLs and the wave-submission and summary scripts are in `grid/dnnroi/` (`grid/README.md`). Points that mattered in practice:

- The full EL9 submission sequence and the log backup notes are in `docs/10_job_submission_cheatsheet.md`.
- Make the tarball with `make_tarball.sh` after `mrb i` (steps and checks in `docs/10`, "Build the Code Tarball"), and rebuild it if the input list is part of what you changed.
- Run `project.py` from the directory containing `inputfiles.list` (how to generate it: `docs/10`, "Make the Input File List").
- On EL9 nodes, export `EXPERIMENT=icarus` in the live shell, and point `TMPDIR`, `XDG_CACHE_HOME`, `JSTMPDIR` and `JOBSUB_TMPDIR` at a scratch directory if the home quota is small.
- For Perlmutter use `--site=NERSC-Perlmutter-CPU` and do not add `--offsite`; `jobsub_submit` rejects the two together.
- `jobsub_rm` needs `-G icarus`.
- Failed inference calls do not fail the job (it still exits 0), so scan the logs for `Infer() failed` rather than relying on `project.py --check` (`docs/13`).

## Known Failure Signatures

| Where | Symptom | Cause |
|---|---|---|
| icaruscode v10_20_09p01 | `OmnibusSigProc::restore_baseline` "empty waveform" in `decon2droiWE`, about 90-95% of jobs | Signal-processing bug upstream of inference. No longer seen in v10_24_00. |
| v10_24_00, some runs | `DaqDecoderICARUSPMT: No DAQ configuration found for PMT readout board ...` | Missing PMT board configuration metadata for those runs; unrelated to Triton. |
| Any Triton client | `no healthy upstream`, `Socket closed`, HTTP/2 504 | Server side or proxy unavailable under load; see `docs/13`. |

## Server-side Throughput Panel (Grafana)

A throughput panel for the EAF "Triton Inference Server" dashboard, titled "Inference Throughput (req/s)", unit requests/sec, legend `{{pod}}`:

```text
sum by (pod) (rate(nv_inference_count{namespace="$namespace", prometheus_replica="$replica"}[$__rate_interval]))
```

Related metrics are `nv_inference_queue_duration_us`, `nv_inference_compute_infer_duration_us` and `nv_inference_request_success`. Mean compute time per request is `rate(nv_inference_compute_infer_duration_us)/rate(nv_inference_request_success)`.

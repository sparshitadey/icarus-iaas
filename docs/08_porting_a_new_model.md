# 08 -- Porting a New Model

> NuGraph2 is the benchmark implementation. DNN ROI is a second worked example that runs inside WireCell rather than an art module. The method is intended to be model-agnostic.

---

NuGraph2 is used here as the worked benchmark because it exercises the complete IaaS chain: FHiCL configuration, Triton model access, EAF deployment, grid submission, diagnostics, and stress testing.

DNN ROI (`docs/12`) is the concrete example of how a second ICARUS ML inference component was moved onto the same infrastructure. The broader goal is to make the pattern portable wherever inference becomes a production bottleneck: keep the submission, monitoring, and diagnostic machinery; swap the model-specific contract.

> ⚠️ **Adaptation Rule:** do not copy NuGraph labels blindly into a new model. Copy the method, then replace the producer labels, tensor names, product labels, model name, and dictionary entries with the target model's real contract.

## The Mental Model

A model runs through Triton in two halves:

```
   ICARUS / LArSoft job (CLIENT)                 Triton server (SERVER)
   ─────────────────────────────                 ──────────────────────
   an art module + its .fcl    ── gRPC over ──▶   model_repository/
   (e.g. NuGraphInferenceSonic)   the network     <model>/1/model.py (+ weights)
                                                   <model>/config.pbtxt
```

To adapt the workflow to another model you touch **both halves**, but only the parts that describe the target
model's tensors, name, and output products. Everything about *how* the client
talks to the server, *where* the server runs, and *how* you submit grid jobs is
reused unchanged.

---

## What Is MODEL-SPECIFIC (NuGraph and DNN ROI Side by Side)

| # | Component | NuGraph reference | DNN ROI equivalent | Lives in |
|---|-----------|-------------------|----------------|----------|
| 1 | **Triton model name** | `nugraph2_icarus_mpvmprbnb` | `dnnroi-icarus-plane0`, `dnnroi-icarus-plane1` | server bucket + your fcl |
| 2 | **`config.pbtxt`** (server) | NuGraph input/output tensor names, shapes, dtypes | `INPUT__0` `[3,H,1024]` -> `OUTPUT__0` `[1,H,1024]`, `max_batch_size: 1` | `server/models/<model>/config.pbtxt` |
| 3 | **`model.py` + weights** (server) | NuGraph checkpoint + forward() | TorchScript `model.pt` per plane (libtorch backend, no `model.py`) | `server/models/<model>/1/` (deployed by model owner) |
| 4 | **Server-side python env** | needed `pynvml` workaround, `FeatureExtension` in `nugraph.util` | libtorch backend: the Triton image must be new enough for the PyTorch that saved the model | server image / models-env |
| 5 | **Inference module fcl** | `nugraph_icarus_triton*.fcl` sets the module + URL + model name | WireCell `TritonService` in the jsonnet; fcl lists the WireCell plugins and jsonnet | `fcl/dnnroi/`, jsonnet in `ICARUSWireCell/icarus/` |
| 6 | **Top-level test fcl** | `testinference_slice_icarus_triton*.fcl` (#includes the above) | the Stage0 fcl itself (`stage0-dnnroi-triton*.fcl`) | `fcl/dnnroi/` |
| 7 | **ROOT dictionary entries** | had to add `art::Assns<anab::FeatureVector<N>, recob::Hit>` etc. to `IcarusObj/classes_def.xml` + `classes.h` | none needed so far (outputs are standard Stage0 products) | `dictionaries/` + `srcs/.../IcarusObj/` |
| 8 | **The inference module .cc** | porting `libtorch single-slice` -> `NuSonic multi-slice` | none; the client is WireCell's `TritonService` (no new icaruscode module) | `icaruscode` / `larrecodnn` |

That's the whole list. If you've handled 1-8, you have adapted the workflow for a new model.

> The reference fcls are now real (`fcl/nugraph/`), so the field-by-field mapping for
> items 1, 5, 6 is concrete -- see **`fcl/dnnroi/README.md`** and `docs/12` for the DNN ROI counterpart. `dictionaries/` now holds the full real `classes_def.xml` for
> item 7, with the NuGraph additions marked `<!--New Add -->`.

## What Is INFRASTRUCTURE (Reuse As-is, Do NOT Reinvent)

- GPVM login, SL7 container, `setup_icarus.sh`, `setup icaruscode`, token auth -- see `docs/01`.
- The Triton **launch mechanism** (apptainer, the `setup_tritonserver-*.sh` pattern) -- `docs/03`.
- The **EAF deployment** pattern and `triton.fnal.gov:443` endpoint -- `docs/04`.
- **Grid submission** via `project.py` + an XML stage definition -- `docs/05`.
- **Monitoring**: Prometheus/Grafana, Landscape, model-store (RustFS) dashboards -- `docs/06`.
- The **stress-test methodology** and the metrics that matter (queue time, pending
  requests, per-inference compute time, success rate) -- `docs/06`.

---

## The Four Modules You Should Know (Single->multi, Libtorch->NuSonic)

There are four flavours of the inference module. The axes are **(libtorch vs NuSonic/Triton)**
and **(single-slice vs multi-slice)**:

| | single slice | multi slice |
|--|--------------|-------------|
| **libtorch (local)** | `larrecodnn` `NuGraphInference_module.cc` | `icaruscode` `ICARUSNuGraphInference_module.cc` |
| **NuSonic (Triton)** | `larrecodnn` `NuGraphInferenceSonicTriton_module.cc` | **the goal -- being built** |

- We started from **libtorch, single slice** and reached **NuSonic, single slice** (stages a + b).
- We want **NuSonic, multi slice**, which is needed to push enough concurrent
  requests to actually saturate the server.
- For another model: find its equivalents of these modules. If the target model already has a
  Sonic/Triton module, you may be able to skip straight to the fcl-level work.
  If it only has a libtorch module, the .cc port is part of the job (item 8).

Reference links (NuGraph):
- libtorch single: `larrecodnn/NuGraph/NuGraphInference_module.cc`
- NuSonic single: `larrecodnn/NuGraph/NuGraphInferenceSonicTriton_module.cc`
- libtorch multi (ICARUS): `icaruscode/TPC/NuGraph/ICARUSNuGraphInference_module.cc`

---

## Step-by-step Adaptation Checklist

> Tick these in order. Each step has a "done when" so you know to move on.

### Phase 0 -- Environment (One-time, Identical to NuGraph)
- [ ] Get onto a GPVM and into the SL7 image -- `docs/01`.
- [ ] Set up `icaruscode` + your dev area, get a token -- `docs/01`.
- [ ] **Done when:** `echo $MRB_TOP` points at *your* dev area, not `/cvmfs/...`
      (see Error 90 in `docs/07`).

### Phase 1 -- Get a Working Reference Chain for the Target Model (No Triton Yet)
- [ ] Find the branch / code that already runs the target model in the ICARUS chain. (For
      NuGraph this was Riccardo & Giuseppe's branch.) Ask the ML reco group.
- [ ] Run the target model locally (libtorch) end-to-end on ~5 events; confirm exit code 0.
- [ ] **Done when:** you can produce a valid output ROOT file with the target model's products
      and inspect its TTrees (`docs/02`).

### Phase 2 -- (a) Target Model via Local Triton on the GPVM (CPU)
- [ ] Deploy / locate the target model in a Triton `model_repository` with a
      `config.pbtxt` -- `server/`. Get its **model name** and tensor spec.
- [ ] Create the Triton fcl (and, for a WireCell-hosted model, the jsonnet) from the NuGraph or DNN ROI
      templates; set the model name + `localhost` URL.
- [ ] Spin up the local Triton server, run the client fcl.
- [ ] **Done when:** the server log shows the target model `READY` and the metrics
      endpoint reports successful inference requests (`docs/03`, `docs/06`).

### Phase 3 -- (B) Target Model via EAF (GPU)
- [ ] Ask the model owner to upload the target model to the EAF `triton-models` bucket
      and fix its `config.pbtxt` -- `docs/04`.
- [ ] Request EAF + RustFS access via Service Desk if you don't have it.
- [ ] Duplicate your fcls to `..._eaf.fcl`, point them at `triton.fnal.gov:443`.
- [ ] **Done when:** a job runs against EAF with exit code 0 and the **server-side**
      dashboard (Landscape) shows it running on GPU.

### Phase 4 -- Validate + Stress Test
- [ ] Run the standard event-count scans; reproduce the time/memory/throughput plots
      (`analysis/notebooks`, `docs/06`).
- [ ] Submit grid jobs and scale up (1k -> 10k jobs) -- `docs/05`.
- [ ] Watch for the saturation signatures (queue time, pending request count) and
      compare the target model's behaviour to NuGraph and to the MicroBooNE failure regime.
- [ ] **Done when:** you can state whether the target model stays in the stable regime or hits
      saturation, with dashboard evidence.

### Phase 5 -- (C) NERSC / AmSC *(Done for DNN ROI, Not Yet for NuGraph)*
- [ ] Get NERSC / American Science Cloud accounts.
- [ ] Re-point the server URL (and set `use_ssl`/`ssl` to match the endpoint); the client should otherwise be unchanged. DNN ROI did this with a one-line jsonnet change per endpoint (`docs/12`).
- [ ] **Done when:** the same job runs against a non-EAF GPU endpoint. Results for DNN ROI are in `docs/13`.

---

## Common Issues That Will Bite You (Learned the Hard Way on NuGraph)

- **Most "file not found" (Error 90) errors are environment problems, not missing
  files.** If `$MRB_TOP` is empty you're running global `lar`, not your local build.
  Re-source `localProducts*/setup` + `mrbsetenv` + `mrbslp`. See `docs/07`.
- **A missing ROOT dictionary (Error 7)** for a model's output associations means
  you must register those classes in `IcarusObj/classes_def.xml` and `classes.h`,
  then rebuild. The target model's output products may differ from NuGraph's. See `dictionaries/`.
- **"Unknown model" (Error 65) is usually a server-side environment failure**, not a
  bad URL -- check the *server* logs (Landscape), not just your client log.
- **The "CPU Memory/Time" label in the LArSoft summary is misleading** -- it prints
  the same string regardless of CPU/GPU. Add a print of `torch.cuda.is_available()`
  / device in `model.py` to confirm you're actually on GPU.
- **More files-per-job ≠ more concurrency.** Files run sequentially within a job; to
  raise concurrency you need multi-slice / multi-batch processing, not bigger jobs.
- **Small batches hide the GPU speedup.** At 5 events CPU and GPU look similar; the
  win shows up at scale.

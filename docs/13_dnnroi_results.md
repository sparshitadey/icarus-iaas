# 13 -- DNN ROI Scale-test Results

> Measured behaviour of DNN ROI inference on CPU, EAF, and NERSC (shared service and per-node GPU), from grid job logs and server metrics. Numbers are from the Run 2 data tests of Sep-Oct 2026 on icaruscode v10_24_00.

---

> 📝 **Presentation:** [ICARUS DNN ROI IaaS presentation (SBN DocDB 49777)](https://sbn-docdb.fnal.gov/cgi-bin/sso/ShowDocument?docid=49777). Treat it as a benchmark of which plots can be replicated with this kit; the analysis has been updated since (see `docs/13_dnnroi_results.md`).

Uncertainties are bootstrap standard errors over jobs. Timing uses only "clean" steps, meaning every inference call in that DNN ROI step succeeded; failed calls are reported separately. The analysis scripts (`analysis/notebooks/dnnroi/`) read each job's `log.tar` (see `analysis/README.md`).

## Configurations Tested

| Label | Client | Server |
|---|---|---|
| CPU only | FermiGrid, Torch inside the job | none |
| FG -> EAF | FermiGrid | EAF Triton (`triton.fnal.gov`) |
| FG -> NERSC | FermiGrid | AmSC/NERSC shared Triton service, over the WAN |
| NERSC -> NERSC | Perlmutter CPU jobs | AmSC/NERSC shared Triton service |
| NERSC per-node | Perlmutter jobs | Triton started on the same GPU node as the jobs, `localhost:8001` |

## Failed Inference Calls

| Run | Calls | Failed | Main reason |
|---|---|---|---|
| CPU only | 59,280 | 0% | - |
| FG -> NERSC, 50 jobs | 59,280 | 2.1% | Socket closed |
| FG -> EAF, 100 jobs | 118,560 | 11.8% | no healthy upstream |
| NERSC -> NERSC, 498 jobs | 548,040 | 17.2% | no healthy upstream |
| NERSC per-node, 49 jobs (re-run) | 58,128 | 0% | - |
| FG -> NERSC, 3000 jobs | 3,216,240 | 8.5% | HTTP/2 504, Socket closed, upstream connect errors |
| FG -> EAF, 3000 jobs | 3,300,318 | 62.6% | no healthy upstream, failed to connect |

- A failed call is not retried. The DNN ROI step carries on without model output for that chunk and the job exits 0, so no job failed because of Triton. The effect of a missing chunk on the DNN ROI output has not been established.
- An earlier per-node attempt failed every call because the local server stopped while loading `dnnroi-icarus-plane1` (a PyTorch "Expected Tuple but got String" error, probably a model saved with a newer PyTorch than the older Triton image). A newer image fixed it.
- In the first hour of the shared-service runs, very short "calls" were instant `no healthy upstream` refusals, not inference; real inference was about 0.22 s per call.

## Matched Comparison (50 Common Input Files)

| Configuration | Median per call [s] | Inference wait per event [s] | Time per event [s] | Event speed-up vs CPU |
|---|---|---|---|---|
| CPU only | 7.2 | 208.0 +- 10.8 | 435 +- 22 | 1.00 |
| FG -> NERSC | 10.1 | 275.7 +- 0.3 | 596 +- 15 | 0.73 +- 0.04 |
| FG -> EAF | 0.208 | 6.8 +- 0.1 | 264 +- 11 | 1.64 +- 0.11 |
| NERSC -> NERSC | 0.223 | 5.7 | 216 | 2.01 +- 0.10 |

Inference alone is about 48% of a CPU event, so the whole-event speed-up from removing inference entirely would be capped near 1.9x.

## Per-node GPU Run (45 Common Files)

The per-node run covered 45 distinct input files, so it is reported separately and is not mixed into the 50-file table above.

| Quantity | Value |
|---|---|
| Failed calls | 0 of 58,128 (job logs and server metrics agree) |
| Per call, job side (bare gRPC) | median 51 ms, 90% 67 ms |
| Server queue / GPU compute | about 0.07 ms / about 28 ms |
| Inference wait per event | 1.68 +- 0.01 s |
| Time per event | 319.1 +- 2.1 s (1.39 +- 0.08x vs CPU) |
| Request rate | about 3.3 req/s typical, peak 5.3 |

> ✅ **Reliability:** zero failed calls, the first fully clean IaaS run.

The GPUs were close to idle, and the extra time per event is outside inference. The reading so far is CPU contention from many jobs sharing one node; this has not been confirmed.

## Where the Time Goes

- Pure inference per call at the server: CPU 7.2 s, NERSC GPU about 20 ms, EAF MIG slice about 100 ms.
- FG -> NERSC wait per event 275.7 s = 274.7 s WAN + 0.5 s GPU + 0.5 s client overhead. The WAN cost is about 9.8 s per call.
- FG -> EAF wait per event 6.8 s = 4.1 s network + 2.4 s GPU + 0.2 s client overhead.
- Each request is about 4-5 MB, roughly 1,200 blocking round trips per job.
- On equal client hardware (CPU on fnpc22/23 = 341 +- 3 s per event) EAF gives 1.81 +- 0.02x and NERSC -> NERSC 1.58 +- 0.01x.
- Memory per job (median peak): CPU 8.3 GB; Triton clients 4.7-4.9 GB.

## Server-side Observations

- NERSC shared service: up to about 75 req/s, queue below 0.2 ms, compute 18-20 ms per request; one of about three GPUs busy at peak. It was not GPU-limited.
- EAF 3000-job ramp: about 53 req/s, queue about 3 s in the first wave and 10-20 s spikes when later bursts started faster than new servers; compute about 100 ms under load. Servers scaled from 1 to 4-6. A replica cap combined with autoscaling lag is the working explanation (not confirmed).
- Input stage-in at NERSC (OpenSearch `fife-dh-*`, pairing `starting_file_transfer` and `finished_file_transfer` by `uuid`): median 14 s per file, p99 34 s.

## Capacity Estimates (Not Tested)

Core-hours per million events: CPU about 121k, EAF about 73k, NERSC shared service about 60k, NERSC per-node about 89k. GPU-hours per million events (compute only): about 133 on NERSC A100 and 667 on an EAF MIG slice.

## Practical Notes for Running at Scale

> ⚠️ **Failed calls still exit 0.** Do not trust the job exit code on its own.

- Scan every job log for `Infer() failed` and treat a non-zero count as a failed job; `project.py --check` will not see it.
- Check model readiness (`docs/12`) before starting a campaign; the first hour of some runs was lost to an endpoint that was not yet serving.
- A warning from `restore_baseline` about zeroed non-finite samples appeared at the same rate in the CPU run as in the Triton runs, so it comes from the input data or signal processing, not from IaaS.
- Roughly 2-3% of jobs in large runs fail for reasons unrelated to Triton (empty inputs, bad DAQ data).

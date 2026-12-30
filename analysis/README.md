# Analysis and Scale-Test Plots

> Scripts and notebooks that turn job logs and server metrics into timing, memory, throughput, and queueing plots.

---

Notebooks and helpers to turn job logs into the time / memory / throughput / queue
plots used to characterise the server's behaviour (`docs/06`).

## DNN ROI Analysis Kit

> 📝 **Presentation:** [ICARUS DNN ROI IaaS presentation (SBN DocDB 49777)](https://sbn-docdb.fnal.gov/cgi-bin/sso/ShowDocument?docid=49777). Treat it as a benchmark of which plots can be replicated with this kit; the analysis has been updated since (see `docs/13_dnnroi_results.md`).

The kit used for the DNN ROI scale tests (`docs/13`) is in `notebooks/dnnroi/`:

- `notebooks/dnnroi/iaas_memcheck.py` -- runs the notebook's loading and timing steps outside Jupyter and prints the peak memory after each step (useful for large `calls.csv` files).
- `notebooks/dnnroi/plot_gen.py` -- plots the average time per DNN ROI call by FermiGrid node generation, CPU in the job vs Triton on EAF, from a CSV with `config`, `node_gen`, `jobs`, `per_call_s` and `per_call_s_err` columns.
- `notebooks/dnnroi/iaas_extract.py` -- reads each grid job's `log.tar` and writes CSVs (including `fails.csv` for failed inference calls).
- `notebooks/dnnroi/iaas_analysis_v2.ipynb` -- builds the tables and plots from those CSVs.
- `notebooks/dnnroi/transfer_time.ipynb` -- histogram and cumulative plot of the input-file copy time per job (median, 90% and 99% marked), from an OpenSearch `fife-dh-*` export; the export steps are in `docs/14`. Set `CSV_PATH`, `BINNED` (histogram export or one row per transfer) and `RUN_LABEL` in the settings block.
- `notebooks/dnnroi/configs_template.txt` -- copy to `configs.txt` and list one run per line (path to the job directories).

```bash
cd notebooks/dnnroi
python3 iaas_extract.py --config configs.txt --out /path/to/csvs
IAAS_DATA=/path/to/csvs jupyter notebook iaas_analysis_v2.ipynb
```

Settings written for ICARUS: `DECON_MODULES` in `iaas_extract.py`, `N_MODULES` and `CALLS_PER_NODE` in the notebook (each marked `>>> EDIT`). Include a CPU-only run on the same input files, since the speed-up plots compare against it. If a run shows logs but zero DNN ROI steps, grep a `larStage0.out` for `Infer took`: the log format probably differs. Failed inference calls do not fail the job (it exits 0), so check `fails.csv`.

## NuGraph Notebooks (Still to Come)

These go in `notebooks/` next to the DNN ROI kit.

- `notebooks/scale_plots.ipynb` -- **TODO: add the NuGraph plotting notebook.** Reads
  the per-job time/memory summaries and plots, for a CPU-vs-GPU event-count scan:
  - Runtime (real time) vs number of events
  - Throughput (events/s) vs number of events
  - Memory (VmHWM) vs number of events
- `notebooks/log_failure_scan.ipynb` -- **TODO: add the batch log-scan notebook.**
  Walks the unpacked `log.tar` of many grid jobs and flags
  error/exception/failure/timeout patterns, to find failure modes at scale.

## Data Sources

- Client side: the `larStageN.out` / `TimeTracker` / `MemoryTracker` summaries in each
  job's output dir; unpack `log.tar` for the rest.
- Server side: Triton `:8002/metrics` (via Grafana), and the Landscape Triton-logs and
  model-store dashboards for EAF.

## Reminder on the "Edge Effect"

Partial files (event counts that aren't a full multiple of the 20-events/file size)
produce a temporary ACLiC ROOT file -> a memory/latency bump. It's **not a bug**.
Filter to full-file multiples or merge inputs when interpreting plots (`docs/06`).

> The canonical NuGraph notebooks + data points live in the original working-area /
> shared notebook. Drop copies here so the same plotting code can be reused for
> any target-model scale test; the DNN ROI results in `docs/13` come from this kind of analysis.

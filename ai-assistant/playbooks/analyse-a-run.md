# Playbook: Analyse a Run

> From grid job logs to timing, failure, memory and transfer-time tables and plots. 📊

---

Guides: `analysis/README.md` (the kit), `docs/10` (log backup), `docs/13` (reference results and how they were built), `docs/14` (transfer times).

## Ask First

1. Which runs exist, and where are their `log.tar` files or unpacked job directories? A run is one configuration (for example CPU only, FG to EAF).
2. Is there a CPU-only run on the same input files? The speed-up plots compare against it.
3. Is this DNN ROI or NuGraph? The kit in `analysis/notebooks/dnnroi/` is written for DNN ROI.

## Steps

1. **Back up the logs first** (`docs/10`, "Back Up log.tar Files"). Measure one job's `log.tar` before copying a whole run.
2. **Write `configs.txt`:** copy `analysis/notebooks/dnnroi/configs_template.txt` and list one run per line (path to the job directories). Comment out configurations that have not been run; the notebook expects only what is listed.
3. **Extract:**
   ```bash
   cd analysis/notebooks/dnnroi
   python3 iaas_extract.py --config configs.txt --out /path/to/csvs
   ```
   This writes the CSVs, including `fails.csv` for failed inference calls.
4. **Check the extraction before plotting.** If a run shows logs but zero DNN ROI steps, grep a `larStage0.out` for `Infer took`: the log format probably differs from what the script expects.
5. **Open the notebook:** `IAAS_DATA=/path/to/csvs jupyter notebook iaas_analysis_v2.ipynb`. Edit the lines marked `>>> EDIT` (`N_MODULES`, `CALLS_PER_NODE`; `DECON_MODULES` is in `iaas_extract.py`).
6. **Optional extras:**
   - Large `calls.csv`: `iaas_memcheck.py` runs the loading and timing steps outside Jupyter and prints peak memory after each step.
   - Per-node-generation plot: `plot_gen.py`, from a CSV with `config`, `node_gen`, `jobs`, `per_call_s`, `per_call_s_err`.
   - Input transfer times: export from OpenSearch following `docs/14`, then run `transfer_time.ipynb` (set `CSV_PATH`, `BINNED`, `RUN_LABEL`).
7. **Report with the caveats the docs use:** failed calls are not retried and the job exits 0; timing uses only "clean" steps (every call in the step succeeded); uncertainties are bootstrap standard errors over jobs; compare configurations on common input files.

## Interpreting

- Compare with `docs/13`, but do not present its numbers as a prediction for a new run.
- Say "has not been confirmed" for anything the docs say that about (for example the reading that the per-node run is limited by CPU contention).
- For NuGraph scale plots, partial files (event counts not a multiple of 20 events per file) give a temporary ACLiC file and a memory or latency bump. That is not a bug; filter to full-file multiples (`analysis/README.md`).

## Not Documented Yet

- The NuGraph plotting and log-scan notebooks are not in the repository yet (`analysis/README.md`, `ongoing/FILES_TO_ADD.md`).

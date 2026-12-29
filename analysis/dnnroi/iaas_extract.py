#!/usr/bin/env python3
"""
iaas_extract.py - turn DNN ROI grid job logs into CSV tables for the analysis notebook.

This is the script I used to pull numbers out of the
ICARUS DNN ROI inference-as-a-service test runs (CPU only, FermiGrid -> EAF,
FermiGrid -> NERSC SPIN, NERSC -> SPIN and per-node Triton on Perlmutter) in autumn
2026. I've tidied it up so that you can run it on your own grid output too. If anything
is unclear or breaks, give me a shout - it's very likely my fault, not yours.

What it does
------------
Each grid job submitted with project.py / larbatch leaves a log.tar in its own job
directory. This script opens every log.tar you point it at, reads the lar log inside,
and writes four CSV files that iaas_analysis_v2.ipynb loads:

    jobs.csv    one row per job: host, exit status, events, time per event, CPU and
                wall time, peak memory, decon2droi module times, failure signature,
                input file, Triton endpoint, number of failed inference calls, ...
    nodes.csv   one row per DNN ROI step ("... inference done"): job, time, volume, plane, ms
    calls.csv   one row per Triton call ("Infer took X ms"): job, time, plane, ms
                (large; use --gzip-calls to write calls.csv.gz instead)
    fails.csv   one row per failed Triton call ("Infer() failed: <message>")

It also writes run_info.json (what was run, when, and with which settings) and prints
a per-configuration summary at the end. Please do glance at that summary before opening
the notebook: it's the quickest way to catch a wrong path in configs.txt, which is much
less fun to discover from a plot that looks odd.

Only the Python standard library is used, so there's no environment to set up: plain
python3 on a GPVM (EL9 or SL7) is enough.

How to run it
-------------
    python3 iaas_extract.py --config configs.txt --out /path/to/output_dir

configs.txt has one run ("configuration") per line: a short label, then a glob that
matches that run's job directories (one directory per job, each holding a log.tar).
Lines starting with '#' are ignored. Example:

    # label       glob of job directories
    cpu           /exp/icarus/data/users/<you>/IaaS/dnnroi_logs/v10_24_00/cpu_test_v1/50/*
    nersc_spin    /exp/icarus/data/users/<you>/IaaS/dnnroi_logs/v10_24_00/nersc_test_v2/50_atnersc/*

>>> IF YOU'RE NOT ME: your file locations go in YOUR configs.txt, not in this script,
>>> so you shouldn't need to touch the code for that.
>>> If you can, reuse the labels the notebook already knows (cpu, fg_eaf, fg_nersc,
>>> nersc_spin, nersc_pernode, fg_nersc_ramp, fg_eaf_ramp). The notebook compares every
>>> run with "cpu" and gives each known label its colour and display name, so a brand
>>> new label will still work but may look a bit plain. A CPU-only run on the same input
>>> files is what makes the speed-up plots meaningful, so do include one if you can.

What the logs must contain
--------------------------
The DNN ROI numbers come from WireCell / Triton client log lines like these
(the patterns are in the "LOG LINES" section below):

    [12:34:56.789] ... dnnroi0u ... (this: 1234 ms) ... inference done   -> nodes.csv
    [12:34:56.789] ... TritonService:dnnroi_u> Infer took 210 ms        -> calls.csv
    [12:34:56.789] ... TritonService:dnnroi_v> Infer() failed: <msg>    -> fails.csv
    Connected to Triton at <host:port> (TLS=on)                         -> jobs.csv
    Full event  <min> <avg> <max> <median> <rms> <n>                    -> jobs.csv
    path:decon2droiEE:WireCellToolkit  <min> <avg> ...                  -> jobs.csv

If a table comes out empty, the most likely reason is that your jobs don't print one
of these lines (a different Triton client version, or timing printouts switched off).
Open one of your larStage0.out files, search for "Infer took", and compare it with the
examples above - that usually settles it in a minute.

One thing worth knowing before you start: a failed inference call does NOT fail the
job. The DNN ROI step just carries on without the model output for that chunk and the
job still exits 0. That's why fails.csv exists, and why I'd always check it rather
than trusting the job exit codes.
"""

import argparse
import csv
import datetime
import glob
import gzip
import json
import os
import re
import sys
import tarfile
from concurrent.futures import ProcessPoolExecutor

# =============================================================================
# >>> SETTINGS: change these for a different user, experiment or job set-up <<<
# Everything I expect someone else might need to change lives in this block.
# If you find yourself editing something further down, let me know and I'll
# move it up here.
# =============================================================================

# Name of the lar stage files inside each log.tar (<prefix>.out, .err, .stat).
# project.py names the first lar stage of a job "larStage0". Change it if your
# job runs the step you want under another stage (or use --stage-prefix).
STAGE_PREFIX = "larStage0"

# WireCell signal-processing modules to report one by one in jobs.csv
# (as <name>_avg_s columns). ICARUS has four TPC volumes (EE, EW, WE, WW).
# SBND folks: you have two, so put your own module names here.
# Every module matching DECON_PATTERN is also summed into decon_total_avg_s,
# whatever its name, so the total is right even if this list is not.
DECON_MODULES = ["decon2droiEE", "decon2droiEW", "decon2droiWE", "decon2droiWW"]
DECON_PATTERN = r"decon2droi\w+"

# Names the DNN ROI models / services carry in the log. "dnnroi" + volume digit +
# plane letter for the per-step lines, "TritonService:dnnroi_<plane>" for the
# per-call lines. Change if your WireCell configuration names them differently.
DNNROI_STEP_TAG = r"dnnroi(\d)([uv])"           # volume digit, plane letter
TRITON_TAG = r"TritonService:dnnroi_([uv])"      # plane letter
TORCH_TAG = r"TorchService:dnnroi_u"             # CPU-only (TorchService) runs
DNN_FRAME_TAG = "dnnsp"                          # tag of the DNN ROI output frame

# Worker-node naming, used for the node_gen column (which machine generation a
# job ran on). FermiGrid nodes are fnpcNNNNN: the thousands give the
# generation (fnpc22045 -> fnpc22). NERSC Perlmutter nodes are nidNNNNNN.
# Add your site's pattern here if your jobs run somewhere else.
HOST_PATTERN = r"(fnpc\d+|nid\d+)"


def node_gen(host):
    """Machine generation from a host name; edit together with HOST_PATTERN."""
    m = re.match(r"fnpc(\d+)", host or "")
    if m:
        return "fnpc%02d" % (int(m.group(1)) // 1000)
    if (host or "").startswith("nid"):
        return "perlmutter"
    return "unknown"


# Default number of parallel worker processes (override with -j). Eight
# keeps things reasonably quick without hogging a shared GPVM.
DEFAULT_WORKERS = 8

# =============================================================================
# LOG LINES: the patterns read from each job's log. Hopefully you won't need
# to touch these; you'd only have to if your client prints its timing in a
# different format.
# =============================================================================

# One DNN ROI step (one TPC volume, one plane) finished; gives the step's time.
RE_TICK = re.compile(r"^\[(\d\d:\d\d:\d\d\.\d+)\].*" + DNNROI_STEP_TAG + r"\D.*\(this: (\d+) ms\).*inference done")
# One Triton call (one chunk of a plane) and its round-trip time.
RE_INFER = re.compile(r"^\[(\d\d:\d\d:\d\d\.\d+)\].*" + TRITON_TAG + r">\s*Infer took (\d+) ms")
# A failed Triton call: the step carries on without DNN output for that chunk.
RE_IFAIL = re.compile(r"^\[(\d\d:\d\d:\d\d\.\d+)\].*" + TRITON_TAG + r">\s*Infer\(\) failed:\s*(.*?)\s*$")
# art TimeTracker summary: time per event (min, avg, max, median, rms, n events).
RE_FULL = re.compile(r"^Full event\s+([\d.eE+-]+)\s+([\d.eE+-]+)\s+([\d.eE+-]+)\s+([\d.eE+-]+)\s+([\d.eE+-]+)\s+(\d+)")
# art TimeTracker line for a signal-processing module (min, avg, ...).
RE_DECON = re.compile(r"^path:(" + DECON_PATTERN + r"):WireCellToolkit\s+([\d.eE+-]+)\s+([\d.eE+-]+)")
# art end-of-job reports.
RE_TRIG = re.compile(r"TrigReport Events total = (\d+) passed = (\d+) failed = (\d+)")
RE_VMHWM = re.compile(r"Peak resident set size usage \(VmHWM\)\s*:\s*([\d.]+)\s*MB")
RE_VMPEAK = re.compile(r"Peak virtual memory usage \(VmPeak\)\s*:\s*([\d.]+)\s*MB")
RE_TIMEREP = re.compile(r"TimeReport CPU = ([\d.]+) Real = ([\d.]+)")
RE_ART = re.compile(r"Art has completed and will exit with status (\d+)")
# Which server the client used, and whether TLS was on.
RE_TRITON_URL = re.compile(r"Connected to Triton at (\S+) \(TLS=(\w+)\)")
# CPU-only runs: the device TorchService loaded the model on.
RE_TORCH = re.compile(TORCH_TAG + r"> loaded model .* to device \"(\w+)\"")
# DNN ROI output frames saved, with their total charge (q=0 means no DNN output).
RE_FSAVE = re.compile(r"FrameSaver: q=(\S+) n=(\d+) tag=" + DNN_FRAME_TAG)
# Any WireCell-style timestamp; the last one anchors the log clock to real time.
RE_TS = re.compile(r"^\[(\d\d:\d\d:\d\d)")
RE_HOST = re.compile(HOST_PATTERN)

# Why a job failed, most specific first (searched in .err, then .out).
# These are the failures I actually ran into. "empty_waveform" was a WireCell
# bug on the WE volume that is fixed from icaruscode v10_24_00, so on a newer
# release you shouldn't see it. Add your own here; the first match wins.
FAIL_SIGS = [
    ("pmt_board_config", re.compile(r"No DAQ configuration found for PMT readout board")),
    ("trigger_decode", re.compile(r"DaqDecoderICARUSTrigger.*|conversion of '-?\d+' to type")),
    ("empty_waveform", re.compile(r"empty waveform")),
    ("product_not_found", re.compile(r"ProductNotFound")),
    ("triton_unavailable", re.compile(r"UNAVAILABLE|DEADLINE_EXCEEDED|failed to connect", re.I)),
    ("bad_alloc", re.compile(r"bad_alloc|std::bad_alloc")),
    ("file_open", re.compile(r"FileOpenError|FatalRootError")),
    ("other_art_exception", re.compile(r"---- \w+ BEGIN")),
]

# Columns of jobs.csv, in order. New columns go at the end so older notebooks
# that read columns by name keep working.
JOB_FIELDS = (["config", "job", "has_log", "host", "node_gen", "input_file", "exit_status", "art_status",
               "fail_sig", "events", "events_passed", "events_failed", "n_events_timed",
               "event_min_s", "event_avg_s", "event_max_s", "event_median_s", "event_rms_s",
               "cpu_s", "real_s", "vmhwm_mb", "vmpeak_mb"]
              + [m + "_avg_s" for m in DECON_MODULES]
              + ["n_node_steps", "n_calls", "triton_url", "triton_tls", "torch_device",
                 "log_end_epoch", "last_ts", "n_infer_fail", "infer_fail_top",
                 "n_dnnsp_frames", "n_dnnsp_frames_q0", "decon_total_avg_s"])

SCRIPT_VERSION = "2026-11-30"


# =============================================================================
# Reading one job
# =============================================================================

def read_member(tf, name):
    """Text of one file inside the tarball ('' if it is not there)."""
    for cand in (name, "./" + name):
        try:
            f = tf.extractfile(cand)
            if f is not None:
                return f.read().decode("utf-8", errors="replace")
        except KeyError:
            continue
    return ""


def member_mtime(tf, name):
    """When the job last wrote a file in the tarball (epoch seconds), or ''."""
    for cand in (name, "./" + name):
        try:
            return int(tf.getmember(cand).mtime)
        except KeyError:
            continue
    return ""


def process_job(args):
    """Read one job's log.tar; return (jobs row, nodes rows, calls rows, fails rows)."""
    label, jobdir, want_calls, stage = args
    job = os.path.basename(os.path.normpath(jobdir))
    row = {"config": label, "job": job, "has_log": 0}
    nodes, calls, fails = [], [], []
    tpath = os.path.join(jobdir, "log.tar")
    if not os.path.isfile(tpath):
        return row, nodes, calls, fails
    row["has_log"] = 1
    try:
        tf = tarfile.open(tpath)
    except Exception:  # corrupt or partial tarball
        row["fail_sig"] = "unreadable_log_tar"
        return row, nodes, calls, fails
    with tf:
        out = read_member(tf, stage + ".out")
        err = read_member(tf, stage + ".err")
        stat = read_member(tf, stage + ".stat").strip()
        host = read_member(tf, "hostname.txt").strip()
        inp = read_member(tf, "condor_lar_input.list").strip().splitlines()
        row["log_end_epoch"] = member_mtime(tf, stage + ".out")
    m = RE_HOST.search(host)
    row["host"] = m.group(1) if m else host
    row["node_gen"] = node_gen(row["host"])
    row["input_file"] = os.path.basename(inp[0]) if inp else ""
    row["exit_status"] = stat

    seen = set()
    decon = {}
    last_ts = ""
    for line in out.splitlines():
        if line.startswith("["):
            m = RE_TS.match(line)
            if m:
                last_ts = m.group(1)
        if "inference done" in line:
            m = RE_TICK.search(line)
            if m:
                # Each step is printed twice (two loggers, sometimes in two
                # formats), so keep only one of each or everything counts double.
                key = m.groups()
                if key in seen:
                    continue
                seen.add(key)
                nodes.append((label, job, m.group(1), int(m.group(2)), m.group(3), int(m.group(4))))
            continue
        if "Infer() failed" in line:
            m = RE_IFAIL.search(line)
            if m:
                fails.append((label, job, m.group(1), m.group(2), m.group(3)[:80]))
            continue
        if want_calls and "Infer took" in line:
            m = RE_INFER.search(line)
            if m:
                calls.append((label, job, m.group(1), m.group(2), int(m.group(3))))
            continue
        m = RE_FULL.match(line)
        if m:
            row["event_min_s"], row["event_avg_s"], row["event_max_s"] = m.group(1), m.group(2), m.group(3)
            row["event_median_s"], row["event_rms_s"], row["n_events_timed"] = m.group(4), m.group(5), m.group(6)
            continue
        m = RE_DECON.match(line)
        if m:
            decon[m.group(1)] = m.group(3)  # average time per event
            continue
        m = RE_TRIG.search(line)
        if m:
            row["events"], row["events_passed"], row["events_failed"] = m.groups()
            continue
        m = RE_VMHWM.search(line)
        if m:
            row["vmhwm_mb"] = m.group(1)
            continue
        m = RE_VMPEAK.search(line)
        if m:
            row["vmpeak_mb"] = m.group(1)
            continue
        m = RE_TIMEREP.search(line)
        if m:
            row["cpu_s"], row["real_s"] = m.groups()
            continue
        m = RE_ART.search(line)
        if m:
            row["art_status"] = m.group(1)
            continue
        if "Connected to Triton" in line and "triton_url" not in row:
            m = RE_TRITON_URL.search(line)
            if m:
                row["triton_url"], row["triton_tls"] = m.groups()
            continue
        if "loaded model" in line and "torch_device" not in row:
            m = RE_TORCH.search(line)
            if m:
                row["torch_device"] = m.group(1)

    for k in DECON_MODULES:
        row[k + "_avg_s"] = decon.get(k, "")
    if decon:
        try:
            row["decon_total_avg_s"] = "%.6g" % sum(float(v) for v in decon.values())
        except ValueError:
            row["decon_total_avg_s"] = ""
    row["last_ts"] = last_ts

    # Failed Triton calls. The job still exits 0 when these happen (the sneaky
    # part), so they have to be counted explicitly.
    row["n_infer_fail"] = len(fails)
    if fails:
        msgs = {}
        for f_ in fails:
            msgs[f_[4]] = msgs.get(f_[4], 0) + 1
        row["infer_fail_top"] = max(msgs, key=msgs.get)

    # DNN ROI output frames, and how many carry zero total charge (no DNN output).
    nq = nz = 0
    for txt in (err, out):
        for m in RE_FSAVE.finditer(txt):
            nq += 1
            try:
                nz += float(m.group(1)) == 0.0
            except ValueError:
                pass
        if nq:
            break
    row["n_dnnsp_frames"], row["n_dnnsp_frames_q0"] = nq, nz
    row["n_node_steps"] = len(nodes)
    row["n_calls"] = len(calls)

    # Why the job failed, if it did.
    if row.get("exit_status") not in ("", "0") or row.get("art_status") not in (None, "0"):
        sig = "unknown"
        for name, rx in FAIL_SIGS:
            if rx.search(err) or rx.search(out):
                sig = name
                break
        row["fail_sig"] = sig
    return row, nodes, calls, fails


# =============================================================================
# Reading the configuration file
# =============================================================================

def read_config(path):
    """[(label, glob), ...] from configs.txt, with clear errors for bad lines."""
    runs = []
    with open(path) as f:
        for n, ln in enumerate(f, 1):
            ln = ln.strip()
            if not ln or ln.startswith("#"):
                continue
            parts = ln.split(None, 1)
            if len(parts) != 2:
                sys.exit("%s line %d: expected '<label> <glob of job directories>', got: %r" % (path, n, ln))
            runs.append((parts[0], parts[1].strip()))
    if not runs:
        sys.exit("%s has no configuration lines" % path)
    return runs


# =============================================================================
# Main
# =============================================================================

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--config", required=True, help="file with '<label> <glob>' lines (your file locations)")
    ap.add_argument("--out", required=True, help="output directory for the CSVs")
    ap.add_argument("--no-calls", action="store_true", help="skip the per-call 'Infer took' table")
    ap.add_argument("--gzip-calls", action="store_true", help="write calls.csv.gz instead of calls.csv")
    ap.add_argument("--stage-prefix", default=STAGE_PREFIX,
                    help="name of the stage files in log.tar (default %s)" % STAGE_PREFIX)
    ap.add_argument("-j", "--jobs", type=int, default=DEFAULT_WORKERS,
                    help="parallel workers (default %d)" % DEFAULT_WORKERS)
    a = ap.parse_args()

    runs = read_config(a.config)
    tasks, found = [], {}
    for label, pattern in runs:
        dirs = sorted(d for d in glob.glob(pattern) if os.path.isdir(d))
        found[label] = len(dirs)
        if dirs:
            print("%-14s %5d job dirs  (%s)" % (label, len(dirs), pattern), file=sys.stderr)
        else:
            print("WARNING: %-14s found NO job directories: check the path %s" % (label, pattern),
                  file=sys.stderr)
        tasks += [(label, d, not a.no_calls, a.stage_prefix) for d in dirs]
    if not tasks:
        sys.exit("no job directories found - check the paths in %s" % a.config)

    os.makedirs(a.out, exist_ok=True)
    jf = open(os.path.join(a.out, "jobs.csv"), "w", newline="")
    nf = open(os.path.join(a.out, "nodes.csv"), "w", newline="")
    cpath = os.path.join(a.out, "calls.csv.gz" if a.gzip_calls else "calls.csv")
    cf = gzip.open(cpath, "wt", newline="") if a.gzip_calls else open(cpath, "w", newline="")
    ff = open(os.path.join(a.out, "fails.csv"), "w", newline="")
    jw = csv.DictWriter(jf, fieldnames=JOB_FIELDS, extrasaction="ignore")
    nw, cw, fw = csv.writer(nf), csv.writer(cf), csv.writer(ff)
    jw.writeheader()
    nw.writerow(["config", "job", "time", "volume", "plane", "ms"])
    cw.writerow(["config", "job", "time", "plane", "ms"])
    fw.writerow(["config", "job", "time", "plane", "msg"])

    # Per-configuration tallies for the summary printed at the end.
    stats = {label: dict(jobs=0, with_log=0, failed=0, steps=0, calls=0, failed_calls=0,
                         jobs_with_failed_calls=0) for label, _ in runs}
    done = 0
    with ProcessPoolExecutor(max_workers=a.jobs) as ex:
        for row, nodes, calls, fails in ex.map(process_job, tasks, chunksize=8):
            jw.writerow(row)
            nw.writerows(nodes)
            cw.writerows(calls)
            fw.writerows(fails)
            s = stats[row["config"]]
            s["jobs"] += 1
            s["with_log"] += row.get("has_log", 0)
            s["failed"] += 1 if row.get("fail_sig") else 0
            s["steps"] += len(nodes)
            s["calls"] += len(calls)
            s["failed_calls"] += len(fails)
            s["jobs_with_failed_calls"] += 1 if fails else 0
            done += 1
            if done % 200 == 0:
                print("  %d / %d jobs" % (done, len(tasks)), file=sys.stderr)
    for f in (jf, nf, cf, ff):
        f.close()

    with open(os.path.join(a.out, "run_info.json"), "w") as f:
        json.dump({"script": os.path.basename(__file__), "script_version": SCRIPT_VERSION,
                   "run_at": datetime.datetime.now().isoformat(timespec="seconds"),
                   "config_file": os.path.abspath(a.config), "configurations": runs,
                   "job_dirs_found": found, "stage_prefix": a.stage_prefix,
                   "decon_modules": DECON_MODULES, "calls_table": not a.no_calls}, f, indent=2)

    print("\nSummary (worth a quick look before opening the notebook):", file=sys.stderr)
    print("%-14s %6s %6s %7s %8s %9s %8s %13s" % ("config", "jobs", "logs", "failed", "steps",
                                                   "calls", "failed", "jobs w/ fails"), file=sys.stderr)
    for label, _ in runs:
        s = stats[label]
        print("%-14s %6d %6d %7d %8d %9d %8d %13d" % (label, s["jobs"], s["with_log"], s["failed"], s["steps"],
                                                       s["calls"], s["failed_calls"], s["jobs_with_failed_calls"]),
              file=sys.stderr)
        if s["with_log"] and not s["steps"]:
            print("  ^ no DNN ROI steps found: check the log line patterns and --stage-prefix", file=sys.stderr)
    print("\nwrote %s, run_info.json in %s" % (", ".join(("jobs.csv", "nodes.csv", os.path.basename(cpath),
                                                          "fails.csv")), a.out), file=sys.stderr)


if __name__ == "__main__":
    main()

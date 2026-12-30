#!/usr/bin/env python3
"""Reproduce the notebook's loading and timing steps outside Jupyter, printing peak memory after each step.
Usage: python3 iaas_memcheck.py [DATA_DIR]"""
import os, sys, resource, time
import pandas as pd

D = sys.argv[1] if len(sys.argv) > 1 else "/path/to/csvs"
t0 = time.time()


def mem(step):
    peak = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / 1024 ** 2   # kB -> GB on Linux
    print(f"{time.time() - t0:6.1f} s  peak RSS {peak:5.2f} GB  after: {step}", flush=True)


print("pandas", pd.__version__, "| address-space limit (ulimit -v):", resource.getrlimit(resource.RLIMIT_AS))
for f in ("jobs.csv", "nodes.csv", "calls.csv", "calls.csv.gz"):
    p = os.path.join(D, f)
    if os.path.exists(p):
        print(f"  {f}: {os.path.getsize(p) / 1e6:.0f} MB")
jobs = pd.read_csv(os.path.join(D, "jobs.csv")); mem(f"jobs.csv ({len(jobs):,} rows)")
nodes = pd.read_csv(os.path.join(D, "nodes.csv"), dtype={"volume": "int8", "ms": "int32"}); mem(f"nodes.csv ({len(nodes):,} rows)")
nodes["tod"] = (pd.to_numeric(nodes["time"].str.slice(0, 2)) * 3600 + pd.to_numeric(nodes["time"].str.slice(3, 5)) * 60 + pd.to_numeric(nodes["time"].str.slice(6))).astype("float32")
nodes = nodes.drop(columns=["time"]); mem("timestamps converted")
cp = next((os.path.join(D, f) for f in ("calls.csv", "calls.csv.gz") if os.path.exists(os.path.join(D, f))), None)
if cp:
    n = 0
    for ch in pd.read_csv(cp, usecols=["config", "job", "ms"], dtype={"ms": "int32"}, chunksize=2_000_000):
        n += len(ch)
    mem(f"calls read in chunks ({n:,} rows)")
print("timing columns present:", {"log_end_epoch", "last_ts"} <= set(jobs.columns))
if {"log_end_epoch", "last_ts"} <= set(jobs.columns):
    jobs["t_end"] = pd.to_numeric(jobs.log_end_epoch, errors="coerce")
    ok = jobs.last_ts.notna() & (jobs.last_ts.astype(str).str.count(":") == 2)
    jobs["last_tod"] = float("nan")
    jobs.loc[ok, "last_tod"] = (lambda t: pd.to_numeric(t.str.slice(0, 2)) * 3600 + pd.to_numeric(t.str.slice(3, 5)) * 60 + pd.to_numeric(t.str.slice(6)))(jobs.loc[ok, "last_ts"].astype(str))
    key = nodes[["config", "job"]].merge(jobs[["config", "job", "t_end", "last_tod"]], on=["config", "job"], how="left")
    mem("timing merge")
    nodes["epoch"] = key.t_end.values - ((key.last_tod.values - nodes.tod.values) % 86400)
    mem("epoch computed")
    print(pd.to_datetime(nodes.epoch.dropna().agg(["min", "max"]), unit="s", utc=True))
print("done")

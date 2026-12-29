#!/bin/bash
# summarise_triton_run.sh
#
# Client-side summary of a DNN ROI Triton grid run, read from each job's log.tar. Thought it might be better to spit out some standard numbers for diagnostics
#
# Usage:   summarise_triton_run.sh <logdir> [label]
# Example: summarise_triton_run.sh /pnfs/icarus/scratch/users/<USER>/dnnroi/v10_24_00/nersc_test_v1/50 nersc_50
#
# Writes <label>_jobs.csv (one row per job) and prints a summary.
#
# Per job:
#   host           worker node (from hostname.txt)
#   events         events processed (TrigReport Events total)
#   event_*_s      time per event, min/avg/max (TimeTracker "Full event")
#   proc_h         processing time = events x avg time per event (excludes grid start-up)
#   calls          number of Triton inference calls ("Infer took" lines)
#   call_*_ms      client-side time per call, mean/max
#
# Jobs without a log.tar (held, removed, still running) are counted as missing.

set -u
dir=${1:?usage: summarise_triton_run.sh <logdir> [label]}
label=${2:-$(basename "$dir")}
csv="${label}_jobs.csv"

echo "job,host,node_gen,events,event_min_s,event_avg_s,event_max_s,proc_h,calls,call_mean_ms,call_max_ms" > "$csv"

missing=0
cap=""
for d in "$dir"/*/; do
  t="${d}log.tar"
  job=$(basename "$d")
  if [ ! -f "$t" ]; then missing=$((missing+1)); continue; fi

  # Event cap passed to lar (-n N), read once
  if [ -z "$cap" ]; then
    cap=$(tar -xOf "$t" ./commandStage0.txt 2>/dev/null | grep -o -- '-n [0-9]*' | awk '{print $2}')
  fi

  # Worker node, e.g. <USER>-<CLUSTER>-25-fnpc23107.fnal.gov -> fnpc23107, generation 23
  host=$(tar -xOf "$t" ./hostname.txt 2>/dev/null | head -1 | grep -o 'fnpc[0-9]*' | head -1)
  [ -z "$host" ] && host="unknown"
  gen=$(echo "$host" | sed -n 's/fnpc\([0-9]*\)/\1/p' | awk '{print int($1/1000)}')
  [ -z "$gen" ] && gen="NA"

  # Events and time per event
  ev_line=$(tar -xOf "$t" ./larStage0.out 2>/dev/null | awk '
    /TrigReport Events total/ {ev=$5}
    /^Full event/ {mn=$3; av=$4; mx=$5}
    END {printf "%s %s %s %s", (ev==""?0:ev), (mn==""?0:mn), (av==""?0:av), (mx==""?0:mx)}')
  read ev mn av mx <<< "$ev_line"

  # Client-side time per inference call
  call_line=$(tar -xOf "$t" --wildcards '*.out' '*.err' 2>/dev/null | grep "Infer took" | awk '
    {for (i=1; i<=NF; i++) if ($i=="took") {v=$(i+1); n++; s+=v; if (v>m) m=v}}
    END {if (n) printf "%d %.0f %.0f", n, s/n, m; else printf "0 0 0"}')
  read calls cmean cmax <<< "$call_line"

  proc=$(awk -v e="$ev" -v a="$av" 'BEGIN {printf "%.2f", e*a/3600}')
  echo "$job,$host,$gen,$ev,$mn,$av,$mx,$proc,$calls,$cmean,$cmax" >> "$csv"
done

echo "Run: $label ($dir)"
echo "Per-job table: $csv"
echo "Jobs without log.tar (held/removed/running): $missing"

awk -F, -v cap="${cap:-NA}" 'NR>1 {
    n++; ev+=$4; evw+=$4*$6
    if (cap!="NA" && $4<cap) short++
    if (n==1 || $6<amin) amin=$6; if ($6>amax) amax=$6
    if (n==1 || $8<pmin) pmin=$8; if ($8>pmax) pmax=$8; ps+=$8
    c+=$9; cs+=$9*$10; if ($11>cmax) cmax=$11
    if (n==1 || $10<cmn) cmn=$10; if ($10>cmx) cmx=$10
    g[$3]++; gs[$3]+=$6
  }
  END {
    if (!n) {print "No completed jobs found."; exit}
    printf "Completed jobs: %d\n", n
    printf "Events: %d total, cap per job = %s, jobs below cap (ran whole file) = %d\n", ev, cap, short
    printf "Time per event: mean %.0f s (job averages %.0f-%.0f s)\n", evw/ev, amin, amax
    printf "Processing time per job: mean %.1f h (%.1f-%.1f h), excludes grid start-up\n", ps/n, pmin, pmax
    printf "Inference calls: %d total, %.1f per event\n", c, c/ev
    printf "Client-side time per call: mean %.0f ms (job means %.0f-%.0f ms), max %.0f ms\n", cs/c, cmn, cmx, cmax
    printf "Time per event spent waiting on inference: ~%.0f s (~%.0f%%)\n", (cs/c)*(c/ev)/1000, 100*(cs/c)*(c/ev)/1000/(evw/ev)
    print "Time per event by node generation (fnpcNN...):"
    for (k in g) printf "  gen %s: %d jobs, mean of job averages %.0f s\n", k, g[k], gs[k]/g[k]
  }' "$csv"

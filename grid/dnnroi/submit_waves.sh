#!/bin/bash
# submit_waves.sh
#
# Submit a project.py stage in timed waves, each wave using its own slice of the
# input list and its own my_version (so outputs, logs and workdirs never collide).
#
# Usage:
#   ./submit_waves.sh -x <template.xml> -s <stage> [-n waves] [-j jobs_per_wave] [-w wait_minutes] [-t tag] [-d]
#
# Example (6 waves of 500 jobs, 30 min apart as a first test to see how far this can push the server):
#   ./submit_waves.sh -x nersc_ramp.xml -s dnn_roi_nersc_test -n 6 -j 500 -w 30 -t ramp
#
# Options:
#   -x  template XML (unchanged; per-wave copies are generated from it)
#   -s  stage name to submit
#   -n  number of waves (default 6)
#   -j  jobs per wave; must match <numjobs> in the XML (default 500)
#   -w  minutes to wait between waves (default 30)
#   -t  tag for my_version, giving <tag>_w0, <tag>_w1, ... (default ramp)
#   -d  dry run: generate and check the per-wave XMLs, but do not submit (good for a quick test run first that this is working as intended - takes seconds)
#
# Requirements in the template XML:
#   <!ENTITY my_version "...">      used in outdir, logdir and workdir
#   <inputlist>FILE</inputlist>     one file per line, at least waves x jobs lines
#
# Run from the directory containing the XML and input list, on EL9, inside tmux:
#   tmux new -s ramp
#   ./submit_waves.sh -x nersc_ramp.xml -s dnn_roi_nersc_test
#
# A log of submission times is appended to <tag>_submit_log.txt (can also view in Fermigrid dashboard: e.g. https://fifemon.fnal.gov/monitor/d/000000116/user-batch-details?orgId=1&var-cluster=fifebatch&var-user=<USER>&from=now-24h&to=now)

set -u

waves=6
jobs=500
wait_min=30
tag=ramp
dry=0
xml=""
stage=""

while getopts "x:s:n:j:w:t:d" opt; do
  case $opt in
    x) xml=$OPTARG ;;
    s) stage=$OPTARG ;;
    n) waves=$OPTARG ;;
    j) jobs=$OPTARG ;;
    w) wait_min=$OPTARG ;;
    t) tag=$OPTARG ;;
    d) dry=1 ;;
    *) sed -n '2,30p' "$0"; exit 1 ;;
  esac
done

die() { echo "ERROR: $*" >&2; exit 1; }

[ -n "$xml" ] && [ -n "$stage" ] || { sed -n '2,30p' "$0"; exit 1; }
[ -f "$xml" ] || die "template XML not found: $xml"

# Checks on the template
inputlist=$(grep -o '<inputlist>[^<]*</inputlist>' "$xml" | sed 's#<inputlist>\(.*\)</inputlist>#\1#')
[ -n "$inputlist" ] || die "no <inputlist> line found in $xml"
[ -f "$inputlist" ] || die "input list not found: $inputlist (run from the directory containing it)"
grep -q '<!ENTITY my_version "' "$xml" || die "no my_version entity found in $xml"
grep -q '&my_version;' "$xml" || die "&my_version; is not used anywhere (outdir/logdir/workdir would collide)"
grep '<workdir>' "$xml" | grep -q '&my_version;' || die "<workdir> does not use &my_version; (waves would share a workdir)"

xml_jobs=$(grep -o '<numjobs>[0-9]*</numjobs>' "$xml" | grep -o '[0-9]*')
[ "$xml_jobs" = "$jobs" ] || die "<numjobs> in XML is $xml_jobs but -j is $jobs"

nfiles=$(grep -c . "$inputlist")
need=$((waves * jobs))
[ "$nfiles" -ge "$need" ] || die "input list has $nfiles files, need $need ($waves waves x $jobs jobs)"

if ! grep -q 'release 9' /etc/redhat-release 2>/dev/null; then
  echo "WARNING: this does not look like EL9 - job submission may fail (you may be in the SL7 container)"
fi

base=$(basename "$xml" .xml)
log="${tag}_submit_log.txt"

# Build the per-wave input lists and XMLs
for ((i=0; i<waves; i++)); do
  list="${tag}_w${i}.list"
  sed -n "$((i*jobs+1)),$(((i+1)*jobs))p" "$inputlist" > "$list"
  out="${base}_${tag}_w${i}.xml"
  sed -e "s#<!ENTITY my_version \"[^\"]*\">#<!ENTITY my_version \"${tag}_w${i}\">#" \
      -e "s#<inputlist>[^<]*</inputlist>#<inputlist>${list}</inputlist>#" \
      "$xml" > "$out"
  echo "wave $i: $out -> $(grep -c . "$list") files, my_version ${tag}_w${i}"
done

if [ "$dry" -eq 1 ]; then
  echo "Dry run: per-wave XMLs and lists written, nothing submitted."
  exit 0
fi

echo "Submitting $waves waves of $jobs jobs, $wait_min min apart. Log: $log"
for ((i=0; i<waves; i++)); do
  out="${base}_${tag}_w${i}.xml"
  htgettoken -a htvaultprod.fnal.gov -i icarus || die "token refresh failed before wave $i"
  if project.py --xml "$out" --stage "$stage" --submit; then
    echo "wave $i submitted at $(date '+%Y-%m-%d %H:%M:%S %Z') ($out)" | tee -a "$log"
  else
    echo "wave $i FAILED to submit at $(date '+%Y-%m-%d %H:%M:%S %Z') ($out)" | tee -a "$log"
    die "stopping; fix the problem and resubmit remaining waves by hand"
  fi
  if [ $i -lt $((waves-1)) ]; then
    echo "sleeping $wait_min min before wave $((i+1))..."
    sleep $((wait_min*60))
  fi
done
echo "All $waves waves submitted." | tee -a "$log"
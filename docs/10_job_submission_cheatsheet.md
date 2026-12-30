# 10 -- Job Submission Cheatsheet

> A compact copy-paste reference for `project.py`, `jobsub`, held jobs, log extraction, and dashboard checks.

---

This is the short copy-paste version of `docs/05_grid_submission.md`. Use the longer guide when something fails.

> ⚠️ **Before Scaling Up:** start with one small validation job, inspect the logs, and only then increase the job count. Grid submission is easy to scale up, but failed paths, wrong FHiCL includes, or oversized resource requests also scale up very quickly.

## Command Map

| Task | Command Family | Where To Look |
|---|---|---|
| Submit a stage | `project.py --submit` | XML in `grid/` |
| Check outputs | `project.py --check` | Stage output directory |
| Recover failures | `project.py --makeup` | After fixing XML/resources |
| Inspect queue | `jobsub_q` | FIFE dashboard |
| Diagnose logs | `tar -xf log.tar` + `grep` | `larStage0.out`, `larStage0.err`, `Stage0.fcl` |

## Start an SL7 Session and Set Up ICARUS

```bash
sh /exp/$(id -ng)/data/users/vito/podman/start_SL7dev_jsl.sh
source /cvmfs/icarus.opensciencegrid.org/products/icarus/setup_icarus.sh
setup icaruscode v10_06_00_01p01 -q e26:prof
cd /exp/icarus/app/users/<USER>/<DEV_AREA>
source localProducts_larsoft_v10_06_00_e26_prof/setup
mrbslp
```

For a full rebuild, prefer `icarusbuild02` rather than a GPVM. On GPVMs you may be restricted to fewer cores; on the build node you can use a larger build command such as:

```bash
mrb i -j20
```

## Token and LArBatch

```bash
htgettoken -a htvaultprod.fnal.gov -i icarus
unsetup larbatch
setup larbatch v01_61_00
```

The LArBatch version matters because this version of `project.py` handles the bearer-token workflow.

## Submit From Native EL9 (icaruscode v10_24_00 and Later)

The SL7 container steps above are for the older releases. For the DNN ROI work (icaruscode v10_24_00) the submission was done from a native EL9 GPVM shell, not inside the SL7 container. 🧭

```bash
# 1. LArBatch and project.py for EL9 (once per new shell)
source /exp/$(id -ng)/data/users/vito/podman/setup_larbatch_el9.sh
source /exp/sbnd/app/users/vito/products/setup_project_py_el9.sh

# 2. Token
htgettoken -a htvaultprod.fnal.gov -i icarus

# 3. Experiment name must be set in the live shell (also fine in ~/.bashrc)
export EXPERIMENT=icarus

# 4. If the home quota is small, point the jobsub scratch areas elsewhere
mkdir -p /tmp/${USER}_jobsub_tmp
export TMPDIR=/tmp/${USER}_jobsub_tmp
export XDG_CACHE_HOME=$TMPDIR
export JSTMPDIR=$TMPDIR
export JOBSUB_TMPDIR=$TMPDIR

# 5. The code tarball (built beforehand in the dev area; see "Build the Code Tarball" below)
#    mrb i -j20            # -j20 on icarusbuild02
#    make_tarball.sh /pnfs/icarus/resilient/users/<USER>/tarballs/icaruscode-v10_24_00_tritoneaf.tar.gz

# 6. Submit from the directory that holds the input file list
cd <DIRECTORY_WITH_inputfiles.list>
project.py --xml eafsubmit_dnnroi.xml --stage <STAGE> --submit
project.py --xml eafsubmit_dnnroi.xml --stage <STAGE> --check
```

What to remember:

| Point | Why |
|---|---|
| The setup scripts do not persist between sessions | Source both again in every fresh EL9 shell |
| `EXPERIMENT=icarus` | Without it `project.py` and `jobsub` do not pick up the experiment |
| Tarball in `/pnfs/icarus/resilient/` | The resilient tier is the right place for a tarball that many jobs fetch (about 290-300 MB for these builds) |
| fcl in `srcs/icaruscode/fcl/reco/Stage0/data/` | An fcl outside the installed fcl area is not packaged in the tarball; the XML then refers to the bare file name |
| Rebuild the tarball after `mrb i` | Jsonnet and fcl changes only reach the jobs through a new tarball |
| `jobsub_rm --jobid <CLUSTER> -G icarus` | `-G icarus` is needed; the `--user` form was not accepted |
| `--site=NERSC-Perlmutter-CPU` without `--offsite` | The two options are rejected together |
| Check logs, not only `--check` | A failed inference call does not fail the job (`docs/13`) |

> 💡 Start with one job (`numevents` small), unpack its `log.tar`, and only then raise the job count. The DNN ROI XMLs are in `grid/dnnroi/`.

## Build the Code Tarball

Grid jobs do not see your dev area. They unpack a tarball of it, which the XML names in `<local>`. Any change to a jsonnet, fcl or C++ file reaches the jobs only through a new tarball. 📦

The tarball for the DNN ROI runs was built in the SL7 container, in the dev area, on `icarusbuild02`. The EL9 shell is for submission only.

```bash
# 1. Enter the environment and the dev area (the top of the area, where localProducts_* lives, not inside it)
source /cvmfs/icarus.opensciencegrid.org/products/icarus/setup_icarus.sh
cd /exp/icarus/app/users/<USER>/<DEV_AREA>            # e.g. icaruscode-v10_24_00_tar
source localProducts*/setup

# 2. Reinstall, so edits in srcs/ reach the installed copies the tarball is made from
cd $MRB_BUILDDIR && mrbsetenv && cd ..
mrb i -j20 && mrbslp                                 # -j20 on icarusbuild02, smaller on a GPVM

# 3. Make the tarball, from the dev area top
make_tarball.sh /pnfs/icarus/resilient/users/<USER>/tarballs/icaruscode-v10_24_00_<variant>.tar.gz

# 4. Check size and contents
ls -lh /pnfs/icarus/resilient/users/<USER>/tarballs/
tar -tzf /pnfs/icarus/resilient/users/<USER>/tarballs/icaruscode-v10_24_00_<variant>.tar.gz \
  | grep -E "<variant>\.(fcl|jsonnet)"
```

| Point | Why |
|---|---|
| Run it from the top of the dev area | The tarball is of the working area (the local release area), so the working directory decides what is packed |
| Give every change a new tarball name (for example `..._tritonnersc_v2.tar.gz`) | The earlier tarball stays usable, and runs from different builds do not get mixed up |
| Point `<local>` in the XML at the new file, and give the stage a new `my_version` | The XML reads the path at submission; a new `my_version` keeps the outputs separate |
| Expect about 290-300 MB for the DNN ROI builds | The NuGraph builds on `v10_06_00_04p04` were about 668 MB |
| Check that the fcl and the jsonnet you changed are listed in the tarball | If they are missing, the fcl was not in the installed fcl area (see the table above) |
| Jsonnet content can be read from the tarball | List it with `tar -tzf`, then `tar -xzOf <tarball> <path from the listing> | grep -n "url\|use_ssl"` shows the endpoint the jobs will use |

Resilient dCache is the right place for a tarball that many jobs fetch, but tarballs left there have gone missing before. Keep a copy somewhere longer-lived and copy it back if the original disappears:

```bash
mkdir -p /pnfs/icarus/persistent/users/<USER>/tarballs
cp /pnfs/icarus/resilient/users/<USER>/tarballs/icaruscode-v10_24_00_<variant>.tar.gz \
   /pnfs/icarus/persistent/users/<USER>/tarballs/
```

> 💡 `makeStrippedTarball.sh` is an alternative that was noted for making a smaller tarball. It was not used for the DNN ROI runs, and how much smaller it comes out has not been measured here.

## Submit, Check, Retry

```bash
cd /exp/icarus/app/users/<USER>/<DEV_AREA>/GridWork

project.py --xml testsubmit.xml --stage ng2test --submit
project.py --xml testsubmit.xml --stage ng2test --check
project.py --xml testsubmit.xml --stage ng2test --makeup
project.py --xml testsubmit.xml --stage ng2test --clean
```

## Job Status

```bash
jobsub_q --user <USER> -G icarus
jobsub_q --hold --user <USER> -G icarus
jobsub_rm --jobid <PID>
```

Release or remove held jobs:

```bash
jobsub_release --constraint '(JobStatus=?=5) && (Owner=?="<USER>")'
jobsub_rm      --constraint '(JobStatus=?=5) && (Owner=?="<USER>")'
```

Be careful with this one; it removes all jobs owned by the user:

```bash
jobsub_rm --constraint '(Owner=?="<USER>")'
```

## After a Job Finishes

In the job output directory:

```bash
cat larStage0.out
less larStage0.err
cat Stage0.fcl

tar -tf log.tar
mkdir -p log_unpack
tar -xf log.tar -C log_unpack
cd log_unpack

grep -Rni "error\|exception\|failed\|triton\|cannot\|file\|art::Exception" .
```

## Back Up log.tar Files

Job outputs and logs in `/pnfs/icarus/scratch/` are subject to the scratch cleanup policy and may be removed, so copy the `log.tar` files you need for analysis to persistent storage as soon as a run finishes. The DNN ROI analysis (`analysis/notebooks/dnnroi/`) reads these files directly. 💾

```bash
# Where the run's logs are (the <logdir> of the XML) and where to keep them
SRC=/pnfs/icarus/scratch/users/<USER>/dnnroi/<RELEASE>/<RUN_NAME>
DST=/exp/icarus/data/users/<USER>/IaaS/dnnroi_logs/<RELEASE>/<RUN_NAME>
mkdir -p $DST

# Measure first: size of one log.tar, then the whole run
ls -lh $(ls -d $SRC/*/ | head -1)log.tar
du -sh $SRC

# Copy only the logs, keeping the job sub-directory names
cd $SRC
for d in */; do
  [ -f "$d/log.tar" ] && mkdir -p "$DST/$d" && cp -p "$d/log.tar" "$DST/$d/"
done
```

Then run `iaas_extract.py` on the backed-up folder; its CSVs are small and are the files worth keeping next to the logs.

How heavy is it? The size per job was not recorded in this repository, so measure one `log.tar` with the commands above and scale. The table is a guide to scaling only, with the per-job size as the unknown:

| Item | Size | Note |
|---|---|---|
| Tarball (`icaruscode-<release>_<variant>.tar.gz`) | about 290-300 MB each | Seen for these builds; lives in `/pnfs/icarus/resilient/`, not in git |
| One `log.tar` | measure with `ls -lh` | Holds `larStage0.out`, `larStage0.err`, the fcl and a few small files |
| A run of N jobs | N x (one `log.tar`) | 50 jobs, 500 jobs and 3000 jobs scale linearly |
| CSVs from `iaas_extract.py` | small | `jobs.csv`, `nodes.csv`, `calls.csv`, `fails.csv`; `calls.csv` grows with the number of inference calls (about 1,200 per 50-event job) |

> ⚠️ Check the space on the destination (`df -h /exp/icarus/data/users/<USER>`) against N x (one `log.tar`) before copying a 3000-job run, and do not commit logs or tarballs to git (`.gitignore` already excludes tarballs).

## Dashboard Links

Replace `<USER>` with your FNAL username. Keeping the links in code form avoids accidentally hard-coding one person's dashboard into a reusable handoff.

| Dashboard | URL Template |
|---|---|
| User batch dashboard | `https://fifemon.fnal.gov/monitor/d/000000116/user-batch-details?orgId=1&var-cluster=fifebatch&var-user=<USER>&from=now-15m&to=now` |
| Held jobs | `https://fifemon.fnal.gov/monitor/d/000000146/why-are-my-jobs-held?orgId=1&var-user=<USER>` |

## Scaling Notes

- ICARUS currently limits submissions to about 10k jobs at a time.
- More files per job usually means longer jobs, not more parallel inference requests.
- For true concurrency pressure, move towards multi-slice or multi-batch processing.
- Save dashboard snapshots or exported data after each stress test so timing, queueing, and failure behaviour can be compared later.

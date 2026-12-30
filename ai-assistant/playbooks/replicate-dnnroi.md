# Playbook: Replicate DNN ROI Through Triton

> Run the ICARUS Stage0 DNN ROI step against a Triton server: local, EAF, or the AmSC/NERSC shared service. Work through the steps in order and stop at each check. 🚦

---

Guides to read as you go: `docs/12_dnnroi_triton.md` (main), `docs/10_job_submission_cheatsheet.md` (grid), `docs/11` (model store), `docs/13` (what to expect).

## Ask First

1. Which target: local GPVM, EAF, NERSC shared service, or per-node Perlmutter? (Per-node needs a wrapper that is not in the repository; see the gaps at the end.)
2. The username, the dev area path, and the icaruscode version (the DNN ROI work used `v10_24_00`).
3. Has the access checklist in `docs/00_before_you_start.md` been completed (GPVM, token, EAF, RustFS permission)?
4. Data or MC? Use the data fcl (`stage0_run2_wcdnn_icarus.fcl` based) for real data.

## Steps

1. **Check access.** Walk through `docs/00` and `docs/01`. Fix permission, token and disk problems before anything else.
2. **Copy the client files into the dev area** (`docs/12`, "Where the Files Go"):
   - jsonnets from `wirecell/icarus/` to `srcs/icaruscode/icaruscode/TPC/ICARUSWireCell/icarus/`
   - fcls from `fcl/dnnroi/` to `srcs/icaruscode/fcl/reco/Stage0/data/`
   - Pick the variant that matches the target (`local`, `eaf`, `nersc`, `nersc-localhost`).
3. **Build:** `mrb i` (`-j20` on icarusbuild02, a smaller `-j` on a GPVM). Without it `WIRECELL_PATH` still points at the old installed jsonnet. For grid jobs, then make the code tarball (`docs/10`, "Build the Code Tarball"): from the top of the dev area in the SL7 container, with a new name for every change, and check that your fcl and jsonnet are listed in it.
4. **Make sure the server has the models.**
   - Local: put `server/models/dnnroi-icarus-plane0` and `dnnroi-icarus-plane1` (each with `config.pbtxt` and `1/model.pt`) in the project's `models/` folder; build and start the server from a plain host shell with `server/local_triton/build_run_apptainer_triton.sh`.
   - EAF or NERSC: the models are already deployed. Check readiness with the `grpcurl` command in `docs/12`; `{"ready": true}` is the pass. An empty `{}` means the server does not have that model loaded; ask the server contact (see the README) to restart or reload.
5. **Test one event:**
   ```bash
   lar -c stage0-dnnroi-tritoneaf.fcl -S inputfiles.list --process-name redo --no-output -n 1
   ```
   Pass: `Connected to Triton at <host>:<port> (TLS=on|off)` and `Events total = 1 passed = 1 failed = 0`. The input must be a real data file.
6. **Submit one grid job** (`docs/10`, "Submit From Native EL9"): set up LArBatch, get a token, `export EXPERIMENT=icarus`, make sure `<local>` in the XML names your tarball (inspect it first, `docs/10`, "Unpack and Inspect It"), then `project.py --xml <xml> --stage <stage> --submit` from the directory that holds `inputfiles.list`. XMLs are in `grid/dnnroi/`.
7. **Inspect that job's log before scaling:** unpack `log.tar`, grep for `Infer took` (success) and `Infer() failed` (failure). A job can exit 0 with every call failed.
8. **Scale in waves** with `grid/dnnroi/submit_waves.sh` and summarise with `grid/dnnroi/summarise_triton_run.sh`. Watch the server dashboards listed in `docs/12` while it runs.
9. **Back up the logs** (`docs/10`, "Back Up log.tar Files") and move to `ai-assistant/playbooks/analyse-a-run.md`.

## Expected Behaviour

`docs/13` gives the reference numbers. Do not promise the user a speed-up: shared-service runs lost 2 to 63% of calls under load in the original tests, and the result depends on the client hardware and the server load at the time.

## Stop and Ask When

- A check above fails twice for the same reason.
- The user is about to submit hundreds or thousands of jobs, or to change anything on the model store. Both need the user's explicit go-ahead and, for the model store, the server contact.
- The log shows a signature you cannot match to `docs/12` or `docs/13`.

## Not Documented Yet

- The glidein wrapper for the per-node Perlmutter run (`triton_wrapper.sh`) is not in the repository.
- The input file lists are not in the repository. `docs/10` ("Make the Input File List") shows how to generate `inputfiles.list` and convert it to the XRootD form with `pnfsToXRootD`. Ask the user which dataset to run; it must match the data fcl.
- Where `make_tarball.sh` is installed from. How to use it is in `docs/10`.

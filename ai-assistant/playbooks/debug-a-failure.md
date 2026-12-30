# Playbook: Debug a Failure

> Decide whether a failure is the client, the server, or the infrastructure before changing anything. 🔍

---

Guides: `docs/07_troubleshooting.md` (error catalogue), `docs/09_grep_cheatsheet.md` (patterns), `docs/12` (known signatures), `docs/13` (failure rates under load).

## Ask First

1. What failed: a local `lar` test, a grid job, a whole campaign, the server, or an analysis step?
2. The exact error text and a few lines either side. Ask for the file, not a summary.
3. Where was it running (local, EAF, NERSC shared, per-node) and with which release and fcl?
4. Did it ever work, and what changed since?

## Order of Checks

1. **Environment sanity** (`docs/07`, "Quick Environment Sanity Checks"). A large share of "software" failures are an inactive `mrb` environment, a missing token or a permission problem.
2. **Classify the failure:**

   | Looks like | Probably | Next |
   |---|---|---|
   | Error 90, a fcl or `#include` not found | Client environment (`FHICL_FILE_PATH`), or two fcls listed in the XML | `docs/07`, Error 90 |
   | Error 7, `DictionaryNotFound` | Client build missing a ROOT dictionary | `docs/07`, Error 7; `dictionaries/` |
   | Error 65, "Unknown Model" / "no available versions" | Server side: the model is in the store but failed to load | Server log, not the client log; ask the server contact |
   | Error 1, `AttributeError` inside the model | Wiring is right; the server environment is out of step with the model | Server environment |
   | Error 137 | Grid job out of memory | Raise the XML memory request |
   | Held jobs | Resource request above what the grid gives | `docs/05`; resubmit with adjusted resources |
   | `no healthy upstream`, `Socket closed`, HTTP/2 504 | Server or proxy unavailable under load | `docs/13`; check the dashboards and whether EAF is in maintenance |
   | `OmnibusSigProc::restore_baseline` "empty waveform" | Signal-processing bug in `v10_20_09p01` | Use `v10_24_00` |
   | `DaqDecoderICARUSPMT: No DAQ configuration found ...` | Missing PMT board configuration for those runs; unrelated to Triton | Not a Triton problem; see the gaps below |
   | Job exits 0 but the output looks wrong | Failed inference calls are skipped, not fatal | grep `Infer() failed` |

3. **Check the server separately.** Readiness (`grpcurl` in `docs/12` for EAF and NERSC; `curl localhost:8000/v2/health/ready` locally), server logs (Landscape for EAF), and the request counters (`nv_inference_request_success` and `nv_inference_request_failure`).
4. **Grep the logs** with the patterns in `docs/09`, from an unpacked `log.tar`.
5. **Rule out the infrastructure** before blaming code: EAF maintenance windows, model-store timeouts, `evhtp ODDITY` warnings and an overloaded GPVM are transient (`docs/07`).

## Habits

- Change one thing at a time and re-run the smallest test (`-n 1`).
- Treat the exit code of a Triton job as meaningless on its own.
- Do not propose changes to model dimensions or physics settings for a server-side symptom. In one earlier case the fix was restarting the server so it reloaded the models.
- Keep what is confirmed apart from what is a hypothesis, and say which is which.

## Not Documented Yet

- A full failure-modes write-up does not exist yet. A candidate fix for the PMT board configuration failure (`RequireBoardConfig: false`) was noted but has not been applied or tested; do not present it as a solution.

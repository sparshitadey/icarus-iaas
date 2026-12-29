# To Do -- Follow-ups After the 13 Oct 2026 Presentation

> Things to work on next for the DNN ROI IaaS tests, as noted after the 13 Oct 2026 presentation. 📌

---

1. **Check the actual outputs.** Make a notebook that checks the DNN ROI output quickly, as a validation each time a test is run (so a run that finishes without error is also checked for sensible output).
2. **wct-ci check jsonnet.** Reference noted: `check_pdsp_sim_sp.jsonnet` in `HaiwangYu/wct-ci` (the link in the original note was truncated; add the full path here).
3. **Multi-threading (Meghna's suggestion).** Replace `Pgrapher` by `TbbFlow` in the jsonnet; the plugin list should already include `WireCellTbb`. This is to go from single-threaded to multi-threaded.
4. **Retry for failed calls.** Add a retry function for failed inference calls. At present a failed call is not retried: the DNN ROI step carries on without model output for that chunk and the job still exits 0 (`docs/13`).
5. **Fail loudly, or fall back.** Make the whole event fail visibly when the call does not reach Triton, or add a fallback to CPU (or something similar), so that a run with failed calls cannot pass as a clean one.

## Also Open

- Failure modes write-up (coming soon; see `FILES_TO_ADD.md`).
- Files still to add from the dev area (see `FILES_TO_ADD.md`).

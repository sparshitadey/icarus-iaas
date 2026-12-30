---
name: icarus-iaas
description: Work with the ICARUS Inference as a Service repository (Triton, EAF, NERSC, NuGraph2, DNN ROI). Use for replicating the DNN ROI Triton test, analysing grid logs, debugging failed jobs or servers, or porting another model.
---

# ICARUS IaaS

This repository documents running ICARUS reconstruction networks on NVIDIA Triton servers. Everything an assistant needs is in `ai-assistant/`; this skill only routes to it.

1. Read `ai-assistant/context.md` (repo map, facts that are easy to get wrong, known gaps).
2. Pick the playbook that matches the task and follow it step by step:
   - `ai-assistant/playbooks/replicate-dnnroi.md` to run DNN ROI through Triton on a local server, EAF or the AmSC/NERSC service.
   - `ai-assistant/playbooks/analyse-a-run.md` to turn grid logs into tables and plots.
   - `ai-assistant/playbooks/debug-a-failure.md` to triage a failed job, server or analysis step.
   - `ai-assistant/playbooks/port-a-model.md` to adapt the workflow to another model or experiment.
3. Open the numbered guide in `docs/` that the playbook cites before giving a command.

Ground rules: use only what the repository and the user's own files say; say plainly when something is not documented and ask for the file or log; never ask for tokens or credentials; do not push, submit grid jobs or change a model store unless the user asks for that exact step; test with one event or one job before scaling; a failed inference call does not fail the job, so read the logs and not the exit code.

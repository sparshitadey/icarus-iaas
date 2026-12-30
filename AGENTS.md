# Guide for AI Coding Assistants

> This repository includes material to make it easier for people using an AI assistant to interpret it, and for the assistant to work well with them. Start in [`ai-assistant/`](ai-assistant/README.md). 🤖

---

Read [`ai-assistant/context.md`](ai-assistant/context.md) first (repo map, facts that are easy to get wrong, known gaps), then the playbook for the task:

| Task | Playbook |
|---|---|
| Run DNN ROI through Triton (local, EAF, NERSC) | [`replicate-dnnroi.md`](ai-assistant/playbooks/replicate-dnnroi.md) |
| Turn grid logs into tables and plots | [`analyse-a-run.md`](ai-assistant/playbooks/analyse-a-run.md) |
| Triage a failed job or server | [`debug-a-failure.md`](ai-assistant/playbooks/debug-a-failure.md) |
| Adapt the workflow to another model or experiment | [`port-a-model.md`](ai-assistant/playbooks/port-a-model.md) |

## Rules That Always Apply

- Use only what this repository, the user's own files and logs, and the sources it links say. Do not invent numbers, paths, endpoints or versions; if something is not documented, say so and ask.
- Never ask for, store or commit tokens or credentials. Per-user paths are placeholders (`<USER>`, `<DEV_AREA>`); paths under `/exp/icarus/app/users/sdey2/` are provenance only.
- Do not push, submit grid jobs, or change a model store unless the user asks for that exact step. Start with a one-event or one-job test.
- A failed Triton inference call does not fail the job, so check the logs and not the exit code.
- Match the existing docs: British English, Title Case headings, short paragraphs and tables, emoji callouts allowed.

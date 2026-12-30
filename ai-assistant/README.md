# AI Assistant Support

> This folder is here to make it easier for anyone using an AI assistant to interpret this repository, and to make it easier for the AI they are working with to work with them. 🤖

---

The repository is large: server configs, WireCell jsonnets, fcls, C++ modules, grid XMLs, analysis scripts and sixteen guides. An assistant that has not been told where things are will guess. The files here tell it where things are, which facts are easy to get wrong, what is not documented yet, and how to carry out the common tasks step by step.

## What Is Here

```text
ai-assistant/
├── README.md        <- this page
├── context.md       <- repo map, facts that are easy to get wrong, known gaps
├── prompts.md       <- starter prompts to paste into any assistant
└── playbooks/
    ├── replicate-dnnroi.md   <- run DNN ROI through Triton (local, EAF, NERSC)
    ├── analyse-a-run.md      <- logs to tables and plots
    ├── debug-a-failure.md    <- triage a failed job or server
    └── port-a-model.md       <- adapt the workflow to another model or experiment
```

Two further files sit where assistants look for them automatically: `AGENTS.md` and `CLAUDE.md` in the repository root, and a skill in `.claude/skills/icarus-iaas/`. All of them are short and point back to this folder, so there is one place to keep up to date.

## How To Use It

| Your setup | What to do |
|---|---|
| Claude Code, run from a clone of this repository | Nothing. `CLAUDE.md` is read at the start of the session and the `icarus-iaas` skill is available. Ask for a task, for example "replicate the DNN ROI EAF test". |
| Another coding assistant that reads `AGENTS.md` | Nothing; it picks up `AGENTS.md`. |
| A chat assistant (claude.ai or similar) | Attach `context.md` and the playbook for your task, then paste a prompt from `prompts.md`. |

## Good Habits

- 🔑 Never paste a bearer token, a vault token or a credential into a chat. Tell the assistant that the token step is done.
- 📁 Give it your own paths and names. Every path in the repository that starts with `/exp/icarus/app/users/sdey2/` is provenance, not yours.
- 🧪 Ask for the one-job or one-event test first, and look at the log yourself before scaling up.
- ❓ If the assistant says something is not documented, believe it. Send it the file or log rather than asking it to fill the gap from memory.
- ✅ Check anything that changes a server, a model store or a submission against the guide it cites. Assistants can be wrong.

## Keeping It Current

When a gap listed in `context.md` is closed (for example the NuGraph model config is added, or the input file list is documented), edit that list and the matching playbook in the same commit as the new file.

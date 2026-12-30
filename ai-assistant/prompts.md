# Starter Prompts

> Paste one of these into your assistant, after attaching `context.md` and the matching playbook. Replace the placeholders. ✏️

---

## Replicate the DNN ROI Test

```text
I want to replicate the ICARUS DNN ROI Triton test on <local | EAF | NERSC shared service>.
Use the attached context.md and replicate-dnnroi.md. My username is <USER> and my dev area is
<PATH>. I have / have not completed the access checklist in docs/00. Go one step at a time, tell
me each command before I run it, and stop and ask when something is not documented.
```

## Analyse My Logs

```text
I have grid logs for these runs: <list: CPU, FG to EAF, ...>. They are in <PATH>. Use the attached
context.md and analyse-a-run.md to take me from log.tar files to the tables and plots. Tell me
which settings in the notebook I need to edit, and do not invent numbers.
```

## Something Failed

```text
This <job | server | notebook> failed. Here is the log excerpt / error: <paste>. Use the attached
context.md and debug-a-failure.md. First tell me whether it looks like a client, server or
infrastructure problem and why, then what to check next. Do not suggest changes to the model or
the physics until that is settled.
```

## Adapt This to Another Model

```text
I want to run <MODEL> through Triton for <ICARUS | SBND | other>. Use the attached context.md and
port-a-model.md. Here is the model's input and output description: <paste>. List what I need to
change and what I can reuse, and ask me for anything you need that is not in the repository.
```

## Explain the Repository to Me

```text
I am new to this. Using the attached context.md, explain in plain language what this repository
does, which parts I need for <my task>, and what I should set up first.
```

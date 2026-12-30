# Playbook: Port a New Model

> Adapt the workflow to another network, or another experiment such as SBND. Keep the infrastructure; change only what describes the model. 🔧

---

Guides: `docs/08_porting_a_new_model.md` (the full mapping), `docs/12` (DNN ROI as an example hosted inside another framework), `fcl/nugraph/README.md` and `cpp/README.md` (NuGraph as an example of an art module).

## Ask First

1. The model's contract: framework and backend (TorchScript, TensorFlow graphdef, Python backend), input and output tensor names, shapes and dtypes, batch handling, and the weights file.
2. Where it runs today: an art module, a WireCell node, or something else? That decides which example to copy.
3. Which experiment, release and dev area?
4. Who owns the model store entry and the server environment?

## Choose the Pattern

| The model is called from | Copy | Client change |
|---|---|---|
| An art module | NuGraph2 (`cpp/`, `fcl/nugraph/`) | A Sonic Triton module, its fcl, and ROOT dictionaries for the new products |
| A WireCell step | DNN ROI (`wirecell/icarus/`, `fcl/dnnroi/`) | A `TritonService` block in the jsonnet and the plugin list in the fcl; no new C++ |

## Steps

1. **Fill in the eight model-specific items** in `docs/08` ("What Is MODEL-SPECIFIC"): model name, `config.pbtxt`, model file or `model.py`, server environment, inference fcl, top-level test fcl, dictionary entries, inference module. Do not copy NuGraph labels, tensor names or product labels across; replace them with the real ones.
2. **Lay out the server files** as `server/models/<model>/config.pbtxt` and `server/models/<model>/1/<model file>`. Keep the weights in the repository only if they are small enough (GitHub warns above 50 MB and blocks above 100 MB), and say how they were produced.
3. **Test locally first** with the Apptainer server (`docs/03`, `server/local_triton/`): confirm the model loads and a single request returns the expected shape.
4. **Then EAF** (`docs/04`, `docs/11`): deployment needs the model owner and the server contact. Verify readiness with `grpcurl`.
5. **Single-event `lar` run, then one grid job, then scale** (`docs/05`, `docs/10`). Use the stress-test method in `docs/06`.
6. **Measure** with the analysis kit (`ai-assistant/playbooks/analyse-a-run.md`) and compare against a CPU-only run on the same inputs.
7. **Record what was done** as a new numbered guide, in the style of `docs/12`, and update the documentation index in the README.

## Pitfalls Seen Before

- Missing ROOT dictionaries show up one class at a time (`DictionaryNotFound`); rebuild and read the next error (`docs/07`).
- A model saved with a newer PyTorch than the Triton image fails to load (the DNN ROI per-node attempt failed this way until the image was updated).
- A model that is in the store but fails to load reports "Unknown Model"; read the server log (`docs/07`).
- Multi-slice art modules need running id offsets in the id map; without them `FilterDecoder::writeToEvent` can corrupt the heap (`cpp/README.md`).

## Stop and Ask When

- A change would touch the model store, the server environment or the EAF deployment.
- The user wants production-scale submission before a single-job test has been inspected.

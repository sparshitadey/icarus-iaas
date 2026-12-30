# Triton Model Configs

> One folder per model, named exactly as the model is served, so a folder can be copied straight into a Triton model repository. 📦

---

| Folder | Model | Backend | Used by |
|---|---|---|---|
| `dnnroi-icarus-plane0/` | DNN ROI, plane 0 | libtorch (`pytorch_libtorch`), `max_batch_size: 1`, input `[3,1056,1024]`, output `[1,1056,1024]` | `fcl/dnnroi/`, `docs/12` |
| `dnnroi-icarus-plane1/` | DNN ROI, plane 1 | libtorch, `max_batch_size: 1`, input `[3,1400,1024]`, output `[1,1400,1024]` | `fcl/dnnroi/`, `docs/12` |
| `cvn/` | CVN | TensorFlow graphdef, three 500 x 500 views in, seven outputs | `docs/12` (served from the same local repository) |
| `nugraph2_icarus_mpvmprbnb/` | NuGraph2 | Python backend (`model.py`) | `fcl/nugraph/`, `cpp/`; files still to add (see the folder README) |

Only the `config.pbtxt` files are stored here. The weights (`model.pt`, `model.graphdef`) are not stored in this repository, and they go in the `1/` sub-folder of each model in your local models directory (layout in `docs/12`). The EAF copies of the models live in the RustFS model store (`docs/11`).

The local server image and launcher are in `../local_triton/`.

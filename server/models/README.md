# Triton Model Configs

> One folder per model, named exactly as the model is served, so a folder can be copied straight into a Triton model repository. 📦

---

| Folder | Model | Backend | Used by |
|---|---|---|---|
| `dnnroi-icarus-plane0/` | DNN ROI, plane 0 | libtorch (`pytorch_libtorch`), `max_batch_size: 1`, input `[3,1056,1024]`, output `[1,1056,1024]` | `fcl/dnnroi/`, `docs/12` |
| `dnnroi-icarus-plane1/` | DNN ROI, plane 1 | libtorch, `max_batch_size: 1`, input `[3,1400,1024]`, output `[1,1400,1024]` | `fcl/dnnroi/`, `docs/12` |
| `cvn/` | CVN | TensorFlow graphdef (`1/model.graphdef`, about 88 MB), three 500 x 500 views in, seven outputs | `docs/12` (served from the same local repository) |
| `nugraph2_icarus_mpvmprbnb/` | NuGraph2 | Python backend (`model.py`) | `fcl/nugraph/`, `cpp/`; files still to add (see the folder README) |

Each model folder has the same layout as a Triton model repository: the `config.pbtxt` at the top, then a `1/` folder holding the model file.

```text
server/models/
  cvn/{config.pbtxt, 1/model.graphdef}
  dnnroi-icarus-plane0/{config.pbtxt, 1/model.pt}
  dnnroi-icarus-plane1/{config.pbtxt, 1/model.pt}
  nugraph2_icarus_mpvmprbnb/{config.pbtxt, 1/model.py}   (still to add)
```

Copy the folder you need into your local models directory (layout in `docs/12`). The EAF copies live in the RustFS model store (`docs/11`). `.gitignore` blocks model files everywhere else, so a stray checkpoint cannot be committed by accident.

The local server image and launcher are in `../local_triton/`.

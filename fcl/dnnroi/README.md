# DNN ROI Stage0 FHiCL

> Stage0 configurations that send the WireCell DNN ROI step to a Triton server: local, EAF, or NERSC.

---

Each fcl includes the data variant of the Stage0 configuration and overrides, for each of the four TPC modules (`decon2droiEE`, `EW`, `WE`, `WW`), the WireCell plugin list (adds `WireCellPytorch` and `WireCellTriton`) and the jsonnet to run.

| fcl | jsonnet it selects | Triton endpoint |
|---|---|---|
| `stage0-dnnroi-tritonlocal.fcl` | `wcls-decode-to-sig-twofaced-dnnroi-tritonlocal.jsonnet` | `localhost:8001`, no TLS |
| `stage0-dnnroi-tritoneaf.fcl` | `wcls-decode-to-sig-twofaced-dnnroi-tritoneaf.jsonnet` | `triton.fnal.gov:443`, TLS |
| `stage0-dnnroi-tritonnersc.fcl` | `wcls-decode-to-sig-twofaced-dnnroi-tritonnersc.jsonnet` | `triton-cluster-svc.ml4phys.com:443`, TLS |
| `stage0-dnnroi-tritonnersc-localhost.fcl` | `wcls-decode-to-sig-twofaced-dnnroi-tritonnersc-localhost.jsonnet` | `localhost:8001`, no TLS (Triton on the same Perlmutter node) |

`stage0-dnnroi.fcl` is the reference version that only overrides the plugin list (it includes the MC base and leaves the jsonnet to the base configuration). The Triton files are identical apart from the jsonnet name. The endpoint lives in the jsonnet, not in the fcl.

> 📝 **Data vs MC:** the base is `stage0_run2_wcdnn_icarus.fcl` (data). Use `stage0_run2_wcdnn_icarus_mc.fcl` only for MC inputs.
- The jsonnets are in `../../wirecell/icarus/`. To be packaged in a grid tarball, copy these into `srcs/icaruscode/fcl/reco/Stage0/data/` in the dev area, then run `mrb i`.
- Test and submission instructions: `docs/12_dnnroi_triton.md`, `grid/dnnroi/`.

import sys, pandas as pd, numpy as np, matplotlib
matplotlib.use("Agg"); import matplotlib.pyplot as plt
d = pd.read_csv(sys.argv[1]); d = d[d.jobs >= 3]
gens = sorted(d.node_gen.unique())
plt.rcParams.update({"font.family": "serif", "font.size": 12})
fig, ax = plt.subplots(figsize=(8, 4.6), dpi=300)
for c, lab, colr in [("cpu", "CPU only (in job)", "#3B1F3F"), ("fg_eaf", "FermiGrid to EAF (Triton)", "#D9A15A")]:
    g = d[d.config == c].set_index("node_gen").reindex(gens).dropna(subset=["per_call_s"])
    x = [gens.index(n) for n in g.index]
    ax.errorbar(x, g.per_call_s, yerr=g.per_call_s_err, fmt="-o", ms=7, lw=1.6, capsize=2.5, color=colr, label=lab)
ax.set_yscale("log"); ax.set_xticks(range(len(gens))); ax.set_xticklabels(gens)
ax.set_xlabel("FermiGrid worker node generation"); ax.set_ylabel("Average time per DNN ROI call [s]")
ax.set_title("Time per DNN ROI call: CPU in the job vs Triton on EAF")
ax.spines[["top", "right"]].set_visible(False); ax.legend(frameon=False)
fig.savefig("fig_per_call_by_generation_cpu_eaf.png", bbox_inches="tight")


from pathlib import Path

import pandas as pd
import plotly.express as px

PROJECT_DIR = Path(__file__).resolve().parents[1]
CSV_PATH = PROJECT_DIR / "results" / "benchmark_results.csv"
OUTPUT_DIR = PROJECT_DIR / "results" / "plots"

if not CSV_PATH.exists():
    raise SystemExit(f"Benchmark CSV not found: {CSV_PATH}")

df = pd.read_csv(CSV_PATH)
OUTPUT_DIR.mkdir(parents=True, exist_ok=True)

# Mean solution value
summary = (
    df.groupby("algorithm", as_index=False)
    .agg(
        mean_value=("total_value", "mean"),
        std_value=("total_value", "std"),
        mean_runtime_ms=("runtime_ms", "mean"),
        feasible_rate=("feasible", "mean"),
    )
)

fig = px.bar(
    summary,
    x="algorithm",
    y="mean_value",
    error_y="std_value",
    title="Mean Solution Value by Algorithm",
    labels={"mean_value": "Mean solution value", "algorithm": "Algorithm"},
)
fig.write_html(OUTPUT_DIR / "solution_value.html")

# Mean runtime
fig = px.bar(
    summary,
    x="algorithm",
    y="mean_runtime_ms",
    title="Mean Runtime by Algorithm",
    labels={"mean_runtime_ms": "Runtime (ms)", "algorithm": "Algorithm"},
)
fig.write_html(OUTPUT_DIR / "runtime.html")

# Solution value across seeds
fig = px.line(
    df.sort_values("seed"),
    x="seed",
    y="total_value",
    color="algorithm",
    markers=True,
    title="Solution Value Across Experiment Seeds",
    labels={"seed": "Seed", "total_value": "Solution value"},
)
fig.write_html(OUTPUT_DIR / "value_by_seed.html")

# Feasibility rate
summary["feasible_rate_pct"] = summary["feasible_rate"] * 100
fig = px.bar(
    summary,
    x="algorithm",
    y="feasible_rate_pct",
    title="Feasibility Rate by Algorithm",
    labels={"feasible_rate_pct": "Feasible runs (%)"},
)
fig.update_yaxes(range=[0, 100])
fig.write_html(OUTPUT_DIR / "feasibility.html")

print(f"Generated charts in: {OUTPUT_DIR}")
for path in sorted(OUTPUT_DIR.glob("*.html")):
    print(path.name)


from pathlib import Path

import pandas as pd
import plotly.express as px
import plotly.graph_objects as go
import streamlit as st

PROJECT_DIR = Path(__file__).resolve().parents[1]
DEFAULT_CSV = PROJECT_DIR / "results" / "benchmark_results.csv"

ALGORITHMS = [
    "Greedy",
    "Dynamic Programming",
    "Hungarian Matching",
    "Exact",
    "Game Theory",
]

st.set_page_config(
    page_title="Satellite Task Allocation",
    page_icon="🛰️",
    layout="wide",
)

st.title("🛰️ Satellite Task Allocation")
st.subheader("Algorithm Benchmarking Dashboard")
st.caption(
    "Compare solution quality, runtime, resource utilization, "
    "feasibility, and game-theory outcomes."
)


@st.cache_data
def load_data(file_path, modified_time):
    df = pd.read_csv(file_path)

    numeric_columns = [
        "seed", "num_tasks", "num_sats", "tightness",
        "total_value", "runtime_ms", "feasible",
        "energy_utilization_pct", "storage_utilization_pct",
        "iterations", "converged", "equilibrium",
    ]

    for column in numeric_columns:
        if column in df.columns:
            df[column] = pd.to_numeric(df[column], errors="coerce")

    return df


csv_path = DEFAULT_CSV

with st.sidebar:
    st.header("Dashboard settings")

    custom_path = st.text_input(
        "CSV file path",
        value=str(DEFAULT_CSV),
        help="Path to your benchmark_results.csv file.",
    )
    csv_path = Path(custom_path)

    if st.button("Reload CSV"):
        st.cache_data.clear()

if not csv_path.is_file():
    st.error(f"CSV file not found: {csv_path}")
    st.info(
        "Run the C++ benchmark first, or enter the correct CSV path "
        "in the sidebar."
    )
    st.stop()

try:
    df = load_data(str(csv_path), csv_path.stat().st_mtime)
except Exception as exc:
    st.error(f"Could not load the CSV: {exc}")
    st.stop()

required_columns = {
    "seed", "algorithm", "total_value", "runtime_ms", "feasible",
    "energy_utilization_pct", "storage_utilization_pct",
}

missing = required_columns - set(df.columns)
if missing:
    st.error(f"CSV is missing required columns: {', '.join(sorted(missing))}")
    st.stop()

df["algorithm"] = df["algorithm"].astype(str)
df = df[df["algorithm"].isin(ALGORITHMS)].copy()

if df.empty:
    st.warning("No recognized algorithm records were found in this CSV.")
    st.stop()

with st.sidebar:
    st.header("Filters")

    available_algorithms = [
        name for name in ALGORITHMS
        if name in df["algorithm"].unique()
    ]

    selected_algorithms = st.multiselect(
        "Algorithms",
        options=available_algorithms,
        default=available_algorithms,
    )

    seeds = sorted(df["seed"].dropna().unique().tolist())
    selected_seeds = st.multiselect(
        "Experiment seeds",
        options=seeds,
        default=seeds,
    )

    if "num_tasks" in df.columns:
        task_counts = sorted(df["num_tasks"].dropna().unique().tolist())
        selected_tasks = st.multiselect(
            "Task counts",
            options=task_counts,
            default=task_counts,
        )
    else:
        selected_tasks = []

filtered = df[
    df["algorithm"].isin(selected_algorithms)
    & df["seed"].isin(selected_seeds)
]

if "num_tasks" in filtered.columns and selected_tasks:
    filtered = filtered[filtered["num_tasks"].isin(selected_tasks)]
elif "num_tasks" in filtered.columns and not selected_tasks:
    filtered = filtered.iloc[0:0]

if filtered.empty:
    st.warning("No records match the selected filters.")
    st.stop()

# Summary metrics
total_runs = len(filtered)
feasible_rate = filtered["feasible"].mean() * 100
avg_value = filtered["total_value"].mean()
avg_runtime = filtered["runtime_ms"].mean()

best_row = filtered.loc[filtered["total_value"].idxmax()]

m1, m2, m3, m4 = st.columns(4)
m1.metric("Algorithm runs", f"{total_runs}")
m2.metric("Feasibility rate", f"{feasible_rate:.1f}%")
m3.metric("Average solution value", f"{avg_value:.2f}")
m4.metric("Average runtime", f"{avg_runtime:.3f} ms")

st.caption(
    f"Highest individual solution in the selected data: "
    f"{best_row['algorithm']} — {best_row['total_value']:.2f} "
    f"(seed {int(best_row['seed'])})."
)

st.divider()

# Aggregate statistics
summary = (
    filtered.groupby("algorithm", as_index=False)
    .agg(
        runs=("seed", "count"),
        mean_value=("total_value", "mean"),
        std_value=("total_value", "std"),
        mean_runtime_ms=("runtime_ms", "mean"),
        median_runtime_ms=("runtime_ms", "median"),
        feasible_rate=("feasible", "mean"),
        mean_energy_utilization=("energy_utilization_pct", "mean"),
        mean_storage_utilization=("storage_utilization_pct", "mean"),
    )
)

summary["feasible_rate_pct"] = summary["feasible_rate"] * 100
summary["feasible_rate"] = summary["feasible_rate_pct"]

st.header("1. Algorithm comparison")

left, right = st.columns(2)

with left:
    fig = px.bar(
        summary,
        x="algorithm",
        y="mean_value",
        error_y="std_value",
        title="Mean solution value (± standard deviation)",
        labels={
            "algorithm": "Algorithm",
            "mean_value": "Mean objective value",
            "std_value": "Standard deviation",
        },
    )
    fig.update_layout(xaxis_tickangle=-25)
    st.plotly_chart(fig, use_container_width=True)

with right:
    fig = px.bar(
        summary,
        x="algorithm",
        y="mean_runtime_ms",
        title="Mean runtime",
        labels={
            "algorithm": "Algorithm",
            "mean_runtime_ms": "Runtime (ms)",
        },
    )
    fig.update_layout(xaxis_tickangle=-25)
    st.plotly_chart(fig, use_container_width=True)

st.caption(
    "Lower runtime is faster. Higher solution value is better only when "
    "the algorithms optimize the same objective on comparable instances. "
    "Runtime measurements on small instances can be noisy."
)

st.header("2. Performance across experiments")

left, right = st.columns(2)

with left:
    fig = px.line(
        filtered.sort_values("seed"),
        x="seed",
        y="total_value",
        color="algorithm",
        markers=True,
        title="Solution value by experiment seed",
        labels={
            "seed": "Experiment seed",
            "total_value": "Solution value",
        },
    )
    st.plotly_chart(fig, use_container_width=True)

with right:
    fig = px.box(
        filtered,
        x="algorithm",
        y="runtime_ms",
        points="all",
        title="Runtime distribution",
        labels={
            "algorithm": "Algorithm",
            "runtime_ms": "Runtime (ms)",
        },
    )
    fig.update_layout(xaxis_tickangle=-25)
    st.plotly_chart(fig, use_container_width=True)

st.header("3. Resource utilization")

utilization = summary.melt(
    id_vars="algorithm",
    value_vars=[
        "mean_energy_utilization",
        "mean_storage_utilization",
    ],
    var_name="resource",
    value_name="utilization_pct",
)

utilization["resource"] = utilization["resource"].map({
    "mean_energy_utilization": "Energy",
    "mean_storage_utilization": "Storage",
})

fig = px.bar(
    utilization,
    x="algorithm",
    y="utilization_pct",
    color="resource",
    barmode="group",
    title="Mean energy and storage utilization",
    labels={
        "algorithm": "Algorithm",
        "utilization_pct": "Utilization (%)",
        "resource": "Resource",
    },
)
st.plotly_chart(fig, use_container_width=True)

st.caption(
    "Higher utilization is not automatically better: it should be interpreted "
    "alongside objective value, feasibility, and remaining resource capacity."
)

st.header("4. Feasibility")

fig = px.bar(
    summary,
    x="algorithm",
    y="feasible_rate_pct",
    title="Feasible solutions by algorithm",
    labels={
        "algorithm": "Algorithm",
        "feasible_rate_pct": "Feasible runs (%)",
    },
)
fig.update_yaxes(range=[0, 100])
st.plotly_chart(fig, use_container_width=True)

st.header("5. Game-theory diagnostics")

game = filtered[filtered["algorithm"] == "Game Theory"]

if game.empty:
    st.info("Select Game Theory in the sidebar to inspect its diagnostics.")
else:
    diagnostic_cols = [
        c for c in ["iterations", "converged", "equilibrium"]
        if c in game.columns
    ]

    if not diagnostic_cols:
        st.info("No game-theory diagnostic columns are available.")
    else:
        diagnostic = game[["seed"] + diagnostic_cols].copy()

        for column in ["iterations", "converged", "equilibrium"]:
            if column in diagnostic.columns:
                diagnostic[column] = diagnostic[column].replace(-1, float("nan"))

        if "converged" in diagnostic.columns:
            valid = diagnostic["converged"].dropna()
            if not valid.empty:
                st.metric(
                    "Convergence rate",
                    f"{valid.mean() * 100:.1f}%",
                )

        if "equilibrium" in diagnostic.columns:
            valid = diagnostic["equilibrium"].dropna()
            if not valid.empty:
                st.metric(
                    "Reported equilibrium rate",
                    f"{valid.mean() * 100:.1f}%",
                )

        st.dataframe(diagnostic, use_container_width=True, hide_index=True)

        st.caption(
            "A value of -1 is treated as unavailable. These rates describe "
            "the solver's reported diagnostics; they do not independently "
            "prove convergence or Nash equilibrium."
        )

st.header("6. Summary table")

display_summary = summary.copy()
display_summary["feasible_rate"] = display_summary["feasible_rate_pct"]
display_summary = display_summary.drop(columns=["feasible_rate_pct"])

st.dataframe(
    display_summary.round(3),
    use_container_width=True,
    hide_index=True,
)

st.header("7. Raw benchmark records")

st.dataframe(
    filtered.sort_values(["seed", "algorithm"]),
    use_container_width=True,
    hide_index=True,
)

csv_bytes = filtered.to_csv(index=False).encode("utf-8")
st.download_button(
    "Download filtered results as CSV",
    data=csv_bytes,
    file_name="filtered_benchmark_results.csv",
    mime="text/csv",
)

st.caption(f"Data source: {csv_path}")

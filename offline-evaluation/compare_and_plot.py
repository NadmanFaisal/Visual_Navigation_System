import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from pathlib import Path
import sys

EPSILON = 1e-2
STEERING_TOLERANCE = 0.09

def unify_and_plot(curr_path, ground_path, output_plot_path, prev_path=None):
    curr_df = pd.read_csv(curr_path, sep=";")
    ground_df = pd.read_csv(ground_path, sep=";")

    curr_df["key"] = curr_df["sampleTimeStamp.seconds"] * 10 + (curr_df["sampleTimeStamp.microseconds"] // 100000)
    ground_df["key"] = ground_df["sampleTimeStamp.seconds"] * 10 + (ground_df["sampleTimeStamp.microseconds"] // 100000)
    ground_df = ground_df[np.abs(ground_df["groundSteering"]) > EPSILON]

    curr_df = curr_df.rename(columns={"estimatedSteering": "estimatedSteering_curr"})

    merged = ground_df.merge(curr_df[["key", "estimatedSteering_curr"]], on="key", how="inner")

    has_prev = prev_path is not None and Path(prev_path).exists()
    if has_prev:
        prev_df = pd.read_csv(prev_path, sep=";")
        prev_df["key"] = prev_df["sampleTimeStamp.seconds"] * 10 + (prev_df["sampleTimeStamp.microseconds"] // 100000)
        prev_df = prev_df.rename(columns={"estimatedSteering": "estimatedSteering_prev"})
        merged = merged.merge(prev_df[["key", "estimatedSteering_prev"]], on="key", how="left")

    if merged.empty:
        print("No matching timestamps found.")
        return

    merged["timestamp"] = merged["sampleTimeStamp.seconds"] * 1_000_000 + merged["sampleTimeStamp.microseconds"]
    merged = merged.sort_values("timestamp")

    # Plotting
    plt.figure(figsize=(12, 6))
    plt.plot(merged["timestamp"], merged["groundSteering"], label="Ground Truth", color="black", linewidth=2)
    plt.plot(merged["timestamp"], merged["estimatedSteering_curr"], label="Current Estimate", color="red", linewidth=2)
    if has_prev and "estimatedSteering_prev" in merged:
        plt.plot(merged["timestamp"], merged["estimatedSteering_prev"], label="Previous Estimate", color="yellow", linewidth=2)

    title = "Steering Comparison (Current vs Ground Truth"
    if has_prev:
        title += " vs Previous"
    title += ")"

    plt.title(title)
    plt.xlabel("Timestamp (μs)")
    plt.ylabel("Steering")
    plt.grid(True)
    plt.legend()
    output_plot_path.parent.mkdir(parents=True, exist_ok=True)
    plt.savefig(output_plot_path)
    print(f"✅ Saved: {output_plot_path.name}")

if __name__ == "__main__":
    if len(sys.argv) not in [4, 5]:
        print("Usage:\n  compare_and_plot.py <curr_csv> <ground_csv> <plot_png> [prev_csv (optional)]")
        sys.exit(1)

    curr = Path(sys.argv[1])
    ground = Path(sys.argv[2])
    output = Path(sys.argv[3])
    prev = Path(sys.argv[4]) if len(sys.argv) == 5 else None

    unify_and_plot(curr, ground, output, prev)
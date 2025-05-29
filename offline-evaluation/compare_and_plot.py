import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from pathlib import Path
import sys

EPSILON = 1e-2
STEERING_TOLERANCE = 0.09

def unify_and_plot(curr_path, prev_path, ground_path, output_plot_path):
    curr_df = pd.read_csv(curr_path, sep=";")
    prev_df = pd.read_csv(prev_path, sep=";")
    ground_df = pd.read_csv(ground_path, sep=";")

    # Construct keys
    for df in [curr_df, prev_df, ground_df]:
        df["key"] = df["sampleTimeStamp.seconds"] * 10 + (df["sampleTimeStamp.microseconds"] // 100000)

    ground_df = ground_df[np.abs(ground_df["groundSteering"]) > EPSILON]

    # Rename steering columns before merge
    curr_df = curr_df.rename(columns={"estimatedSteering": "estimatedSteering_curr"})
    prev_df = prev_df.rename(columns={"estimatedSteering": "estimatedSteering_prev"})

    # Merge
    merged = ground_df.merge(curr_df[["key", "estimatedSteering_curr"]], on="key", how="inner")
    merged = merged.merge(prev_df[["key", "estimatedSteering_prev"]], on="key", how="inner")

    if merged.empty:
        print("No matching timestamps found.")
        return

    # Timestamp for x-axis
    merged["timestamp"] = merged["sampleTimeStamp.seconds"] * 1_000_000 + merged["sampleTimeStamp.microseconds"]
    merged = merged.sort_values("timestamp")

    # Plotting
    plt.figure(figsize=(12, 6))
    plt.plot(merged["timestamp"], merged["groundSteering"], label="Ground Truth", linewidth=2)
    plt.plot(merged["timestamp"], merged["estimatedSteering_curr"], label="Current Estimate", linestyle="--")
    plt.plot(merged["timestamp"], merged["estimatedSteering_prev"], label="Previous Estimate", linestyle=":")

    plt.title("Steering Comparison (Current vs Previous vs Ground Truth)")
    plt.xlabel("Timestamp (μs)")
    plt.ylabel("Steering")
    plt.grid(True)
    plt.legend()
    output_plot_path.parent.mkdir(parents=True, exist_ok=True)
    plt.savefig(output_plot_path)
    print(f"✅ Saved: {output_plot_path.name}")

if __name__ == "__main__":
    if len(sys.argv) != 5:
        print("Usage: compare_and_plot.py <current_csv> <previous_csv> <ground_csv> <output_plot>")
        sys.exit(1)

    unify_and_plot(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]), Path(sys.argv[4]))
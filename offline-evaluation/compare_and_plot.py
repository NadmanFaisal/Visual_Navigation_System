import pandas as pd
import matplotlib.pyplot as plt
import numpy as np
from pathlib import Path
import sys

EPSILON = 1e-2
STEERING_TOLERANCE = 0.09

def unify_and_plot(estimated_path, ground_path, output_plot_path):
    estimated_df = pd.read_csv(estimated_path, sep=";")
    ground_df = pd.read_csv(ground_path, sep=";")

    # Construct matching 11-digit key: sec * 10 + (usec // 100000)
    estimated_df["key"] = estimated_df["sampleTimeStamp.seconds"] * 10 + (estimated_df["sampleTimeStamp.microseconds"] // 100000)
    ground_df["key"] = ground_df["sampleTimeStamp.seconds"] * 10 + (ground_df["sampleTimeStamp.microseconds"] // 100000)

    # Filter out ground truth steering == 0
    ground_df = ground_df[np.abs(ground_df["groundSteering"]) > EPSILON]

    # Merge by 11-digit key
    merged = pd.merge(estimated_df, ground_df, on="key", suffixes=("_est", "_gt"))

    if merged.empty:
        print("No matching timestamps found.")
        return

    # Sort for plotting (based on ground truth timestamp)
    merged["timestamp_gt"] = merged["sampleTimeStamp.seconds_gt"] * 1_000_000 + merged["sampleTimeStamp.microseconds_gt"]
    merged["timestamp_est"] = merged["sampleTimeStamp.seconds_est"] * 1_000_000 + merged["sampleTimeStamp.microseconds_est"]
    merged = merged.sort_values("timestamp_gt")

    # Accuracy calculation
    merged["error"] = np.abs(merged["estimatedSteering"] - merged["groundSteering"])
    accurate_count = (merged["error"] <= STEERING_TOLERANCE).sum()
    total_count = len(merged)
    avg_error = merged["error"].mean()
    avg_accuracy = 100 * accurate_count / total_count

    # Plotting
    plt.figure(figsize=(12, 6))
    plt.plot(merged["timestamp_gt"], merged["groundSteering"], label="Ground Truth")
    plt.plot(merged["timestamp_est"], merged["estimatedSteering"], label="Estimated", linestyle='dashed')
    plt.title(f"Steering Comparison\nAvg Error: {avg_error:.4f} | Accuracy: {accurate_count}/{total_count} ({avg_accuracy:.2f}%)")
    plt.xlabel("Timestamp (μs)")
    plt.ylabel("Steering")
    plt.legend()
    plt.grid(True)
    output_plot_path.parent.mkdir(parents=True, exist_ok=True)
    plt.savefig(output_plot_path)

    print(f"Saved plot: {output_plot_path.name}")
    print(f"Matched frames: {total_count}")
    print(f"Accurate predictions: {accurate_count} / {total_count} ({avg_accuracy:.2f}%)")
    print(f"Avg error: {avg_error:.4f}")

if __name__ == "__main__":
    if len(sys.argv) != 4:
        print("Usage: compare_and_plot.py <estimated_csv> <ground_csv> <output_plot>")
        sys.exit(1)

    unify_and_plot(Path(sys.argv[1]), Path(sys.argv[2]), Path(sys.argv[3]))
import os
import sys
import pandas as pd
import matplotlib.pyplot as plt

results_dir = sys.argv[1] if len(sys.argv) > 1 else "results"

# Load ground truth once
ground_truth_path = os.path.join(results_dir, "GroundSteeringRequest-0.csv")
if not os.path.exists(ground_truth_path):
    print("Missing ground truth file: GroundSteeringRequest-0.csv")
    sys.exit(1)

ground_df = pd.read_csv(ground_truth_path, sep=";")
if not {'time.microseconds', 'value.double'}.issubset(ground_df.columns):
    print("Missing expected columns in ground truth CSV.")
    sys.exit(1)

ground_df = ground_df.rename(columns={
    'time.microseconds': 'timestamp',
    'value.double': 'ground_steering'
})
ground_df = ground_df.sort_values("timestamp")

# Process estimated CSVs
for filename in os.listdir(results_dir):
    if not filename.endswith(".csv"):
        continue
    if filename.startswith("GroundSteeringRequest"):
        continue

    path = os.path.join(results_dir, filename)
    df = pd.read_csv(path)

    if not {'sample_timestamp', 'estimated_steering'}.issubset(df.columns):
        print(f"Skipping {filename}: missing expected columns.")
        continue

    df = df.sort_values("sample_timestamp")

    # Merge with ground truth by nearest timestamp (within 10ms)
    combined = pd.merge_asof(df, ground_df, left_on="sample_timestamp", right_on="timestamp", tolerance=10000)

    plt.figure(figsize=(10, 5))
    plt.plot(combined["sample_timestamp"], combined["estimated_steering"], label="Estimated Steering")
    plt.plot(combined["sample_timestamp"], combined["ground_steering"], label="Ground Truth", alpha=0.8)
    plt.xlabel("Timestamp (µs)")
    plt.ylabel("Steering")
    plt.title(filename.replace(".csv", ""))
    plt.legend()
    plt.grid(True)
    plt.tight_layout()

    output_path = os.path.join(results_dir, filename.replace(".csv", "_compare.png"))
    plt.savefig(output_path)
    print(f"Saved: {output_path}")
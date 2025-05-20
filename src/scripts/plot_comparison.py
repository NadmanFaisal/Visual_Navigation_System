import os
import sys
import pandas as pd
import matplotlib.pyplot as plt

results_dir = sys.argv[1] if len(sys.argv) > 1 else "results"

for filename in os.listdir(results_dir):
    if filename.endswith(".csv"):
        path = os.path.join(results_dir, filename)
        df = pd.read_csv(path, header=None, names=["group", "timestamp", "calculated", "ground"])

        plt.figure(figsize=(10, 5))
        plt.plot(df["timestamp"], df["calculated"], label="Calculated Steering")
        plt.plot(df["timestamp"], df["ground"], label="Ground Truth")
        plt.xlabel("Timestamp (µs)")
        plt.ylabel("Steering")
        plt.title(filename.replace(".csv", ""))
        plt.legend()
        plt.grid(True)
        plt.tight_layout()

        output_path = os.path.join(results_dir, filename.replace(".csv", ".png"))
        plt.savefig(output_path)
        print(f"Saved: {output_path}")
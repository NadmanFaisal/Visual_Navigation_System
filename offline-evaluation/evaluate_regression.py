import pandas as pd
from pathlib import Path
import numpy as np

STEERING_TOLERANCE = 0.09

current_dir = Path("offline-evaluation/output/steering")
previous_dir = Path("offline-evaluation/previous-results/steering")

results = []

for curr_file in sorted(current_dir.glob("*.csv")):
    name = curr_file.name
    prev_file = previous_dir / name
    if not prev_file.exists():
        results.append((name, None, None, "No previous result"))
        continue

    curr = pd.read_csv(curr_file, sep=";")
    prev = pd.read_csv(prev_file, sep=";")

    if "estimatedSteering" not in curr or "estimatedSteering" not in prev:
        results.append((name, None, None, "Missing column"))
        continue

    EPSILON = 1e-2

    def compute_accuracy(curr, prev):
        curr["key"] = curr["sampleTimeStamp.seconds"] * 10 + (curr["sampleTimeStamp.microseconds"] // 100000)
        prev["key"] = prev["sampleTimeStamp.seconds"] * 10 + (prev["sampleTimeStamp.microseconds"] // 100000)

        # Filter: ground truth not close to 0
        prev = prev[np.abs(prev["groundSteering"]) > EPSILON]

        merged = pd.merge(curr, prev, on="key", suffixes=("_est", "_gt"))
        if merged.empty:
            return 0.0

        merged["error"] = abs(merged["estimatedSteering"] - merged["groundSteering"])
        acc = (merged["error"] <= STEERING_TOLERANCE).mean()
        return round(acc * 100, 2)

    curr_acc = compute_accuracy(curr, prev)
    prev_acc = compute_accuracy(prev, curr)

    verdict = "✅ Improved" if curr_acc > prev_acc else "Regressed" if curr_acc < prev_acc else "➖ Same"
    results.append((name, round(prev_acc * 100, 2), round(curr_acc * 100, 2), verdict))

df = pd.DataFrame(results, columns=["File", "Prev Accuracy (%)", "Curr Accuracy (%)", "Verdict"])
df.to_csv("offline-evaluation/output/regression_report.csv", index=False)
print(df.to_string(index=False))
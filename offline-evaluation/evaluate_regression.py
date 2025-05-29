import pandas as pd
import numpy as np
from pathlib import Path

STEERING_TOLERANCE = 0.09
EPSILON = 1e-2

current_dir = Path("offline-evaluation/output/steering")
previous_dir = Path("offline-evaluation/previous-results/steering")

results = []

def compute_accuracy(curr, prev):
    curr["key"] = curr["sampleTimeStamp.seconds"] * 10 + (curr["sampleTimeStamp.microseconds"] // 100000)
    prev["key"] = prev["sampleTimeStamp.seconds"] * 10 + (prev["sampleTimeStamp.microseconds"] // 100000)

    merged = pd.merge(curr, prev, on="key", suffixes=("_est", "_prev"))

    if merged.empty:
        return 0.0

    merged = merged[np.abs(merged["estimatedSteering_prev"]) > EPSILON]
    merged["error"] = np.abs(merged["estimatedSteering_est"] - merged["estimatedSteering_prev"])
    acc = (merged["error"] <= STEERING_TOLERANCE).mean()
    return round(acc * 100, 2)

for curr_file in sorted(current_dir.glob("*.csv")):
    name = curr_file.name
    prev_file = previous_dir / name

    if not prev_file.exists():
        results.append((name, None, None, None, "No previous result"))
        continue

    curr = pd.read_csv(curr_file, sep=";")
    prev = pd.read_csv(prev_file, sep=";")

    if "estimatedSteering" not in curr or "estimatedSteering" not in prev:
        results.append((name, None, None, None, "Missing column"))
        continue

    curr_acc = compute_accuracy(curr, prev)
    prev_acc = compute_accuracy(prev, curr)
    delta = round(curr_acc - prev_acc, 2)

    verdict = (
        "✅ Improved" if delta > 0 else
        "Regressed" if delta < 0 else
        "➖ Same"
    )

    results.append((name, prev_acc, curr_acc, delta, verdict))

df = pd.DataFrame(results, columns=[
    "File", "Prev Accuracy (%)", "Curr Accuracy (%)", "Change (%)", "Verdict"
])
df.to_csv("offline-evaluation/output/regression_report.csv", index=False)
print(df.to_string(index=False))
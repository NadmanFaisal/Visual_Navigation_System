import pandas as pd
import numpy as np
from pathlib import Path

STEERING_TOLERANCE = 0.09
EPSILON = 1e-2

curr_dir = Path("offline-evaluation/output/steering")
prev_dir = Path("offline-evaluation/previous-results/steering")
gt_dir = Path("offline-evaluation/input/csv")

results = []

current_files = set(curr_file.stem for curr_file in curr_dir.glob("*.csv"))
prev_files = set(prev_file.stem for prev_file in prev_dir.glob("*.csv"))

missing_in_current = prev_files - current_files
new_in_current = current_files - prev_files

if missing_in_current:
    print("⚠️ Warning: These files were in previous run but are missing now:")
    for f in missing_in_current:
        print(f" - {f}")

if new_in_current:
    print("🆕 Info: These files are new in the current run:")
    for f in new_in_current:
        print(f" - {f}")

def accuracy_vs_gt(pred_df, gt_df):
    pred_df["key"] = pred_df["sampleTimeStamp.seconds"] * 10 + (pred_df["sampleTimeStamp.microseconds"] // 100000)
    gt_df["key"] = gt_df["sampleTimeStamp.seconds"] * 10 + (gt_df["sampleTimeStamp.microseconds"] // 100000)
    gt_df = gt_df[np.abs(gt_df["groundSteering"]) > EPSILON]

    merged = pd.merge(pred_df, gt_df, on="key", suffixes=("_pred", "_gt"))
    if merged.empty:
        return 0.0

    merged["error"] = np.abs(merged["estimatedSteering"] - merged["groundSteering"])
    acc = (merged["error"] <= STEERING_TOLERANCE).mean()
    return round(acc * 100, 2)

for curr_file in sorted(curr_dir.glob("*.csv")):
    name = curr_file.name
    prev_file = prev_dir / name
    gt_folder = gt_dir / name.replace("_steering.csv", "")
    gt_file = gt_folder / "ground_filtered.csv"

    if not gt_file.exists():
        results.append((name, None, None, None, f"❌ Missing ground truth: {gt_file}"))
        continue

    curr_df = pd.read_csv(curr_file, sep=";")
    gt_df = pd.read_csv(gt_file, sep=";")

    if "estimatedSteering" not in curr_df or "groundSteering" not in gt_df:
        results.append((name, None, None, None, "❌ Missing column"))
        continue

    curr_acc = accuracy_vs_gt(curr_df, gt_df)

    if not prev_file.exists():
        results.append((name, None, curr_acc, None, "No previous result"))
        continue

    prev_df = pd.read_csv(prev_file, sep=";")
    if "estimatedSteering" not in prev_df:
        results.append((name, None, curr_acc, None, "❌ Missing column in prev"))
        continue

    prev_acc = accuracy_vs_gt(prev_df, gt_df)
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
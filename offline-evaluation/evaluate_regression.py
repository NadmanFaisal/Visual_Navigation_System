import pandas as pd
import numpy as np
from pathlib import Path

STEERING_TOLERANCE = 0.09
EPSILON = 1e-2

curr_dir = Path("offline-evaluation/output/steering")
prev_dir = Path("offline-evaluation/previous-results/steering")
gt_dir = Path("offline-evaluation/input/csv")

results = []

current_files = set(f.stem for f in curr_dir.glob("*.csv"))
prev_files = set(f.stem for f in prev_dir.glob("*.csv"))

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
    try:
        pred_df["key"] = pred_df["sampleTimeStamp.seconds"] * 10 + (pred_df["sampleTimeStamp.microseconds"] // 100000)
        gt_df["key"] = gt_df["sampleTimeStamp.seconds"] * 10 + (gt_df["sampleTimeStamp.microseconds"] // 100000)
        gt_df = gt_df[np.abs(gt_df["groundSteering"]) > EPSILON]

        merged = pd.merge(pred_df, gt_df, on="key", suffixes=("_pred", "_gt"))
        if merged.empty:
            return 0.0

        merged["error"] = np.abs(merged["estimatedSteering"] - merged["groundSteering"])
        acc = (merged["error"] <= STEERING_TOLERANCE).mean()
        return round(acc * 100, 2)
    except Exception as e:
        print(f"❌ Error in accuracy_vs_gt: {e}")
        return None

for curr_file in sorted(curr_dir.glob("*.csv")):
    name = curr_file.name
    prev_file = prev_dir / name
    gt_folder = gt_dir / name.replace("_steering.csv", "")
    gt_file = gt_folder / "ground_filtered.csv"

    print(f"🔍 Evaluating {name}...")

    if not gt_file.exists():
        print(f"❌ Missing ground truth file: {gt_file}")
        results.append((name, None, None, None, "❌ Missing ground truth"))
        continue

    try:
        curr_df = pd.read_csv(curr_file, sep=";")
        gt_df = pd.read_csv(gt_file, sep=";")
    except Exception as e:
        print(f"❌ Error reading CSVs: {e}")
        results.append((name, None, None, None, "❌ Error reading CSVs"))
        continue

    # ✅ Now it's safe to inspect the columns
    print("Current:", curr_df.columns)
    print("GT:", gt_df.columns)

    if "estimatedSteering" not in curr_df.columns or "groundSteering" not in gt_df.columns:
        results.append((name, None, None, None, "❌ Missing column"))
        continue

    curr_acc = accuracy_vs_gt(curr_df, gt_df)

    if not prev_file.exists():
        print(f"ℹ️ No previous file found: {prev_file}")
        results.append((name, None, curr_acc, None, "No previous result"))
        continue

    try:
        prev_df = pd.read_csv(prev_file, sep=";")
    except Exception as e:
        print(f"❌ Error reading previous CSV: {e}")
        results.append((name, None, curr_acc, None, "❌ Error in prev CSV"))
        continue

    if "estimatedSteering" not in prev_df.columns:
        results.append((name, None, curr_acc, None, "❌ Missing column in prev"))
        continue

    prev_acc = accuracy_vs_gt(prev_df, gt_df)

    if prev_acc is None or curr_acc is None:
        results.append((name, prev_acc, curr_acc, None, "❌ Error in accuracy calc"))
        continue

    delta = round(curr_acc - prev_acc, 2)

    verdict = (
        "✅ Improved" if delta > 0 else
        "📉 Regressed" if delta < 0 else
        "➖ Same"
    )

    results.append((name, prev_acc, curr_acc, delta, verdict))

# Save and print results
df = pd.DataFrame(results, columns=[
    "File", "Prev Accuracy (%)", "Curr Accuracy (%)", "Change (%)", "Verdict"
])
df.to_csv("offline-evaluation/output/regression_report.csv", index=False)

print("\n📊 Regression Evaluation Report:")
print(df.to_string(index=False))
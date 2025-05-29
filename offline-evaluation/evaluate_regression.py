import pandas as pd
from pathlib import Path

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

    curr["error"] = abs(curr["estimatedSteering"] - curr.get("groundSteering", 0))
    prev["error"] = abs(prev["estimatedSteering"] - prev.get("groundSteering", 0))

    curr_acc = (curr["error"] <= STEERING_TOLERANCE).mean()
    prev_acc = (prev["error"] <= STEERING_TOLERANCE).mean()

    verdict = "✅ Improved" if curr_acc > prev_acc else "Regressed" if curr_acc < prev_acc else "➖ Same"
    results.append((name, round(prev_acc * 100, 2), round(curr_acc * 100, 2), verdict))

df = pd.DataFrame(results, columns=["File", "Prev Accuracy (%)", "Curr Accuracy (%)", "Verdict"])
df.to_csv("offline-evaluation/output/regression_report.csv", index=False)
print(df.to_string(index=False))
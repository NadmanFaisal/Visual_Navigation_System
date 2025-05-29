import pandas as pd
import sys

df = pd.read_csv("offline-evaluation/output/regression_report.csv")

regressions = df[df["Verdict"] == "Regressed"]
if not regressions.empty:
    print("❌ Regression detected:")
    print(regressions[["File", "Prev Accuracy (%)", "Curr Accuracy (%)"]].to_string(index=False))
    sys.exit(1)

print("✅ No regressions found.")
sys.exit(0)
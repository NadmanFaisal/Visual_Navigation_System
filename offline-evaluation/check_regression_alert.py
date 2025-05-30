import pandas as pd
import sys

THRESHOLD = 1.5  # percent
df = pd.read_csv("offline-evaluation/output/regression_report.csv")

# Convert to float just in case
df["Change (%)"] = df["Change (%)"].astype(float)

# Consider only regressions with significant drop
significant_regressions = df[df["Change (%)"] < -THRESHOLD]

# Calculate how many files are significantly worse
total_files = len(df)
num_regressions = len(significant_regressions)

if num_regressions > 0 and num_regressions >= (total_files / 2):
    print("❌ Significant regression(s) detected:")
    print(significant_regressions[["File", "Prev Accuracy (%)", "Curr Accuracy (%)", "Change (%)"]].to_string(index=False))
    sys.exit(1)

print("✅ No significant regressions found.")
sys.exit(0)
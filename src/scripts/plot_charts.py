import os
import pandas as pd
import matplotlib.pyplot as plt

os.makedirs("src/results", exist_ok=True)

for csv_file in os.listdir("data"):
    if csv_file.endswith("_prev.csv"):
        continue  # Skip backup files
    name = csv_file[:-4]
    df_cur = pd.read_csv(f"data/{name}.csv")
    time = df_cur.iloc[:, 1]  # sample_timestamp
    pred = df_cur.iloc[:, 2]  # estimated_steering
    gt = df_cur.iloc[:, 3]    # groundSteering_heading

    prev_pred = None
    prev_path = f"data/{name}_prev.csv"
    if os.path.exists(prev_path):
        df_prev = pd.read_csv(prev_path)
        prev_pred = df_prev.iloc[:, 2]  # estimated_steering column

    plt.figure(figsize=(8, 4))
    plt.plot(time, gt, 'r-', label='Ground Truth')
    plt.plot(time, pred, 'b-', label='Predicted (current)')
    if prev_pred is not None:
        plt.plot(time, prev_pred, color='gray', linestyle='--', label='Predicted (prev)')
    plt.xlabel("Timestamp (µs)")
    plt.ylabel("Steering")
    plt.title(f"Steering: {name}")
    plt.legend()
    plt.savefig(f"src/results/{name}.png")
    plt.close()

#!/usr/bin/env python3
import sys
import pandas as pd
import matplotlib.pyplot as plt

def main(csv_path, png_path):
    df = pd.read_csv(csv_path)
    plt.figure()
    plt.plot(df['sample_timestamp'], df['estimated_steering'],       label='Estimated')
    plt.plot(df['sample_timestamp'], df['groundSteering_heading'],   label='Ground Truth')
    plt.xlabel('Timestamp (µs)')
    plt.ylabel('Steering')
    plt.legend()
    plt.tight_layout()
    plt.savefig(png_path)

if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Usage: plot_csv.py <input.csv> <output.png>")
        sys.exit(1)
    main(sys.argv[1], sys.argv[2])

#!/usr/bin/env python3
import csv
import sys
import math

import matplotlib.pyplot as plt


def main():
    csv_path = sys.argv[1] if len(sys.argv) > 1 else "results.csv"

    injection_rates = []
    latencies = []

    with open(csv_path, "r", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            r_str = row.get("injection_rate", "").strip()
            lat_str = row.get("avg_packet_latency", "").strip()

            if not r_str:
                continue

            try:
                r = float(r_str)
            except ValueError:
                continue

            try:
                lat = float(lat_str)
                if math.isnan(lat):
                    continue
            except ValueError:
                continue
            

            injection_rates.append(r)
            latencies.append(lat)

    if not injection_rates:
        print(f"No valid data found in {csv_path}")
        sys.exit(1)

    # Sort by injection rate
    paired = sorted(zip(injection_rates, latencies), key=lambda x: x[0])
    injection_rates, latencies = zip(*paired)

    plt.figure()
    plt.plot(injection_rates, latencies, marker="o")
    plt.xlabel("Injection rate (packets/cycle/node)")
    plt.ylabel("Average packet latency (cycles)")
    plt.title("Latency vs Offered Load")
    plt.grid(True)

    plt.ylim([0,50])
    plt.xlim([0,0.15])

    out_png = "latency_vs_load.png"
    plt.savefig(out_png, bbox_inches="tight")
    print(f"Plot saved to {out_png}")

    try:
        plt.show()
    except Exception:
        pass


if __name__ == "__main__":
    main()

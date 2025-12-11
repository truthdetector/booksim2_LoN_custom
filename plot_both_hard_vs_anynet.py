#!/usr/bin/env python3
import csv
import sys
import math

import matplotlib.pyplot as plt


def load_csv(path, latency_field_candidates):
    """Load (injection_rate, latency) from a CSV.

    latency_field_candidates: list of possible column names for latency.
    """
    injection_rates = []
    latencies = []

    with open(path, "r", newline="") as f:
        reader = csv.DictReader(f)
        # Pick the first latency field that exists
        header_fields = reader.fieldnames or []
        latency_field = None
        for cand in latency_field_candidates:
            if cand in header_fields:
                latency_field = cand
                break
        if latency_field is None:
            raise ValueError(
                f"No latency field found in {path}. "
                f"Tried: {latency_field_candidates}. Found: {header_fields}"
            )

        for row in reader:
            r_str = (row.get("injection_rate") or "").strip()
            lat_str = (row.get(latency_field) or "").strip()
            if not r_str or not lat_str:
                continue

            try:
                r = float(r_str)
                lat = float(lat_str)
            except ValueError:
                continue
            if math.isnan(lat):
                continue

            injection_rates.append(r)
            latencies.append(lat)

    if not injection_rates:
        raise ValueError(f"No valid data in {path}")

    # Sort by injection rate
    paired = sorted(zip(injection_rates, latencies), key=lambda x: x[0])
    return list(zip(*paired))


def main():
    # Usage:
    #   python3 plot_both.py [booksim_csv] [anynet_csv]



    booksim_csv = sys.argv[1] if len(sys.argv) > 1 else "booksim_results.csv"
    anynet_csv = sys.argv[2] if len(sys.argv) > 2 else "anynet_results.csv"

    # Load BookSim
    bs_r, bs_lat = load_csv(
        booksim_csv,
        latency_field_candidates=["avg_packet_latency"]
    )

    # Load anynet (allow either field name)
    anynet_r, anynet_lat = load_csv(
        anynet_csv,
        latency_field_candidates=[
            "avg_packet_latency_cycles",
            "avg_packet_latency"
        ],
    )

    plt.figure()

    plt.plot(bs_r, bs_lat, marker="o", linestyle="-", label="Hardcoded")
    plt.plot(anynet_r, anynet_lat, marker="s", linestyle="--", label="Anynet")

    plt.xlabel("Injection rate (packets/cycle/node)")
    plt.ylabel("Average packet latency (cycles)")
    plt.title("Latency vs Offered Load: BookSim hardcoded mesh vs anynet")
    plt.grid(True)
    plt.legend()

    plt.ylim([0,50])
    plt.xlim([0,0.15])

    out_png = "latency_vs_load_hardcode_vs_anynet.png"
    plt.savefig(out_png, bbox_inches="tight")
    print(f"Plot saved to {out_png}")

    try:
        plt.show()
    except Exception:
        pass


if __name__ == "__main__":
    main()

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
        header_fields = reader.fieldnames or []

        # Pick the first latency field that exists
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
    """
    Usage:
      python3 plot_four_topologies.py \
          booksim_topo1.csv booksim_topo2.csv \
          gem5_topo1.csv    gem5_topo2.csv

    If arguments are omitted, defaults are:
      booksim_topo1.csv, booksim_topo2.csv, gem5_topo1.csv, gem5_topo2.csv
    """
    # CLI or defaults
    bs1_csv = sys.argv[1] if len(sys.argv) > 1 else "golden/booksim_hard.csv"
    bs2_csv = sys.argv[2] if len(sys.argv) > 2 else "golden/booksim_arb.csv"
    g51_csv = sys.argv[3] if len(sys.argv) > 3 else "golden/gem5_hard.csv"
    g52_csv = sys.argv[4] if len(sys.argv) > 4 else "golden/gem5_arb.csv"
    cnsim1_csv = sys.argv[5] if len(sys.argv) > 5 else "golden/cnsim_arb.csv"
    cnsim2_csv = sys.argv[6] if len(sys.argv) > 6 else "golden/cnsim_hard.csv"

    latency_fields = ["avg_packet_latency_cycles", "avg_packet_latency", "avg_latency"]

    # Load all four
    bs1_r, bs1_lat = load_csv(bs1_csv, latency_fields)
    bs2_r, bs2_lat = load_csv(bs2_csv, latency_fields)
    g51_r, g51_lat = load_csv(g51_csv, latency_fields)
    g52_r, g52_lat = load_csv(g52_csv, latency_fields)
    cnsim1_r, cnsim1_lat = load_csv(cnsim1_csv, latency_fields)
    cnsim2_r, cnsim2_lat = load_csv(cnsim2_csv, latency_fields)

    plt.figure(figsize=(8, 3))

    # BookSim curves
    plt.plot(bs1_r, bs1_lat, marker="o", linestyle="-", label="BookSim hardcoded")
    plt.plot(bs2_r, bs2_lat, marker="o", linestyle="--", label="BookSim arbitrary")

    # gem5 curves
    plt.plot(g51_r, g51_lat, marker="s", linestyle="-", label="gem5 hardcoded")
    plt.plot(g52_r, g52_lat, marker="s", linestyle="--", label="gem5 arbitrary")

    # cnsim curves
    plt.plot(cnsim2_r, cnsim2_lat, marker="^", linestyle="-", label="CNSim hardcoded")
    plt.plot(cnsim1_r, cnsim1_lat, marker="^", linestyle="--", label="CNSim arbitrary")

    fs_a = 14
    fs_b = 12

    plt.xlabel("Injection rate (packets/cycle/node)",fontsize=fs_a)
    plt.ylabel("Average packet latency (cycles)",fontsize=fs_a)
    # plt.title("Injection Rate vs Latency: BookSim & gem5 4x4 Mesh DOR routing")
    plt.grid(True)
    plt.legend(
        fontsize=fs_b,
        ncol=3,
        loc="lower center",
        bbox_to_anchor=(0.5, 1.04),
        borderaxespad=0,
    )
    plt.subplots_adjust(top=0.78)

    plt.xlim([0,1.0])
    plt.ylim([0,50])
    plt.yticks([10*x for x in range(5)], fontsize=fs_b)
    plt.xticks(fontsize=fs_b)

    # vlines = {
    #     "SC":         0.0625,
    #     "Approx. SC": 0.06249999999999993,
    #     "SC MIP": 0.0625,
    #     "MCF":        0.0625,
    #     "DOR bound":  0.0625,
    # }

    vlines = {
        "Analytical":         0.0625,
        "Queueing" :   0.042725
    }

    analytical = 0.0625*(15)
    radix = 2 #3
    queueing_mult = 1 - (1 - (1/radix))**radix
    print(f"queueing_mult = {queueing_mult}")
    vlines = {
        "Analytical":        analytical ,
        "Queueing" :   queueing_mult
    }
    # Get current y-limits so we can place labels near the top
    ymin, ymax = plt.ylim()

    for label, x in vlines.items():
        plt.axvline(x=x, linestyle=":", linewidth=2)
        y = ymax * 0.98
        y = 25
        plt.text(
            x,
            y,
            label,
            rotation=90,
            va="top",
            ha="right",
            fontsize=14,
        )


    # # one line (all x the same)
    # x_ref = next(iter(vlines.values()))
    # plt.axvline(x=x_ref, linestyle=":", linewidth=3)

    # ymin, ymax = plt.ylim()
    # yrange = ymax - ymin
    # labels = list(vlines.keys())
    # n = len(labels)

    # for i, label in enumerate(labels):
    #     y = ymax - (i - 0.25) * (0.05 * yrange)
    #     y = ymax - 20
    #     plt.text(
    #         x_ref,
    #         y,
    #         label,
    #         rotation=90,
    #         va="center",
    #         ha="right",
    #         fontsize=12,
    #         backgroundcolor="white",
    #     )




    out_png = "latency_vs_load_six.png"
    # plt.savefig(out_png, bbox_inches="tight")
    plt.savefig(out_png, bbox_inches="tight",dpi=1200)
    print(f"Plot saved to {out_png}")

    try:
        plt.show()
    except Exception:
        pass


if __name__ == "__main__":
    main()

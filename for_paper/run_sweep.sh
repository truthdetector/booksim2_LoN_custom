#!/usr/bin/env bash
# set -euo pipefail

# Config file and output csv
BIN="./src/booksim"

# CHANGE THIS
# ===========
USE_ANYNET=true #false
USE_ANYNET=false



if [ "$USE_ANYNET" = true ] ; then
    CONFIG_FILE="./src/examples/mesh4x4_anynet_xy.cfg"
    OUT_DIR="mesh_sweep_anynet"
else
    CONFIG_FILE="./src/examples/mesh4x4_xy.cfg"
    OUT_DIR="mesh_sweep"
fi

echo "Use anynet? $USE_ANYNET. config file $CONFIG_FILE"

mkdir -p $OUT_DIR


OUT_CSV="./${OUT_DIR}/results.csv"

echo "Writing to $OUT_DIR"

# 100k
SIM_CYCLES="100000"
SIM_CYCLES="1000000"

# Range of injection rates: start, step, end
START=0.05
END=1.0
STEP=0.05

# START=0.6
# END=0.8
# STEP=0.05

# Header for CSV
echo "injection_rate,avg_packet_latency" > "${OUT_CSV}"

# Sweep injection rates
for r in $(seq ${START} ${STEP} ${END}); do
    echo "Running BookSim at injection_rate=${r}"
    LOG_FILE="${OUT_DIR}/out_${r}.log"


    # Run BookSim, override injection_rate from CLI
    # $BIN "${CONFIG_FILE}" injection_rate="${r}" | tee "${LOG_FILE}"
    $BIN "${CONFIG_FILE}" injection_rate="${r}" sample_period="${SIM_CYCLES}" > "${LOG_FILE}"

    echo "Completed simulation"

    # Parse the *overall* Packet latency average (last such line in the file)
    latency=$(
        awk '/^Packet latency average/ {val=$5} END { if (val == "") print "NaN"; else print val; }' "${LOG_FILE}"
    )
    echo "Injection rate ${r} => latency $latency"

    # If for some reason grep failed, guard against empty latency
    if [[ -z "${latency}" ]]; then
        echo "Warning: could not find latency line for injection_rate=${r}, writing NaN."
        latency="NaN"
    fi

    echo "${r},${latency}" >> "${OUT_CSV}"
done

echo "Done. Results written to ${OUT_CSV}"

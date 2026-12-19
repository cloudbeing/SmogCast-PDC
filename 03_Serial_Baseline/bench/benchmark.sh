#!/usr/bin/env bash
# Repeated timing of the serial baseline. Run from 03_Serial_Baseline/:
#   bash bench/benchmark.sh [runs]
# Writes results/timings.csv and results/system_info.txt. Re-run this on your own
# laptop to get numbers for your hardware; the PDF tables come from these files.
set -euo pipefail
cd "$(dirname "$0")/.."
RUNS=${1:-5}
mkdir -p results
g++ -O2 -std=c++17 -o serial src/serial.cpp
{
  echo "date: $(date -u +%Y-%m-%dT%H:%MZ)"
  echo "compiler: $(g++ --version | head -1)"
  echo "flags: -O2 -std=c++17"
  if command -v lscpu >/dev/null; then lscpu | grep -E "Model name|^CPU\(s\)|Thread|Core|Socket|L1d|L2|L3"; fi
  if command -v free >/dev/null; then free -h | head -2; fi
  uname -a
} > results/system_info.txt
echo "tier,run,read_initial,read_forcing,stencil,reductions,write,compute,total" > results/timings.csv
for tier in S M; do
  [ -d dataset/data_$tier ] || { echo "skip tier $tier (no dataset)"; continue; }
  sed -e "s#^data_dir.*#data_dir = dataset/data_$tier#" -e "s#^output_dir.*#output_dir = output/tier_$tier#" smogcast.cfg > results/bench_$tier.cfg
  ./serial results/bench_$tier.cfg > /dev/null   # warm-up run (file cache), not recorded
  for r in $(seq 1 "$RUNS"); do
    line=$(./serial results/bench_$tier.cfg | grep '^TIMING')
    vals=$(echo "$line" | sed -E 's/TIMING //; s/[a-z_]+=//g; s/ /,/g')
    echo "$tier,$r,$vals" >> results/timings.csv
    echo "tier $tier run $r: $line"
  done
done
python3 bench/summarize.py results/timings.csv | tee results/timing_summary.txt

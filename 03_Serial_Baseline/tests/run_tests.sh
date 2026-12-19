#!/usr/bin/env bash
# Verification suite for the serial baseline. Run from 03_Serial_Baseline/:  bash tests/run_tests.sh
set -euo pipefail
cd "$(dirname "$0")/.."
[ -x ./serial ] || g++ -O2 -std=c++17 -o serial src/serial.cpp
work=tests/work; rm -rf "$work"; mkdir -p "$work"
python3 tests/make_test_cases.py "$work"
for c in uniform decay diffusion_mass emission advection_east; do
  case $c in
    uniform)        extra="lambda = 0";;
    decay)          extra="lambda = 1e-5";;
    diffusion_mass) extra="lambda = 0";;
    emission)       extra=$'lambda = 0\nthresholds = 50,100';;
    advection_east) extra="lambda = 0";;
  esac
  cat > "$work/$c.cfg" <<CFG
data_dir = $work/$c
output_dir = $work/out_$c
hours = 2
east_inflow = -1
$extra
CFG
  ./serial "$work/$c.cfg" > "$work/$c.log"
done
echo "== Analytic test cases =="
python3 tests/check_test_cases.py "$work"
echo "== C++ vs independent NumPy model =="
for tier in data_default data_S; do
  [ -d dataset/$tier ] || continue
  sed -e "s#^data_dir.*#data_dir = dataset/$tier#" -e "s#^output_dir.*#output_dir = $work/ref_$tier#" smogcast.cfg > "$work/ref_$tier.cfg"
  ./serial "$work/ref_$tier.cfg" > /dev/null
  python3 tests/reference_model.py dataset/$tier "$work/ref_$tier.cfg" "$work/ref_$tier/final_pm25.csv"
done
echo "== Determinism: two runs give bit-identical output =="
./serial smogcast.cfg > /dev/null; cp output/tier_S/final_pm25.csv "$work/run1.csv"
./serial smogcast.cfg > /dev/null
cmp -s "$work/run1.csv" output/tier_S/final_pm25.csv && echo "PASS  identical final_pm25.csv" || { echo "FAIL  outputs differ"; exit 1; }

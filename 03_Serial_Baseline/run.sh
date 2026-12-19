#!/usr/bin/env bash
# One-command build + data + run + test for the Phase 1 serial baseline.
#   bash run.sh          (tier S only, ~5 s)
#   bash run.sh M        (also tier M: generates a 365 MB dataset, ~1-2 min)
set -euo pipefail
cd "$(dirname "$0")"
make serial
(cd dataset && [ -d data_S ] || python3 make_tier.py 120 120 data_S)
mkdir -p output/tier_S && ./serial smogcast.cfg | tee output/tier_S/run_log.txt
if [ "${1:-}" = "M" ]; then
  (cd dataset && [ -d data_M ] || python3 make_tier.py 480 480 data_M)
  mkdir -p output/tier_M && ./serial smogcast_M.cfg | tee output/tier_M/run_log.txt
fi
bash tests/run_tests.sh

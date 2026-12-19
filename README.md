# SmogCast — CC425 Parallel and Distributed Computing (Fall 2026)

A 48-hour PM2.5 smog forecast for a 120 km × 120 km grid around Lahore, built first as a verified serial C++ baseline (Phase 1) and later in OpenMP, MPI and CUDA (Phase 2–3).

**Group members**

| Name | Roll number |
|---|---|
| Shameer | F2023266578 |
| Zain Bashir | F2023266596 |
| Noor ul Huda | F2023266591 |
| Khadija Idrees | F2023266566 |

Roles and weekly work: see [`Contribution_Log.md`](Contribution_Log.md).

## Phase 1 deliverables

| File / folder | Activity | Content |
|---|---|---|
| [`01_Problem_Analysis.pdf`](01_Problem_Analysis.pdf) | A1.1 | Problem, stakeholders, requirements, conflicts, acceptance criteria, assumptions |
| [`02_Decomposition_Design.pdf`](02_Decomposition_Design.pdf) | A1.2 | Dependency analysis, partition diagram, Foster's four steps, halo/communication needs, OpenMP/MPI/CUDA strategies, rejected alternatives |
| [`03_Serial_Baseline/`](03_Serial_Baseline) | A1.3 | Serial C++ program, dataset generator, configuration, sample output, verification suite |
| [`04_Baseline_Performance.pdf`](04_Baseline_Performance.pdf) | A1.4 | Hardware/compiler, methodology, timings, profiling, performance model, Amdahl bound, predictions |
| [`Contribution_Log.md`](Contribution_Log.md) | — | Work performed by each member |
| [`docs/`](docs) | — | Markdown sources and figures for the PDFs, `build_pdfs.sh`, viva notes |

## Quick start (Linux, macOS, or Windows with WSL)

Requirements: `g++` (C++17), `make`, `python3` (standard library only for the generator; `numpy` for the reference test).

```bash
cd 03_Serial_Baseline
bash run.sh            # build, run tier S (120x120), run all tests   (~10 s)
bash run.sh M          # also generate and run tier M (480x480)      (~2 min, ~450 MB data)
```

Step by step:

```bash
cd 03_Serial_Baseline
g++ -O2 -std=c++17 -o serial src/serial.cpp          # or: make
./serial smogcast.cfg                                # tier S -> output/tier_S/
(cd dataset && python3 make_tier.py 480 480 data_M)  # tier M input
./serial smogcast_M.cfg                              # tier M -> output/tier_M/
bash tests/run_tests.sh                              # verification suite
bash bench/benchmark.sh 5                            # 5 timed runs per tier -> results/
```

### Windows without WSL (how the laptop numbers in 04 were measured)

Install [Git for Windows](https://git-scm.com/download/win) (gives Git Bash), Python 3 with `pip install numpy`, and unzip a [WinLibs MinGW-w64](https://winlibs.com) g++ anywhere (any drive). In Git Bash:

```bash
export PATH=/d/SmogCast/tools/mingw64/bin:$PATH    # folder where you unzipped WinLibs
alias python3=python                               # or put a python3 wrapper on PATH
cd 03_Serial_Baseline
g++ -O2 -std=c++17 -o serial src/serial.cpp
(cd dataset && python3 make_tier.py 480 480 data_M)
bash tests/run_tests.sh
bash bench/benchmark.sh 5
```

`make` and `lscpu` are not available there; build with `g++` directly, and the benchmark script will record only the compiler and `uname` in `results/system_info.txt`.

### Outputs (written to `output/tier_X/`)

| File | Content |
|---|---|
| `hourly_summary.csv` | per hour: domain mean, domain max, population-weighted exposure, total, cells above 150 and 250 µg/m³ |
| `hourly_district_stats.csv` | per hour and district (9): mean and max PM2.5 |
| `hourly_top_hotspots.csv` | per hour: top-20 cells (row, col, value) |
| `final_pm25.csv` | final concentration of every cell (12 significant digits) |
| `run_log.txt` | grid, Δx, Δt, steps, stability number, checksum and timings |

## Input data

Only the instructor's synthetic generator is used: [`03_Serial_Baseline/dataset/generate_smogcast_dataset.py`](03_Serial_Baseline/dataset/generate_smogcast_dataset.py), copied **unchanged** from the *SmogCast Synthetic Dataset Generation Guide* (seed 42, 48 hours). The guide says to change the grid size by editing `ROWS` and `COLS`; `make_tier.py` does exactly that edit in memory so the original file is never modified.

| Tier | Command (inside `dataset/`) | Grid | Δx | In git? |
|---|---|---|---|---|
| default | `python3 make_tier.py 64 64 data_default` | 64 × 64 | 1.875 km | no (regenerate) |
| S | `python3 make_tier.py 120 120 data_S` | 120 × 120 | 1 km | **yes** (27 MB) |
| M | `python3 make_tier.py 480 480 data_M` | 480 × 480 | 250 m | no (365 MB) |
| L | `python3 make_tier.py 1200 1200 data_L` | 1200 × 1200 | 100 m | no (≈ 2.3 GB) |

The data are synthetic and Lahore-inspired, not real measurements.

## Model and assumptions (summary)

Discrete update supplied by the instructor (5-point stencil, first-order upwind advection, diffusion K = 50 m²/s, decay λ, emission S), time step Δt ≤ 0.9 / ((|u|max+|v|max)/Δx + 4K/Δx²) rounded down to a whole number of steps per hour. Values not given by the client are configurable in `smogcast.cfg` and justified in `01_Problem_Analysis.pdf` §5: λ = 1e-5 s⁻¹, eastern inflow 120 µg/m³ (other edges zero-gradient), 3 × 3 districts, centre-peaked population weights, emission converted from per hour to per second.

## Verification (Phase 1 gate)

`bash tests/run_tests.sh` runs: analytic cases (uniform field, pure decay, mass conservation, symmetry, emission, thresholds, advection distance, non-negativity), a comparison against an independent NumPy implementation (max relative difference 1.1e-13 on 64², 120² and 480²), and a determinism check. Results: `03_Serial_Baseline/results/test_report.txt`.

## Rebuilding the PDFs

```bash
python3 docs/figures/make_figures.py   # needs matplotlib, numpy
bash docs/build_pdfs.sh                # needs pandoc + LibreOffice
```

## Sources and reused code

* `generate_smogcast_dataset.py` — instructor, *SmogCast Synthetic Dataset Generation Guide* (unchanged).
* Model equations, stability limit and work table — instructor, *CC425 PDC CCP Fall 2026* and *CC425 SmogCast Phase Guidelines*.
* No third-party libraries in the C++ program (C++17 standard library only).

## AI assistance disclosure

_Required by the course rules. Edit this section so it truthfully describes how your group used AI._

An AI assistant (Claude, by Anthropic) was used during Phase 1 to help draft and explain the serial program, the test scripts and the analysis documents. What was asked: _list your prompts/questions here_. Every group member has read the code and documents and can explain every submitted line in the viva. All timing numbers in the reports are real measurements produced by `bench/benchmark.sh`.

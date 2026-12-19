---
title: "SmogCast — 04 Baseline Performance"
subtitle: "CC425 Parallel and Distributed Computing · CCP Phase 1 · Activities A1.3 (methodology) and A1.4"
author: "Group: Shameer (F2023266578), Zain Bashir (F2023266596), Noor ul Huda (F2023266591), Khadija Idrees (F2023266566)"
date: "December 2026"
---

All numbers in this report are **real measurements** taken on the machine described in Section 1 (a 4-core cloud Linux virtual machine), stored in `03_Serial_Baseline/results/`. Anyone can reproduce them with `bash bench/benchmark.sh 5`; on different hardware the absolute times will differ, but the method and the conclusions (input parsing dominates, the stencil is memory-bound) are expected to hold.

# 1. Platform

| Item | Value |
|---|---|
| Machine | Cloud Linux virtual machine (KVM) |
| CPU | Intel Xeon Processor @ 2.30 GHz (x86-64, AVX-512 capable) |
| Cores / threads | 4 cores, 1 thread per core, 1 socket |
| Caches | L1d 48 KB per core, L2 2 MB per core (8 MB total), L3 504 MB shared |
| RAM | 15 GB |
| Measured memory bandwidth | 10.9 GB/s (STREAM-style triad, `bench/membw.cpp`, best of 5) |
| GPU | none on this machine (CUDA figures in Section 6 are predictions) |
| OS | Linux 6.18 (Ubuntu 24.04 userland) |
| Compiler | g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0 |
| Compile command | `g++ -O2 -std=c++17 -o serial src/serial.cpp` |

# 2. Measurement methodology

| Item | Our choice |
|---|---|
| **Input configuration** | Instructor generator, seed 42, 48 hours. Tier S = 120 × 120 (Δx = 1 km, 25 steps/h, 1,200 steps). Tier M = 480 × 480 (Δx = 250 m, 109 steps/h, 5,232 steps). Model settings in `smogcast.cfg`. |
| **Timer** | `std::chrono::steady_clock` (monotonic wall-clock, nanosecond resolution on Linux), read inside the program. |
| **Timed regions** | Separately: reading the initial grid, reading hourly forcing, stencil time loop (boundary fill + update + swap), hourly reductions, output writing, and total. **Compute** = stencil + reductions (no file I/O). |
| **Repetitions** | 1 untimed warm-up run (so the input file is in the OS file cache), then **5 timed runs**. We report **minimum**, mean and standard deviation; the minimum is the least disturbed by other activity on the machine. |
| **Conditions** | Same binary, same input, nothing else running, outputs written to the same folder. |
| **Correctness before timing** | Every timed binary first passes `tests/run_tests.sh` (Section 3). |

# 3. Verified baseline (A1.3)

The instructor has not yet published a reference output, so we verified the serial program three independent ways (`03_Serial_Baseline/results/test_report.txt`):

1. **Analytic tests** on tiny synthetic inputs with known answers: a uniform field stays uniform (error 0); pure decay equals (1 − λΔt)<sup>n</sup> (error 1.9 × 10⁻¹³); diffusion conserves total mass (error 2 × 10⁻¹⁴) and stays symmetric; emission adds exactly E per hour; threshold counts are exact; an eastward wind moves a blob exactly u·t/Δx = 7.20 cells east; no negative concentrations.
2. **Independent re-implementation** in NumPy (`tests/reference_model.py`, whole-array slicing instead of loops). Maximum relative difference from the C++ program: **1.1 × 10⁻¹³ on 64 × 64, tier S and tier M** — the size of normal floating-point rounding.
3. **Determinism:** two runs give bit-identical output files.

The stability number reported by the program for the actual winds is 0.77 (tier S) and 0.79 (tier M), below the limit of 1, confirming the time step is stable.

# 4. Timing results

## 4.1 Tier S (120 × 120, 1.73 × 10⁷ cell updates)

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 0.2095 | 0.0336 | 0.0042 | 0.0056 | 0.2577 |
| 2 | 0.2046 | 0.0329 | 0.0043 | 0.0054 | 0.2513 |
| 3 | 0.2088 | 0.0338 | 0.0044 | 0.0053 | 0.2570 |
| 4 | 0.2066 | 0.0345 | 0.0042 | 0.0054 | 0.2554 |
| 5 | 0.2101 | 0.0357 | 0.0049 | 0.0066 | 0.2621 |
| **Min** | 0.2046 | **0.0329** | 0.0042 | 0.0053 | **0.2513** |
| **Mean ± sd** | 0.2079 ± 0.0023 | 0.0341 ± 0.0011 | 0.0044 ± 0.0003 | 0.0057 ± 0.0005 | **0.2567 ± 0.0039** |

## 4.2 Tier M (480 × 480, 1.21 × 10⁹ cell updates)

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 3.905 | 3.619 | 0.104 | 0.067 | 7.732 |
| 2 | 4.291 | 4.197 | 0.119 | 0.093 | 8.731 |
| 3 | 3.729 | 3.277 | 0.095 | 0.084 | 7.224 |
| 4 | 3.543 | 2.939 | 0.092 | 0.079 | 6.691 |
| 5 | 3.992 | 3.964 | 0.107 | 0.090 | 8.183 |
| **Min** | 3.543 | **2.939** | 0.092 | 0.067 | **6.691** |
| **Mean ± sd** | 3.892 ± 0.282 | 3.599 ± 0.508 | 0.103 ± 0.011 | 0.083 ± 0.011 | **7.712 ± 0.797** |

The tier-M runs vary by ±10 %. The machine is a shared virtual machine, so we report the minimum as the best estimate of the program's own cost and the spread as an honest measure of noise.

**Stencil throughput:** 525 M cell-updates/s on tier S and 410 M cell-updates/s on tier M (minimum times).


## 4.3 Tier L (1,200 × 1,200, 2.21 × 10¹⁰ cell updates) — a test of the model

Tier L tests the performance model built from tiers S and M (Section 6). We generated the tier-L input (≈ 3 GB, not in git) and ran it twice (`results/tier_L_runs.txt`):

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 23.99 | 86.14 | 0.62 | 0.39 | 111.38 |
| 2 | 23.56 | 88.99 | 0.63 | 0.44 | 113.78 |

The stencil rate fell to **257 M updates/s** (from 410 at tier M): the 58 MB working set no longer behaves like cached data. Section 6.2 compares this with the predictions.

![Where the time goes (mean of 5 runs).](../figures/fig_timing.png){width=95%}

# 5. Profiling observations and bottlenecks

**Tools:** manual timers (above), `gprof` flat profile (tier M, `results/gprof_flat_M.txt`) and Valgrind `callgrind` instruction counts (tier S, `results/callgrind_S.txt`).

| Observation | Evidence |
|---|---|
| **Reading the CSV forcing file is the largest single cost**: 81 % of the run at tier S and 50 % at tier M. | Timers; callgrind shows `strtod` (text → double conversion) alone is **44 %** of all instructions at tier S, `strtol` another 7 %. |
| The **stencil loop is the computational hotspot**: 92 % of the program's own (non-library) time. | gprof: `stencil_step` 91.6 % self time. |
| Reductions and output are small (≈ 1–2 % each). | Timers. |
| The stencil loop is **not vectorised** with `-O2` (the `if (u > 0)` upwind choice blocks it). With `-O3 -march=native` it runs about 20 % faster (2.36 s vs 2.94 s), and the result changes by 2.3 × 10⁻¹³ because of fused multiply-add. | `-fopt-info-vec-missed`; `results/compiler_flags_experiment.txt`. This is also evidence for using a tolerance, not bit-equality, in Phase 2. |
| Tier M runs at 410 M updates/s although DRAM could only feed ~227 M updates/s: its whole working set fits in cache. | Section 6. |

**Bottlenecks:** (1) text parsing of the hourly forcing (CPU-bound, serial in the current design); (2) memory traffic of the stencil, which will become the limit once the data no longer fit in cache (tiers L and XL, or a machine with a smaller L3) and when several cores share the memory bus.

# 6. Performance model

## 6.1 Work (verifying the CCP work table)

Our program computes Δx, Δt and steps exactly as specified. The table below is produced by the same formula and matches the CCP table:

| Tier | Δx | Grid | Steps/h | Steps (48 h) | Cell updates | One field |
|---|---|---|---|---|---|---|
| S | 1 km | 120 × 120 | 25 | 1,200 | 1.73 × 10⁷ | 0.12 MB |
| M | 250 m | 480 × 480 | 109 | 5,232 | 1.21 × 10⁹ | 1.84 MB |
| L | 100 m | 1,200 × 1,200 | 320 | 15,360 | 2.21 × 10¹⁰ | 11.5 MB |
| XL | 50 m | 2,400 × 2,400 | 800 | 38,400 | 2.21 × 10¹¹ | 46 MB |

Going from L to XL multiplies cells by 4 and steps by 2.5, so work grows by **10×**, as the CCP says.

## 6.2 Computation and memory traffic per cell update

* **Floating-point operations:** diffusion ≈ 7, two upwind terms ≈ 7, decay 1, final combination ≈ 5 → **≈ 20 flops**.
* **Memory traffic** (neighbours reused from cache): read C, u, v, S (4 × 8 B) + write next (8 B) + write-allocate read of next (8 B) → **≈ 48 bytes**.
* **Arithmetic intensity** ≈ 20 / 48 ≈ **0.42 flop/byte**, far below what the CPU needs to be compute-bound, so the stencil is **memory-bandwidth bound** when data come from DRAM.
* **Working set** = 5 arrays (current, next, u, v, S): 0.58 MB at S, 9.2 MB at M, 58 MB at L, 230 MB at XL.

| Prediction | Tier S | Tier M |
|---|---|---|
| DRAM-bound time = updates × 48 B / 10.9 GB/s | 0.076 s | 5.3 s |
| Measured stencil time (min) | 0.033 s | 2.94 s |
| Ratio measured / DRAM model | 0.43 | 0.55 |

The pure-DRAM model over-predicts for S and M because both working sets fit in cache (S in each core's 2 MB L2, M within the 8 MB of L2 plus the L3), and caches deliver more bandwidth than DRAM. The model therefore has two regimes: **cache-resident**, where we use the measured rate (410–525 M updates/s), and **DRAM-resident**, where time = updates × 48 B / bandwidth.

**Testing the model on tier L.** The two regimes give two different estimates for tier L, so the measurement decides between them:

| Model for tier L stencil | Model estimate | Measured (mean of 2) | Error |
|---|---|---|---|
| Cache-resident rate from tier M (2.21 × 10¹⁰ / 410 M/s) | 54 s | 87.6 s | −38 % (too optimistic) |
| DRAM-bound (2.21 × 10¹⁰ × 48 B / 10.9 GB/s) | 97 s | 87.6 s | **+11 %** |
| Forcing read at 3.1 M records/s (6.9 × 10⁷ records) | 22 s | 23.8 s | −8 % |

The DRAM model predicts tier L within 11 %, so once the working set (58 MB) is well beyond the L2 caches the stencil behaves as memory-bandwidth bound, as the arithmetic intensity says. We therefore use the **DRAM model for tiers L and XL** and the measured cache rate for S and M. On a typical lab PC with a smaller L3, tier M may also move into the DRAM regime.

## 6.3 Communication (for the parallel versions)

From 02_Decomposition_Design, Section 5: per step each MPI rank exchanges two 3.84 KB halo rows at tier M. In one node this is ≈ 4 µs per step (≈ 3 % of the 0.14 ms of compute per rank at P = 4); over 1 Gb Ethernet it is ≈ 160 µs, more than the compute, so a tier-M member should not be split across Ethernet nodes. Hourly reductions (48 Allreduces of ~25 values) are negligible.

## 6.4 Amdahl's law and predicted speedup

Amdahl's law: S(p) = 1 / (f + (1 − f)/p), where f is the fraction that stays serial.

| Scenario (tier M, 1 member) | Serial fraction f | Max speedup (p → ∞) | Predicted S(4) |
|---|---|---|---|
| A. Parallelise stencil + reductions, keep CSV reading serial | (0.027 + 3.892 + 0.083) / 7.712 = **0.52** | **1.9×** | 1.56× |
| B. Compute only (input already in memory, e.g. binary input or reading overlapped with compute) | ≈ 0.01 (pointer swap, barriers, merge of top-20) | ≈ 100× | 3.9× (Amdahl), **3.0–3.6× expected** because 4 cores share cache/memory bandwidth |

Like the CCP's own example (20 % serial → at most 5×), our measurement shows that **leaving input parsing serial would cap the whole program at under 2× however many cores we use**. Speeding up input (binary format, parallel parsing, or prefetching the next hour while computing the current one) is therefore a Phase 3 priority, not only the stencil.

## 6.5 Falsifiable predictions for Phase 2

| Platform | Prediction (tier M, stencil time unless stated) | How we will check |
|---|---|---|
| OpenMP, 4 threads | 0.8–1.0 s (speedup 3.0–3.6×); end-to-end with serial CSV reading ≈ 4.5 s (1.5–1.6×) | Same benchmark script, `OMP_NUM_THREADS=1..4` |
| MPI, 4 processes, one node | ≈ 0.9 s (≈ 3.3×), halo time < 5 % of the run | Timers around halo exchange |
| CUDA (GPU with ~300 GB/s) | ≈ 0.2 s (~15×); host–device transfers ≈ 22 ms in total | `nvprof`/Nsight timings, kernel vs memcpy |
| Serial tier S | No platform will beat 0.033 s by much: too little work to cover thread start-up, messages or GPU transfers. This is our candidate **"do not parallelise"** case (1 km quick-look). | Measured speedup ≤ 1.5× or slower |

## 6.6 What this means for the 60-minute deadline (R1)

Serial estimates on this machine (S/M measured; L measured; XL from the DRAM model plus reading at 3.1 M records/s), assuming every member needs its own wind input:

| Configuration | Estimated serial time | Meets 60 min? |
|---|---|---|
| Tier M, 16 members | 16 × 7.7 s ≈ 2 min | Yes |
| Tier L, 16 members | 16 × 112 s ≈ 30 min | Yes, with little margin |
| Tier L, 32 members | 32 × 112 s ≈ 60 min | **No margin** (fails R1 once human-review buffer and I/O jitter are counted) |
| Tier XL, 16 members | 16 × (≈ 973 s + ≈ 90 s) ≈ 4.7 h | **No — parallelism required** |
| Tier XL, 32 members | ≈ 9.4 h | **No** — needs CPU + GPU and/or a nested design |

These are the numbers we will refine in Phase 3 to choose the recommended configuration.

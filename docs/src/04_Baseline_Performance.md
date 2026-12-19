---
title: "SmogCast: 04 Baseline Performance"
subtitle: "CC425 Parallel and Distributed Computing · CCP Phase 1 · Activities A1.3 (methodology) and A1.4"
author: "Group: Noor ul Huda (F2023266591), Shameer (F2023266578), Zain Bashir (F2023266596), Khadija Idrees (F2023266566)"
date: "December 2026"
---

All numbers in this report are **real measurements** stored in `03_Serial_Baseline/results/`. We timed the same program on **two machines** (Section 1):

* **Machine A, our own laptop** (Lenovo ThinkPad L14, Intel Core i5-10310U, Windows 10). These are the main numbers of this report (`results/timings.csv`, `results/system_info.txt`).
* **Machine B, a 4-core cloud Linux virtual machine** (Intel Xeon @ 2.30 GHz), where we first developed and profiled the program (`results/cloud_xeon/`). The profiling (gprof, callgrind) and the tier-L test were done on this machine.

Anyone can reproduce them with `bash bench/benchmark.sh 5`. The absolute times differ a lot between the two machines, but the conclusions (input parsing dominates, the stencil is memory-bound) hold on both, and are even stronger on the laptop.

# 1. Platform

| Item | Machine A: our laptop (main numbers) | Machine B: cloud VM |
|---|---|---|
| Machine | Lenovo ThinkPad L14 (20U2S11203), on AC power, "Balanced" power plan | Cloud Linux virtual machine (KVM) |
| CPU | Intel Core i5-10310U @ 1.70 GHz (turbo up to 4.4 GHz, 15 W laptop chip) | Intel Xeon Processor @ 2.30 GHz (AVX-512 capable) |
| Cores / threads | 4 cores, 8 threads (Hyper-Threading), 1 socket | 4 cores, 1 thread per core, 1 socket |
| Caches | L2 256 KB per core (1 MB total), L3 6 MB shared | L1d 48 KB per core, L2 2 MB per core (8 MB total), L3 504 MB shared |
| RAM | 16 GB DDR4-2667 (one module) | 15 GB |
| Measured memory bandwidth | **10.2 GB/s** | 10.9 GB/s |
| GPU | none used (CUDA figures in Section 6 are predictions) | none |
| OS | Windows 10 Pro (build 19045) | Linux 6.18 (Ubuntu 24.04 userland) |
| Compiler | MinGW-w64 g++ 16.2.0 (UCRT C library), run from Git Bash | g++ (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0 |
| Compile command | `g++ -O2 -std=c++17 -o serial src/serial.cpp` (same on both) | same |

Memory bandwidth is measured with a STREAM-style triad (`bench/membw.cpp`, best of 5).

# 2. Measurement methodology

| Item | Our choice |
|---|---|
| **Input configuration** | Instructor generator, seed 42, 48 hours. Tier S = 120 × 120 (Δx = 1 km, 25 steps/h, 1,200 steps). Tier M = 480 × 480 (Δx = 250 m, 109 steps/h, 5,232 steps). Model settings in `smogcast.cfg`. |
| **Timer** | `std::chrono::steady_clock` (monotonic wall-clock; nanosecond resolution on Linux, 100 ns on Windows), read inside the program. |
| **Timed regions** | Separately: reading the initial grid, reading hourly forcing, stencil time loop (boundary fill + update + swap), hourly reductions, output writing, and total. **Compute** = stencil + reductions (no file I/O). |
| **Repetitions** | 1 untimed warm-up run (so the input file is in the OS file cache), then **5 timed runs**. We report **minimum**, mean and standard deviation; the minimum is the least disturbed by other activity on the machine. |
| **Conditions** | Same binary, same input, nothing else running, outputs written to the same folder. |
| **Correctness before timing** | Every timed binary first passes `tests/run_tests.sh` (Section 3), on both machines. |

# 3. Verified baseline (A1.3)

The instructor has not yet published a reference output, so we verified the serial program three independent ways (`03_Serial_Baseline/results/test_report.txt`):

1. **Analytic tests** on tiny synthetic inputs with known answers: a uniform field stays uniform (error 0); pure decay equals (1 − λΔt)<sup>n</sup> (error 1.9 × 10⁻¹³); diffusion conserves total mass (error 2 × 10⁻¹⁴) and stays symmetric; emission adds exactly E per hour; threshold counts are exact; an eastward wind moves a blob exactly u·t/Δx = 7.20 cells east; no negative concentrations.
2. **Independent re-implementation** in NumPy (`tests/reference_model.py`, whole-array slicing instead of loops). Maximum relative difference from the C++ program: **1.1 × 10⁻¹³ on 64 × 64, tier S and tier M**, the size of normal floating-point rounding.
3. **Determinism:** two runs give bit-identical output files.

The whole suite passes on both machines (Linux/glibc and Windows/MinGW), so the program is portable. The only change needed for Windows was creating the output folder with `std::filesystem::create_directories` instead of calling the shell command `mkdir -p`.

The stability number reported by the program for the actual winds is 0.77 (tier S) and 0.79 (tier M), below the limit of 1, confirming the time step is stable.

# 4. Timing results

## 4.1 Laptop, tier S (120 × 120, 1.73 × 10⁷ cell updates)

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 3.0368 | 0.0866 | 0.0125 | 0.0388 | 3.1983 |
| 2 | 3.3441 | 0.0959 | 0.0137 | 0.0353 | 3.5139 |
| 3 | 2.6703 | 0.0774 | 0.0110 | 0.0313 | 2.8080 |
| 4 | 2.9275 | 0.0839 | 0.0124 | 0.0371 | 3.0773 |
| 5 | 2.7191 | 0.0768 | 0.0114 | 0.0360 | 2.8669 |
| **Min** | 2.6703 | **0.0768** | 0.0110 | 0.0313 | **2.8080** |
| **Mean ± sd** | 2.9395 ± 0.2713 | 0.0841 ± 0.0078 | 0.0122 ± 0.0010 | 0.0357 ± 0.0028 | **3.0929 ± 0.2832** |

## 4.2 Laptop, tier M (480 × 480, 1.21 × 10⁹ cell updates)

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 46.46 | 6.399 | 0.115 | 0.466 | 53.68 |
| 2 | 41.56 | 5.689 | 0.103 | 0.405 | 48.04 |
| 3 | 44.64 | 6.464 | 0.111 | 0.405 | 51.82 |
| 4 | 35.70 | 5.317 | 0.097 | 0.532 | 41.85 |
| 5 | 50.04 | 6.965 | 0.127 | 0.532 | 57.94 |
| **Min** | 35.70 | **5.317** | 0.097 | 0.405 | **41.85** |
| **Mean ± sd** | 43.68 ± 5.41 | 6.167 ± 0.658 | 0.110 ± 0.012 | 0.468 ± 0.063 | **50.67 ± 6.08** |

Reading the forcing file is **95 %** of the run at tier S and **86 %** at tier M on the laptop; the stencil is only 2.7 % and 12.2 %. The runs vary by about ±12 % because a laptop changes its clock speed with temperature (turbo boost) and Windows runs background services, so again we use the minimum as the best estimate.

**Stencil throughput (laptop):** 225 M cell-updates/s on tier S and 227 M cell-updates/s on tier M (minimum times).

## 4.3 Comparison of the two machines (minimum of 5 runs)

| Tier, phase | Laptop i5-10310U, Windows | Cloud Xeon, Linux | Laptop / cloud |
|---|---|---|---|
| S, read forcing | 2.670 s | 0.205 s | 13.0× slower |
| S, stencil | 0.077 s | 0.033 s | 2.3× slower |
| S, total | 2.808 s | 0.251 s | 11.2× slower |
| M, read forcing | 35.70 s | 3.54 s | 10.1× slower |
| M, stencil | 5.317 s | 2.939 s | 1.8× slower |
| M, total | 41.85 s | 6.69 s | 6.3× slower |

Cloud mean ± sd for reference: tier S total 0.257 ± 0.004 s, tier M total 7.71 ± 0.80 s (full tables in `results/cloud_xeon/timing_summary.txt`).

**Why is reading 10 to 13× slower on the laptop?** We measured it with a small probe (`bench/io_probe.cpp`, `results/windows_strtod_probe.txt`): just reading the 691,201 lines of the tier-S forcing file with `fgets` takes only 0.11 to 0.20 s, but reading **and converting** the numbers with `strtod`/`strtol` takes 2.9 to 4.7 s. So about 95 % of the read time on Windows is the text-to-number conversion inside Microsoft's C library (UCRT), which is much slower than the Linux C library (glibc). This is not a slow disk. It makes the Phase 3 plan (binary input or our own fast number parser) even more important.

**Why is the stencil 1.8 to 2.3× slower?** The laptop has the same measured memory bandwidth (10.2 vs 10.9 GB/s) but much smaller caches (6 MB L3 instead of 8 MB L2 + 504 MB L3), so tier M's 9.2 MB working set no longer fits in cache on the laptop and the stencil runs at DRAM speed (Section 6.2).

## 4.4 Tier L (1,200 × 1,200, 2.21 × 10¹⁰ cell updates), a test of the model (cloud machine)

Tier L tests the performance model built from tiers S and M (Section 6). On the cloud machine we generated the tier-L input (≈ 3 GB, not in git) and ran it twice (`results/tier_L_runs.txt`):

| Run | Read forcing (s) | Stencil (s) | Reductions (s) | Write (s) | Total (s) |
|---|---|---|---|---|---|
| 1 | 23.99 | 86.14 | 0.62 | 0.39 | 111.38 |
| 2 | 23.56 | 88.99 | 0.63 | 0.44 | 113.78 |

The stencil rate fell to **257 M updates/s** (from 410 at tier M): the 58 MB working set no longer behaves like cached data. Section 6.2 compares this with the predictions.

![Where the time goes on the cloud machine (mean of 5 runs). On the laptop the reading share is even larger: 95 % (S) and 86 % (M).](../figures/fig_timing.png){width=95%}

# 5. Profiling observations and bottlenecks

**Tools:** manual timers (above, both machines), `gprof` flat profile (tier M, `results/gprof_flat_M.txt`) and Valgrind `callgrind` instruction counts (tier S, `results/callgrind_S.txt`) on the cloud machine (Valgrind does not run on Windows), and the parsing probe `bench/io_probe.cpp` on the laptop.

| Observation | Evidence |
|---|---|
| **Reading the CSV forcing file is the largest single cost**: 95 % (S) and 86 % (M) on the laptop, 81 % (S) and 50 % (M) on the cloud machine. | Timers; on the laptop 95 % of the reading time is `strtod`/`strtol` (`io_probe`); on Linux callgrind shows `strtod` (text → double conversion) alone is **44 %** of all instructions at tier S, `strtol` another 7 %. |
| The **stencil loop is the computational hotspot**: 92 % of the program's own (non-library) time. | gprof: `stencil_step` 91.6 % self time. |
| Reductions and output are small (≈ 1 to 2 % each). | Timers. |
| The stencil loop is **not vectorised** with `-O2` (the `if (u > 0)` upwind choice blocks it). With `-O3 -march=native` it runs about 20 % faster (2.36 s vs 2.94 s), and the result changes by 2.3 × 10⁻¹³ because of fused multiply-add. | `-fopt-info-vec-missed`; `results/compiler_flags_experiment.txt`. This is also evidence for using a tolerance, not bit-equality, in Phase 2. |
| On the cloud machine tier M runs at 410 M updates/s although DRAM could only feed ~227 M updates/s: its working set fits in cache. On the laptop (6 MB L3) it does not fit, and the stencil runs at 227 M updates/s, almost exactly the DRAM limit. | Section 6.2. |

**Bottlenecks:** (1) text parsing of the hourly forcing (CPU-bound, serial in the current design); (2) memory traffic of the stencil, which is already the limit on our laptop at tier M and will be on every machine for tiers L and XL and when several cores share the memory bus.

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

| Prediction (DRAM-bound time = updates × 48 B / bandwidth) | Tier S | Tier M |
|---|---|---|
| Cloud: DRAM model at 10.9 GB/s | 0.076 s | 5.3 s |
| Cloud: measured stencil time (min) | 0.033 s | 2.94 s |
| Cloud: ratio measured / model | 0.43 | 0.55 |
| **Laptop: DRAM model at 10.2 GB/s** | **0.081 s** | **5.66 s** |
| **Laptop: measured stencil time (min)** | **0.077 s** | **5.32 s** |
| **Laptop: ratio measured / model** | **0.95** | **0.94** |

On the cloud machine the pure-DRAM model over-predicts for S and M because both working sets fit in its very large caches (S in each core's 2 MB L2, M within the 8 MB of L2 plus the L3), and caches deliver more bandwidth than DRAM. The model therefore has two regimes: **cache-resident**, where we use the measured rate (410 to 525 M updates/s), and **DRAM-resident**, where time = updates × 48 B / bandwidth.

**The laptop confirms the DRAM regime.** With only 6 MB of L3, tier M (9.2 MB) cannot stay in cache, and the DRAM model predicts the laptop's stencil time within **6 %** for both tiers (tier S, 0.58 MB, is larger than the laptop's 256 KB L2 and is fed from L3 at a similar rate). This is the result we predicted in Phase 1 for "a typical PC with a smaller L3". Note that 227 M updates/s × 48 B ≈ 10.9 GB/s, so **one laptop core already uses the whole memory bandwidth**.

**Testing the model on tier L.** The two regimes give two different estimates for tier L, so the measurement decides between them:

| Model for tier L stencil | Model estimate | Measured (mean of 2) | Error |
|---|---|---|---|
| Cache-resident rate from tier M (2.21 × 10¹⁰ / 410 M/s) | 54 s | 87.6 s | −38 % (too optimistic) |
| DRAM-bound (2.21 × 10¹⁰ × 48 B / 10.9 GB/s) | 97 s | 87.6 s | **+11 %** |
| Forcing read at 3.1 M records/s (6.9 × 10⁷ records) | 22 s | 23.8 s | −8 % |

The DRAM model predicts tier L within 11 %, so once the working set (58 MB) is well beyond the L2 caches the stencil behaves as memory-bandwidth bound, as the arithmetic intensity says. We therefore use the **DRAM model for tiers L and XL** on every machine, and for tier M on the laptop; the measured cache rate is used only for S and M on the cloud machine.

## 6.3 Communication (for the parallel versions)

From 02_Decomposition_Design, Section 5: per step each MPI rank exchanges two 3.84 KB halo rows at tier M. In one node this is ≈ 4 µs per step (≈ 3 % of the 0.14 ms of compute per rank at P = 4); over 1 Gb Ethernet it is ≈ 160 µs, more than the compute, so a tier-M member should not be split across Ethernet nodes. Hourly reductions (48 Allreduces of ~25 values) are negligible.

## 6.4 Amdahl's law and predicted speedup

Amdahl's law: S(p) = 1 / (f + (1 − f)/p), where f is the fraction that stays serial.

| Scenario (tier M, 1 member) | Serial fraction f | Max speedup (p → ∞) | Predicted S(4) |
|---|---|---|---|
| A (laptop). Parallelise stencil + reductions, keep CSV reading serial | (0.232 + 43.682 + 0.468) / 50.668 = **0.88** | **1.14×** | 1.10× |
| A (cloud). Same, cloud machine | (0.027 + 3.892 + 0.083) / 7.712 = **0.52** | **1.9×** | 1.56× |
| B. Compute only (input already in memory, e.g. binary input or reading overlapped with compute) | ≈ 0.01 (pointer swap, barriers, merge of top-20) | ≈ 100× | 3.9× (Amdahl). **Cloud: 3.0 to 3.6× expected** (4 cores share cache/memory bandwidth). **Laptop: only ≈ 1.0 to 1.3× expected for tier M**, because one core already uses all 10.2 GB/s of DRAM bandwidth (Section 6.2) |

Like the CCP's own example (20 % serial → at most 5×), our measurements show that **leaving input parsing serial would cap the whole program at under 2× on the cloud machine, and at only 1.14× on our laptop, however many cores we use**. Speeding up input (binary format, parallel parsing, or prefetching the next hour while computing the current one) is therefore a Phase 3 priority, not only the stencil.

## 6.5 Falsifiable predictions for Phase 2

| Platform | Prediction (tier M, stencil time unless stated) | How we will check |
|---|---|---|
| OpenMP, 4 threads, cloud machine | 0.8 to 1.0 s (speedup 3.0 to 3.6×); end-to-end with serial CSV reading ≈ 4.5 s (1.5 to 1.6×) | Same benchmark script, `OMP_NUM_THREADS=1..4` |
| OpenMP, 4 threads, our laptop | 4.1 to 5.3 s (only 1.0 to 1.3×: memory-bandwidth bound); end-to-end ≈ 41 to 50 s, almost no gain until input parsing is fixed | Same script on the laptop |
| MPI, 4 processes, one node | ≈ 0.9 s (≈ 3.3×), halo time < 5 % of the run | Timers around halo exchange |
| CUDA (GPU with ~300 GB/s) | ≈ 0.2 s (~15×); host-device transfers ≈ 22 ms in total | `nvprof`/Nsight timings, kernel vs memcpy |
| Serial tier S | No platform will beat the serial stencil time (0.033 s cloud, 0.077 s laptop) by much: too little work to cover thread start-up, messages or GPU transfers. This is our candidate **"do not parallelise"** case (1 km quick-look). | Measured speedup ≤ 1.5× or slower |

## 6.6 What this means for the 60-minute deadline (R1)

Serial estimates on the cloud machine (S/M measured; L measured; XL from the DRAM model plus reading at 3.1 M records/s), assuming every member needs its own wind input:

| Configuration | Estimated serial time | Meets 60 min? |
|---|---|---|
| Tier M, 16 members | 16 × 7.7 s ≈ 2 min (laptop: 16 × 50.7 s ≈ 13.5 min) | Yes (both machines) |
| Tier L, 16 members | 16 × 112 s ≈ 30 min | Yes, with little margin |
| Tier L, 32 members | 32 × 112 s ≈ 60 min | **No margin** (fails R1 once human-review buffer and I/O jitter are counted) |
| Tier XL, 16 members | 16 × (≈ 973 s + ≈ 90 s) ≈ 4.7 h | **No, parallelism required** |
| Tier XL, 32 members | ≈ 9.4 h | **No**, needs CPU + GPU and/or a nested design |

On our laptop every tier-L and tier-XL figure is larger still, because reading is about 10× slower there; so on ordinary Windows PCs the input format matters as much as the number of cores. These are the numbers we will refine in Phase 3 to choose the recommended configuration.

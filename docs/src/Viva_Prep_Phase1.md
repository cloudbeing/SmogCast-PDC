---
title: "SmogCast Phase 1 — Viva Preparation"
subtitle: "Likely questions with short answers (every member should know all of them)"
date: "Viva: Monday 21 December 2026"
---

# A1.1 Problem analysis

**Q: Explain SmogCast in one minute.**
A 120 km × 120 km region around Lahore is split into square cells, each holding a PM2.5 value. Starting from the current map, we step forward in time; each step every cell is recomputed from itself and its four neighbours using wind (advection), spreading (diffusion), decay and emissions. Every hour we summarise the grid (district mean/max, population exposure, cells above 150/250, top-20 hotspots). It must finish 48 hours of forecast within 60 minutes so the 8 pm advisory (e.g. school closures) can go out.

**Q: Who are the stakeholders and where do they conflict?**
Air-quality cell (client), schools, hospitals/health, citizens, industry/kilns/traffic police, the computing centre. Schools want few false alarms, health wants caution; citizens want honest maps, officials want one number; the computing centre limits node-hours and gives the GPU only 30 minutes while the client wants finer grids and more ensemble members.

**Q: Which requirements conflict?** R1 deadline vs R2 resolution vs R3 ensemble size vs R6 resources. 100 m → 50 m is 10× more work; 32 members is 32× one member.

**Q: Give a measurable acceptance criterion.** Total wall-clock ≤ 3600 s (min of 5 runs); parallel results within 1e-9 relative of serial; ≥ 16 members; borderline threshold cells reported, not dropped.

**Q: Name two assumptions and justify them.** λ = 1e-5 s⁻¹ (~28 h lifetime, PM2.5 lasts about a day to a week). East boundary fixed at 120 µg/m³ because the CCP says crop-burning smog enters from the east; others zero-gradient so nothing artificial enters. 3×3 districts because the generator has no district mask.

**Q: Why are the dataset values never above 150?** The instructor's synthetic generator gives hotspots up to ~150 at hour 0 which diffuse and get carried away by the ~2.5 m/s westerly wind. We still test threshold counting with a dedicated case.

# A1.2 Decomposition

**Q: What is independent and what is dependent?** Inside one time step, every cell update is independent (reads only `current`, writes only its own `next` cell; Bernstein conditions hold). Between steps there is a true (flow) dependence, so the time loop is sequential. Hourly reductions are associative, so they can be done in parallel and combined.

**Q: Why current_grid for reading and next_grid for writing? Why is in-place unsafe?** With one array some neighbours would already be new values. Example (0,100,0), r=0.25: double buffer gives (25,50,25), total 100; in-place gives (25,56.25,14.06), total 95.3 — mass is lost and the result depends on sweep order; in parallel it becomes a data race (non-deterministic).

**Q: What is a halo/ghost cell? What width?** A copy of a neighbour's boundary value needed to update my edge cells. Width 1, because the 5-point stencil and first-order upwind only reach one cell. Corners are not needed (no diagonal neighbours).

**Q: Foster's four steps?** Partitioning: one task per cell per step (and per ensemble member). Communication: 4 neighbours each step (halo), hourly global reductions. Agglomeration: contiguous row blocks (tiles on GPU) because one cell is only ~20 flops. Mapping: one block per core/process; one thread per cell on GPU; static because work per cell is uniform.

**Q: How much MPI communication at tier M?** One 480-double row (3.84 KB) to each of 2 neighbours per step, 5,232 steps ≈ 40 MB per rank. In one node ≈ 3 % of compute; over 1 Gb Ethernet it exceeds compute, so give whole ensemble members to nodes instead.

**Q: OpenMP plan?** `parallel` region outside the time loop, `omp for schedule(static)` over rows, implicit barrier = step sync, `single` for swap, array reductions for districts, local top-20 merged in `critical`.

**Q: CUDA plan?** One thread per cell, 16×16 or 32×8 blocks, keep all fields on the GPU, copy only hourly forcing (5.5 MB/h) in and statistics out, kernel boundary = global barrier, block-level shared-memory reductions.

**Q: A rejected alternative?** 2-D MPI blocks for P ≤ 4: same halo volume as 1-D (2N) but twice the messages and non-contiguous column halos. Also: one task per cell (overhead ≫ 20 flops), in-place update (unsafe), cyclic rows (halo for every row).

**Q: What if rows don't divide evenly?** First R mod P workers get one extra row; imbalance < 1 row.

# A1.3 Serial baseline

**Q: Walk through serial.cpp.** Read config and metadata → read initial grid into a flat array with a 1-cell ghost ring → compute Δx = 120 km / cols, Δt from the stability formula rounded so whole steps fill each hour → for each hour: read that hour's forcing (streamed, never all 48 h in memory), do steps_per_hour × (fill ghosts → stencil into next → swap pointers), then reduce and write hourly CSVs → write final grid, checksum, timings.

**Q: How did you verify it without an instructor reference?** Analytic tests (uniform stays uniform, exact decay, mass conservation, symmetry, exact emission, threshold counts, advection moves u·t/Δx cells), an independent NumPy implementation (difference 1e-13 on S and M), and bit-identical repeat runs.

**Q: Why does upwind use `if (u > 0)`?** Pollution comes from the upwind side, so we difference towards the side the wind comes from; this keeps the scheme stable and non-negative.

**Q: How are steps per hour computed?** Δt_max = 0.9 / ((3+3)/Δx + 4·50/Δx²); steps = ceil(3600/Δt_max); Δt = 3600/steps. 1 km → 25 steps/h (1,200 total); 250 m → 109 (5,232) — matches the CCP table.

# A1.4 Performance

**Q: Timing method?** `std::chrono::steady_clock` inside the program, separate timers for input, stencil, reductions, output; 1 warm-up + 5 runs; report min, mean, sd; same binary (-O2), same input.

**Q: Results?** On our laptop (Lenovo ThinkPad L14, Intel Core i5-10310U, 4 cores / 8 threads, 16 GB, Windows 10, MinGW g++ 16.2 -O2, 5 runs, minimum reported): tier S total 2.81 s (stencil 0.077 s), tier M total 41.9 s min / 50.7 s mean (stencil 5.32 s). Reading the CSV forcing is 86–95 % of the time. We also ran it on a 4-core cloud Linux VM (Xeon 2.3 GHz, g++ 13.3): tier S 0.25 s, tier M 6.7 s, reading 50–81 %.

**Q: Why is the laptop so much slower at reading?** Our probe (`bench/io_probe.cpp`) shows reading the lines takes only ~0.15 s; ~95 % of the read time is `strtod`/`strtol` in Microsoft's C library (UCRT), which is much slower than Linux glibc. Not the disk.

**Q: What does profiling show?** callgrind: `strtod` (text→number) is 44 % of instructions at tier S; gprof: the stencil is 92 % of our own code's time. The stencil loop isn't vectorised at -O2 (the upwind `if`); -O3 -march=native is 20 % faster and changes results by 2e-13 (FMA) — that's why we need a tolerance.

**Q: Performance model?** ≈ 20 flops and ≈ 48 bytes per update → 0.42 flop/byte → memory bound. DRAM model (10.9 GB/s) predicts 5.3 s for M, measured 2.94 s because M's 9.2 MB working set fits in cache; so two regimes: cache-resident (measured rate) and DRAM-resident (bytes/bandwidth). On the laptop (6 MB L3) tier M does not fit in cache, and the DRAM model at 10.2 GB/s predicts 5.66 s vs 5.32 s measured (within 6 %): one laptop core already uses all the memory bandwidth. We tested it on tier L (cloud): cache-rate predicted 54 s, DRAM model 97 s, measured 87.6 s — the DRAM model was within 11 %.

**Q: Amdahl?** If CSV reading stays serial: laptop f = 0.88 → max 1.14×, S(4) = 1.10×; cloud f = 0.52 → max 1.9×, S(4) = 1.56×. If input is made fast/overlapped, f ≈ 0.01 → S(4) ≈ 3.9 (expect 3.0–3.6 due to shared bandwidth).

**Q: When should we NOT parallelise?** Tier S (1 km quick-look): 0.033 s of compute — thread/GPU/MPI overheads would eat any gain.

**Q: Can serial meet 60 minutes?** Tier M ×16 ≈ 2 min yes; L ×16 ≈ 30 min yes, L ×32 ≈ 60 min no margin; XL ×16 ≈ 4.7 h no — that's where parallelism (and GPU/nesting) becomes necessary.

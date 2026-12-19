---
title: "SmogCast: 01 Problem Analysis"
subtitle: "CC425 Parallel and Distributed Computing · CCP Phase 1 · Activity A1.1"
author: "Group: Noor ul Huda (F2023266591), Shameer (F2023266578), Zain Bashir (F2023266596), Khadija Idrees (F2023266566)"
date: "December 2026"
---

# 1. Problem description

Lahore's air-quality cell (a fictional client) must publish a smog advisory every evening. Wind forecasts for the next 48 hours arrive at **6:00 pm** and the public advisory, including whether schools in each district should close, must be issued by **8:00 pm**. The forecast run, post-processing and output must therefore finish within **60 minutes**, leaving an hour for human review.

SmogCast is the computer program that produces this forecast. The 120 km × 120 km region around Lahore is divided into a grid of square cells. Each cell stores one number: its PM2.5 concentration in µg/m³ (PM2.5 = airborne particles 2.5 micrometres or smaller). Starting from the current pollution map, the program steps forward in time and, at every step, recalculates each cell's concentration from four physical processes:

| Process | Meaning in plain words | Term in the update |
|---|---|---|
| Advection | Wind carries pollution downwind | upwind difference `A[i][j]` |
| Diffusion | Pollution spreads to neighbouring cells | `K·(sum of 4 neighbours − 4C)/Δx²` |
| Decay | Particles settle or wash out over time | `−λ·C` |
| Emission | Traffic, industry, brick kilns and crop burning add pollution | `+S` |

The instructor supplied the discrete update (no PDE derivation is needed):

C<sup>n+1</sup><sub>i,j</sub> = C<sup>n</sup><sub>i,j</sub> + Δt · [ K(C<sub>i+1,j</sub> + C<sub>i−1,j</sub> + C<sub>i,j+1</sub> + C<sub>i,j−1</sub> − 4C<sub>i,j</sub>)/Δx² − A<sub>i,j</sub> − λC<sub>i,j</sub> + S<sub>i,j</sub> ]

Every cell is updated from itself and its four neighbours (a **five-point stencil**). The time step is limited by stability: Δt ≤ 0.9 / ((|u|<sub>max</sub> + |v|<sub>max</sub>)/Δx + 4K/Δx²), rounded down so that a whole number of steps fills each hour.

**Intended output.** For every forecast hour 1 to 48: district mean and maximum PM2.5 for the 9 districts, population-weighted exposure, the number of cells above each threshold (150 and 250 µg/m³), the top-20 hotspot cells, and the final concentration map. Later phases add an ensemble of at least 16 members and a 1 km exceedance-probability map.

**Project objective.** Find the grid resolution, ensemble size and computing platform (serial, OpenMP, MPI, CUDA) that produce a reliable, defensible advisory within the 60-minute window and the available resources, and be able to justify that choice with measurements.

**Why it is a parallel computing problem.** The work grows very quickly with resolution. Halving the cell size quadruples the cells *and* shrinks the stable time step, so going from 100 m to 50 m multiplies the work by 10, not 4. At 50 m one ensemble member needs 2.2 × 10¹¹ cell updates; 16 to 32 members cannot be done serially within an hour (see 04_Baseline_Performance).

# 2. Stakeholder analysis

| Stakeholder | What they need | Conflicts with |
|---|---|---|
| **Air-quality cell (client)** | A timely, defensible advisory with honest uncertainty | Budget limits on ensemble size and resolution |
| **School Education Department** | A clear yes/no per district by 8 pm; false alarms cost school days | Health authorities' preference for caution |
| **Hospitals and health department** | Early warning; hotspot locations near clinics and schools | Coarse grids that blur hotspots |
| **Citizens (public app)** | Simple, honest maps; never a false all-clear | Officials' wish for one single number |
| **Industry, brick kilns, traffic police** | Emission curbs only when evidence justifies them | Precautionary closures |
| **University computing centre** | Node-hours within a fair-share cap; GPU guaranteed for only 30 minutes | Every request for more resolution or more ensemble members |
| **Development team (us)** | A correct serial reference before parallel work; reproducible results | Pressure to start with parallel code |

# 3. Requirements

| ID | Requirement (from the client) | Source |
|---|---|---|
| R1 | **Timeliness:** the full 48-hour product completes within 60 minutes wall-clock, including input and output | CCP statement |
| R2 | **Resolution:** 100 m or finer near schools; 250 m acceptable for district statistics | CCP statement |
| R3 | **Uncertainty:** at least 16 ensemble members to report probability of exceeding 150 and 250 µg/m³ | CCP statement |
| R4 | **Correctness:** every parallel version matches the serial baseline within a justified tolerance; threshold flips from rounding are handled explicitly | CCP statement |
| R5 | **Outputs:** hourly district statistics, population-weighted exposure, top-20 hotspots, 1 km exceedance-probability map | CCP statement |
| R6 | **Resources:** stay within the node-hour cap; GPU available for only 30 minutes | CCP statement |
| R7 | **Communication:** a two-page advisory brief with uncertainty shown honestly | CCP statement |

## 3.1 Conflicts between requirements

1. **R1 vs R2 (deadline vs resolution).** Going from 250 m (tier M) to 100 m (tier L) multiplies the work by about 18×, and to 50 m (XL) by about 180×. Finer grids directly threaten the 60-minute deadline.
2. **R1 vs R3 (deadline vs ensemble size).** 16 members cost 16× one member; 32 members cost 32×. More members give better probabilities but take longer.
3. **R2/R3 vs R6 (accuracy vs resources).** The GPU is only available for 30 of the 60 minutes, and node-hours are capped, so the highest resolution with the most members cannot simply be bought with more hardware.
4. **Schools vs health (false alarms vs missed alarms).** A cautious threshold closes schools more often; a relaxed one risks exposure. This decides how borderline cells (R4) are treated.
5. **Citizens vs officials (map vs one number).** Honest uncertainty (R7) is harder to communicate than a single yes/no.
6. **Industry vs health.** Emission curbs need evidence; precautionary closures need speed.

The CCP states that R1, R2, R3 and R6 **cannot all be met** at tier XL with 32 members. Our job across the three phases is to quantify this trade-off and defend a configuration.

# 4. Measurable acceptance criteria

| ID | Acceptance criterion (how we will test it) | Checked in |
|---|---|---|
| AC1 | End-to-end wall-clock time (read + compute + write) ≤ 3600 s for the chosen tier × members × platform, measured with `std::chrono::steady_clock`, minimum of ≥ 5 runs | Phase 3 |
| AC2 | District statistics computed at ≤ 250 m; school-area statistics at ≤ 100 m (or nested fine grid) | Phase 3 |
| AC3 | Ensemble of ≥ 16 members; exceedance probability reported per 1 km cell for 150 and 250 µg/m³ | Phase 2 to 3 |
| AC4 | Serial baseline matches an independent reference implementation with max relative error ≤ 1 × 10⁻⁹ on tiers S and M, and passes all analytic tests | **Phase 1 (met: 1.1 × 10⁻¹³)** |
| AC5 | Every parallel version matches the serial output with max relative error ≤ 1 × 10⁻⁹ per cell (proposed tolerance, justified in Phase 2) | Phase 2 |
| AC6 | Threshold rule: a cell whose serial and parallel values straddle a threshold, and differ by less than the tolerance, is reported as **borderline** and counted as exceeding (health-cautious), never silently dropped | Phase 2 |
| AC7 | GPU used for ≤ 30 minutes per forecast; total node-hours within the stated cap | Phase 3 |
| AC8 | Every output file listed in R5 is produced every hour (48 rows per statistic) | **Phase 1 (met)** |
| AC9 | Results reproducible: same inputs + same seed give bit-identical serial output | **Phase 1 (met)** |

# 5. Assumptions and justifications

The client has not specified everything. These are our working assumptions. Each is a single line in `smogcast.cfg` or the source, so it can be changed and its sensitivity tested.

| # | Assumption | Why it is reasonable |
|---|---|---|
| A1 | **Input data** come from the instructor's `generate_smogcast_dataset.py` (seed 42), kept unchanged. Tiers are made by changing only `ROWS`/`COLS`, as the Dataset Guide (§8) instructs | Course rule: only instructor synthetic data |
| A2 | **Domain** is 120 km × 120 km, so Δx = 120 km / COLS (1 km for 120×120, 250 m for 480×480) | Matches the CCP work table exactly (1,200 and 5,232 steps) |
| A3 | **K = 50 m²/s, |u|, |v| ≤ 3 m/s, safety factor 0.9** for the time step | Given in the CCP statement |
| A4 | **Decay λ = 1 × 10⁻⁵ s⁻¹** (e-folding time ≈ 28 h) | Not given; PM2.5 typically stays airborne for about a day to a week. Value is configurable |
| A5 | **Emission** column (µg/m³ per hour) is divided by 3600 to get per second, matching the seconds-based Δt | Unit consistency |
| A6 | **Hourly forcing is constant within each hour** (piecewise constant) | Data are hourly; no finer information exists |
| A7 | **Direction convention:** column j is x (east positive, wind u); row i is y (wind v) | Needed for upwind differencing; documented in code |
| A8 | **Boundaries:** north, south and west are zero-gradient (ghost = edge cell). East is a fixed inflow of 120 µg/m³ representing crop-burning smog | CCP: "smog from crop burning enters across the eastern boundary." Value is configurable; set `east_inflow = -1` for zero-gradient |
| A9 | **Districts:** 9 districts as a 3 × 3 block partition of the grid | Generator supplies no district mask |
| A10 | **Population:** smooth density peaked at the city centre (Gaussian, σ = 15 % of domain, plus a 0.1 floor) | Generator supplies no population grid; city centre is the most populated |
| A11 | **Temperature and humidity** are read but not used in the Phase 1 update | The supplied update has no temperature or humidity term. If the instructor specifies one, it plugs into the decay or emission term |
| A12 | **Thresholds** are 150 and 250 µg/m³ (client example) | Given in R3 |
| A13 | **Phase 1 runs one ensemble member** (the generator's single wind field) | The supplied generator produces one wind field; ensembles are a Phase 2 to 3 topic |
| A14 | **Accuracy target:** agreement with the serial reference to 10⁻⁹ relative; no target versus real observations | Data are synthetic, so no real accuracy can be measured |
| A15 | **Course platform:** our measurements come from a 4-core Intel Xeon (2.3 GHz), 15 GB RAM, Linux; numbers will be re-measured on the lab machine | Exact course hardware not yet announced |

**Open questions for the instructor:** the official filename and format of the dataset, the boundary-inflow value, λ, whether temperature/humidity should modify the model, and whether a nested (fine-only-over-city) design is acceptable.

# 6. What the Phase 1 serial run shows (tier S, 120 × 120)

![PM2.5 at hour 0 and at hour 48 (tier S). Dashed lines show the 3 × 3 district partition.](../figures/fig_pm25_maps.png){width=95%}

The westerly wind (u ≈ 2.5 m/s) carries the initial hotspots east and the emissions keep a background of 45 to 58 µg/m³. With this synthetic dataset **no cell exceeds 150 µg/m³** during the 48 hours, so no district would trigger school closure. The threshold logic is still verified with a dedicated test case (see 03_Serial_Baseline/results/test_report.txt).

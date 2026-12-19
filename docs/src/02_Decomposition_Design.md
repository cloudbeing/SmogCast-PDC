---
title: "SmogCast: 02 Decomposition Design"
subtitle: "CC425 Parallel and Distributed Computing · CCP Phase 1 · Activity A1.2"
author: "Group: Noor ul Huda (F2023266591), Shameer (F2023266578), Zain Bashir (F2023266596), Khadija Idrees (F2023266566)"
date: "December 2026"
---

# 1. What has to be computed

For each of the 48 forecast hours the program (1) reads that hour's forcing (emission, wind u and v), (2) performs `steps_per_hour` stencil updates over the whole grid (25 at 1 km, 109 at 250 m), and (3) reduces the grid to hourly statistics. The serial program in `03_Serial_Baseline/src/serial.cpp` follows exactly this structure:

```
read initial grid -> current
for hour = 0 .. 47:
    read forcing for this hour          # I/O
    repeat steps_per_hour times:
        fill ghost cells of current     # boundaries
        for every cell (i, j):          # 5-point stencil
            next[i][j] = f(current, i, j, u, v, S)
        swap(current, next)             # O(1)
    reduce current -> hourly statistics
write final grid
```

# 2. Dependency analysis

![Five-point stencil with double buffering: each new value reads five old values and writes one location in a separate array.](../figures/fig_stencil.png){width=80%}

## 2.1 Inside one time step: every cell is independent

For cell (i, j) during step n:

| | Set |
|---|---|
| **Reads** | current[i][j], current[i−1][j], current[i+1][j], current[i][j−1], current[i][j+1], u[i][j], v[i][j], S[i][j] |
| **Writes** | next[i][j] only |

By Bernstein's conditions two cell updates can run in parallel if neither writes anything the other reads or writes. Writes go only to `next`, reads come only from `current`, and every cell writes a different location. So within a step there is **no flow (read-after-write), anti (write-after-read) or output (write-after-write) dependence** between cells. All R × C updates of one step are independent and can be done in any order, by any number of workers, and give bit-identical results.

## 2.2 Between time steps: a true dependence

Step n + 1 reads the values written by step n, so the steps form a chain. **The time loop cannot be parallelised**; workers must synchronise (barrier, halo exchange or kernel boundary) after every step. For tier M that is 5,232 synchronisation points per forecast.

## 2.3 Other dependences

| Calculation | Depends on | Parallel? |
|---|---|---|
| Ghost-cell fill (boundary conditions) | current grid of this step | Yes, each ghost is independent; must finish before the stencil |
| Stencil update | ghost fill + current grid | Yes, fully (2.1) |
| Pointer swap | all cells of the step written | No (one O(1) operation after a barrier) |
| Hourly reductions (sum, max, count) | last step of the hour | Yes: associative operations → parallel reduction |
| Top-20 hotspots | last step of the hour | Yes: each worker keeps a local top-20, then one merge of P × 20 candidates |
| Reading next hour's forcing | nothing from the stencil | Can overlap with the current hour's computation (prefetch) |
| Different ensemble members (Phase 2 to 3) | nothing from each other | Yes, embarrassingly parallel |

## 2.4 Why `current_grid` is read and `next_grid` is written

If both were the same array, a cell would read some neighbours that have **already been updated in this step**. Example with three cells (0, 100, 0), diffusion number r = K·Δt/Δx² = 0.25 and zero-gradient ends:

| Method | Cell 1 | Cell 2 | Cell 3 | Total |
|---|---|---|---|---|
| Double buffer (correct) | 25 | 50 | 25 | **100 (conserved)** |
| In-place, left to right | 25 | 56.25 | 14.06 | **95.31 (mass lost)** |
| In-place, right to left | 14.06 | 56.25 | 25 | 95.31, different cells |

In-place updating silently changes the numerical method (it becomes a Gauss-Seidel-like sweep), breaks mass conservation and makes the answer depend on the sweep order. In parallel it is worse: whether a thread sees the old or new value of a neighbour depends on timing, which is a **data race** and gives different answers from run to run. The rubric calls this an unsafe parallelisation. Double buffering costs one extra grid (1.8 MB at tier M) and makes every cell independent; swapping the two pointers after each step costs nothing.

# 3. Grid partitioning

![Proposed partitioning for each platform (4 workers shown).](../figures/fig_partition.png){width=100%}

## 3.1 Halo (ghost) cells

A **halo or ghost cell** is a copy of a value owned by a neighbouring worker (or the physical boundary) that a worker needs to update its own edge cells. The five-point stencil and first-order upwind advection reach only **one cell** in each direction, so the **halo width is 1**. Because the stencil never reads diagonal neighbours, **corner ghost cells are never needed**, which removes a classic source of bugs at decomposition corners. Our serial program already stores the grid with a one-cell ghost ring and fills it every step; in MPI the internal edges of this ring are filled by messages instead of by boundary conditions.

# 4. Foster's four steps applied to SmogCast

| Foster step | What we decided | Reason |
|---|---|---|
| **1. Partitioning** | Domain decomposition: the finest task is one cell update per step (R × C tasks per step). Second level: one task per ensemble member (16 to 32). | 2.1 shows cell updates are independent; members are completely independent. |
| **2. Communication** | Each cell needs its 4 neighbours from the previous step → *local, structured* communication (halo exchange) every step. Hourly reductions → *global* communication (Allreduce, 48 times). Ensemble statistics → one gather per hour. | Derived from the read sets in 2.1. |
| **3. Agglomeration** | Group cells into **contiguous blocks of whole rows** (one block per thread or process), and on the GPU into 16 × 16 tiles. Communication then only happens at block edges (surface), while computation grows with block area (volume). | One cell = ~20 floating-point operations, far too small to be a task on its own. Row blocks are contiguous in memory (row-major storage), so halos are contiguous and caches are used well. |
| **4. Mapping** | OpenMP: one row block per core (static schedule). MPI: one row block per process; members across nodes for the ensemble. CUDA: one thread per cell, tiles to thread blocks, all fields stay on the GPU. | Work per cell is uniform, so a static, equal-size mapping balances load without dynamic scheduling. |

**Uneven division.** When R is not divisible by P, the first R mod P workers get one extra row (block sizes differ by at most one row, so the imbalance is below 1/(R/P), e.g. 0.8 % for 481 rows on 4 workers). The Phase 2 tests will include such sizes.

# 5. Communication and halo requirements (quantified)

Numbers are for **tier M (480 × 480, 5,232 steps)** with a 1-D row decomposition.

| Quantity | Value |
|---|---|
| Halo per neighbour per step | 1 row × 480 doubles = **3.84 KB** |
| Messages per interior rank per step | 2 sends + 2 receives |
| Messages per interior rank per forecast | 2 × 5,232 = 10,464 sends |
| Halo data per interior rank per forecast | 2 × 3.84 KB × 5,232 ≈ **40 MB** |
| Compute per rank per step (P = 4) | 120 × 480 = 57,600 updates ≈ 0.14 ms (at the measured 410 M updates/s) |
| Halo time per step, shared memory (α ≈ 1 µs, β ≈ 5 GB/s) | 2 × (1 + 0.8) µs ≈ 4 µs → **~3 % of compute** |
| Halo time per step, 1 Gb Ethernet (α ≈ 50 µs, β ≈ 0.125 GB/s) | 2 × (50 + 31) µs ≈ 160 µs → **larger than compute** |
| Hourly reductions | ~25 doubles (9 district sums and maxima, exposure, counts) via `MPI_Allreduce` + 20 (value, index) pairs per rank gathered to rank 0; 48 times per forecast → negligible |

Conclusions: (1) within one node, domain decomposition is cheap; (2) across Ethernet-connected nodes, a tier-M member is too small to split. It is better to give **whole ensemble members** to different nodes (no halos at all) and split a member only inside a node, or only for the large tiers L and XL where each rank has much more work per halo row. Halo exchange will use non-blocking `MPI_Isend/MPI_Irecv` so that interior rows can be computed while halos are in flight (Phase 3 overlap).

**Synchronisation and deadlock.** Every rank posts both receives before its sends (or uses `MPI_Sendrecv`), and the top and bottom ranks use `MPI_PROC_NULL` for the missing neighbour, so no rank waits on a message that is never sent.

# 6. Proposed strategy per platform

These are reasoned hypotheses: MPI and CUDA are taught after Phase 1, and any change will be recorded in the Phase 2 design-change log.

## 6.1 OpenMP (shared memory, one node)

* `#pragma omp parallel` opened **once, outside the time loop**; inside, `#pragma omp for schedule(static)` over rows for both the ghost fill and the stencil. The implicit barrier at the end of the stencil loop is the per-step synchronisation; one thread (`omp single`) swaps the pointers.
* Granularity: 480 rows / 4 threads = 120 rows (57,600 cells) per thread per step. Synchronisation: ~2 barriers × 5,232 steps; at a few µs each that is < 30 ms, about 1 % of the 2.9 s stencil time.
* Hourly reductions: `reduction(+: sum, wsum) reduction(max: mx)` and OpenMP 4.5 array reductions `reduction(+: dsum[:9], dcount[:9]) reduction(max: dmax[:9])` for district statistics; per-thread top-20 lists merged in a `critical` section.
* First-touch initialisation of the arrays with the same static schedule, so each thread's rows live in its local memory.
* Predicted speedup on 4 cores for the stencil: **3.0 to 3.6×** (limited by shared cache/memory bandwidth; see 04).

## 6.2 MPI (distributed memory)

* 1-D row-block decomposition, local arrays of (rows/P + 2) × (C + 2) including the ghost ring.
* Per step: halo exchange with the north and south neighbours (non-blocking), boundary conditions on physical edges only, local stencil, local swap.
* Per hour: rank 0 reads the forcing and sends each rank its rows (`MPI_Scatterv`); district statistics with `MPI_Allreduce`; top-20 via gather and merge.
* Ensemble (Phase 3): communicator split into groups; each group runs one or more members. Ensemble statistics (exceedance probability) via `MPI_Reduce`.
* Predicted: tier M on 4 processes in one node ≈ **3.3×** for the stencil; multi-node only pays off with ensemble distribution or tier L/XL.

## 6.3 CUDA (GPU)

* One thread per cell, 2-D thread blocks of 16 × 16 (or 32 × 8 so that a warp reads one contiguous row segment, giving coalesced memory access).
* `current`, `next`, `u`, `v`, `S` **stay in GPU memory for the whole run**; the host only copies in one hour of forcing (3 × 1.84 MB = 5.5 MB at tier M, ≈ 0.5 ms over PCIe) and copies back ~1 KB of hourly statistics. Total transfer for 48 hours ≈ 265 MB ≈ 22 ms.
* Separate kernels: ghost fill, stencil, reduction (block-level shared-memory reductions, then atomics or a second pass); pointer swap on the host between launches (the kernel boundary is the global barrier).
* Predicted: the stencil is memory-bound (≈ 48 bytes per update). At ~300 GB/s a tier-M member needs ≈ 58 GB / 300 GB/s ≈ 0.2 s, i.e. **~15× faster than our 2.9 s serial stencil**. Tier S (14,400 cells) is too small to fill a GPU and should stay on the CPU.

# 7. Rejected alternatives

| Alternative | Why rejected |
|---|---|
| **In-place stencil update** (single array) | Unsafe: order-dependent results, mass not conserved, and a data race when parallel (Section 2.4). |
| **One task per cell** (e.g. an OpenMP task per cell) | ~20 flops per task; task creation and scheduling cost far more than the work. Rows are agglomerated instead. |
| **Parallelising the time loop** | Impossible: step n + 1 needs the result of step n (true dependence). |
| **2-D block decomposition for MPI at P ≤ 4** | For P = 4 it has the same halo volume as 1-D (2N vs 4N/√P = 2N) but twice as many messages, and column halos are not contiguous (need packing or derived datatypes). We will reconsider it for P ≥ 9, where 4N/√P < 2N. |
| **Cyclic (round-robin) row distribution** | Every row would need both neighbours from other workers: halo traffic grows from 2 rows per worker to the whole grid, and cache locality is lost. |
| **Copying next → current each step** | Adds about 24 bytes of memory traffic per cell per step (≈ 50 % on top of the 48-byte update); a pointer swap is free. |
| **Splitting a single tier-M member across Ethernet nodes** | Halo time exceeds compute time per step (Section 5); ensemble distribution has no halos. |

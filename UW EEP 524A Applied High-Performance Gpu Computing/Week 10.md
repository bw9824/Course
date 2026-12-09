# Week 10 – Reductions, Scans, FlashAttention and Mamba

> **Lecture 10 (Tue Dec 8, 2026).** The last lecture of the course. Two new parallel primitives, **reduction** and **scan**, are built from per-thread folds, warp shuffles and one shared-memory step. They are then used to explain two production fused kernels: **FlashAttention**, where softmax becomes a commutative reduction, and the **Mamba selective scan**, where a linear recurrence becomes a non-commutative scan. This is a first overview; both come back in the next two quarters of the track (Hopper next quarter, Triton in the third). Not needed for the project ([[Final Project]]), apart from the presentation and report requirements in §1.
>
> **Logistics**
> - **Code submissions close Tue 12/15, 5 PM**; the final leaderboard follows Tuesday night or Wednesday. Leaderboard updates also on Fri 12/11 and Sun 12/13.
> - Staff will open the fastest kernels to check that each one really belongs to its declared tier.
> - As of the last update **no FP16 (tensor-core) entries** had been submitted.
> - **Presentations Tue–Thu 12/15–12/17**: a 15-minute slot, about 10 minutes of talk plus questions. **Final report due Thu 12/17**, end of day.
> - Lecture 10 slides and the Lecture 9 tensor-core example code, including the v5 kernel, are on the course website under Lectures.

---

## 1. Final Project: Presentation and Report
| | Presentation (≈ 10 min) | Final report |
|---|---|---|
| Form | oral, team | written, formatted version of the talk |
| Tier manifest | each tier you submitted | **summary of all tiers + the kernel source file names** for each |
| Code review | kernel design and structure, key code sections | same, plus **strengths and what could still be improved** |
| Optimization | NCU results; which metrics **guided** each change and which **confirm** the measured gain | same |
| Challenges | what went wrong; if solved, how; if not, the outcome / status | same, plus anything not covered in the talk |
- Metrics the instructor wants to see: occupancy, bank conflicts, global loads, sectors per request (coalescing); register tiling and other advanced techniques are of special interest.
- Unfinished work or ideas that were abandoned are welcome in both, as long as the outcome is stated.

## 2. Four Ideas, Two Algorithms
| # | Idea | FlashAttention | Mamba |
|---|---|---|---|
| 1 | **Fuse to stay on chip**: the big intermediate is produced, used and discarded inside one kernel | P (N × N) never written | h (B × L × D × N) never written |
| 2 | **Find the associative operator**: a sequential-looking dependency becomes a reduction or scan | (m, ℓ, O), commutative | (a, b), not commutative |
| 3 | **Choose the parallel axes** so the accumulator stays in registers and the GPU stays full | FA2: one Q tile per block | one (sequence, channel) per block |
| 4 | **Recompute in the backward pass**: store O(N) statistics, not the O(N²) / O(LDN) intermediate | L = m + log ℓ | rerun the scan |
- Same thesis as implicit GEMM in [[Week 7]]: not materializing the patch matrix was the big win there too.
- Over 90% of the FLOPs in both algorithms are GEMMs (tensor cores, [[Week 9]]); the reductions and scans are what make the fusion possible.
- Recompute pays because both kernels are **bandwidth-bound**: spending FLOPs to save bytes is cheaper.

## 3. Reduction and Scan
```c
// Reduction: n values -> 1 value
float reduce_sum(const float* x, int n) {
    float acc = 0.0f;                     // identity for +
    for (int i = 0; i < n; ++i) acc = acc + x[i];
    return acc;
}
// Inclusive scan: n values -> n running totals
void scan(const float* x, float* y, int n) {
    float acc = 0.0f;
    for (int i = 0; i < n; ++i) { acc = acc + x[i]; y[i] = acc; }
}
```
| i | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| x[i] | 3 | 1 | 4 | 1 | 5 | 9 | 2 | 6 |
| inclusive | 3 | 4 | 8 | 9 | 14 | 23 | 25 | 31 |
| exclusive | 0 | 3 | 4 | 8 | 9 | 14 | 23 | 25 |
- The reduction (31) is the **last entry of the inclusive scan**.
- Exclusive = inclusive shifted right by one with the **identity** in front ("what comes before i?"). Inclusive = exclusive ⊕ x.
- Reductions in disguise: dot products, norms, softmax normalizers, loss values, row max / row sum of an attention tile.
- Scans in disguise: memory offsets (exclusive scan of per-item counts = write position), stream compaction, radix sort, segmented sums for MoE routing, and **running a linear recurrent model forward in time** (Mamba).

## 4. What an Operator Must Satisfy
| Property | Definition | Needed for |
|---|---|---|
| **Associative** | (a ⊕ b) ⊕ c = a ⊕ (b ⊕ c) | **every** parallel reduction and scan (grouping can change) |
| Commutative | a ⊕ b = b ⊕ a | not by the algorithms, but **silently assumed** by some fast implementations |
| Identity | e ⊕ a = a ⊕ e = a | first entry of an exclusive scan; what an idle thread / pad contributes |

| ⊕ | Assoc. | Comm. | Identity |
|---|---|---|---|
| +, ×, max, min, AND, OR | yes | yes | 0, 1, −∞, +∞, true, false |
| string concatenation | yes | no ("ab" ≠ "ba") | empty string |
| matrix multiplication | yes | no, in general | I |
| subtraction | no: (5−3)−1 ≠ 5−(3−1) | no | none |
| average of two values | no: avg(avg(1,3),5) = 3.5 ≠ 2.5 | yes | none |
- **Monoid** = a type with an associative operator and an identity: exactly what a tree reduction needs.
- A non-associative operation can often be **rewritten** as one: average → (sum, count) pairs (§11); softmax → (m, ℓ, O) (§13); recurrence → (a, b) (§17).

## 5. Parallel Reduction Is a Tree
![EEP524_W10_reduce_tree|700](HW/Picture/EEP524_W10_reduce_tree.png)
*Same work (n − 1 combines), depth collapses to log₂ n*

- Level 1 computes (x0 ⊕ x1), (x2 ⊕ x3), …: the elements **never change order**, so only associativity is used.
- Work-efficient, logarithmic depth. n not a power of two → pad with e (e ⊕ x = x).
- **Two-level shape** (p processors, n ≫ p): each processor folds n/p elements sequentially in registers, then a tree over the p partials → about **n/p + log₂ p** steps. The sequential loop is the cheapest level (no communication).
- Every GPU reduction and scan in the lecture is this shape, applied at thread, warp, block and grid level.

## 6. Block Reduction in Shared Memory
```cuda
__global__ void reduce_block(const float* x, float* partial, int n) {
    extern __shared__ float s[];                 // one slot per thread (size set at launch)
    int tid = threadIdx.x;
    float acc = 0.0f;
    // Step A: sequential fold (grid-stride loop)
    for (int i = blockIdx.x * blockDim.x + tid; i < n; i += blockDim.x * gridDim.x)
        acc = acc + x[i];
    s[tid] = acc;
    __syncthreads();
    // Step B: tree in SMEM
    for (int st = blockDim.x / 2; st > 0; st >>= 1) {
        if (tid < st) s[tid] = s[tid] + s[tid + st];
        __syncthreads();                         // one level per barrier
    }
    if (tid == 0) partial[blockIdx.x] = s[0];
}
```
- Halving stride: active threads stay packed at the left (whole warps retire, little divergence, [[Week 4]]).
- ⚠️ Thread 0 computes ((x0+x4)+(x2+x6))+((x1+x5)+(x3+x7)): the elements are **permuted**, so this tree assumes a **commutative** operator.
- The in-order alternative (stride doubling 1, 2, 4, …) keeps order but scatters active threads across warps → poor warp utilization.
- The block partials still need a second step (§8).

## 7. Warp Shuffles
| Intrinsic | Lane i receives from | If absent |
|---|---|---|
| `__shfl_down_sync(m, v, off)` | lane i + off | its own v |
| `__shfl_up_sync(m, v, off)` | lane i − off | its own v |
| `__shfl_xor_sync(m, v, k)` | lane i XOR k | always exists |
```cuda
__device__ float warp_sum(float v) {
    for (int off = 16; off > 0; off >>= 1)       // 16, 8, 4, 2, 1
        v = v + __shfl_down_sync(0xffffffff, v, off);
    return v;                                    // lane 0 holds the sum
}
```
- Registers to registers inside the warp: **no shared memory, no barrier**, five instructions. Mask `0xffffffff` → all 32 lanes must execute the call.
- Same XOR idea as the swizzle in [[Week 6]], used here for data exchange instead of bank placement.

![EEP524_W10_shuffles|700](HW/Picture/EEP524_W10_shuffles.png)
*Descending shfl_down: only lane 0 is valid; butterfly: every lane gets the total*

- **Ascending** offsets 1, 2, 4 (shfl_down): lane 0 builds x0 ⊕ ⋯ ⊕ x7 **in order** → associativity only (usable for LinRec).
- **Descending** offsets and the **butterfly** permute operands (in the butterfly, lane i swaps operands at level k when bit k of i is set) → need **commutativity**.
- 💡 Our T3 engine already uses the butterfly: the fc kernel (one warp per class) sums its 512 products with `__shfl_xor_sync`, and top-5 does a butterfly arg-max.

## 8. Block Reduction from Warp Reductions
```cuda
__device__ float block_sum(float v) {
    __shared__ float warp_total[32];             // <= 32 warps
    int lane = threadIdx.x % 32, warp = threadIdx.x / 32;
    v = warp_sum(v);                             // level 1: my warp's 32 values
    if (lane == 0) warp_total[warp] = v;
    __syncthreads();                             // the only barrier
    int nwarps = (blockDim.x + 31) / 32;
    v = (threadIdx.x < nwarps) ? warp_total[threadIdx.x] : 0.0f;   // identity pad
    if (warp == 0) v = warp_sum(v);              // level 2: warp 0
    return v;                                    // valid in thread 0
}
__global__ void reduce_kernel(const float* x, float* partial, int n) {
    float v = 0.0f;                              // Step A: each thread folds
    for (int i = blockIdx.x * blockDim.x + threadIdx.x; i < n; i += blockDim.x * gridDim.x)
        v = v + x[i];
    v = block_sum(v);                            // Step B
    if (threadIdx.x == 0) partial[blockIdx.x] = v;
}
```
- **Two levels, one barrier**: shuffles inside each warp, shared memory once for ≤ 32 partials, shuffles again in warp 0.
- **The identity pads**: lanes of warp 0 beyond `nwarps` must contribute something that changes nothing: 0 for sum, (−∞, 0) for LogSumExp, (1, 0) for LinRec.
- No lane or warp id goes into the shuffle: it is collective over whoever executes as lane i. Ids are needed only where data **leaves** the warp.
- Across blocks: a second kernel over the partials; an atomic (commutative only; float result bits vary run to run); or a **"last block done" counter** (a global atomic; the last block to finish sums the partials), which avoids a second launch and is what production code does.

## 9. Parallel Scan: Hillis–Steele and Blelloch
![EEP524_W10_scans|700](HW/Picture/EEP524_W10_scans.png)
*Hillis–Steele gives the inclusive scan; Blelloch's down-sweep gives the exclusive scan*

| | Hillis–Steele (Kogge–Stone) | Blelloch (Brent–Kung, exclusive output) |
|---|---|---|
| Step | combine with the element 2ᵏ to the left (skip if i < 2ᵏ) | up-sweep = reduction tree; root ← e; down-sweep: parent → left, parent ⊕ left child → right |
| Work / depth | ≈ n log₂ n / log₂ n | ≈ 2n / 2 log₂ n (work-efficient) |
| Needs | associativity | associativity + identity |
| Best use | **inside a warp**: n = 32, 5 shuffles, extra work is free | across a block or an array, where work dominates |

## 10. Scan on the GPU: Thread → Warp → Block → Grid
```cuda
__device__ float warp_scan_inclusive(float v) {
    int lane = threadIdx.x % 32;
    for (int off = 1; off < 32; off <<= 1) {     // 1, 2, 4, 8, 16
        float left = __shfl_up_sync(0xffffffff, v, off);
        if (lane >= off) v = left + v;           // left operand first
    }
    return v;                                    // every lane: its inclusive prefix
}
```
| Level | Work |
|---|---|
| 1 thread | scan its K consecutive elements sequentially in registers; keep the total |
| 2 warp | shuffle-scan the thread totals; exclusive = previous lane's inclusive (identity on lane 0); add it to every element as a **carry** |
| 3 block | warp 0 scans the ≤ 32 warp totals; one barrier before, one after |

| Across the grid (block j needs blocks 0 … j−1) | How | Used by |
|---|---|---|
| three kernels | reduce each chunk → scan chunk totals → re-scan with carries (input read twice) | teaching code |
| single pass, decoupled look-back | each block publishes its total, then its prefix, with a status flag; later blocks look back | CUB DeviceScan (Merrill & Garland 2016) |
| sequential carry | one block walks the array chunk by chunk carrying the running prefix; parallel only across independent arrays | **Mamba** (B × D independent scans) |
- Every level combines **left to right**, so the whole construction is valid for a **non-commutative** operator: that is why it works for Mamba.

## 11. The Operator as a Template Parameter
```cuda
struct Sum {
    typedef float V;
    __device__ static V op(V a, V b) { return a + b; }
    __device__ static V identity() { return 0.f; }
};
struct ArgMax {                                   // first non-scalar type
    struct V { float v; int i; };
    __device__ static V op(V a, V b) {
        if (a.v != b.v) return a.v > b.v ? a : b;
        return a.i < b.i ? a : b;                 // tie-break → deterministic
    }
    __device__ static V identity() { return {-INFINITY, INT_MAX}; }
};
struct MeanParts {                                // average is not associative, (sum, count) is
    struct V { float sum; int count; };
    __device__ static V op(V a, V b) { return {a.sum + b.sum, a.count + b.count}; }
    __device__ static V identity() { return {0.f, 0}; }
};
// float s = block_reduce<Sum>(x);   ArgMax::V a = block_reduce<ArgMax>({x, i});
```
- `warp_reduce<Op>` / `block_reduce<Op>` are the §8 code with `+` → `Op::op` and `0` → `Op::identity()`; the lecture's generic `warp_reduce` uses **ascending** offsets so it stays order-preserving.
- The compiler inlines `op`: the `Sum` instantiation compiles to the hand-written kernel.
- A struct is shuffled **word by word** (`shfl_down_any` copies it to `unsigned[]`, shuffles each word, copies back).

---

## 12. Attention Recap and Why It Is Memory-Bound
S = QKᵀ / √d, P = softmax(S) row by row, O = PV. Q, K, V are N × d (d = 64 or 128; N up to hundreds of thousands), B × H independent copies per layer; causal masking sets s_ij = −∞ for j > i.

| key | k_j | v_j | s_j = q·k_j | e^(s_j − 4) | p_j |
|---|---|---|---|---|---|
| 1 | (1, 0) | (1, 0) | 2 | 0.1353 | 0.0871 |
| 2 | (0, 1) | (0, 1) | 1 | 0.0498 | 0.0321 |
| 3 | (1, 1) | (1, 1) | 3 | 0.3679 | 0.2369 |
| 4 | (2, 0) | (2, 2) | 4 | 1.0000 | 0.6439 |
*q = (2, 1), d = 2, scale dropped. Each row is independent; subtracting the row max changes nothing (it cancels) and prevents overflow.*

| Pass | FLOPs | HBM traffic (elements) | Bound by |
|---|---|---|---|
| S = QKᵀ | 2N²d | write N² | compute |
| softmax (+ mask, dropout) | ~5N² (≈ 11N² counting exp, div) | read N², write N² per pass | memory |
| O = PV | 2N²d | read N² | compute |
| total | 4N²d + O(N²) | **≥ 4N²** (6N² with a 3-pass softmax) | **memory** |
- A100, N = 4096, d = 64, one head: 4.3 GFLOP at 312 TFLOP/s ≈ **14 µs**; 4N² × 2 B = 134 MB at 1.5 TB/s ≈ **90 µs**. AI ≈ 32 FLOP/B vs a ridge of ~200: the tensor cores wait for S and P ([[Week 3]] roofline).
- The GEMMs are ~97% of the FLOPs, yet softmax takes as much wall time.
- Memory wall: S and P are 4096² × 2 B = 32 MB each per head; 8 sequences × 32 heads × 2 matrices = 16 GB per layer if kept for backward; at N = 32,768 one matrix of one head is 2 GB. **Quadratic memory, not quadratic FLOPs, capped context length.**
- Lever = **bytes**: never write S and P, even at the cost of more arithmetic → one fused, "IO-aware" kernel.

## 13. Tiling and Online Softmax
- One Q tile (B_r rows) sweeps the K/V tiles (B_c rows); S_ij = Q_i K_jᵀ is B_r × B_c and needs only Q_i and K_j; O_i = Σ_j P̃_ij V_j is already a reduction. With d = 64 and tiles of 128: Q_i, K_j, V_j are 16 KB each, S_ij 64 KB → fits one SM.
- **The obstacle**: p_rj needs the row max m_r and row sum ℓ_r over **all** tiles. Tile 1 (scores 2, 1) sees max 2; the true max 4 arrives in tile 2, so tile 1's terms are too large by e^(4−2) = 7.39.
- A 3-pass safe softmax (row max, row sum, weights × V) never writes S either, but reads K three times.
- **Fix**: carry a partial result that can be corrected by a known factor when a larger score arrives:

(m₁, ℓ₁, O₁) ⊕ (m₂, ℓ₂, O₂) = (m, e^(m₁−m)ℓ₁ + e^(m₂−m)ℓ₂, e^(m₁−m)O₁ + e^(m₂−m)O₂), m = max(m₁, m₂)

- Slot by slot, O·e^m = O₁e^(m₁) + O₂e^(m₂): the sum of the true numerators. Associative **and** commutative, identity (−∞, 0, 0). Output row = O / ℓ once at the end.

![EEP524_W10_online_softmax|700](HW/Picture/EEP524_W10_online_softmax.png)
*The worked example two keys at a time: same output, tile 1 never revisited*

- Per row: m, ℓ scalars and O a d-vector; rowmax and rowsum are small reductions across the tile's columns (warp shuffles, §7).
- Associativity makes the fold correct; commutativity lets **split** blocks (split-KV) combine their triples in any order.

## 14. FlashAttention v1 Forward
| Step | |
|---|---|
| 1 Tile sizes | B_c = ⌈M/4d⌉, B_r = min(⌈M/4d⌉, d): one K, V, Q and O tile must fit in M elements of SRAM |
| 2 Init | identity triple in HBM: O = 0 (N × d), ℓ = 0 (N), m = −∞ (N) |
| 3 Outer loop | over K/V tiles j: load K_j, V_j to SRAM once |
| 4 Inner loop | over Q tiles i: load Q_i, O_i, ℓ_i, m_i; S_ij on chip; mask / dropout on the tile; m̃ = rowmax, P̃ = e^(S−m̃), ℓ̃ = rowsum; combine; write O_i, ℓ_i, m_i back |
| 5 Finish | return O; save **L = m + log ℓ** (one number per row) for the backward pass |
- Traffic: K, V read once (2Nd); per outer iteration every Q_i read and every O_i read + written (≈ 3Nd), T_c = N/B_c times → ≈ 2Nd + 3N²d/B_c ≈ **12N²d²/M**, the paper's Θ(N²d²/M), versus Θ(N² + Nd) for standard attention.
- N = 4096, d = 64, M = 100 KB: T_c = 21, ≈ 16.5 M elements vs ≥ 67 M (4N²) → **~4× fewer elements**, before mask and dropout. Extra memory: two N-vectors. The paper proves a matching lower bound for d ≤ M ≤ Nd.

## 15. FlashAttention-2: Same Math, Three Systems Changes
| Change | Why |
|---|---|
| 1 **Cut non-matmul work** | A100: 312 TFLOP/s matmul vs 19.5 TFLOP/s FP32 scalar → one scalar op costs ~16 matmul FLOPs. Keep O unnormalized, divide once at the end; store only L |
| 2 **Swap the loops, parallelize the sequence** | outer loop over Q, inner over K/V; grid = (Q tiles) × heads × batch instead of heads × batch → a long sequence with a small batch fills every SM; (m, ℓ, O) stay in registers; causal masking becomes skipped tiles (half the work) |
| 3 **Split warps by rows, not keys** | v1 split K_j across warps → row max/sum and partial P̃V_j combined through shared memory; v2 gives each warp whole rows → no cross-warp reduction, fewer barriers |
- Result: **~2× over v1**, 225 TFLOP/s on A100; head dimension up to 256; multi-query / grouped-query attention. Backward: K/V tiles outer, blocks over column tiles, dQ by atomics.
- In the production flowchart the QKᵀ and PV products are tensor-core `mma` (m16n8k16) and the rest is row reductions plus plumbing.

## 16. `flash_fwd_teaching` (simplified FA1/FA2 hybrid)
```cuda
template <int D_, int BC_>
__global__ void flash_fwd_teaching(const float* Q, const float* K, const float* V,
                                   float* O, float* L, int N, float scale, int causal) {
    __shared__ float Ks[BC_][D_], Vs[BC_][D_];
    const int row = blockIdx.x * blockDim.x + threadIdx.x;          // one thread = one query row
    float q[D_];
    for (int c = 0; c < D_; ++c) q[c] = (row < N) ? Q[row*D_+c]*scale : 0.f;
    float m = -INFINITY, l = 0.f, o[D_];                            // the identity triple
    for (int c = 0; c < D_; ++c) o[c] = 0.f;
    const int last_row = min(N, (int)((blockIdx.x+1) * blockDim.x)) - 1;
    const int n_keys = causal ? last_row + 1 : N;                    // skip masked tiles
    for (int j0 = 0; j0 < n_keys; j0 += BC_) {                       // fold over key tiles
        for (int idx = threadIdx.x; idx < BC_ * D_; idx += blockDim.x) {   // stage K, V
            const int r = idx / D_, c = idx % D_, key = j0 + r;
            Ks[r][c] = (key < N) ? K[key*D_ + c] : 0.f;
            Vs[r][c] = (key < N) ? V[key*D_ + c] : 0.f;
        }
        __syncthreads();
        float s[BC_], mj = -INFINITY;                                // my row of S_ij
        for (int r = 0; r < BC_; ++r) {
            float acc = 0.f;
            for (int c = 0; c < D_; ++c) acc += q[c] * Ks[r][c];
            const int key = j0 + r;
            const bool masked = key >= N || (causal && key > row);
            s[r] = masked ? -INFINITY : acc;
            mj = fmaxf(mj, s[r]);
        }
        const float m_new = fmaxf(m, mj);                            // ---- the operator
        const float alpha = (m_new == -INFINITY) ? 1.f : __expf(m - m_new);
        l *= alpha;
        for (int c = 0; c < D_; ++c) o[c] *= alpha;                  // rescale old terms
        for (int r = 0; r < BC_; ++r) {
            const float p = __expf(s[r] - m_new);                    // 0 for masked keys
            l += p;
            for (int c = 0; c < D_; ++c) o[c] += p * Vs[r][c];
        }
        m = m_new;
        __syncthreads();                                             // before the next tile overwrites Ks, Vs
    }
    if (row < N) { for (int c = 0; c < D_; ++c) O[row*D_+c] = o[c] / l; L[row] = m + logf(l); }
}
```
- Where things live: q[D], o[D], m, l in **registers** for the whole sweep; Ks, Vs in **shared memory** (8 KB at D = 32, BC = 32); S and P **nowhere**.
- ⚠️ The guard: a row whose keys were all masked so far has m = m_new = −∞; without it α = e^(−∞ − (−∞)) is NaN.
- sm_75, D = 32: **143 registers / thread, 0 spills**; 64 rows per block → occupancy limited by registers. Spreading one row over a warp (demo 04) drops it to 61 registers ([[Week 8]] trade-off).
- `#pragma unroll` on every loop with compile-time bounds, so the compiler can reorder for ILP.

---

## 17. Mamba: Why Look Beyond Attention
| Cost | |
|---|---|
| 4N²d | FLOPs per head per layer: double the context → 4× the attention work |
| tens of GB | KV cache per sequence for a 70B model at 32K context, read in full for every generated token |
| O(1) | per-token cost and memory of a recurrent model: update h_t from h_(t−1) and x_t |
- RNNs lost the first time: h_t = f(h_(t−1), x_t) is sequential (no parallel training), and a fixed-size state forgets.
- Mamba: keep the recurrent shape; make the update **linear** in h so the sequence of states is a **scan** (parallel training); let the coefficients **depend on the input** (selection).

**State space model.** h′(t) = A h(t) + B x(t), y(t) = C h(t). N = 1, A = −1/RC, B = 1/RC, C = 1 is the **RC low-pass filter** (leaky integrator); A needs a negative real part. Discretized with step Δ: Ā = e^(ΔA) (zero-order hold, kept exact), B̄ ≈ ΔB (Euler), h_t = Ā h_(t−1) + B̄ x_t, y_t = C h_t.

| Δ (A = −1) | Ā = e^(−Δ) | B̄ = Δ | Behaviour |
|---|---|---|---|
| 0.1 | 0.905 | 0.1 | keeps 90% of the state, admits little: remember |
| 0.5 | 0.607 | 0.5 | an exponential moving average |
| 1 | 0.368 | 1 | mostly the new input |
| 2 | 0.135 | 2 | state nearly erased: reset to the input |
- **Δ is a gate**: small step freezes the state and ignores the token; large step flushes it and loads the token.
- A = diag(A₁ … A_N), A_n < 0 → a bank of N independent RC filters at N time scales; init A_n = −(n + 1), parameterized A = −e^(A_log).

| Symbol | Meaning | Typical |
|---|---|---|
| B | sequences in the batch | 8–64 |
| L | sequence length | 2,048 – 1,000,000 |
| D | channels = 2 × d_model | 5,120 (Mamba-2.8B) |
| N | state size per channel | 16 |
| Δ | step size per channel (per token in Mamba) | learned, > 0 |
- Per sequence: D × N independent scalar recurrences of length L: lots of parallelism, **none along time**. Storing all states = B × L × D × N; one sequence, L = 2,048, D = 5,120, N = 16 → 168 M floats = **671 MB per layer**, 16× larger than x, Δ or y (42 MB each).

## 18. S4 (Time-Invariant) vs Mamba (Selective)
- If Ā, B̄, C are the same at every t, y is a **causal convolution** with impulse response K̄ = (C B̄, C Ā B̄, C Ā² B̄, …): train in convolution mode (FFT, O(L log L)), infer in recurrence mode (O(N) per token, no cache).
- Worked: A = −1, Δ = 0.5, C = 1 → Ā = 0.6065, B̄ = 0.5, x = (1, 0, 0, 2): K̄ = (0.5, 0.303, 0.184, 0.112, …); recurrence and convolution both give h = (0.500, 0.303, 0.184, 1.112).
- Time invariance treats every token the same: fine for audio and time series, but **selective copying and induction are unsolvable** by an LTI model at any size.

| Quantity | S4 | Mamba | Effect |
|---|---|---|---|
| Δ_t | fixed per channel | per token: large to keep, ≈ 0 to skip | how much of the state is overwritten |
| B_t | one write vector | per token | which coordinates the token is written into |
| C_t | one read vector | per token | which coordinates feed this token's output |
- B_t = W_B x_t, C_t = W_C x_t, Δ_t = softplus(δ + W_Δ x_t) → Ā_t = e^(Δ_t A), B̄_t = Δ_t B_t; softplus keeps Δ > 0, so every Ā_t ∈ (0, 1).
- Buys: language modelling matching Transformers of ~2× the size, **~5× inference throughput** (no KV cache).
- Breaks: the coefficient of x_(t−k) now depends on t, so there is no impulse response and no FFT. What remains is h_t = Ā_t h_(t−1) + B̄_t x_t: the sequential RNN loop, **unless it is a scan**.

## 19. The Selection Recurrence Is a LinRec Scan, Fused
a_t = e^(Δ_t A_n), b_t = Δ_t B_(t,n) x_t, h_t = a_t h_(t−1) + b_t → inclusive scan of the pairs (a_t, b_t) under

**(a₁, b₁) ⊕ (a₂, b₂) = (a₁a₂, a₂b₁ + b₂)**, identity (1, 0); with h₀ = 0, h_t is the second component.

![EEP524_W10_mamba_fused|700](HW/Picture/EEP524_W10_mamba_fused.png)
*Fusing discretize → scan → readout removes both B·L·D·N tensors*

- Tree check: (0.368, 1) ⊕ (0.905, 0) = (0.333, 0.905); (0.905, 0) ⊕ (0.135, 4) = (0.122, 4); (0.333, 0.905) ⊕ (0.122, 4) = (0.041, 4.111) ✓. Reversed: (0.905, 0) ⊕ (0.368, 1) = (0.333, 1) ✗ → **not commutative**.
- With N = 16, each coordinate n has its own a_(t,n), b_(t,n); y_t = Σ_n C_(t,n) h_(t,n). Per batch: **B × D × N independent scans of length L**.
- Fused kernel: the two B·L·D·N tensors are gone → traffic falls by about N (**≈ 20× fewer bytes**); the paper measures the fused scan at **20–40×** the naive one. Recomputing Ā costs one exp per (t, n), work the scan does anyway. Backward reloads the inputs and reruns the forward scan on chip, then the reverse scan.

**Mapping onto the GPU**
| Decision | Detail |
|---|---|
| Grid = (B, D) | one block per (sequence, channel): B = 8, D = 5,120 → 40,960 blocks, each with N = 16 scans; **no cross-block carry ever** |
| Chunks with a carried pair | each thread holds K consecutive steps in registers (K = 16 in production); a block covers THREADS × K steps (≈ 2,048); longer sequences walked chunk by chunk, running (a, b) carried in shared memory |
| Order-preserving scan | thread fold → warp shuffle scan → scan of warp totals, left to right at every level; CUB BlockScan with `SSMScanOp`, **never the butterfly** |
| N loop + readout | coordinates one at a time: discretize (one exp per (t, n)), scan, y_t += C_(t,n) h_(t,n) while h is still in registers; y written once per chunk |
| Layouts | x, Δ, y are (B, D, L), B and C are (B, N, L): time contiguous. A direct blocked load is **uncoalesced** (lanes K·4 bytes apart); production uses BlockLoad `WARP_TRANSPOSE` (striped → blocked through shared memory, [[Week 5]]) |
| Arithmetic | 32-bit scan even with 16-bit inputs; 0 < a_t < 1 by parameterization, so prefix products decay instead of overflowing |
- `selective_scan_teaching<K, NTHREADS, N>` on sm_75: 128 threads × K = 8 → chunks of 1,024; carry[N] = 16 pairs in shared memory (384 B; 12.7 KB with the transpose tiles); **70 registers / thread, 0 spills**. Tail steps beyond L contribute the identity (1, 0). The direct load leaves lanes 32 B apart, which NCU shows.

## 20. FlashAttention and Mamba Side by Side
| | FlashAttention | Mamba selective scan |
|---|---|---|
| Never written | P: N × N per head (32 MB at N = 4,096) | h: B × L × D × N (671 MB per sequence at L = 2,048) |
| Sequential-looking step | softmax needs the whole row | h_t needs h_(t−1) |
| Operator | (m, ℓ, O): LogSumExp with an O slot, **commutative** | (a, b): affine composition, **not commutative** |
| Encodes | a sum of exponentials, stably | the composition of maps h ↦ ah + b |
| Pattern | reduction over key tiles (a fold; a tree for split-KV) | scan over time (tree in a chunk, carry across chunks) |
| Parallel axis | (Q tile, head, sequence) | (sequence, channel) |
| In registers | one (m, ℓ, O) per query row | K steps' (a, b) and y per thread; carry per coordinate |
| Order matters? | no | yes, time order at every level |
| Tensor cores | the two tile multiplies | none in Mamba-1; intra-chunk product in Mamba-2 |
| Backward recomputes from | Q, K and the row statistic L | x, Δ, A, B, C (forward scan rerun on chip) |
| Stability | subtract the running max | 0 < a_t < 1; 32-bit scan |
| Gain | 2–4× end to end, 7.6× kernel (v1); 2× more (v2) | 20–40× over the naive scan; 5× inference throughput vs Transformer |

**Further reading:** PMPP 4th ed. ch. 10–11; Harris, *Optimizing Parallel Reduction in CUDA* (2007); Blelloch, *Prefix Sums and Their Applications* (1990); Merrill & Garland, single-pass scan with decoupled look-back (2016); Milakov & Gimelshein, online softmax (2018); Dao et al. FlashAttention 1/2/3; Gu et al. S4; Gu & Dao, Mamba; Dao & Gu, Mamba-2. Code: `Dao-AILab/flash-attention` (`csrc/flash_attn/src/`), `state-spaces/mamba` (`csrc/selective_scan/`).

---

## 21. Takeaways
- A monoid operator is a struct with `op()` and `identity()`; one warp_reduce, one block_reduce and one block_scan serve every monoid.
- Ascending-offset shuffles keep order (associativity only); descending offsets and the butterfly need commutativity. The butterfly gives every lane the result.
- GPU reductions and scans are always **two-level**: sequential fold in registers, then shuffles, one shared-memory hop, and a carry or second pass across blocks.
- **Softmax hides a commutative reduction**: (m, ℓ, O) encodes a sum of exponentials stably, so FlashAttention is a tiled GEMM feeding a fold over key tiles and the N × N matrix is never written. v2 changed only where data lives and which unit does the work.
- **A linear recurrence hides a non-commutative scan**: (a, b) composes affine maps; Mamba runs it per (sequence, channel) with a carried pair, so the B × L × D × N state is never written.
- **Recompute in the backward**: store L per row, or nothing of size L·D·N; spend FLOPs to save bytes, because both kernels are bandwidth-bound.

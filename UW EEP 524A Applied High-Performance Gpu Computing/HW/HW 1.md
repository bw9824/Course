> **Context.** HW1 (due Tue Oct 20, 2026, 5:59 PM) practices the Week 1–2 material: thread → data index mapping, explicit host/device memory management, 1-D/2-D/3-D execution configurations, bounds checking, the `checkCuda` error macro, and CPU-vs-GPU result verification with a tolerance.

---

## Problem 1
**Q:** If we need to use each thread to calculate one output element of a vector addition, what would be the expression for mapping the thread/block indices to the data index?
A. `i=blockIdx.x*blockDim.x + threadIdx.x;` B. `i=threadIdx.x + threadIdx.y;` C. `i=blockIdx.x * threadIdx.x;` D. `i=blockIdx.x + threadIdx.x;`

**Ans: A** `i = blockIdx.x * blockDim.x + threadIdx.x`
- Block b starts at b·blockDim.x; add threadIdx.x for the offset inside the block → every thread gets a unique, consecutive index.
- B uses threadIdx.y (meaningless for a 1-D launch); C gives 0 for every thread of block 0; D gives duplicate indices across blocks.

Example with `blockDim.x = 2`:

|         | Thread 0       | Thread 1       |
| ------- | -------------- | -------------- |
| block 0 | 0×2+0 = **0**  | 0×2+1 = **1**  |
| block 1 | 1×2+0 = **2**  | 1×2+1 = **3**  |
| block 2 | 2×2+0 = **4**  | 2×2+1 = **5**  |
| block 3 | 3×2+0 = **6**  | 3×2+1 = **7**  |

## Problem 2
**Q:** We want to use each thread to calculate two **adjacent** output elements of a vector addition. Variable i is the index of the first element processed by a thread. What is the mapping?
A. `i=blockIdx.x*threadIdx.x*2` B. `i=blockIdx.x*blockDim.x + threadIdx.x +2;` C. `i=blockIdx.x*blockDim.x*2 + threadIdx.x` D. `i=(blockIdx.x*blockDim.x + threadIdx.x)*2`

**Ans: D** `i = (blockIdx.x * blockDim.x + threadIdx.x) * 2`
- Let g = global thread ID. Each thread owns 2 elements, so thread g handles **2g** and **2g + 1**.

|         | Thread 0          | Thread 1            |
| ------- | ----------------- | ------------------- |
| block 0 | (0×2+0)×2 = **[0, 1]**   | (0×2+1)×2 = **[2, 3]**     |
| block 1 | (1×2+0)×2 = **[4, 5]**   | (1×2+1)×2 = **[6, 7]**     |
| block 2 | (2×2+0)×2 = **[8, 9]**   | (2×2+1)×2 = **[10, 11]**   |
| block 3 | (3×2+0)×2 = **[12, 13]** | (3×2+1)×2 = **[14, 15]**   |

## Problem 3
**Q:** Each thread calculates two output elements. Each block processes 2·blockDim.x consecutive elements that form **two sections**: all threads first process one element of section 1, then all move to section 2. What is the index i of a thread's first element?
A. `i=blockIdx.x*blockDim.x*2 + threadIdx.x` B. `i=blockIdx.x*threadIdx.x*2` C. `i=(blockIdx.x*blockDim.x + threadIdx.x)*2` D. `i=blockIdx.x*blockDim.x + threadIdx.x +2;`

**Ans: A** `i = blockIdx.x * blockDim.x * 2 + threadIdx.x`
- Block b starts at b·2·blockDim.x; the thread handles **i** (section 1) and **i + blockDim.x** (section 2).
```
block 0: [0 1 | 2 3]      block 1: [4 5 | 6 7]  ...
pass 1 (first element of each thread):  0 1 | 4 5 | 8 9  | 12 13
pass 2 (second element):                2 3 | 6 7 | 10 11 | 14 15
```
> 💡 This is the layout that stays **coalesced**: in each pass consecutive threads touch consecutive elements (Week 5). Problem 2's layout makes each warp access a stride-2 pattern.

![EEP524_HW1_index_maps|700](Picture/EEP524_HW1_index_maps.png)
*Which elements each thread owns in P1–P3*

## Problem 4
**Q:** Vector length 8000, one output per thread, block size 1024, minimal number of blocks. How many threads are in the grid? A. 8192 B. 8200 C. 8000 D. 8196

**Ans: A. 8192**
```
blocks  = ceil(8000 / 1024) = ceil(7.8125) = 8
threads = 8 × 1024 = 8192   → 192 extra threads → the kernel needs if (i < N)
```

## Programming: Error Checking
- `checkCuda()` macro from Lecture 1 in its own header (`check_Cuda_Status.h`), `#include`d in `kernel.cu`, wrapped around every call that returns `cudaError_t`; `cudaGetLastError()` after each launch, `cudaDeviceSynchronize()` to catch execution errors.
- Every host `malloc()` is paired with a `free()`, every `cudaMalloc()` with a `cudaFree()`.

## Programming: printf Kernel
```cuda
__global__ void printfKernel() {
    int tid = threadIdx.x, bid = blockIdx.x;
    int gtid = bid * blockDim.x + tid;            // globally unique thread ID
    printf("tid=%d bid=%d gtid=%d\n", tid, bid, gtid);
}
// tested with <<<1,32>>>, <<<4,8>>>, <<<32,1>>>, 10 runs each
```
**Q (a):** Is the result consistent / predictable?
**Ans:** The values are always correct (every (tid, bid, gtid) appears exactly once), but the **print order changes between runs**. Inside one block tid appears in order; the block order jumps around.

**Q (b):** Do block and thread indices behave differently?
**Ans:** Yes. Threads of one block run together in warps, so their output looks ordered. **Blocks are scheduled independently** onto the SMs, so their order is arbitrary; most visible with `<<<32,1>>>`.

**Q (c):** What does this imply for kernel computations?
**Ans:** No execution order between threads or blocks can be assumed. Each thread must do independent work selected by its GTID and must not depend on another thread's or block's result.

## Programming: SAXPY, 2-D and 3-D Addition Kernels
```cuda
__global__ void saxpyKernel(int n, float a, const float* x, float* y) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i < n) y[i] = a * x[i] + y[i];                        // bounds check
}
__global__ void matAdd2D(const float* A, const float* B, float* C, int M, int N) {
    int col = blockIdx.x * blockDim.x + threadIdx.x;
    int row = blockIdx.y * blockDim.y + threadIdx.y;
    if (row < M && col < N) {
        size_t idx = (size_t)row * N + col;                   // row-major
        C[idx] = A[idx] + B[idx];
    }
}
__global__ void gridAdd3D(const float* A, const float* B, float* C, int M, int N, int P) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    int z = blockIdx.z * blockDim.z + threadIdx.z;
    if (x < N && y < M && z < P) {
        size_t idx = ((size_t)z * M + y) * N + x;
        C[idx] = A[idx] + B[idx];
    }
}
```
| Kernel | Launch | Test cases |
|---|---|---|
| SAXPY | 1-D, ceil(N / block) blocks | N = 10, 1e3, 1e7 |
| 2-D add | `dim3 block(16, 16)`, `grid(ceil(N/16), ceil(M/16))` | 4×4, 500×500, 3024×4032 |
| 3-D add | `dim3 block(8, 8, 8)` (512 threads), grid = ceil per dimension | 3³, 100³, 1000³ (Release build) |
- `size_t` for the linear index: 1000³ = 10⁹ elements is close to the 32-bit limit once multiplied out.

## Programming: Host-Side Result Verification
**Q:** At what tolerance value do verifications start to fail?
**Ans:** Only SAXPY fails. It passes at tol = 1e-4 and starts to fail at **tol = 1e-5** (641,654 mismatches at N = 1e7); at tol = 0 there are 2,552,973 mismatches. Max difference = **1.526e-5 = 1 ULP** for floats between 128 and 256. The 2-D and 3-D kernels pass at every tolerance (maxAbsDiff = 0).

**Q:** Which kernel shows the most severe disagreement, and why?
**Ans:** **SAXPY.** The 2-D/3-D kernels do one correctly rounded add per element → CPU and GPU are bit-identical. SAXPY's `a*x + y` is fused by nvcc into one **FMA** (one rounding), while the CPU rounds after the multiply and again after the add → 1 ULP difference. Compiling with `--fmad=false` dropped the SAXPY mismatches to **0**.

> 💡 This is why verification uses a tolerance instead of `==`: floating-point results depend on instruction choice and order, not only on the math.

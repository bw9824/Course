# Week 2 – Multidimensional Grids, CUDA Device Code, GPU Hardware 101

> **Lecture 2 (Tue Oct 13, 2026).** Second pass over CUDA: multidimensional grids and the index math that maps threads to 2-D/3-D data, explicit device memory management, kernel language rules, result verification, and a first look at the T4 hardware (SMs, warps, occupancy). This is the material HW1 is built on.

---

## 1. CUDA Platform and Compilation (continued)
- Two host APIs: **Runtime API** (`cuda_runtime.h`, `cudart.lib`/`.dll`) sits on top of the **Driver API** (`cuda.h`, `cuda.lib`). Start with Runtime.
- Toolkit location (Windows): `Program Files\NVIDIA GPU Computing Toolkit\CUDA\v13.x\` → `include`, `lib`, `bin` (nvcc and tools).
- nvcc splits a `.cu` file: device code → PTX → cubin (SASS); host code → host compiler → PE-COFF (Windows) / ELF (Linux). All device variants go into the **fatbin** section.
- **Compute capability (CC)**: major.minor. `x.0` = base of a new generation (8.0), `x.y` = variant (8.6). T4 = **7.5** → `compute_75` / `sm_75`.

**What runs at load time**
1. Driver looks for a **cubin for the exact real arch** → use it.
2. Otherwise **JIT-compiles PTX** for the device (a few seconds; cached by the driver afterwards).
3. PTX is **forward compatible only**: old PTX runs on new GPUs (without new features, e.g. newer tensor cores); new PTX/cubin can't run on old GPUs.
- Demo: build for `sm_80` only, run on the T4 → **"no kernel image is available for execution on the device"**.
- Trade-off: more variants = bigger binary (cuBLAS ships dozens), fewer = JIT cost and less tuned code. Include **at least one PTX** for portability.

## 2. Visual Studio Setup
- One **solution** (e.g. `GPUCompute`) with one **project** per homework → easy to zip and back up.
- New project → **CUDA 13.x Runtime** template (creates `kernel.cu` with a sample vector add).
- **Project → Properties → CUDA C/C++ → Device → Code Generation**: e.g. `compute_75,sm_75;compute_80,sm_80` (comma inside a pair, semicolon between pairs). The **Command Line** page shows the actual nvcc flags (`-gencode=arch=...,code=...`).
- Build **x64**; **Debug** config for debugging, **Release** for timing.

## 3. Data Dimensionality: Application View vs Computer View
- Domain experts think in natural dimensions: image `h(x,y)`, volume `f(x,y,z)`.
- Memory is a flat address space: **base + offset**, contiguous.
- C multi-dim arrays: `y[i][j][k]` → **leftmost index slowest, rightmost fastest**.
- In kernels, `a[i][j]` syntax only works for sizes known at compile time → buffers from the host are **1D pointers** and you compute offsets yourself.

## 4. Little-Endian
- x86/x64 (and ARM, RISC-V in practice) store multi-byte values **least significant byte first**.
- `0x12345678` in memory: `78 56 34 12` (addresses 0x00 → 0x03).
- Matters when viewing raw memory in the debugger.

## 5. Row-Major vs Column-Major
For an R×C matrix (R rows, C columns):
| Layout | Offset of `M(row, col)` | Used by |
|---|---|---|
| **Row-major** | `row * C + col` | **C, C++, CUDA, OpenCL** |
| Column-major | `col * R + row` | Fortran, MATLAB, cuBLAS |

- Careful: `M(row, col) = M(y, x)` → **y = row, x = column** (y points down).
- 4×4 example: `M(2,1)` → `2*4 + 1 = 9`.
- 3D `M(z, y, x)` = (slice, row, col): offset = `z*W*H + y*W + x`.
- Same math as the 1D thread index `blockDim.x * blockIdx.x + threadIdx.x` (block = "row", thread = "column").

> 💡 cuBLAS (Fortran heritage) is column-major — a common bug source later when calling it from row-major C code.

![EEP524_W2_row_major|700](HW/Picture/EEP524_W2_row_major.png)
*How a 2-D index flattens into a 1-D address*

## 6. Device Memory: cudaMalloc / cudaMemcpy
```c
float *h_p = (float*)malloc(N * sizeof(float));                    // host
float *d_p;
cudaMalloc(&d_p, N * sizeof(float));                                // device global memory (GMEM)
cudaMemcpy(d_p, h_p, N * sizeof(float), cudaMemcpyHostToDevice);    // dst, src, bytes, direction
```
- `cudaMalloc` takes a **pointer to the pointer** (`void**`) and returns `cudaError_t`.
- Directions: `HostToDevice`, `DeviceToHost`, `DeviceToDevice` (`cudaMemcpyDefault` infers it — prefer explicit).
- Naming `h_`/`d_` (or `_h`/`_d`) matters: dereferencing a device pointer on the host (or vice versa) crashes.
- Specialized alternative: **CUDA arrays** (opaque, for textures/images) — later.

## 7. Index Space Dimensionality
```cuda
dim3 numBlocks(Nx, Ny, 1);        // gridDim  = blocks in the grid
dim3 threadsPerBlock(Tx, Ty, Tz); // blockDim = threads in a block
// unspecified dim3 components default to 1
```
Device built-ins: `threadIdx`, `blockIdx`, `blockDim`, `gridDim` (each `.x .y .z`), `warpSize`.
- Grid size in a dimension = `gridDim.i * blockDim.i`.
- Grid and block may have **different dimensionality** (e.g. 2D grid of 3D blocks).
- Each "clone" kernel instance wakes up and asks *who am I?* from these registers.

## 8. Global Index Formulas (most important this week)
Let `Dx = blockIdx.x * blockDim.x`, `Dy = blockIdx.y * blockDim.y`, `Dz = …`; `Wx = gridDim.x * blockDim.x` (total threads across), `Wy = gridDim.y * blockDim.y`.
```
1D:  gid = Dx + threadIdx.x
2D:  gid = Wx * (Dy + threadIdx.y) + (Dx + threadIdx.x)
3D:  gid = Wx*Wy * (Dz + threadIdx.z) + Wx * (Dy + threadIdx.y) + (Dx + threadIdx.x)
```
- Same pattern as array offsets: 2D = `WIDTH*y + x`, 3D = `WIDTH*HEIGHT*z + WIDTH*y + x`.
- Usually written as:
```cuda
int col = blockIdx.x * blockDim.x + threadIdx.x;   // x
int row = blockIdx.y * blockDim.y + threadIdx.y;   // y
int gid = row * width + col;
```
- **Worked example** (gridDim = blockDim = 2×2): block (row 1, col 0), thread (row 1, col 1) → row = 2·1+1 = 3, col = 2·0+1 = 1 → gid = 4·3 + 1 = **13** (of 0–15).
- ⚠️ Using the 1D formula on a 2D grid gives the **wrong** (non-unique) index — the lecturer made exactly this mistake on the whiteboard.
- Assumes **uniform** grids (constant width/height/depth).
- OpenCL naming: work-group = block, work-item = thread, NDRange = grid.

## 9. Three Related Spaces
1. **Application space** — the problem's natural size/dimensions
2. **Computational index space** — how you decompose it (grid/blocks/threads)
3. **Hardware resources** — SMs, cores, memory, limits

Choosing (2) is guided by both (1) and (3).

## 10. Boundary Handling: 62×76 Image
- Image 62 rows × 76 cols, blocks 16×16:
```cuda
dim3 dimGrid(ceil(76/16.0), ceil(62/16.0), 1);   // (5, 4) blocks
dim3 dimBlock(16, 16, 1);                         // 80 × 64 threads total
```
- Extra threads land **outside the image** → every kernel needs `if (col < width && row < height)`.
- Four regions: (1) fully inside; (2) right-edge blocks with empty columns; (3) bottom-edge blocks with empty rows; (4) corner with both.
- These edges cause **warp control-flow divergence** (threads in one warp take different paths) → slower. Region 3 has whole warps idle; region 2 has partially active warps.
- Larger images → edge cost becomes negligible.

![EEP524_W2_boundary|700](HW/Picture/EEP524_W2_boundary.png)
*The grid is rounded up, so the extra threads must be masked by an if*

## 11. Example Kernels
**Color → grayscale** (one input pixel → one output pixel, fully independent)
```cuda
__global__ void colorToGray(unsigned char *gray, unsigned char *rgb, int width, int height) {
    int col = blockIdx.x * blockDim.x + threadIdx.x;
    int row = blockIdx.y * blockDim.y + threadIdx.y;
    if (col < width && row < height) {
        int grayOffset = row * width + col;
        int rgbOffset  = grayOffset * 3;            // R,G,B interleaved per pixel
        unsigned char r = rgb[rgbOffset], g = rgb[rgbOffset + 1], b = rgb[rgbOffset + 2];
        gray[grayOffset] = (unsigned char)(0.21f*r + 0.71f*g + 0.08f*b);
    }
}
```
- Cast back to `unsigned char` (8-bit pixels); the math is done in wider types.

**Box blur** (many input pixels → one output pixel)
```cuda
__global__ void blurKernel(unsigned char *in, unsigned char *out, int w, int h, int BLUR_SIZE) {
    int col = blockIdx.x * blockDim.x + threadIdx.x;
    int row = blockIdx.y * blockDim.y + threadIdx.y;
    if (col < w && row < h) {                                   // check 1: valid OUTPUT pixel
        int pixVal = 0, pixels = 0;
        for (int dr = -BLUR_SIZE; dr <= BLUR_SIZE; ++dr)
            for (int dc = -BLUR_SIZE; dc <= BLUR_SIZE; ++dc) {
                int r = row + dr, c = col + dc;
                if (r >= 0 && r < h && c >= 0 && c < w) {      // check 2: valid INPUT pixel
                    pixVal += in[r * w + c];
                    pixels++;
                }
            }
        out[row * w + col] = (unsigned char)(pixVal / pixels);
    }
}
```
- Blur = 2D **convolution** with a low-pass filter; window = (2·BLUR_SIZE+1)².
- Neighboring threads **read overlapping inputs** (fine — read-only), but each **writes one unique output**.
- Edges average fewer pixels → slight edge artifacts.
- Work per thread grows with BLUR_SIZE — the start of "compute per data loaded" analysis (later: arithmetic intensity, roofline).
- HW1 replaces the equal weights with a **Gaussian** kernel.

## 12. Host Side: Explicit Memory Management
```c
cudaMallocHost(&A, bytes);            // pinned host memory (preferred over malloc)
cudaMalloc(&devA, bytes);
cudaMemcpy(devA, A, bytes, cudaMemcpyHostToDevice);
cudaMemset(devC, 0, bytes);           // zero the output on the device
kernel<<<grid, block>>>(devA, devB, devC, n);
cudaDeviceSynchronize();              // wait for the GPU
cudaMemcpy(C, devC, bytes, cudaMemcpyDeviceToHost);
cudaFree(devA);  cudaFreeHost(A);
```
- **Pinned (page-locked)** host memory can't be swapped out → faster transfers, enables async copies later.
- `cudaDeviceSynchronize()` blocks until **all** previous GPU work finishes. Without it, you might copy back a half-finished result.

**Launch configurations**
```cuda
// 1D
int threads = 256;
int blocks  = cuda::ceil_div(n, threads);   // or (n + threads - 1) / threads, or ceil(n/256.0)
vecAdd<<<blocks, threads>>>(dA, dB, dC, n);

// 2D image, m rows × n cols
dim3 DimGrid((n - 1)/16 + 1, (m - 1)/16 + 1, 1);
dim3 DimBlock(16, 16, 1);
blurKernel<<<DimGrid, DimBlock>>>(d_in, d_out, n, m, BLUR_SIZE);
```
- Scalar `<<<a, b>>>` only for 1D; use `dim3` for 2D/3D.
- Usual approach: fix the block size, scale the grid to cover the data.

## 13. 3D Example: MRI Volume
- Data 1001×1001×511 → round up to powers of two: **1024×1024×512**.
- Blocks 8×8×8 = **512 threads**; grid 128×128×64 = **1,048,576 blocks**.
```cuda
dim3 numBlocks{128, 128, 64};
dim3 threadsPerBlock{8, 8, 8};
myKnl<<<numBlocks, threadsPerBlock>>>(a, b, c);
```
- Hypothetical GPU: 64 SMs × 32 cores. The scheduler deals **blocks** to SMs (each SM has a queue). A 512-thread block on a 32-core SM runs as **16 strips of 32** — each strip is a **warp**.
- **Wave** = the set of blocks running at the same time across the whole device.

## 14. Grid-Stride Loop
When data N > total threads, each thread loops, jumping by the grid size:
```cuda
__global__ void vecAdd_gridstride(float *result, float *a, float *b, int N) {
    int index  = threadIdx.x + blockIdx.x * blockDim.x;
    int stride = blockDim.x * gridDim.x;           // total threads in the grid
    for (int i = index; i < N; i += stride)        // loop condition = bounds check
        result[i] = a[i] + b[i];
}
```
- N = 10, 4 threads: t0 → 0, 4, 8; t1 → 1, 5, 9; t2 → 2, 6; t3 → 3, 7.
- Fewer threads than elements; works for any N; each loop step stays **coalesced** (adjacent threads → adjacent elements).

**Grid sizing rules of thumb (sometimes broken)**
- Threads per block: **multiple of 32**; **128–256** is a good start.
- Aim for **512+ threads per SM** / maximum occupancy.
- Grid must cover the whole domain and respect device limits (query them at runtime).

## 15. CUDA Kernel Language
**Vector types**: `char/uchar/short/int/uint/long/float/double` + `1–4` (e.g. `float4`), fields `.x .y .z .w` (`w` from graphics); constructors `make_float4(1,2,3,4)`. Sizes: `float2` 8 B, `float3` 12 B, `float4` 16 B (alignment rules apply). `dim3` = integer vector, unset fields = 1.

**Function execution space specifiers**
| Specifier | Runs on | Callable from |
|---|---|---|
| `__global__` | device | host (a **kernel**, must return `void`) |
| `__device__` | device | device |
| `__host__` | host | host (default) |
- `__host__ __device__` together → compiled for both.

**Variable memory space qualifiers**: `__device__` (global), `__shared__` (per-block on-chip), `__constant__` (read-only cached) — details with the memory hierarchy.

**Built-ins**: `threadIdx`, `blockIdx`, `blockDim`, `gridDim`, `warpSize`; functions: math, memory fences, atomics, synchronization, async barriers/copies.

## 16. Result Verification
Same math on CPU and GPU may differ because:
- **Floating point is not associative**: `(A+B)+C ≠ A+(B+C)` — parallel code sums in a different order
- Different hardware precision, rounding modes, FMA, IEEE 754 options

```c
if (fabs(cpu - gpu) <= fmax(aTol, rTol * fmax(fabs(cpu), fabs(gpu))))  correct = true;
```
| Type | rTol | aTol |
|---|---|---|
| FP32 | 1e-5 | 1e-6 |
| FP64 | 1e-12 | 1e-15 |
- CPU version doubles as **timing baseline** and **reference answer** (make sure it's correct!).

> 💡 **FMA** (fused multiply-add, `a*b+c` with one rounding) is a classic source of tiny CPU/GPU differences; nvcc uses it by default (`--fmad=false` turns it off).

## 17. NVIDIA Product Families
- **Professional / data center** (Tesla T4, A100, H100): ECC memory.
- **Consumer / gaming** (GeForce): no ECC, display outputs.

## 18. Turing Tesla T4 (CC 7.5)
- **40 SMs**; each SM: **64 FP32 + 64 INT32** cores (concurrent pipes), **4 processing blocks** each with 16 FP32 + 16 INT32 cores, 2 tensor cores, 1 warp scheduler, 1 dispatch unit, L0 I-cache, 64 KB register file.
- ⚠️ Only 16 FP32 lanes per partition → a 32-thread warp instruction takes **2 cycles**.
- **96 KB** unified L1/shared memory per SM (64/32 or 32/64 split); L2 4 MB (device query).
- 1st-gen RT cores, 2nd-gen tensor cores.
- **Global memory: large & slow; shared memory: small & fast** → use shared memory when data is **reused** within a block enough to pay for loading it.

**Device limits (from device query)**
| Limit | T4 |
|---|---|
| Max threads per block | 1024 |
| Max block dim (x/y/z) | 1024 / 1024 / 64 |
| Max grid dim (x/y/z) | 2³¹−1 / 65535 / 65535 |
| Max threads per SM | **1024** |
| Max blocks per SM | **16** |
| Registers per block / per SM | 65536 / 65536 |
| Shared memory per block (default) / per SM | 48 KB / 64 KB |
| Constant memory | 64 KB |
| Warp size | 32 |
| FP32 : FP64 performance | 32 : 1 |
| Clock / memory clock / bus | 1.59 GHz / 5.0 GHz / 256-bit |
| ECC | on |

> 💡 Back-of-envelope peaks: FP32 = 2560 cores × 2 FLOP (FMA) × 1.59 GHz ≈ **8.1 TFLOPS**; bandwidth = 5.0 GHz × 2 (DDR) × 256 bit / 8 ≈ **320 GB/s** → ~25 FLOP per byte needed to be compute-bound. (Roofline model next week.)

## 19. Transparent Scalability and Block Assignment
- **Blocks must be able to run in any order** → hardware can place any block on any SM at any time.
- Same kernel runs on a small GPU (2 blocks at a time) or a big one (8 at a time) — faster on bigger devices automatically. Peak performance still needs device-specific tuning.
- Threads are assigned to SMs **per block**: all warps of a block go to the **same SM**.
- Turing SM: up to **16 blocks and 1024 threads** (e.g. 4 × 256 or 2 × 512).
- SM keeps the thread/block indices and schedules the warps.

## 20. Von Neumann, Flynn, SIMD vs SIMT
- **Von Neumann**: processing unit (ALU + registers), control unit (PC + IR), memory holding both data and instructions, storage, I/O.
- **Flynn's taxonomy (1966)**: SISD, **SIMD**, MISD, MIMD.
- GPU processing block = Von Neumann with **one control unit driving many ALUs** (SIMD) + shared memory (SRAM) + global memory (DRAM).

| | CPU SIMD | NVIDIA SIMT |
|---|---|---|
| Unit of programming | The **vector** (wide registers, one thread) | The **scalar thread** |
| Who handles width, masking, layout | Programmer / compiler, explicitly | **Hardware**, at runtime |
| Divergence, per-lane addressing, latency hiding | Manual | Automatic |

## 21. Warps
- Once on an SM, a block is split into **32-thread warps** — an implementation choice, not part of the CUDA programming model (could change).
- Warps are formed from **consecutive thread indices**: warp 0 = threads 0–31, warp 1 = 32–63; 2D/3D blocks are flattened **row-major** first (x fastest).
- Partial warps are padded with **inactive** threads.
- Examples:
  - 3 blocks × 256 threads on one SM → 8 warps each → **24 warps**.
  - Block z×y×x = 2×8×4: warp 0 = T(0,0,0)…T(0,7,3), warp 1 = T(1,0,0)…T(1,7,3).
- **Zero-overhead warp scheduling**: warps whose operands are ready are *eligible*; the scheduler picks one by priority; all threads in the warp run the **same instruction**. Switching warps hides memory latency.
- **Warp-level primitives** (vote, match, reduce, shuffle, `__sync` variants): fast data exchange inside a warp — warps as an extra level between blocks and threads.

## 22. Block Size and Occupancy
Lecture example (Volta: 2048 threads, 32 blocks per SM):
| Block | Threads/block | Blocks per SM | Threads per SM | Utilization |
|---|---|---|---|---|
| 4×4 | 16 | 32 (block limit) | 512 | 25% |
| **8×8** | 64 | 32 | 2048 | **100%** |
| 30×30 | 900 | 2 | 1800 | 88% |

> 💡 Same analysis on the **T4** (1024 threads, 16 blocks per SM): 4×4 → 16 × 16 = 256 threads (**25%**); 8×8 → 16 × 64 = 1024 (**100%**); 16×16 → 4 × 256 = 1024 (**100%**); 30×30 → 1 × 900 (**88%**). Registers and shared memory per thread can lower this further.

- Prefer shapes with **contiguous rows of 32** threads (e.g. 32×2, 32×8) to match warps.
- **Thread block clusters** (H100+): groups of blocks guaranteed to run together on SMs of one GPC, with hardware barriers and shared memory access across SMs.

## 23. Debugging: Nsight VSE and printf
- Debug build → set breakpoints (host and kernel) → **Extensions → Nsight → Start CUDA Debugging** (the normal debugger can't stop in kernels).
- At a kernel breakpoint: **Nsight → Windows → Warp Info / Lanes / Registers**. Grey lanes = **inactive** (masked off by the predicate mask). Click a lane to switch thread; `threadIdx` updates.
- `printf` in kernels prints to the host console.
  - Good for checking values; **not** for race/deadlock debugging or profiling (it serializes execution). Remove in Release.
  - Output order is **not guaranteed** (in practice monotonic within a warp only).
- `--resource-usage` nvcc flag: registers and shared memory per kernel (VS: CUDA C/C++ → Command Line → Additional Options).

---

## 24. Takeaways
- Memory is **flat (1D)**. 2D images and 3D volumes are **linearized** (row-major in C/CUDA). A thread's **global index** is computed with exactly the same math as an offset into a flattened array.
- Grids and blocks can be **1D/2D/3D** (`dim3`). Data size is rarely a multiple of the block size → extra threads → **bounds checks** in every kernel.
- **Reads may overlap, writes must be unique** — the rule that keeps simple kernels (grayscale, blur) race-free.
- Hardware view: **blocks** are assigned to **SMs**; inside an SM, **warps of 32 threads** are the scheduling unit. Block size choice decides how full each SM gets (**occupancy**).
- Always **verify** GPU results against a CPU baseline using **tolerances** — floating point isn't associative.

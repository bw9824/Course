# Week 1 – Intro to GPU Computing and CUDA

> **Lecture 1 (Tue Oct 6, 2026).** Course overview and the first pass over the whole stack: why GPUs became general-purpose processors, why single-core speedups stopped (the three walls), the GPU hardware hierarchy, and the CUDA basics needed for HW0/HW1 (grid → block → thread indexing, the host program recipe, error checking, nvcc compilation).

---

## 1. Where This Course Sits
```
  UI / Python / frameworks / middle tiers      ← host application (CPU)
  ─────────────────────────────────────────
  CUDA layer (thin, specialized)               ← THIS course
  ─────────────────────────────────────────
  GPU(s)                                       ← heavy number crunching
```
- The CUDA layer is small but often decides **end-to-end performance** of the whole stack.
- Track: Autumn = single-GPU CUDA foundations → Winter = multi-GPU / multi-node (NCCL, NVLink, InfiniBand, data/tensor/pipeline parallelism) → Spring = Triton, CuTe DSL, PyTorch custom ops, FlashAttention, Gaussian splatting, quantization.
- Teaching style: several **"passes"** over the same topics, each with more detail (hardware, software/API, runtime analysis/profiling).

## 2. Dev Environment
- **AWS WorkSpaces VDE** (virtual desktop): Windows + Visual Studio 2026 + CUDA Toolkit 13.4, one **dedicated Tesla T4** per session.
- **Stateless**: everything is wiped when the session ends (4-hour sessions) → back up work to cloud storage every time.
- Own machine is fine if: NVIDIA GPU with **CC ≥ 7.5**, Windows, VS 2022/2026, CUDA Toolkit.
- `nvidia-smi` (in the x64 Native Tools Command Prompt): shows driver, CUDA version, GPU model, memory (T4: 16 GB).

> 💡 **T4 at a glance**: 40 SMs × 64 FP32 cores = 2560 CUDA cores, 2nd-gen **tensor cores**, 16 GB GDDR6 (~320 GB/s), ~8 TFLOPS FP32, 70 W. "CC 7.5" = **compute capability** major.minor — decides which hardware features you can use.

## 3. GPU History: From Graphics to General Compute
1. **Fixed-function** 3D cards (1990s): hard-wired vertex and pixel (fragment) units. Graphics pipeline = streams of vertices → triangles → raster → pixels; each element processed the same way, independently.
2. **Programmable shaders**: small user programs for the vertex and fragment stages (so new effects didn't need new chips). Eventually every stage became programmable (OpenGL, DirectX, Vulkan, Metal).
3. **GPGPU hacks** (early 2000s): draw a fake grid of 2 triangles, feed numbers in as "vertices", write a shader that solves e.g. fluid equations instead of shading. Motivation: games needed physics but **round trips to the CPU broke the frame budget**.
4. **CUDA + Tesla architecture (2006–07)**: GeForce 8800 with 128 cores. Shaders generalized into **kernels** — any function running on the GPU, decoupled from the graphics pipeline.
5. **OpenCL** (open standard, ~1 year later), DirectCompute, OpenGL/Vulkan compute shaders. CUDA dominates today; concepts transfer almost 1:1 to OpenCL / AMD HIP.
- Architectures since: Tesla → Fermi → Kepler → Maxwell → Pascal → **Turing (2018, our T4)** → Ampere → Hopper → Blackwell → Rubin (2026). The basic layout has mostly **scaled up**, not changed (the whole 8800 ≈ one GPC of a modern GPU).

## 4. Why Now: The Three Walls
| Wall | Meaning |
|---|---|
| **Power wall** | Clock rate and density can't go up without exceeding cooling limits → clocks flat for years |
| **Memory wall** | Data access is much slower than compute and the gap keeps growing |
| **ILP wall** | Automatic instruction-level parallelism (out-of-order, reordering) is already used up |

- Transistor counts still grow only because of **more cores** (multi-core, many-core) and packaging (chiplets, 2.5D/3D).
- **Memory gap**: on-chip SRAM is >10× faster than DRAM; a core's cycle is ~100× faster than DRAM. With thousands of cores (RTX 5090: 21,760), the *effective* compute time per operation is tiny compared to memory access.
- → Conclusion: speedups now need **explicit parallel algorithms**, written with the memory gap in mind.

> 💡 This is the theme of the whole course: most GPU kernels are limited by **moving data**, not by arithmetic.

## 5. Terms
| Term | Meaning |
|---|---|
| **Multi-core** | CPU: tens of complex cores |
| **Many-core** | GPU: thousands of simple cores |
| **Heterogeneous computing** | Using CPU + GPU together (ideal: no idle cores — but data transfer between them is the catch) |
| **Host / Device** | CPU + its memory / GPU + its memory |

## 6. GPU Hardware Hierarchy (NVIDIA)
```
GPU → GPC (Graphics Processing Cluster)
        → TPC (Texture Processing Cluster)
            → SM (Streaming Multiprocessor)
                → 4 sub-partitions, each with:
                    warp scheduler + instruction cache
                    register file
                    FP32/INT32 cores, tensor core, load/store units, SFU
              + L1 data cache / shared memory (shared by the whole SM)
     + L2 cache (shared by all SMs) + memory controllers → global memory (DRAM)
```
- Recent NVIDIA: **32 cores per sub-partition × 4 = 128 per SM**. "32" keeps coming back → it's the **warp** size.
- Also in an SM: RT cores (graphics), texture units (hardware interpolation — sometimes useful for compute, e.g. 3D volume interpolation).
- **Intel Xe** (render/compute slices, Xe cores with vector engines XVE + matrix engines XMX) and **AMD** (shader engines, compute units) have the **same basic structure**.
- Everyone now adds **matrix/tensor accelerators** for ML (dense matrix math). Plus dedicated AI chips: TPU, Trainium/Inferentia, Gaudi, MTIA, Maia, Tenstorrent…

![EEP524_W1_gpu_hierarchy|700](HW/Picture/EEP524_W1_gpu_hierarchy.png)
*GPU → GPC/TPC → SM → sub-partition; the warp is the scheduling unit*

## 7. Parallelism Basics
**Three goals of parallel computing**
1. Same problem, **less time**
2. **Bigger problem**, same time
3. **Better solution**, same time (more accurate models, higher resolution, more data)

Good candidates: large problems, complex models (HPC physics/chemistry/biology, ML/big data).

**Independence**: component S(n) has no dependency on S(m) for all n ≠ m.
| Dependency | Meaning |
|---|---|
| **Data** | Components access/modify the same resource |
| **Control** | One component's results decide whether another runs |

- Independent components have **no ordering requirement** → any order, or all at once.

> 💡 Examples: `C[i] = A[i] + B[i]` — independent. `A[i] = A[i-1] + B[i]` (prefix sum) — data dependency, looks serial, but later lectures show parallel scan algorithms. Much of the course is about **restructuring** algorithms that look dependent.

## 8. Vector Addition (CPU Baseline)
```c
void vecadd(int n, const float *a, const float *b, float *c) {
    for (int x = 0; x < n; x++)
        c[x] = a[x] + b[x];
}
// pointer version: for (...; a++, b++, c++) *c = *a + *b;
```
- Always keep a **serial CPU version**:
  1. **Performance baseline** (worst case to compare speedup against)
  2. **Correctness reference** — a fast kernel with a wrong answer is useless

**C refresher**
- `p++` advances by `sizeof(*p)` bytes (a `float*` moves 4 bytes).
- An array name is a pointer to its first element: `A2 == &A2[0]`.
- `malloc` returns `void*` → cast: `float *A = (float*)malloc(N * sizeof(float));`

## 9. Loop Unrolling and Time vs Space
- Loop of 8 independent adds on 1 core = **8 time steps**. With 2 / 4 / 8 lanes → 4 / 2 / 1 steps.
- Assigning elements one by one across lanes = **strip mining**.
- Fundamental trade-off: **time** (serial, small hardware) vs **space** (parallel, more chip area).
- **GPUs prefer space**: as many parallel units as possible; the code must keep them all busy.

## 10. CUDA Index Space: Grid → Block → Thread
| Concept | Built-in variable |
|---|---|
| Whole computational domain = **grid** | `gridDim` |
| Grid split into **blocks** | `blockIdx`, `blockDim` |
| Each block has **threads** | `threadIdx` |

- Total threads = (blocks per grid) × (threads per block).
- Example: N = 16 → 4 blocks × 4 threads.

```cuda
__global__ void vecAdd1D(float *a, float *b, float *c) {
    int gid = threadIdx.x + blockDim.x * blockIdx.x;   // global thread index
    c[gid] = a[gid] + b[gid];                           // each thread owns one element
}
```
- gid examples (blockDim = 4): block 0 thread 0 → **0**; block 3 thread 3 → 3 + 4×3 = **15**.
- One kernel, many instances: when launched, each core's **registers** are filled with that instance's `threadIdx`/`blockIdx` → each instance knows "who it is".
- Safe because every thread **reads and writes only its own element** (no races).

![EEP524_W1_grid_index|700](HW/Picture/EEP524_W1_grid_index.png)
*gid = threadIdx.x + blockDim.x·blockIdx.x*

## 11. How the System Works
```
Host (CPU)                                       Device (GPU)
 host application                                 device memory (global)
  → GPU API (CUDA / OpenCL runtime)    PCIe        scheduler / work distribution
      kernel config + dispatch       ───────►       → cores run kernel instances
      memory alloc + data transfer
  → GPU driver (vendor/model specific, has compilers)
```

## 12. Development Recipe
1. Configure the IDE (include paths, link libraries)
2. `#include` the API headers
3. Write the host app with a GPU API:
   - **Runtime API** (`cuda_runtime.h`): simple, less control — used in HW0/HW1
   - **Driver API** (`cuda.h`): complex, full low-level control — used later
4. Write kernels in CUDA C++
5. Compile + link: **nvcc** (device code) + **CL.exe** (MSVC host compiler)
6. Analyze, debug, profile, optimize

Common build errors:
| Error | Usual cause |
|---|---|
| `C3861: identifier not found` | Missing `#include` |
| `LNK2001: unresolved external symbol` | Missing `.lib` in Linker → Additional Dependencies |

**Host program template**
```c
int main() {
    // init constants; init GPU API; query device
    // allocate + init host memory (_h)
    // allocate device memory (_d)
    // copy host → device
    // choose execution configuration; launch kernel
    // wait for completion, check errors
    // copy device → host
    // use / verify results
}
```
- Simplest case: host + kernel in **one `.cu` file**; `nvcc -o app app.cu -run`.

## 13. Kernel Launch Syntax
```cuda
int threadsPerBlock = 32;   // warps are 32 threads
int blocksPerGrid = (numElements + threadsPerBlock - 1) / threadsPerBlock;   // ceil division
cudaFoo<<<blocksPerGrid, threadsPerBlock>>>(a_d);
```
- `<<<blocks, threads>>>` = **execution configuration**; the driver uses it to fill the built-in variables on the device.
- Ceil division guarantees enough threads to cover all elements (the extra threads need a bounds check — Week 2).

## 14. Error Handling
- Errors can be **synchronous** or **asynchronous**: a kernel launch **returns immediately**, before the GPU has run it.
- Kernels return `void` → check right after launch, and again after it finishes:
```cuda
myKernel<<<grid, block>>>(...);
checkCuda(cudaGetLastError(), "launch");          // launch errors: bad config, bad args...
checkCuda(cudaDeviceSynchronize(), "execution");  // errors while the kernel ran
```
- Every Runtime API call returns `cudaError_t` → wrap all of them:
```c
inline static cudaError_t checkCuda(cudaError_t result, char *srcStr) {
    if (result != cudaSuccess) {
        fprintf(stderr, "CUDA Runtime Error (src: %s): %s\n", srcStr, cudaGetErrorString(result));
        assert(result == cudaSuccess);
    }
    return result;
}
```
- Related APIs: `cudaGetErrorName`, `cudaGetErrorString`, `cudaGetLastError` (returns **and clears** the error), `cudaPeekAtLastError` (doesn't clear).

## 15. Compilation: PTX, SASS, fatbin
```
 .cu ──nvcc splits──► host code ──CL.exe──► host object
                  └─► device code ─► PTX (virtual arch, compute_XY, text IR)
                                      └─ptxas─► cubin/SASS (real arch, sm_XY, binary)
 all PTX + cubins → packed into the fatbin section of the .exe
```
| Form | Meaning |
|---|---|
| **PTX** | Virtual-architecture assembly (`compute_75`), human-readable, forward compatible |
| **SASS** | Real machine code for one GPU (`sm_75` = T4) |
| **cubin** | ELF file holding SASS |
| **fatbin** | Container in the executable with all variants |

```bash
nvcc example.cu -arch=compute_80 -gpu-code=sm_86,compute_80
nvcc example.cu -gencode=arch=compute_80,code=[compute_80,sm_86,sm_89]
```
- Inspect: `dumpbin /headers app.exe` (look for the `.nv_fatb` section), `cuobjdump -lelf app.exe`, `cuobjdump -lptx app.exe`.
- `nvcc` = **offline** compilation; `nvrtc` = runtime (JIT) compilation.

![EEP524_W1_nvcc_flow|700](HW/Picture/EEP524_W1_nvcc_flow.png)
*nvcc splits a .cu into host and device paths and packs the device code into a fatbin*

## 16. Homework 0 (practice, not graded)
- Log into the VDE, build and run a CUDA Runtime project, **query device properties** (`cudaGetDeviceProperties`: name, CC major/minor, SM count, warp size, max threads per block…).
- Purpose: self-check that you have the prerequisites (C/C++, Visual Studio, debugging).

---

## 17. Takeaways
- GPUs started as **graphics chips**: vertices and pixels can be processed **independently** → massive parallel hardware → later reused for general compute (**GPGPU**) → NVIDIA made it official with **CUDA** (2006–07).
- Single-core speedups have hit three walls (**power, memory, ILP**) → more performance now requires **explicit parallel programming**.
- The key requirement for parallelism is **independence**. Vector add `C[i] = A[i] + B[i]` is the perfect example.
- CUDA model: write **one scalar kernel function**; the GPU runs a copy on thousands of threads. Each thread uses `threadIdx` / `blockIdx` / `blockDim` to find **which element it owns**.
- Course focus: the low-level **GPU compute layer** (CUDA, GPU architecture, debugging, profiling, optimization) on a **single GPU** (NVIDIA Tesla **T4**, Turing, CC 7.5).

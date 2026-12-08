# HW 1
## Problem 1: 一個 thread 算 1 個 output 元素

共同設定
- `blockDim.x = 2`(每個 block 有 2 個 thread)

**答案: A** `i = blockIdx.x * blockDim.x + threadIdx.x`

| | Thread 0 | Thread 1 |
|---|---|---|
| block 0 | i = 0×2+0 = 0 → **[0]** | i = 0×2+1 = 1 → **[1]** |
| block 1 | i = 1×2+0 = 2 → **[2]** | i = 1×2+1 = 3 → **[3]** |
| block 2 | i = 2×2+0 = 4 → **[4]** | i = 2×2+1 = 5 → **[5]** |
| block 3 | i = 3×2+0 = 6 → **[6]** | i = 3×2+1 = 7 → **[7]** |

block 起點 = `blockIdx.x * blockDim.x`(前面有幾個 block × 每個 block 的大小),再加 block 內偏移 `threadIdx.x`。每個 thread 得到唯一、連續、不重複的編號。

## Problem 2: 一個 thread 算 2 個 (adjacent) output 元素

**答案:D** `i = (blockIdx.x * blockDim.x + threadIdx.x) * 2`

| | Thread 0 | Thread 1 |
|---|---|---|
| block 0 | i = (0×2+0)×2 = 0 → **[0, 1]** | i = (0×2+1)×2 = 2 → **[2, 3]** |
| block 1 | i = (1×2+0)×2 = 4 → **[4, 5]** | i = (1×2+1)×2 = 6 → **[6, 7]** |
| block 2 | i = (2×2+0)×2 = 8 → **[8, 9]** | i = (2×2+1)×2 = 10 → **[10, 11]** |
| block 3 | i = (3×2+0)×2 = 12 → **[12, 13]** | i = (3×2+1)×2 = 14 → **[14, 15]** |

```
資料:  [0 1] [2 3] | [4 5] [6 7] | [8 9] [10 11] | [12 13] [14 15]
         T0    T1  |   T0    T1  |   T0     T1   |   T0      T1
        ← block 0 →  ← block 1 →   ← block 2 →     ← block 3 →
```

**為什麼對:** 括號內是 global thread ID(g)。每個 thread 佔 2 格,所以第 g 個 thread 的起點是 `g * 2`,處理 `[2g]` 和 `[2g+1]`。不重複、不遺漏。

## Problem 3: 一個 thread 算 2 個 output 元素(two sections, first process a section, each processing one element)

**答案:A** `i = blockIdx.x * blockDim.x * 2 + threadIdx.x`

每個 block 負責連續 `2 * blockDim.x` 格,分成兩段。所有 thread 先各做第 1 段的一格,再各做第 2 段的一格。負責 `i` 和 `i + blockDim.x`。

| | Thread 0 | Thread 1 |
|---|---|---|
| block 0 | i = 0×2×2+0 = 0 → **[0, 2]** | i = 0×2×2+1 = 1 → **[1, 3]** |
| block 1 | i = 1×2×2+0 = 4 → **[4, 6]** | i = 1×2×2+1 = 5 → **[5, 7]** |
| block 2 | i = 2×2×2+0 = 8 → **[8, 10]** | i = 2×2×2+1 = 9 → **[9, 11]** |
| block 3 | i = 3×2×2+0 = 12 → **[12, 14]** | i = 3×2×2+1 = 13 → **[13, 15]** |

```
block 0: [0 1 | 2 3]      block 1: [4 5 | 6 7]
block 2: [8 9 | 10 11]    block 3: [12 13 | 14 15]
          第1段 第2段

第 1 趟(每個 thread 的第一格):  0 1 | 4 5 | 8 9 | 12 13
第 2 趟(每個 thread 的第二格):  2 3 | 6 7 | 10 11 | 14 15
```
## Programming Exercises

|     |                          |                                                        |
| --- | ------------------------ | ------------------------------------------------------ |
|     | 陣列大小                     | `arraySize` 固定為 5，運算量太小                                |
|     | 陣列宣告方式                   | `a`、`b` 靜態宣告並初始化，不適合真實的大規模資料，也沒用到 host 端動態配置           |
|     | Kernel 啟動設定              | `addKernel<<<1, size>>>`：只有 1 個 block、5 個 thread，平行度很低 |
|     | `malloc()` / `free()` 配對 | 每個 `malloc()` 都要有對應的 `free()`，資料不再使用時釋放，避免 memory leak |
|     |                          |                                                        |

```cuda
#include "cuda_runtime.h"
#include "device_launch_parameters.h"

#include <stdio.h>

cudaError_t addWithCuda(int *c, const int *a, const int *b, unsigned int size);

__global__ void addKernel(int *c, const int *a, const int *b)
{
    int i = threadIdx.x;
    c[i] = a[i] + b[i];
}

int main()
{
    const int arraySize = 5;
    const int a[arraySize] = { 1, 2, 3, 4, 5 };
    const int b[arraySize] = { 10, 20, 30, 40, 50 };
    int c[arraySize] = { 0 };

    // Add vectors in parallel.
    cudaError_t cudaStatus = addWithCuda(c, a, b, arraySize);
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "addWithCuda failed!");
        return 1;
    }

    printf("{1,2,3,4,5} + {10,20,30,40,50} = {%d,%d,%d,%d,%d}\n",
        c[0], c[1], c[2], c[3], c[4]);

    // cudaDeviceReset must be called before exiting in order for profiling and
    // tracing tools such as Nsight and Visual Profiler to show complete traces.
    cudaStatus = cudaDeviceReset();
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaDeviceReset failed!");
        return 1;
    }

    return 0;
}

// Helper function for using CUDA to add vectors in parallel.
cudaError_t addWithCuda(int *c, const int *a, const int *b, unsigned int size)
{
    int *dev_a = 0;
    int *dev_b = 0;
    int *dev_c = 0;
    cudaError_t cudaStatus;

    // Choose which GPU to run on, change this on a multi-GPU system.
    cudaStatus = cudaSetDevice(0);
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaSetDevice failed!  Do you have a CUDA-capable GPU installed?");
        goto Error;
    }

    // Allocate GPU buffers for three vectors (two input, one output)    .
    cudaStatus = cudaMalloc((void**)&dev_c, size * sizeof(int));
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMalloc failed!");
        goto Error;
    }

    cudaStatus = cudaMalloc((void**)&dev_a, size * sizeof(int));
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMalloc failed!");
        goto Error;
    }

    cudaStatus = cudaMalloc((void**)&dev_b, size * sizeof(int));
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMalloc failed!");
        goto Error;
    }

    // Copy input vectors from host memory to GPU buffers.
    cudaStatus = cudaMemcpy(dev_a, a, size * sizeof(int), cudaMemcpyHostToDevice);
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMemcpy failed!");
        goto Error;
    }

    cudaStatus = cudaMemcpy(dev_b, b, size * sizeof(int), cudaMemcpyHostToDevice);
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMemcpy failed!");
        goto Error;
    }

    // Launch a kernel on the GPU with one thread for each element.
    addKernel<<<1, size>>>(dev_c, dev_a, dev_b);

    // Check for any errors launching the kernel
    cudaStatus = cudaGetLastError();
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "addKernel launch failed: %s\n", cudaGetErrorString(cudaStatus));
        goto Error;
    }

    // cudaDeviceSynchronize waits for the kernel to finish, and returns
    // any errors encountered during the launch.
    cudaStatus = cudaDeviceSynchronize();
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaDeviceSynchronize returned error code %d after launching addKernel!\n", cudaStatus);
        goto Error;
    }

    // Copy output vector from GPU buffer to host memory.
    cudaStatus = cudaMemcpy(c, dev_c, size * sizeof(int), cudaMemcpyDeviceToHost);
    if (cudaStatus != cudaSuccess) {
        fprintf(stderr, "cudaMemcpy failed!");
        goto Error;
    }

Error:
    cudaFree(dev_c);
    cudaFree(dev_a);
    cudaFree(dev_b);

    return cudaStatus;
}
```

# Lab 8 / Project 4 — 61kaChow (optional)
Due Mon 12/14/2026. The Fa26 page only says it is **optional** and follows the Fall 2025 version (details on Ed); the Fa25 page could not be loaded, so this note only records what's known.
- Topic: performance programming on the hive — the same toolbox as [Lab 7](Week%2014_Lab%207.md) and [Week 11](../Week%2011.md): **SIMD intrinsics + OpenMP + cache-friendly loops / blocking**, measured as speedup over a naive version.
- Optimization order that usually pays off:
  1. Fix the algorithm / loop order for locality (stride-1 inner loops, blocking).
  2. SIMD the inner loop (handle the tail).
  3. OpenMP across the outer loop (no shared writes; reductions; avoid false sharing).
  4. Measure each step (`clock()` / `omp_get_wtime()`), keep what helps.

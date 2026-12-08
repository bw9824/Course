# Segmentation

> Context: Base/bounds (CH15) wastes the big free gap between heap and stack and can't fit an address space larger than memory. Crux: how to support a **large, sparse** address space? **Segmentation**: one base/bounds pair **per logical segment** (code, heap, stack), so each segment is placed independently in physical memory.

## 1. Generalized Base/Bounds
![OSTEP_CH16_segments|750](Picture/OSTEP_CH16_segments.png)

| Segment | Base | Size (Fig 16.3) |
|---|---|---|
| Code | 32K | 2K |
| Heap | 34K | 3K |
| Stack | 28K | 2K |
- Code VA **100** → 32KB + 100 = **32868** (code starts at VA 0).
- Heap VA **4200** → offset = 4200 − 4096 (heap starts at VA 4KB) = 104 → 34KB + 104 = **34920**.
- Address beyond the end of a segment → **segmentation violation / segfault** (the name stuck even on machines without segments).

## 2. Which Segment Are We Referring To?
**Explicit approach** (VAX/VMS): the **top bits** of the VA select the segment.
```
14-bit VA:  | Segment (2) | Offset (12) |      00 = code, 01 = heap, 11 = stack
VA 4200 = 01 0000 0110 1000 → segment 01 (heap), offset 104
```
```c
// get top 2 bits of 14-bit VA
Segment = (VirtualAddress & SEG_MASK) >> SEG_SHIFT;   // SEG_MASK = 0x3000, SEG_SHIFT = 12
// now get offset
Offset  =  VirtualAddress & OFFSET_MASK;              // OFFSET_MASK = 0xFFF
if (Offset >= Bounds[Segment])
    RaiseException(PROTECTION_FAULT);
else
    PhysAddr = Base[Segment] + Offset;
    Register = AccessMemory(PhysAddr);
```
- 2 bits for 3 segments wastes one value → some systems put code in the same segment as the heap (1 bit).
- Top bits also limit each segment to a **max size** (here 4KB).
- **Implicit approach**: hardware infers the segment from **how the address was formed** — from the PC → code; from the stack/base pointer → stack; else → heap.

## 3. What About the Stack? (grows backward)
- Hardware needs one more bit per segment: **grows positive?** (1 = toward higher addresses).

| Segment | Base | Size (max 4K) | Grows positive? |
|---|---|---|---|
| Code₀₀ | 32K | 2K | 1 |
| Heap₀₁ | 34K | 3K | 1 |
| Stack₁₁ | 28K | 2K | **0** |
- Stack VA **15KB** (0x3C00) → segment 11, offset **3KB** → negative offset = 3KB − 4KB (max size) = **−1KB** → PA = 28KB − 1KB = **27KB**.
- Bounds check: |negative offset| ≤ current size (2KB) ✓.

## 4. Support for Sharing
- **Protection bits** per segment: Read / Write / Execute.

| Segment | Base | Size | Grows positive? | Protection |
|---|---|---|---|---|
| Code₀₀ | 32K | 2K | 1 | **Read-Execute** |
| Heap₀₁ | 34K | 3K | 1 | Read-Write |
| Stack₁₁ | 28K | 2K | 0 | Read-Write |
- Read-only code can be **shared** across processes safely; each still thinks it owns it.

## 5. Fine-Grained vs Coarse-Grained Segmentation
| | Coarse-grained | Fine-grained |
|---|---|---|
| Segments | A few (code, heap, stack) | Thousands (Multics, Burroughs B5000) |
| Hardware | A few registers | A **segment table** in memory |

## 6. OS Support
| Issue | What the OS does |
|---|---|
| Context switch | Save/restore all segment registers |
| Segment growth | `malloc()` → `sbrk()` → OS grows the heap segment (updates size), or rejects |
| **Managing free space** | Segments have **variable sizes** → memory fills with small holes → **external fragmentation** |

![OSTEP_CH16_compaction|600](Picture/OSTEP_CH16_compaction.png)
- **Compaction**: stop processes, copy segments together, update their base registers → **expensive** (copying is memory-intensive), and makes growing segments harder.
- **Free-list algorithms**: best-fit, worst-fit, first-fit, **buddy** (CH17). Fragmentation always exists; algorithms only **minimize** it.

> 💡 **If 1000 solutions exist, no great one does** — the many free-space algorithms show there's no perfect answer to external fragmentation.

## 7. Summary
| ✅ Pros | ❌ Cons |
|---|---|
| Supports **sparse** address spaces (no waste between heap and stack) | **External fragmentation** |
| Fast translation (few registers, simple arithmetic) | Not flexible enough: a large **sparsely-used heap** must still be entirely in memory |
| **Code sharing** | |
- → Next: fixed-size pieces → **paging** (CH18).

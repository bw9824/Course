# Free-Space Management

> Context: Segmentation (CH16) and the `malloc` library (CH14) both manage **variable-sized** free space, which leads to **external fragmentation**: free memory is chopped into pieces too small to use. (Fixed-size units, as in paging, are easy.) Crux: how to manage free space to minimize fragmentation while keeping time/space overheads low?

## 1. Assumptions
- Interface: `void *malloc(size_t size)` and `void free(void *ptr)` — **`free()` takes no size**.
- Managed region = the **heap**; free space is tracked in a **free list** (any data structure).
- Mostly about **external** fragmentation (internal = waste inside an allocated chunk bigger than requested).
- **No compaction**: once handed out, memory can't be moved — the C program owns the pointer.
- The heap is a fixed-size region (mostly).

## 2. Low-Level Mechanisms
### Splitting and Coalescing
```
30-byte heap:   [ free 0–9 ][ used 10–19 ][ free 20–29 ]
free list:      head → (addr 0, len 10) → (addr 20, len 10) → NULL
```
- A request for **15 bytes fails** even though 20 bytes are free → external fragmentation.
- **Splitting**: request 1 byte → split a free chunk: return 1 byte, keep (addr 21, len 9) on the list.
- **Coalescing**: on `free(10)`, merge with free **neighbors** → one chunk (addr 0, len 30) instead of three 10-byte chunks.

### Tracking the Size of Allocated Regions
- A **header** sits just before the pointer handed to the user (Fig 17.1/17.2).
```c
typedef struct {
    int size;
    int magic;                       // integrity check, e.g., 1234567
} header_t;

void free(void *ptr) {
    header_t *hptr = (header_t *) ptr - 1;
    assert(hptr->magic == 1234567);
    // free region size = hptr->size + sizeof(header_t)
}
```
- So `malloc(N)` really looks for **N + sizeof(header)** bytes.

![OSTEP_CH17_header_freelist|800](Picture/OSTEP_CH17_header_freelist.png)

### Embedding a Free List
- The list nodes live **inside the free space** itself:
```c
typedef struct __node_t {
    int size;
    struct __node_t *next;
} node_t;

// mmap() returns a pointer to a chunk of free space
node_t *head = mmap(NULL, 4096, PROT_READ|PROT_WRITE, MAP_ANON|MAP_PRIVATE, -1, 0);
head->size   = 4096 - sizeof(node_t);    // 4088
head->next   = NULL;
```
| Step | Heap state (heap starts at VA 16KB, 8-byte headers) |
|---|---|
| Initial (Fig 17.3) | One free node: size **4088**, next 0 |
| `malloc(100)` (Fig 17.4) | 108 bytes used (8 header + 100); free chunk shrinks to **3980** |
| Three × `malloc(100)` (Fig 17.5) | 3 × 108 used; free chunk **3764** |
| `free(16500)` (Fig 17.6) | 16500 = 16384 + 108 + 8 → the middle chunk becomes a small free node pushed at the **head** of the list |
| Free the other two too (Fig 17.7) | All memory free, but list = 4 separate chunks → **fragmented** unless coalesced |
- Fix: walk the list and **merge neighbors**; keeping the list **sorted by address** makes this easy.

### Growing the Heap
- Out of space → return NULL, or ask the OS for more (`sbrk()`), add it to the list.

## 3. Basic Strategies
| Strategy | How | Pros / Cons |
|---|---|---|
| **Best fit** | Smallest chunk ≥ request | Less waste; must **search the whole list** |
| **Worst fit** | Largest chunk | Tries to leave big leftovers; full search; studies show it does **badly** (excess fragmentation) |
| **First fit** | First chunk that's big enough | **Fast**; pollutes the start of the list with small chunks (an **address-ordered** list helps coalescing) |
| **Next fit** | First fit, but start where the last search ended | Spreads searches evenly; similar speed |

Example: free list **10 → 30 → 20**, request **15**:
| Policy | Picks | List after |
|---|---|---|
| Best fit | 20 | 10 → 30 → **5** |
| Worst fit | 30 | 10 → **15** → 20 |
| First fit | 30 | 10 → **15** → 20 |

## 4. Other Approaches
### Segregated Lists
- Separate lists for **popular sizes** (e.g., kernel objects); a general allocator handles the rest. Allocation/free of those sizes is fast and fragmentation-free.
- **Slab allocator** (Jeff Bonwick, Solaris): **object caches** per kernel object type (locks, inodes...); caches get **slabs** from the general allocator; free objects are kept **pre-initialized** → avoids repeated init/destroy cost.

> 💡 **Great engineers are really great**: Bonwick (slab allocator, ZFS) shows how much one strong engineer can do.

### Buddy Allocation
![OSTEP_CH17_buddy|650](Picture/OSTEP_CH17_buddy.png)
- Free memory = one big 2^N space. A request **recursively halves** free space until the block just fits (Fig 17.8: 64KB → 32 → 16 → 8KB for a 7KB request).
- ✅ **Easy coalescing**: a block's **buddy** address differs in **exactly one bit** (the bit for that level). On free: if the buddy is free → merge; repeat up the tree.
- ❌ **Internal fragmentation**: only power-of-two sizes (7KB → 8KB).

### Other Ideas
- List searching doesn't scale → **balanced binary trees, splay trees, partially-ordered trees**.
- **Multi-threaded** scalability: per-CPU/thread arenas (Hoard, **jemalloc**, glibc's allocator).

> 💡 There's no perfect allocator — fast, space-efficient, scalable, good for every workload. (Wilson's survey of allocators is ~80 pages.)

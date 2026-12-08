# Multiprocessor Scheduling (Advanced)

> Context: Multicore CPUs are everywhere, but a single-threaded app doesn't get faster with more CPUs → **multi-threaded** apps (Part 2). Scheduling many jobs on many CPUs raises new problems: **caches**, **cache coherence**, **synchronization**, **cache affinity**. (Advanced chapter: best read after the concurrency part.)

## 1. Background: Caches
- Each CPU has its own **cache**, backed by shared main memory.
- Caches work because of **locality**:
| Locality | Meaning |
|---|---|
| **Temporal** | Data accessed now will likely be accessed again soon (loops) |
| **Spatial** | Data near an accessed address will likely be accessed (arrays) |

![OSTEP_CH10_caches|650](Picture/OSTEP_CH10_caches.png)

- Problem: CPU 1 reads A (value D), updates it to D′ **in its cache only**; the OS moves the program to CPU 2, which reads A from memory → gets the **stale** D.
- **Cache coherence** — solved in **hardware**: **bus snooping**: each cache watches the shared bus; when it sees an update to data it holds, it **invalidates** or **updates** its copy.

## 2. Don't Forget Synchronization
- Coherence does **not** make shared data structures correct — accesses still need **locks**.
```c
typedef struct __Node_t {
    int value;
    struct __Node_t *next;
} Node_t;

int List_Pop() {
    Node_t *tmp = head;          // remember old head ...
    int value   = head->value;   // ... and its value
    head        = head->next;    // advance head to next pointer
    free(tmp);                   // free old head
    return value;                // return value at head
}
```
- Two CPUs run `List_Pop()` together → both grab the same head → same value returned twice + **double free** (Fig 10.3).
- Fix: `pthread_mutex_lock(&m)` at the start, unlock at the end. But locks **hurt performance** as the number of CPUs grows.

## 3. One Final Issue: Cache Affinity
- A process builds up state in a CPU's caches and TLB → it runs faster next time **on the same CPU**.
- A multiprocessor scheduler should **prefer to keep a process on the same CPU**.

## 4. Single-Queue Multiprocessor Scheduling (SQMS) vs Multi-Queue (MQMS)
![OSTEP_CH10_sqms_mqms|750](Picture/OSTEP_CH10_sqms_mqms.png)

| | SQMS: one shared queue | MQMS: one queue per CPU |
|---|---|---|
| How | Each CPU picks the next job from the single queue | Each job placed in one queue (random / shortest); queues scheduled independently (e.g., RR) |
| ✅ | Simple; reuses a single-CPU policy; naturally balanced | **Scalable** (no shared lock); natural **cache affinity** |
| ❌ | **Lock contention** on the queue; jobs **bounce** across CPUs (poor affinity) | **Load imbalance** |
| Fix | Affinity mechanism (keep most jobs on one CPU, migrate a few) → complex | **Migration** |

### Load imbalance and migration (MQMS)
- Q0: A, C; Q1: B, D. If C finishes → A gets **2×** the CPU of B and D. If A and C both finish → CPU0 sits **idle**.
- **Migration**: move jobs between queues. With A alone on CPU0 and B, D on CPU1 → keep migrating one job back and forth so everyone gets an even share.
- **Work stealing**: a queue low on work **peeks** at another queue and steals jobs if that one is fuller. Peek too often → overhead (no scaling); too rarely → imbalance (another voo-doo constant).

## 5. Linux Multiprocessor Schedulers
| Scheduler | Queues | Policy |
|---|---|---|
| **O(1)** | Multiple | Priority-based (like MLFQ), interactivity heuristics |
| **CFS** | Multiple | Deterministic proportional share (CH09) |
| **BFS** | **Single** | Proportional share — EEVDF (Earliest Eligible Virtual Deadline First) |

> 💡 Single queue = simple and balanced, but poor scaling and affinity. Multiple queues = scalable with affinity, but needs load balancing.

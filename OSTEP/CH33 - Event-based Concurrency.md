# Event-based Concurrency (Advanced)

> Context: Threads (CH26–CH32) are one way to build concurrent servers, but they're hard to get right (locks, deadlocks) and give the programmer little control over scheduling. GUI programs and servers like **node.js** use a different style: **event-based concurrency**. Crux: how to build concurrent servers **without threads**?

## 1. The Basic Idea: An Event Loop
- Wait for something (an **event**) to happen → check what type it is → do the small amount of work it needs (**event handler**).
```c
while (1) {
    events = getEvents();
    for (e in events)
        processEvent(e);
}
```
![OSTEP_CH33_event_loop|650](Picture/OSTEP_CH33_event_loop.png)
- When a handler runs, it's the **only** activity in the system → the program **explicitly** decides what runs next (scheduling under your control).

## 2. An Important API: select() (or poll())
```c
int select(int nfds,
           fd_set *restrict readfds,
           fd_set *restrict writefds,
           fd_set *restrict errorfds,
           struct timeval *restrict timeout);
```
- Examines the descriptor sets: which are ready for **reading**, **writing**, or have an **exceptional condition**; returns the total number ready.
- `timeout = NULL` → block until something is ready; timeout 0 → return immediately (poll).

> 💡 **Blocking vs non-blocking interfaces**: a **blocking** (synchronous) call finishes all its work before returning; a **non-blocking** (asynchronous) call starts the work and returns immediately. Event-based designs depend on non-blocking calls.

## 3. Using select() (Fig 33.1)
```c
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

int main(void) {
    // open and set up a bunch of sockets (not shown)
    // main loop
    while (1) {
        // initialize the fd_set to all zero
        fd_set readFDs;
        FD_ZERO(&readFDs);

        // now set the bits for the descriptors
        // this server is interested in
        // (for simplicity, all of them from min to max)
        int fd;
        for (fd = minFD; fd < maxFD; fd++)
            FD_SET(fd, &readFDs);

        // do the select
        int rc = select(maxFD+1, &readFDs, NULL, NULL, NULL);

        // check which actually have data using FD_ISSET()
        int fd;
        for (fd = minFD; fd < maxFD; fd++)
            if (FD_ISSET(fd, &readFDs))
                processFD(fd);
    }
}
```

## 4. Why Simpler? No Locks Needed
- On a **single CPU**, only one handler runs at a time and it isn't interrupted by another thread → none of the thread-style concurrency bugs; **no locks** needed.

## 5. A Problem: Blocking System Calls
- A handler that calls a **blocking** syscall (e.g., `open()` + `read()` on a file not in memory → disk I/O) blocks the **whole server**: there's only one thread, so nothing else runs.

> ⚠️ **Don't block in event-based servers** — no blocking calls are allowed.

## 6. A Solution: Asynchronous I/O
```c
struct aiocb {
    int             aio_fildes;   // File descriptor
    off_t           aio_offset;   // File offset
    volatile void  *aio_buf;      // Location of buffer
    size_t          aio_nbytes;   // Length of transfer
};

int aio_read(struct aiocb *aiocbp);         // issue the read; returns immediately
int aio_error(const struct aiocb *aiocbp);  // 0 = done; EINPROGRESS = still running
```
- Polling many outstanding I/Os with `aio_error()` is tedious → some systems notify completion with an **interrupt-like** mechanism: **UNIX signals**.
- Without async I/O: hybrid — **thread pools** for disk I/O, events for network I/O (e.g., the Flash web server).

> 💡 **UNIX signals**: a way to tell a process something happened. `signal(SIGHUP, handle)` registers a handler; `kill -HUP <pid>` sends it; the process stops what it's doing, runs the handler, then resumes. Also sent by the kernel (e.g., SIGSEGV on a bad access).

## 7. Another Problem: State Management
- With threads, state lives on the thread's **stack**. An event handler that issues async I/O must **package up** the state it needs for when the I/O completes → **manual stack management**.
```c
// thread version: easy, sd is on the stack
int rc = read(fd, buffer, size);
rc = write(sd, buffer, size);
```
- Event version: **continuation** — record the needed info (the socket `sd`) in a structure (e.g., a hash table keyed by `fd`); when the read on `fd` completes, look up `sd` and finish the work.

## 8. What Is Still Difficult with Events
| Difficulty | Why |
|---|---|
| **Multiple CPUs** | Run handlers in parallel → back to locks and synchronization |
| **Paging** | A page fault inside a handler blocks the server implicitly |
| **Evolving code** | A routine that becomes blocking later forces the handler to be split in two |
| **Integration** | Async disk I/O and network I/O don't combine cleanly (`select()` for network, AIO calls for disk) |

> 💡 Threads vs events is an old debate (Ousterhout: "Why Threads Are A Bad Idea"; von Behren et al.: "Why Events Are A Bad Idea"). Both work; choose by problem.

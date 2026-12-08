# I/O Devices

> Context: Part 3 (**Persistence**) begins. Before file systems, we need to know how the OS talks to **I/O devices** — a program with no input or output is pointless. Crux: how should I/O be integrated into systems, and how can the OS interact with devices efficiently?

## 1. System Architecture
![OSTEP_CH36_system_architecture|750](Picture/OSTEP_CH36_system_architecture.png)
| Bus | Connects | Notes |
|---|---|---|
| **Memory bus** | CPU ↔ main memory | Fastest, shortest, proprietary |
| **General I/O bus** (e.g., PCI) | High-performance devices (graphics) | |
| **Peripheral bus** (SCSI, SATA, USB) | Slow devices: disks, mice, keyboards | Long, cheap, many devices |
- A **hierarchy** because of **physics and cost**: the faster a bus, the shorter it must be; high-performance buses are expensive.
- Modern (Fig 36.2, Intel Z270): CPU ↔ graphics over **PCIe**; CPU ↔ **I/O chip** over **DMI**; the I/O chip connects eSATA disks, USB, and **PCIe NVMe** SSDs / network cards.

## 2. A Canonical Device and the Canonical Protocol
![OSTEP_CH36_canonical_device|750](Picture/OSTEP_CH36_canonical_device.png)
| Part | Contents |
|---|---|
| **Interface** (what the OS sees) | Three registers: **status**, **command**, **data** |
| **Internals** (implementation-specific) | Micro-controller (CPU), memory (DRAM/SRAM), **firmware**, other chips |
```c
While (STATUS == BUSY)
    ;   // wait until device is not busy
Write data to DATA register
Write command to COMMAND register
    (starts the device and executes the command)
While (STATUS == BUSY)
    ;   // wait until device is done with your request
```
- **Polling**: repeatedly reading the status register. **Programmed I/O (PIO)**: the CPU itself moves the data.
- ❌ Polling wastes CPU time that another process could use.

## 3. Lowering CPU Overhead with Interrupts
- Issue the request, put the calling process to **sleep**, **context switch** to another; when done, the device raises a **hardware interrupt** → the OS runs an **ISR (interrupt service routine / interrupt handler)** that finishes the request and wakes the process.
- Allows **overlap** of computation and I/O.

![OSTEP_CH36_polling_interrupt|750](Picture/OSTEP_CH36_polling_interrupt.png)

> 💡 **Interrupts are not always better than polling**:
> - **Fast device** → the first poll often finds it done; an interrupt + context switch would cost more. **Hybrid (two-phased)**: poll briefly, then fall back to interrupts.
> - **Network floods** → constant interrupts → **livelock** (the OS only handles interrupts, never runs user work). Polling gives the OS control.
> - **Interrupt coalescing**: the device waits a little before interrupting, so several completions share one interrupt (lower overhead, higher latency).

## 4. More Efficient Data Movement with DMA
- With PIO, copying e.g. a 4KB block from memory to the device keeps the CPU busy with a trivial task.
- **DMA (Direct Memory Access) engine**: the OS tells it where the data is in memory, how much to copy, and which device; the DMA engine does the copy and **interrupts** when done. The CPU runs other work meanwhile.

## 5. Methods of Device Interaction
| Method | How | Notes |
|---|---|---|
| **Explicit I/O instructions** | x86 `in` / `out` with a port number | **Privileged** → only the OS can talk to devices |
| **Memory-mapped I/O** | Device registers appear at memory addresses; ordinary `load`/`store` | Hardware routes the access to the device |
- No big advantage either way; both are still used.

## 6. Fitting into the OS: The Device Driver
- Goal: keep most of the OS **device-neutral**. The **device driver** encapsulates all device-specific details (**abstraction**).

![OSTEP_CH36_fs_stack|600](Picture/OSTEP_CH36_fs_stack.png)
- The file system issues **generic block** read/write requests; the generic block layer routes them to the right driver.
- **Raw interface**: lets special apps (fsck, disk defragmenters) read/write blocks directly, bypassing the file system.
- Downside: devices with rich features must hide them behind a generic interface — e.g., SCSI's detailed error reporting reduced to a generic **EIO** error in Linux.
- Drivers are **over 70%** of Linux kernel code, and have about **7×** more bugs than the core kernel → a major source of kernel crashes.

## 7. Case Study: A Simple IDE Disk Driver (xv6)
### IDE interface (Fig 36.5)
| Register | Address | Contents |
|---|---|---|
| Control | 0x3F6 | 0x08 (0000 1RE0): R = reset, E = 0 means "enable interrupt" |
| Data port | 0x1F0 | |
| Error | 0x1F1 | BBK, UNC, MC, IDNF, MCR, ABRT, T0NF, AMNF |
| Sector count | 0x1F2 | |
| LBA low / mid / hi | 0x1F3 / 0x1F4 / 0x1F5 | Logical block address |
| Drive / LBA top | 0x1F6 | 1B1D TOP4LBA: B = LBA, D = drive |
| Command / status | 0x1F7 | Status: BUSY, READY, FAULT, SEEK, DRQ, CORR, IDDEX, ERROR |
- Protocol: **wait for drive ready** → **write parameters** (sector count, LBA, drive) to 0x1F2–0x1F6 → **start the I/O** (READ/WRITE command to 0x1F7) → **data transfer** (writes: wait for ready + DRQ, then write data) → **handle the interrupt** → **error handling** (check ERROR bit, read error register).

### Driver code (Fig 36.6, simplified)
```c
static int ide_wait_ready() {
    int r;
    while (((r = inb(0x1f7)) & IDE_BSY) || !(r & IDE_DRDY))
        ;   // loop until drive isn't busy
    // return -1 on error, or 0 otherwise
}

static void ide_start_request(struct buf *b) {
    ide_wait_ready();
    outb(0x3f6, 0);                        // generate interrupt
    outb(0x1f2, 1);                        // how many sectors?
    outb(0x1f3, b->sector & 0xff);         // LBA goes here ...
    outb(0x1f4, (b->sector >> 8) & 0xff);  // ... and here
    outb(0x1f5, (b->sector >> 16) & 0xff); // ... and here!
    outb(0x1f6, 0xe0 | ((b->dev&1)<<4) | ((b->sector>>24)&0x0f));
    if (b->flags & B_DIRTY) {
        outb(0x1f7, IDE_CMD_WRITE);        // this is a WRITE
        outsl(0x1f0, b->data, 512/4);      // transfer data too!
    } else {
        outb(0x1f7, IDE_CMD_READ);         // this is a READ (no data)
    }
}

void ide_rw(struct buf *b) {
    struct buf **pp;
    acquire(&ide_lock);
    for (pp = &ide_queue; *pp; pp = &(*pp)->qnext)
        ;                                  // walk queue
    *pp = b;                               // add request to end
    if (ide_queue == b)                    // if q is empty
        ide_start_request(b);              // send req to disk
    while ((b->flags & (B_VALID|B_DIRTY)) != B_VALID)
        sleep(b, &ide_lock);               // wait for completion
    release(&ide_lock);
}

void ide_intr() {
    struct buf *b;
    acquire(&ide_lock);
    if (!(b->flags & B_DIRTY) && ide_wait_ready() >= 0)
        insl(0x1f0, b->data, 512/4);       // if READ: get data
    b->flags |= B_VALID;
    b->flags &= ~B_DIRTY;
    wakeup(b);                             // wake waiting process
    if ((ide_queue = b->qnext) != 0)       // start next request
        ide_start_request(ide_queue);      // (if one exists)
    release(&ide_lock);
}
```
| Function | Role |
|---|---|
| `ide_rw()` | Queue a request (or issue it if the queue is empty), then **sleep** until done |
| `ide_start_request()` | Send a request (and data, for a write) to the disk using `in`/`out` instructions |
| `ide_wait_ready()` | **Poll** until the drive is ready |
| `ide_intr()` | Interrupt handler: read data (for reads), mark done, **wake** the waiter, start the next request |

## 8. Historical Notes
- Interrupts and DMA date back to the 1950s (UNIVAC, DYSEAC, IBM SAGE) — engineers built what was needed as soon as machines got fast enough.

## 9. Summary
| Technique | Improves |
|---|---|
| **Interrupts** | CPU efficiency (no polling), overlap |
| **DMA** | CPU efficiency (no data copying) |
| **Explicit I/O instructions / memory-mapped I/O** | How the OS reaches devices |
| **Device drivers** | Device-neutral OS via abstraction |

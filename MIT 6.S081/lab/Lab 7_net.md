# Lab 7 — Network Driver (net)
- Goal: write the transmit and receive halves of an xv6 driver for the **Intel E1000** NIC (emulated by QEMU).
- xv6 = 10.0.2.15 on QEMU's emulated LAN; the host appears as 10.0.2.2. `make server` in one window, `make qemu` + `nettests` in the other. Packets are recorded in `packets.pcap` → `tcpdump -XXnr packets.pcap`.
- Provided: `e1000_init()` (rings set up, DMA), `e1000_dev.h` (registers/flags), `net.c` (IP/UDP/ARP + **mbufs**), `pci.c`. You write **`e1000_transmit()`** and **`e1000_recv()`** in `kernel/e1000.c`.
- Background: LEC09 (drivers, top/bottom halves), LEC21 (network stack), LEC24 (staff solution walk-through); E1000 manual §2, §3.2–3.4, §13, §14.

##### The DMA rings
![MIT6S081_LEC24_rings|750](../HW/Picture/MIT6S081_LEC24_rings.png)
- **TX ring**: driver puts descriptors at the **tail (`TDT`)**; the NIC sends from the **head** and sets `E1000_TXD_STAT_DD` when done with a descriptor.
- **RX ring**: the NIC DMAs each arriving packet into the buffer of the next free descriptor, sets `E1000_RXD_STAT_DD`, raises an interrupt. The driver processes from **`RDT + 1`** and gives slots back by moving `RDT`.
- Registers are accessed as `regs[E1000_TDT]` etc. (memory-mapped I/O).

##### Task 1 — e1000_transmit (moderate)
**Q:** Place a pointer to the packet (`m->head`, `m->len`) in the next TX descriptor, set the command flags, remember the mbuf so it can be **freed after the NIC is done**, and advance `TDT`. Return 0 on success, −1 if the ring is full (caller frees the mbuf).

**Ans:**
```c
int
e1000_transmit(struct mbuf *m)
{
  acquire(&e1000_lock);

  uint32 idx = regs[E1000_TDT];           // where the NIC expects the next packet
  struct tx_desc *desc = &tx_ring[idx];

  if((desc->status & E1000_TXD_STAT_DD) == 0){
    // NIC hasn't finished the previous packet in this slot → ring full
    release(&e1000_lock);
    return -1;
  }

  if(tx_mbufs[idx])
    mbuffree(tx_mbufs[idx]);              // free what was sent from this slot last time

  desc->addr = (uint64)m->head;
  desc->length = m->len;
  desc->cmd = E1000_TXD_CMD_EOP | E1000_TXD_CMD_RS;  // whole packet; report status (DD)
  desc->status = 0;
  tx_mbufs[idx] = m;

  __sync_synchronize();                   // descriptor fully in RAM before the NIC sees it
  regs[E1000_TDT] = (idx + 1) % TX_RING_SIZE;

  release(&e1000_lock);
  return 0;
}
```
- **EOP** = end of packet (one descriptor holds the whole packet). **RS** = report status → NIC sets **DD** when done, which is how we know the slot (and its mbuf) is free.
- **Lock**: many processes may transmit at once (top half).

##### Task 2 — e1000_recv (moderate)
**Q:** Scan the RX ring from `RDT + 1`; for each descriptor with `DD` set, set `m->len`, hand the mbuf to the stack with `net_rx()`, put a **fresh** mbuf in the descriptor, clear its status, and update `RDT`. Must cope with more packets than the ring size (16) over time.

**Ans:**
```c
static void
e1000_recv(void)
{
  while(1){
    uint32 idx = (regs[E1000_RDT] + 1) % RX_RING_SIZE;
    struct rx_desc *desc = &rx_ring[idx];

    if((desc->status & E1000_RXD_STAT_DD) == 0)
      break;                               // no more received packets

    struct mbuf *m = rx_mbufs[idx];
    m->len = desc->length;

    // replace the buffer before handing the old one up
    rx_mbufs[idx] = mbufalloc(0);
    if(!rx_mbufs[idx])
      panic("e1000_recv: mbufalloc");
    desc->addr = (uint64)rx_mbufs[idx]->head;
    desc->status = 0;

    regs[E1000_RDT] = idx;                 // give this slot back to the NIC

    net_rx(m);                             // up into the stack (may call e1000_transmit)
  }
}
```
- **Why a loop?** A burst of packets may raise only **one** interrupt; handling only one packet would leave the rest stuck until the next interrupt (which may never come). `nettests` sends many pings in parallel to test this.
- **Why no lock here?** Only one `e1000_recv` runs at a time (it's called from the interrupt), and it shares no data with `transmit` (different ring). Taking `e1000_lock` here would **deadlock**: an ARP request → `net_rx` → `net_rx_arp` → **`e1000_transmit`** → tries to acquire the same lock → xv6 panics (`acquire`).
- `e1000_intr()` writes `ICR` to acknowledge the interrupt, otherwise the NIC raises no more.

##### Expected output
```
$ nettests
nettests running on port 25603
testing ping: OK
testing single-process pings: OK
testing multi-process pings: OK
testing DNS
DNS arecord for pdos.csail.mit.edu. is 128.52.129.126
DNS OK
all tests passed.
```
- `tcpdump -XXnr packets.pcap` should contain "ARP, Request", "ARP, Reply", "UDP", "a.message.from.xv6" and "this.is.the.host".

> 💡 Flow of the first test: xv6 sends a UDP packet to 10.0.2.2 → before replying, the host sends an **ARP request** "who has 10.0.2.15?" → `net.c` answers with xv6's MAC → host sends the UDP reply → `nettests` sees it.

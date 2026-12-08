# LEC24 HW — Q&A
- Reading: Lab 7 net handout; E1000 manual §3.2–3.4
- Assignment form: submit one question about the reading before lecture; below are reading-check questions with answers.

## Problem 1
**Q:** Why does the receive path need a loop over the ring?

**Ans:**
![MIT6S081_LEC24_rings|600](Picture/MIT6S081_LEC24_rings.png)
- Several packets may arrive per interrupt; processing only one would leave the rest until the next interrupt (which may not come).

## Problem 2
**Q:** Why can't `e1000_recv` take the same lock as `e1000_transmit`?

**Ans:**
- `net_rx` may answer (ARP) by calling `e1000_transmit` → re-acquiring the held spinlock → panic/deadlock.

## Problem 3
**Q:** What does the DD bit tell the driver?

**Ans:**
- TX: the NIC finished sending that descriptor → the mbuf can be freed and the slot reused. RX: the NIC has written a packet into that slot.

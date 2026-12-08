# Distributed Systems

> Context: The book's persistence part ends with storage that spans **many machines**. Distributed systems (Google, Facebook, any client/server service) must keep working even though **components fail** all the time — machines, disks, networks, software. Crux: how to build systems that work when components fail? Other concerns: **performance** (minimize messages) and **security**. The central problem: **communication**, which is inherently **unreliable**.

## 1. Communication Basics
- Packets can be **lost**: bit corruption, a dead link or router, or most often **lack of buffer space** in a switch, router, or end host (a busy server drops incoming packets).
- Packet loss is **fundamental** — so how do we deal with it?

> 💡 **Communication is inherently unreliable**: design for loss from the start.

## 2. Unreliable Communication Layers
- **UDP/IP**: send/receive **datagrams**; no delivery guarantee. Example (Fig 48.1): client sends "hello world", server replies "goodbye world".
```c
// Fig 48.2: a simple UDP library (udp.c)
int UDP_Open(int port) {
    int sd;
    if ((sd = socket(AF_INET, SOCK_DGRAM, 0)) == -1) { return -1; }
    struct sockaddr_in myaddr;
    bzero(&myaddr, sizeof(myaddr));
    myaddr.sin_family      = AF_INET;
    myaddr.sin_port        = htons(port);
    myaddr.sin_addr.s_addr = INADDR_ANY;
    if (bind(sd, (struct sockaddr *) &myaddr, sizeof(myaddr)) == -1) {
        close(sd);
        return -1;
    }
    return sd;
}

int UDP_FillSockAddr(struct sockaddr_in *addr, char *hostName, int port) {
    bzero(addr, sizeof(struct sockaddr_in));
    addr->sin_family = AF_INET;        // host byte order
    addr->sin_port   = htons(port);    // network byte order
    struct in_addr *inAddr;
    struct hostent *hostEntry;
    if ((hostEntry = gethostbyname(hostName)) == NULL) { return -1; }
    inAddr = (struct in_addr *) hostEntry->h_addr;
    addr->sin_addr = *inAddr;
    return 0;
}

int UDP_Write(int sd, struct sockaddr_in *addr, char *buffer, int n) {
    int addrLen = sizeof(struct sockaddr_in);
    return sendto(sd, buffer, n, 0, (struct sockaddr *) addr, addrLen);
}

int UDP_Read(int sd, struct sockaddr_in *addr, char *buffer, int n) {
    int len = sizeof(struct sockaddr_in);
    return recvfrom(sd, buffer, n, 0, (struct sockaddr *) addr, (socklen_t *) &len);
}
```
- UDP has a **checksum** to detect corruption — but not loss.

> 💡 **Use checksums for integrity**: a quick, effective way to detect corrupted data (also used in storage, CH45).

> 💡 **The end-to-end argument** (Saltzer, Reed, Clark): some functions (e.g., reliable file transfer) can only be correctly implemented at the **ends** (the application); lower-layer reliability is just an optimization. E.g., reliable packets don't help if the receiving disk corrupts the file — the app still needs an end-to-end checksum.

## 3. Reliable Communication Layers
![OSTEP_CH48_ack_retry|800](Picture/OSTEP_CH48_ack_retry.png)
| Technique | Purpose |
|---|---|
| **Acknowledgment (ack)** | Receiver sends a short reply on receipt (Fig 48.3) |
| **Timeout / retry** | Sender keeps a copy and resends if no ack arrives in time (Fig 48.4: dropped request) |
| **Sequence counter** | Lost **ack** → sender retries → receiver gets a **duplicate** (Fig 48.5). Sender and receiver agree on a start value; each message carries counter N; if N was already seen, the receiver acks again but doesn't pass it up → **exactly-once** delivery |
- **Timeout value**: too small → wasted resends (and load); too large → slow recovery.

> 💡 **Be careful setting the timeout value**: with many clients and an overloaded server, aggressive retries make it worse → **exponential back-off** (double the timeout after each failure).

- **TCP/IP** provides all of this and more (congestion control, many outstanding requests).

## 4. Communication Abstractions
### Distributed Shared Memory (DSM)
- Processes on different machines share one virtual address space; accessing a non-local page → **page fault** → fetch it from the remote machine.
- ❌ **Failure handling**: a machine dies → parts of the address space disappear (e.g., a linked list whose `next` pointer points into lost memory).
- ❌ **Performance**: any memory access might be a network round trip → programmers must organize data carefully anyway. → Largely abandoned.

## 5. Remote Procedure Call (RPC)
- Make executing code on a remote machine as simple as calling a **local function** (Birrell & Nelson).

![OSTEP_CH48_rpc|750](Picture/OSTEP_CH48_rpc.png)

### Stub generator (protocol compiler)
| Stub | Steps |
|---|---|
| **Client stub** | Create a message buffer → **marshal** (serialize) a function identifier and the arguments → send to the RPC server → **wait** for the reply → **unmarshal** (deserialize) the return code/values → return to the caller |
| **Server stub** | Unpack the message (function ID + args) → call the actual function → package the results into a reply → send it back |
- Server concurrency: usually a **thread pool** handles requests in parallel (needs locks/synchronization).

### Run-time library
| Issue | Approach |
|---|---|
| **Naming** | Hostname + port number (DNS for names) |
| **Transport** | Often built on **UDP** with its own acks/timeouts (TCP would duplicate the reliability work → more messages) |
| **Long-running calls** | Client may time out → server sends an explicit **ack** early; client can periodically ask "are you still working?" |
| **Large arguments** | **Fragmentation** on the sender, **reassembly** on the receiver |
| **Byte ordering** | **Big endian** vs **little endian** → RPC packages pick a format (e.g., Sun's **XDR**) and convert |
| **Synchronous vs asynchronous** | Async RPC returns immediately; the client collects the result later |

## 6. Summary
- Failure is normal; build reliability from **acks**, **timeouts/retries**, and **sequence numbers** (TCP does this). The most common abstraction on top is **RPC**, which hides messaging behind a function call.

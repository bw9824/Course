# Machine-Level Programming III: Procedures; IV: Data (+ Advanced Topics: Buffer Overflow)

> Context: Week 2 built single functions. This week adds the **stack discipline** that makes function calls, recursion and local variables work (Machine Prog III), then shows how arrays, structs and unions are laid out in memory (Machine Prog IV). The last part — memory layout, buffer overflow, code injection, ROP — is the foundation of **Attack Lab (L3, out Sep 15)**. Recitation: Bomb Lab part 2, then Attack Lab and Stacks.

## 1. Procedure Mechanisms
Calling `Q` from `P` needs three things:

| Mechanism | How on x86-64 |
|---|---|
| **Passing control** | `call Q` pushes the return address and jumps; `ret` pops it into `%rip` |
| **Passing data** | first 6 integer/pointer args in `%rdi, %rsi, %rdx, %rcx, %r8, %r9`; more on the stack; return value in `%rax` |
| **Memory management** | allocate locals on entry (`sub $N,%rsp`), free on return (`add $N,%rsp`) |
- These conventions are the **ABI** (System V AMD64). Any compiler must follow them so separately compiled code can call each other.

## 2. The Stack
- Region of memory managed with stack discipline; grows toward **lower** addresses; `%rsp` holds the lowest (top) address.
- `pushq Src`: `%rsp -= 8; M[%rsp] = Src`.   `popq Dest`: `Dest = M[%rsp]; %rsp += 8`.

![CSAPP_W3_stack_frame|750](HW/Picture/CSAPP_W3_stack_frame.png)

### 2.1 Control-flow example
```
0000000000400540 <multstore>:
  400544: callq 400550 <mult2>     # push 0x400549, %rip = 0x400550
  400549: mov   %rax,(%rbx)        # ← execution resumes here
0000000000400550 <mult2>:
  400550: mov   %rdi,%rax
  400557: retq                     # pop 0x400549 into %rip
```
| Step | `%rsp` | `M[%rsp]` | `%rip` |
|---|---|---|---|
| before `call` | 0x120 | — | 0x400544 |
| after `call` | 0x118 | 0x400549 | 0x400550 |
| after `ret` | 0x120 | — | 0x400549 |

## 3. Stack Frames and Local Data
- Each **active** procedure instance has a frame: return info, saved registers, locals, args for its own calls.
- Frames follow LIFO order because procedure lifetimes nest → recursion works naturally.
```c
long call_incr() {
    long v1 = 15213;
    long v2 = incr(&v1, 3000);   // &v1 forces v1 into memory (the stack)
    return v1 + v2;
}
```
```
call_incr:
    subq  $16, %rsp          # allocate frame
    movq  $15213, 8(%rsp)    # v1 on the stack
    movl  $3000, %esi        # arg 2 (movl: upper bits zeroed)
    leaq  8(%rsp), %rdi      # arg 1 = &v1
    call  incr
    addq  8(%rsp), %rax      # v1 + v2
    addq  $16, %rsp          # free frame
    ret
```

## 4. Register Saving Conventions
| Class | Registers | Rule |
|---|---|---|
| **Caller-saved** ("call-clobbered") | `%rax`, args `%rdi %rsi %rdx %rcx %r8 %r9`, `%r10 %r11` | callee may overwrite; caller saves them if it needs them after the call |
| **Callee-saved** | `%rbx %rbp %r12 %r13 %r14 %r15` | callee must restore before `ret` (push at entry, pop at exit) |
| Special | `%rsp` | restored to the original value on return |

### 4.1 Recursion example
```c
long pcount_r(unsigned long x) {
    if (x == 0) return 0;
    return (x & 1) + pcount_r(x >> 1);
}
```
```
pcount_r:
    movl  $0, %eax
    testq %rdi, %rdi
    je    .L6
    pushq %rbx               # callee-saved: will hold x & 1 across the call
    movq  %rdi, %rbx
    andl  $1, %ebx           # rbx = x & 1
    shrq  %rdi               # arg = x >> 1
    call  pcount_r
    addq  %rbx, %rax         # result = (x&1) + rec
    popq  %rbx
.L6:
    rep; ret
```
- Nothing special is needed for recursion: the frame gives each call private storage; register conventions keep calls from clobbering each other.
- **Tail-call optimization** (`-O2`): if the call is the last action (`return f(...)`), the compiler reuses the frame and emits `jmp` instead of `call` → no stack growth.

## 5. Arrays
- `T A[L]`: contiguous `L * sizeof(T)` bytes; `A` can be used as a pointer to element 0 (type `T*`).
- `A[i]` = `*(A + i)`, address `A + i·sizeof(T)` → `movl (%rdi,%rsi,4), %eax` for `int`.

| Declaration | `A[i]` address | `sizeof(A)` |
|---|---|---|
| `char A[12]` | A + i | 12 |
| `int A[5]` | A + 4i | 20 |
| `double *A[3]` | A + 8i | 24 |
```c
void zincr(int z[5]) { for (size_t i = 0; i < 5; i++) z[i]++; }
```
```
    movl $0, %eax          # i = 0
    jmp  .L3
.L4: addl $1, (%rdi,%rax,4)   # z[i]++
    addq $1, %rax
.L3: cmpq $4, %rax
    jbe  .L4               # unsigned i <= 4
    rep; ret
```

### 5.1 Multi-dimensional arrays
![CSAPP_W3_arrays|850](HW/Picture/CSAPP_W3_arrays.png)

- **Nested** `T A[R][C]`: row-major; `&A[i][j] = A + (i·C + j)·sizeof(T)`. Compiler computes `i·C` with `lea`.
- **Multi-level** (array of pointers): each row can live anywhere and have its own length; costs an extra memory read.
- Fixed `N×N` matrices: compiler uses constant multiply. Variable-size (C99 VLA `int a[n][n]`) needs a real `imul`.

## 6. Structures and Alignment
- Fields are laid out in declaration order; the compiler never reorders them.
- **Alignment rule (x86-64)**: a K-byte primitive must start at an address that is a multiple of K. The whole struct is aligned to its largest K, and padded at the end to a multiple of K (so arrays of structs stay aligned).

![CSAPP_W3_struct_align|850](HW/Picture/CSAPP_W3_struct_align.png)

> 💡 Save space by declaring **larger fields first**. `offsetof(struct S, field)` gives a field's offset.

### 6.1 Linked-list example
```c
struct rec { int a[4]; size_t i; struct rec *next; };    // a: 0, i: 16, next: 24
void set_val(struct rec *r, int val) {
    while (r) { size_t i = r->i; r->a[i] = val; r = r->next; }
}
```
```
.L11:
    movq  16(%rdi), %rax       # i = r->i
    movl  %esi, (%rdi,%rax,4)  # r->a[i] = val
    movq  24(%rdi), %rdi       # r = r->next
    testq %rdi, %rdi
    jne   .L11
```

### 6.2 Unions
- All fields share the **same** storage; size = largest field. Used to view one bit pattern two ways:
```c
typedef union { float f; unsigned u; } bit_float_t;
unsigned float2bit(float f) { bit_float_t a; a.f = f; return a.u; }   // NOT (unsigned) f
```
- Byte order matters when a union mixes `char[8]`, `int[2]`, `long` views (little endian on x86-64).

## 7. Floating Point in x86-64 (brief)
- 16 registers `%xmm0–%xmm15` (128-bit; AVX `%ymm` 256-bit). Float args in `%xmm0–%xmm7`, return in `%xmm0`. All XMM registers are **caller-saved**.
- `movss/movsd`, `addss/addsd`, `cvttsd2si` (double → int, truncate), `ucomisd` (compare; sets CF/ZF/PF).

## 8. Memory Layout
![CSAPP_W3_mem_layout|650](HW/Picture/CSAPP_W3_mem_layout.png)

## 9. Buffer Overflow
```c
void echo() {
    char buf[4];      /* way too small! */
    gets(buf);        /* no length check */
    puts(buf);
}
```
![CSAPP_W3_buffer_overflow|850](HW/Picture/CSAPP_W3_buffer_overflow.png)
- Unsafe libc functions: `gets`, `strcpy`, `strcat`, `scanf("%s")`, `sprintf`. Safe versions take a length: `fgets`, `strncpy`/`strlcpy`, `scanf("%10s")`, `snprintf`.
- Famous exploits: the 1988 **Internet worm** (`fingerd` → `gets`), many IM / web server bugs. Still the #1 class of security bugs in C/C++.

### 9.1 Code-injection attack
1. Input string = **exploit code** + padding + **address of buf** (overwrites the return address).
2. When the function returns, `ret` jumps into the injected code on the stack.

### 9.2 Defenses
| Defense | Idea | Stops |
|---|---|---|
| Safe code | bounded functions | the bug itself |
| **ASLR** (stack randomization) | random stack offset each run → attacker can't guess buf's address | absolute-address injection |
| **NX** (non-executable stack) | page permission bit: stack is not executable | running injected code |
| **Stack canary** (`-fstack-protector`) | random value between buf and return address, checked before `ret` (`xor %fs:0x28, %rax; jne __stack_chk_fail`) | overwriting the return address |

### 9.3 Return-Oriented Programming
![CSAPP_W3_rop|850](HW/Picture/CSAPP_W3_rop.png)
- Defeats ASLR (code segment is not randomized without PIE) **and** NX (no new code is executed).
- A **gadget** is a byte sequence ending in `0xc3` (`ret`). It may sit in the middle of another instruction: e.g. `movl $0xc78948d4, (%rdi)` contains `48 89 c7` = `movq %rax, %rdi` followed by `c3`.
- Attack Lab phases 4–5 build a gadget chain from the provided "gadget farm".

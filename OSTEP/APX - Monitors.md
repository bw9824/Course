# Monitors (Deprecated)

> Context: Appendix D. Around the time semaphores appeared, Brinch Hansen and Hoare proposed **monitors**: a language-level concurrency construct, popular with object-oriented programming. A monitor is a class where **only one thread can be active inside at a time** (an implicit lock). Modern relevance: **Mesa semantics**, the "use `while`" rule, and Java's `synchronized` all come from here.

## 1. A Monitor (Fig D.1)
```cpp
monitor class account {
private:
    int balance = 0;
public:
    void deposit(int amount) {
        balance = balance + amount;
    }
    void withdraw(int amount) {
        balance = balance - amount;
    }
};
```
- No explicit locks: the monitor acquires a lock on **method entry** and releases it on **exit**.

## 2. What the Compiler Effectively Builds (Fig D.2)
```cpp
class account {
private:
    int balance = 0;
    pthread_mutex_t monitor;
public:
    void deposit(int amount) {
        pthread_mutex_lock(&monitor);
        balance = balance + amount;
        pthread_mutex_unlock(&monitor);
    }
    void withdraw(int amount) {
        pthread_mutex_lock(&monitor);
        balance = balance - amount;
        pthread_mutex_unlock(&monitor);
    }
};
```

## 3. Why Bother with Monitors?
- Object-oriented programming was rising; monitors fit concurrency into OOP — each object protects its own data.
- Removes "forgot to lock / unlock" bugs.

## 4. More Than Automatic Locking: Condition Variables (Fig D.3)
```cpp
monitor class BoundedBuffer {
private:
    int buffer[MAX];
    int fill, use;
    int fullEntries = 0;
    cond_t empty;
    cond_t full;
public:
    void produce(int element) {
        if (fullEntries == MAX)      // line P0
            wait(&empty);            // line P1
        buffer[fill] = element;      // line P2
        fill = (fill + 1) % MAX;     // line P3
        fullEntries++;               // line P4
        signal(&full);               // line P5
    }
    int consume() {
        if (fullEntries == 0)        // line C0
            wait(&full);             // line C1
        int tmp = buffer[use];       // line C2
        use = (use + 1) % MAX;       // line C3
        fullEntries--;               // line C4
        signal(&empty);              // line C5
        return tmp;                  // line C6
    }
};
```
- `wait()` releases the monitor and sleeps; `fullEntries` is the **state** the CVs are paired with.
- This `if` version is correct only under **Hoare semantics**.

## 5. Where Theory Meets Practice: Hoare vs Mesa
![OSTEP_APX_hoare_vs_mesa|750](Picture/OSTEP_APX_hoare_vs_mesa.png)
| | Hoare semantics | Mesa semantics |
|---|---|---|
| On `signal()` | Signaler **immediately** hands the monitor to the woken thread | Woken thread is moved to the **ready** queue; signaler keeps running |
| Guarantee | Condition is still true when the waiter runs | Condition may have changed before the waiter runs |
| Waiting code | `if` is OK | Must use **`while`** |
| Used by | Theory | Mesa (Xerox PARC) — and virtually every real system (pthreads, Java) |

> 💡 **Theory vs practice** (old saying): "In theory, there is no difference between theory and practice. In practice, there is."

## 6. Oh Oh, A Race (Figs D.4–D.6)
- Mesa semantics + `if`: consumer C1 waits on `full`; producer adds an item and signals → C1 becomes **ready**; consumer **C2** runs first and takes the item; C1 then continues at line C2 → reads an **empty** buffer.
- Fix (Fig D.5): change `if` to **`while`** at P0 and C0 → the woken thread rechecks. Safe under **both** semantics.

## 7. Other Uses of Monitors
- **Memory allocator** (Fig D.7): `allocate(size)` waits while `available < size`; `free()` signals — but a single signal may wake the wrong waiter → use **broadcast** (wake all). Cost: the **thundering herd** of needless wakeups.
- **Semaphore as a monitor** (Fig D.8): a monitor with a value, `wait()` (while value ≤ 0, wait; value--) and `post()` (value++; signal).

## 8. Monitors in the Real World
- C++ (Fig D.9): a class with a `pthread_mutex_t` locked/unlocked in each public method plus `pthread_cond_t` members — exactly the hand-written lock + CV code of CH28–30.
- **Java** (Fig D.10):
```java
public class SynchronizedCounter {
    private int c = 0;
    public synchronized void increment() { c++; }
    public synchronized void decrement() { c--; }
    public synchronized int value()      { return c; }
}
```
- `synchronized` methods acquire the object's monitor lock. Original Java had only **one condition variable per object** (`wait()`, `notify()`, `notifyAll()`) → `notifyAll()` was often needed. Later Java added an explicit **`Condition`** class (multiple CVs per lock).

> 💡 Monitors themselves are mostly historical now, but they explain **why** we always write `while (condition) wait(...)`.

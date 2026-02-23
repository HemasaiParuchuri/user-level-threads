# User-Level Threads Library with Preemptive Scheduling

This project implements a user-level threading library in C using a many-to-one threading model. The library manages multiple user-level threads within a single process and provides preemptive scheduling without relying on kernel-level thread support.

The implementation focuses on efficient context switching, signal-based preemption, and scheduler design.

---

## Project Overview
The library supports multiple concurrent user-level threads that execute on a single kernel thread. Since the kernel is unaware of these threads, all scheduling decisions are handled entirely in user space.

Key goals of the project include:
- Implementing user-level thread creation and management
- Supporting preemptive scheduling
- Comparing different scheduling policies

---

## Features
- User-level thread creation and termination
- Context switching using execution contexts
- Preemptive scheduling using timer signals
- Multiple scheduling policies:
  - Round-robin scheduler
  - Lottery scheduler (proportional-share scheduling)
- Thread state management (ready, running, completed)

---

## Scheduling Policies

### Round-Robin Scheduler
Threads are scheduled in a cyclic order, each receiving a fixed time slice. If a thread does not voluntarily yield, it is preempted when its time slice expires and another ready thread is scheduled.

### Lottery Scheduler
Each thread is assigned a number of lottery tickets. At each scheduling decision, a random ticket is drawn, and the thread holding the winning ticket is selected to run. This approach enables proportional-share scheduling and flexible resource allocation.

---

## Experiments and Evaluation
The project includes performance experiments to evaluate scheduler behavior. One proportional-share scheduling experiment was reconstructed to observe how CPU time distribution varies under the lottery scheduler compared to round-robin scheduling.

Performance results and graphs are included in the `experiments/` directory.

---

## Implementation Details
- Language: C
- Context management: `getcontext`, `setcontext`, `makecontext`, `swapcontext`
- Preemption: interval timers and signal handlers
- Scheduling decisions performed entirely in user space

---

## Build and Run
The project is designed to compile and run on a UNIX-based system.

```bash
make
./uthreads

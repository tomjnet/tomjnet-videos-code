# Inside the CPU: Interrupts and Timers Lab

Runnable code from the [Inside the CPU: Interrupts and Timers Lab](https://www.youtube.com/@TomJNet) video series: the IRQ path, APIC routing, MSI and MSI-X, interrupt affinity, the kernel tick, TSC and HPET, clock_gettime, busy polling and tail latency.
One folder per episode, one complete C++20 program per idea shown on the slides, and next to each one its C17 twin (`NN_name.c` beside `NN_name.cpp`) that teaches the same idea in plain C, plus the shell scripts that run the Linux tools of the episode.

| Name | Description | Folder |
|---|---|---|
| Hardware Interrupts in 5 Minutes: From Device to Handler | Episode 1 of the Interrupts and Timers Lab, the Inside the CPU playlist about how a CPU reacts to devices, keeps time and accumulates jitter. In five minutes we follow one hardware interrupt from the device to its handler: the device raises an IRQ, the interrupt controller turns it into a vector, the CPU finishes the current instruction, saves its state, indexes the interrupt descriptor table and jumps to the handler. Then why the handler runs in interrupt context and cannot sleep, how Linux splits the work into a top half and deferred work (softirq or threaded IRQ), what an interrupt storm is, and why all of it is latency your thread never planned for. In the lab we watch /proc/interrupts change under network and storage traffic and read it from C++. The IRQ path and the top half timeline are animated. | `01-interrupts-lab-hardware-interrupts-in-5-minutes` |
| APIC and Interrupt Routing in 7 Minutes | Episode 2 of the Interrupts and Timers Lab. With many CPUs in the machine, which one answers when a device raises an interrupt? The APIC decides. We meet the local APIC that lives in every logical CPU (APIC ID, local timer, IPIs, in service and pending vectors, EOI), the I/O APIC with one redirection table entry per pin (vector, destination, mask, trigger mode), the vector space from 32 to 255 and its priority classes, and the modern x2APIC mode. A small C++ model routes source pins to CPUs and prints every delivery, and a short script finds the APIC on your own Linux machine. The routing and the full path from a PCIe device to a logical CPU are animated. The model is a teaching model: user space never programs a real APIC. | `02-interrupts-lab-apic-interrupt-routing-in-7-minutes` |
| MSI and MSI-X in 7 Minutes: Interrupts as Messages | Episode 3 of the Interrupts and Timers Lab. Modern PCIe devices do not pull an interrupt pin: they write a small data value to a special memory address, and that write is the interrupt. We start with the legacy pins that share lines and need the I/O APIC, see how MSI turns an interrupt into a memory write where the address picks the CPU and the data picks the vector, and how MSI-X adds a table of up to 2048 vectors, each with its own address, data, mask bit and pending bit. That table is what lets a network card or an NVMe drive use one vector per queue per core. Then we model the table in C++ and find the real one on Linux with lspci and /proc/interrupts. The pin against message picture and the queue to core mapping are animated. | `03-interrupts-lab-msi-and-msi-x-in-7-minutes` |
| Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ | Episode 4 of the Interrupts and Timers Lab. Every IRQ on Linux carries a CPU mask, and that mask decides which core gets interrupted when a device wants attention. In eight minutes: how to read the hex mask in smp_affinity and its list twin smp_affinity_list, why effective_affinity is usually a single CPU on x86, a small C++ program that lists every IRQ with its allowed and effective CPUs, the root only writes that move an IRQ, a second program that proves the move by showing which column of /proc/interrupts grows, how irqbalance undoes your work and how to keep it off the application CPUs, why managed IRQs refuse the write, and why the IRQ belongs on the NUMA node of its device. The IRQ move and the NUMA picture are animated. | `04-interrupts-lab-interrupt-affinity-in-8-minutes` |
| Timer Interrupts and the Kernel Tick in 7 Minutes | The one interrupt you cannot move to another core: the timer. What the Linux kernel tick is, how often it fires (CONFIG_HZ, 250 or 1000 times per second), the three jobs it does on every busy core, and why a latency critical thread sees it as noise in the tail. Then one shot high resolution timers (hrtimers) against the timer wheel, and tickless operation in two levels: NO_HZ_IDLE, which stops the tick on idle cores, and nohz_full, which stops it on a core that runs a single task. In the lab we find the tick rate of our own kernel, read the LOC row of /proc/interrupts twice and compare an idle second against a second with a spinning thread. The path of a tick and the tickless timelines are animated. | `05-interrupts-lab-timer-interrupts-kernel-tick-in-7-minutes` |
| TSC, HPET and Hardware Time Sources in 8 Minutes | When your program asks what time it is, which piece of hardware answers? Episode 6 of the Interrupts and Timers Lab follows a timestamp from steady_clock and clock_gettime through the vDSO down to the counter the Linux kernel picked as its clocksource. We compare the timestamp counter inside every core (rdtsc, tens of cycles) with the HPET and the ACPI PM timer on the chipset (about a microsecond per read), see what the constant_tsc and nonstop_tsc flags promise, and how the clocksource watchdog can demote a bad TSC and quietly make every timestamp many times slower. In the lab we read the active clocksource from the shell and from C++, model the multiply and shift that turns cycles into nanoseconds, and measure the cost of back to back timestamps. All numbers are typical orders of magnitude: run the samples and read your own. | `06-interrupts-lab-tsc-hpet-time-sources-in-8-minutes` |
| clock_gettime in 8 Minutes: Measuring Short Events Correctly | Episode 7 of the Interrupts and Timers Lab. How to time code on Linux without fooling yourself: which clock to pass to clock_gettime (CLOCK_REALTIME can jump, CLOCK_MONOTONIC never goes back, CLOCK_MONOTONIC_RAW ignores NTP), why the call is a plain function call thanks to the vDSO and not a system call, why a resolution of 1 ns does not mean you can time 1 ns, and how to measure an event that is shorter than the clock read itself: the wrong way with one read pair per event, and the right way with batching, overhead subtraction and the minimum and median of many samples. The vDSO path and the batching timeline are animated. All numbers are typical orders of magnitude: run the samples and read your own. | `07-interrupts-lab-clock-gettime-short-events-in-8-minutes` |
| Interrupts vs Busy Polling in 8 Minutes | How should a thread wait for an event? Episode 8 of the Interrupts and Timers Lab compares the two classic answers. Sleep and wake, the interrupt way: a condition variable or a blocking read, a system call to notify, a scheduler wakeup, a C-state exit and a cold cache, typically tens of microseconds, with zero CPU while idle. Busy polling: a spin on an atomic flag that answers in tens of nanoseconds and keeps one core at 100 percent. Then the hybrid that real systems use: spin for a short budget, then block. We build the three consumers in C++20, send 2000 events in bursts, and read p50, p99 and CPU time for each one. The timelines and the hybrid are animated. | `08-interrupts-lab-interrupts-vs-busy-polling-in-8-minutes` |
| Jitter and Tail Latency: A Measurement Lab in 10 Minutes | The last episode of the Interrupts and Timers Lab is a measurement lab. Why an average hides the shape of latency, what jitter and tail latency really are, how to compute p50, p99 and p99.9 from raw samples, why a latency histogram needs logarithmic buckets, and where the outliers come from: device IRQs, the timer tick, migrations, power states and SMIs. Then we write a wakeup latency loop in the style of cyclictest, add a warm up, print an ASCII histogram, and apply the before and after method: change one thing (IRQ affinity or thread pinning), measure again, and compare distributions instead of averages. The numbers on the slides are typical orders of magnitude; run the samples on real Linux hardware and read your own. | `09-interrupts-lab-jitter-tail-latency-in-10-minutes` |

## The lab

- C++20 with `g++` on Ubuntu 24.04, x86 64 hardware. WSL Ubuntu is fine for writing and running most samples.
- Take timings on real Linux hardware: a virtual machine shares cores and hides the counters `perf` reads, and WSL shows no real PCIe devices, IRQs or NUMA nodes.
- Linux system calls sit inside `#if defined(__linux__)`. On Windows the programs still build and run, and print what the Linux branch would show.
- Every timing program prints its own numbers for the machine it runs on and never fails because of them. A call the system refuses (no root, one NUMA node, a filesystem without direct I/O) prints why and moves on.
- Hardware a program cannot touch is a small C++ model with deterministic output: read it, run it, change it.

## Build and run

Ubuntu or WSL Ubuntu:

```bash
sudo apt update
sudo apt install build-essential make linux-tools-common linux-tools-generic
```

Every folder has the same Makefile, for both languages. It picks the compilers by operating system: MSVC on Windows (run from a Developer Command Prompt), g++ and gcc on Linux, clang++ and clang on macOS.

```bash
cd 07-interrupts-lab-clock-gettime-short-events-in-8-minutes
make STD=c++20          # build everything
make run STD=c++20      # build and run every sample
make cpp STD=c++20      # only the C++ samples
make c                  # only the C samples (C17; make CSTD=c11 to change)
make run-NN_name_c      # one C sample: NN_name.c builds NN_name_c
make clean
```

The C samples build with `gcc -std=c17 -Wall -Wextra -pedantic -O2 -pthread` on Linux and MinGW, and with `cl /std:c17 /experimental:c11atomics /W4` on Windows. They use C11 `<threads.h>` and `<stdatomic.h>`; MinGW has no `<threads.h>`, so the files that start threads carry a ten line mapping onto pthreads.

The `.sh` scripts need Linux; some commands in them need `sudo` or real hardware and say so.

## License

MIT

# Inside the CPU: Cache and NUMA Lab

Runnable code from the [Inside the CPU: Cache and NUMA Lab](https://www.youtube.com/@TomJNet) video series: the memory wall, the cache hierarchy, cache lines, MESI, false sharing, TLBs and huge pages, NUMA placement and pinning.
One folder per episode, one complete C++20 program per idea shown on the slides, and next to each one its C17 twin (`NN_name.c` beside `NN_name.cpp`) that teaches the same idea in plain C, plus the shell scripts that run the Linux tools of the episode.

| Name | Description | Folder |
|---|---|---|
| Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes | Episode 1 of the Cache and NUMA Lab. A core at 3 GHz finishes a cycle in about a third of a nanosecond, and DRAM needs about 100 nanoseconds to answer one request: that gap is the memory wall, and it is why clock frequency tells you so little about real programs. In six minutes we separate latency from bandwidth, place registers, L1, L2, L3, DRAM and remote NUMA memory in one hierarchy with typical sizes and latencies, define cache hit, cache miss and working set, and then run a pointer chasing benchmark in C++20 over buffers of 16 KiB, 256 KiB, 4 MiB and 64 MiB that prints nanoseconds per hop, so every cache level shows up as a step. The roadmap of the playlist, the hierarchy and the latency staircase are animated. All numbers on the slides are typical orders of magnitude: run the samples and read your own. | `01-cache-numa-lab-why-memory-is-slower-in-6-minutes` |
| L1, L2 and L3 in 7 Minutes: The Cache Hierarchy | Episode 2 of the Cache and NUMA Lab. The previous episode showed the memory wall as steps in a pointer chasing benchmark; this one opens the levels behind those steps. Which caches belong to one core and which are shared, why L1 is split into an instruction cache and a data cache, what sets and ways are and how associativity turns into conflict misses, replayed on a tiny C++ cache model. Then the lab: read the cache layout of your own machine with lscpu -C and the Linux sysfs files, read the same files from C++, and compare sequential against random reads over the same 64 MiB. All sizes and latencies are typical orders of magnitude, not measurements: run the samples and read your own numbers. | `02-cache-numa-lab-l1-l2-l3-hierarchy-in-7-minutes` |
| Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops | Episode 3 of the Cache and NUMA Lab. The cache never loads a single byte: it loads a 64 byte cache line, and that one fact explains why two loops with the same arithmetic can differ several times in speed. We see why the hardware moves lines, what spatial and temporal locality mean, then walk a 2048 by 2048 matrix by rows and by columns, sweep the stride over a 64 MiB array until the cost per touched element bends at the line size, meet the hardware prefetcher and its limits, and check alignment so one object costs one line. The cache line, the matrix walk, the stride curve and the prefetcher are animated. Numbers in the video are typical orders of magnitude: run the samples and read your own. | `03-cache-numa-lab-cache-lines-and-locality-in-7-minutes` |
| Cache Coherence and MESI in 8 Minutes: How Cores Share Data | Episode 4 of the Cache and NUMA Lab. Every core has its own private cache, so the same cache line can exist in two places at once. This video shows how the hardware keeps those copies coherent with the MESI protocol: the four states (Modified, Exclusive, Shared, Invalid), why a write needs ownership of the line, what an invalidation and a read for ownership cost, and how the store buffer hides the wait. Then the lab: MESI as a small state machine in portable C++ that replays a trace and counts invalidations, and two real threads that hammer one shared std::atomic counter against two threads with private, cache line aligned counters. The states and the line bouncing between cores are animated. | `04-cache-numa-lab-cache-coherence-mesi-in-8-minutes` |
| False Sharing in 7 Minutes: When Independent Threads Collide | Episode 5 of the Cache and NUMA Lab. Two threads that share no data in the source code can still slow each other down in the hardware, because the cache keeps coherence per 64 byte line and not per variable. We follow one line that holds two counters as it bounces between two cores on every write, print the size and the address distance of two adjacent std::atomic counters, benchmark them with two threads, and then give each counter its own line with alignas(64). The sample prints the throughput ratio and the per batch tail (p50, p99, p99.9 and max) of both layouts, and a lab script shows how perf c2c points at the guilty line on real Linux hardware. The line bouncing and the fix are animated. All numbers in the video are typical orders of magnitude: run the samples and read your own. | `05-cache-numa-lab-false-sharing-in-7-minutes` |
| TLBs, Page Walks and Huge Pages in 8 Minutes | Episode 6 of the Cache and NUMA Lab. Every address your program uses is virtual, and the CPU must translate it before any cache or memory access completes. This video splits a 48 bit address into its four page table indexes and its offset, follows the four level page walk that a TLB miss costs, computes the translation reach of a TLB (entries times page size), and then measures a random access workload over 256 MiB with normal 4 KiB pages against transparent huge pages requested with madvise. It closes with the costs of huge pages and the rule for low latency code: pay early, never on the hot path. The address split and the page walk are animated. | `06-cache-numa-lab-tlb-page-walks-huge-pages-in-8-minutes` |
| NUMA Topology and Memory Placement in 9 Minutes | On a server with two sockets, not all RAM is at the same distance from your core. Episode 7 of the Cache and NUMA Lab reads the topology of a machine (sockets, NUMA nodes, cores and the distance table), explains why remote memory crosses the inter socket link and typically costs 1.3 to 2 times a local access, and shows first touch: the rule that places each page on the node of the thread that writes it first. In the lab we read the node folders of sysfs from C++, reproduce the classic bug where main initializes a buffer that workers on another socket then read remotely, fix it by initializing where we compute, and use numactl to compare a local run against a forced remote run. The topology and the first touch placement are animated. | `07-cache-numa-lab-numa-topology-memory-placement-in-9-minutes` |
| CPU Pinning and a Complete Latency Experiment | The last episode of the Cache and NUMA Lab puts the whole playlist into one program. Why the Linux scheduler moves a thread and what a migration costs (a cold L1 and L2, and remote memory on another socket), how to pin a thread with sched_setaffinity, why you allocate and first touch the memory after pinning, and how to build a repeatable latency experiment: warm up, 100000 iterations timed one by one, every sample kept, then p50, p99, p99.9 and max instead of the mean. We compare a pinned run against an unpinned one, read the two histograms, and confirm the cause with perf stat counting cycles, cache-misses and migrations. The migration, the recipe, the percentiles and the histograms are animated. Every number on the slides is a typical order of magnitude: run the samples on real Linux hardware and read your own. | `08-cache-numa-lab-cpu-pinning-latency-experiment-in-10-minutes` |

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
cd 05-cache-numa-lab-false-sharing-in-7-minutes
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

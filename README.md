# TomJNet Videos Code

All the runnable code from the playlists of the [TomJNet YouTube channel](https://www.youtube.com/@TomJNet), collected in one repository.

Every top level folder is one playlist, and inside it every numbered folder is one episode: the programs shown on the slides as complete, buildable files (C++20, C17, CUDA or NASM), plus the shell scripts that run the tools used in the video. Each playlist folder has its own README with the build requirements and a longer description of every episode.

The playlists are listed in series order, from the first playlist (Modern C++ Deep Dives) to the most recent one (Inside the CPU: NVIDIA CUDA Lab).

## Playlists

| # | Playlist | Episodes | Folder |
|---|---|---|---|
| 1 | [Modern C++ Deep Dives](#1-modern-c-deep-dives) | 14 | [`Modern-Cpp-Deep-Dives`](Modern-Cpp-Deep-Dives/) |
| 2 | [Inside the CPU: x86 Assembly Lab](#2-inside-the-cpu-x86-assembly-lab) | 9 | [`Inside-the-CPU-x86-Assembly-Lab`](Inside-the-CPU-x86-Assembly-Lab/) |
| 3 | [Inside the CPU: Low Latency C++ Lab](#3-inside-the-cpu-low-latency-c-lab) | 9 | [`Inside-the-CPU-Low-Latency-Cpp-Lab`](Inside-the-CPU-Low-Latency-Cpp-Lab/) |
| 4 | [Inside the CPU: Memory Lab](#4-inside-the-cpu-memory-lab) | 10 | [`Inside-the-CPU-Memory-Lab`](Inside-the-CPU-Memory-Lab/) |
| 5 | [Inside the CPU: Storage and Disk Lab](#5-inside-the-cpu-storage-and-disk-lab) | 10 | [`Inside-the-CPU-Storage-and-Disk-Lab`](Inside-the-CPU-Storage-and-Disk-Lab/) |
| 6 | [Inside the CPU: Networking and NIC Lab](#6-inside-the-cpu-networking-and-nic-lab) | 10 | [`Inside-the-CPU-Networking-and-NIC-Lab`](Inside-the-CPU-Networking-and-NIC-Lab/) |
| 7 | [Inside the CPU: Cache and NUMA Lab](#7-inside-the-cpu-cache-and-numa-lab) | 8 | [`Inside-the-CPU-Cache-and-NUMA-Lab`](Inside-the-CPU-Cache-and-NUMA-Lab/) |
| 8 | [Inside the CPU: Scheduler and CPU Affinity Lab](#8-inside-the-cpu-scheduler-and-cpu-affinity-lab) | 10 | [`Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/) |
| 9 | [Inside the CPU: Interrupts and Timers Lab](#9-inside-the-cpu-interrupts-and-timers-lab) | 9 | [`Inside-the-CPU-Interrupts-and-Timers-Lab`](Inside-the-CPU-Interrupts-and-Timers-Lab/) |
| 10 | [Inside the CPU: PCIe and DMA Lab](#10-inside-the-cpu-pcie-and-dma-lab) | 9 | [`Inside-the-CPU-PCIe-and-DMA-Lab`](Inside-the-CPU-PCIe-and-DMA-Lab/) |
| 11 | [Inside the CPU: GPU and Accelerator Lab](#11-inside-the-cpu-gpu-and-accelerator-lab) | 10 | [`Inside-the-CPU-GPU-and-Accelerator-Lab`](Inside-the-CPU-GPU-and-Accelerator-Lab/) |
| 12 | [Inside the CPU: GPU Architecture Lab](#12-inside-the-cpu-gpu-architecture-lab) | 12 | [`Inside-the-CPU-GPU-Architecture-Lab`](Inside-the-CPU-GPU-Architecture-Lab/) |
| 13 | [Inside the CPU: NVIDIA CUDA Lab](#13-inside-the-cpu-nvidia-cuda-lab) | 12 | [`Inside-the-CPU-NVIDIA-CUDA-Lab`](Inside-the-CPU-NVIDIA-CUDA-Lab/) |

## 1. Modern C++ Deep Dives

Folder: [`Modern-Cpp-Deep-Dives`](Modern-Cpp-Deep-Dives/).

| # | Episode | Folder |
|---|---|---|
| 01 | C++ Data Structures: Time and Space Complexity from C++98 to C++26 | [`01-big-O`](Modern-Cpp-Deep-Dives/01-big-O/) |
| 02 | C Array and std::array in 10 Minutes: Big-O, Decay and Bounds | [`02-cpp-carray-and-std-array-in-10-minutes`](Modern-Cpp-Deep-Dives/02-cpp-carray-and-std-array-in-10-minutes/) |
| 03 | std::vector in 10 Minutes: Big-O, Growth and Memory Layout | [`03-cpp-std-vector-in-10-minutes`](Modern-Cpp-Deep-Dives/03-cpp-std-vector-in-10-minutes/) |
| 04 | std::deque in 10 Minutes: Big-O, Blocks and Memory Layout | [`04-cpp-std-deque-in-10-minutes`](Modern-Cpp-Deep-Dives/04-cpp-std-deque-in-10-minutes/) |
| 05 | std::string in 10 Minutes: Big-O, SSO and Memory Layout | [`05-cpp-std-string-in-10-minutes`](Modern-Cpp-Deep-Dives/05-cpp-std-string-in-10-minutes/) |
| 06 | std::list in 10 Minutes: Big-O, Nodes and Memory Layout | [`06-cpp-std-list-in-10-minutes`](Modern-Cpp-Deep-Dives/06-cpp-std-list-in-10-minutes/) |
| 07 | std::set in 10 Minutes: Big-O, Red-Black Trees and Ordered Lookup | [`07-cpp-std-set-in-10-minutes`](Modern-Cpp-Deep-Dives/07-cpp-std-set-in-10-minutes/) |
| 08 | std::map in 10 Minutes: Big-O, Red-Black Tree and Memory Layout | [`08-cpp-std-map-in-10-minutes`](Modern-Cpp-Deep-Dives/08-cpp-std-map-in-10-minutes/) |
| 09 | std::unordered_map in 10 Minutes: Hashing, Buckets and Big-O | [`09-cpp-std-unordered_map-in-10-minutes`](Modern-Cpp-Deep-Dives/09-cpp-std-unordered_map-in-10-minutes/) |
| 10 | std::unordered_set in 10 Minutes: Hashing, Buckets and Big-O | [`10-cpp-std-unordered_set-in-10-minutes`](Modern-Cpp-Deep-Dives/10-cpp-std-unordered_set-in-10-minutes/) |
| 11 | std::priority_queue in 10 Minutes: Big-O, Heaps and Memory Layout | [`11-cpp-std-priority_queue-in-10-minutes`](Modern-Cpp-Deep-Dives/11-cpp-std-priority_queue-in-10-minutes/) |
| 12 | std::stack in 10 Minutes: Big-O, Adapters and LIFO | [`12-cpp-std-stack-in-10-minutes`](Modern-Cpp-Deep-Dives/12-cpp-std-stack-in-10-minutes/) |
| 13 | std::queue in 10 Minutes: Adapter, Big-O and Backends | [`13-cpp-std-queue-in-10-minutes`](Modern-Cpp-Deep-Dives/13-cpp-std-queue-in-10-minutes/) |
| 14 | std::multiset, std::multimap, equal_range in 10 Minutes: Big-O, Duplicates and Groups | [`14-cpp-std-multiset-multimap-equal_range-in-10-minutes`](Modern-Cpp-Deep-Dives/14-cpp-std-multiset-multimap-equal_range-in-10-minutes/) |

## 2. Inside the CPU: x86 Assembly Lab

Folder: [`Inside-the-CPU-x86-Assembly-Lab`](Inside-the-CPU-x86-Assembly-Lab/).

| # | Episode | Folder |
|---|---|---|
| 01 | Assembly Language in 5 Minutes: From Machine Code to Modern CPUs | [`01-x86-assembly-history-in-5-minutes`](Inside-the-CPU-x86-Assembly-Lab/01-x86-assembly-history-in-5-minutes/) |
| 02 | Build an x86 Assembly Lab in 10 Minutes: NASM + QEMU | [`02-x86-assembly-lab-nasm-qemu-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/02-x86-assembly-lab-nasm-qemu-in-10-minutes/) |
| 03 | My First Bare Metal x86 Program: Hello TomJNET Community | [`03-x86-first-bare-metal-program-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/03-x86-first-bare-metal-program-in-10-minutes/) |
| 04 | Registers, Memory and the Stack in 10 Minutes | [`04-x86-registers-memory-stack-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/04-x86-registers-memory-stack-in-10-minutes/) |
| 05 | Loops, Conditions and Functions in x86 Assembly | [`05-x86-loops-conditions-functions-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/05-x86-loops-conditions-functions-in-10-minutes/) |
| 06 | Build a C Style Array in Assembly: Data Structures + Big O | [`06-x86-c-style-array-in-assembly-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/06-x86-c-style-array-in-assembly-in-10-minutes/) |
| 07 | Build a Dynamic Array or C++ vector in Assembly: Data Structures + Big O | [`07-x86-dynamic-array-vector-in-assembly-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/07-x86-dynamic-array-vector-in-assembly-in-10-minutes/) |
| 08 | Build a Queue in Assembly: Data Structures + Big O | [`08-x86-queue-in-assembly-in-10-minutes`](Inside-the-CPU-x86-Assembly-Lab/08-x86-queue-in-assembly-in-10-minutes/) |
| 09 | Inside the CPU: What We Built in x86 Assembly | [`09-x86-assembly-series-summary-in-3-minutes`](Inside-the-CPU-x86-Assembly-Lab/09-x86-assembly-series-summary-in-3-minutes/) |

## 3. Inside the CPU: Low Latency C++ Lab

Folder: [`Inside-the-CPU-Low-Latency-Cpp-Lab`](Inside-the-CPU-Low-Latency-Cpp-Lab/).

| # | Episode | Folder |
|---|---|---|
| 01 | Low Latency C++ in 5 Minutes: What It Is and Why It Matters | [`01-low-latency-cpp-what-and-why-in-5-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/01-low-latency-cpp-what-and-why-in-5-minutes/) |
| 02 | Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump | [`02-low-latency-cpp-lab-gcc-clang-perf-objdump-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/02-low-latency-cpp-lab-gcc-clang-perf-objdump-in-10-minutes/) |
| 03 | My First C++ Performance Benchmark: Measure Before You Optimize | [`03-low-latency-cpp-first-benchmark-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/03-low-latency-cpp-first-benchmark-in-10-minutes/) |
| 04 | Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly | [`04-low-latency-cpp-read-compiler-output-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/04-low-latency-cpp-read-compiler-output-in-10-minutes/) |
| 05 | Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins | [`05-low-latency-cpp-cache-memory-latency-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/05-low-latency-cpp-cache-memory-latency-in-10-minutes/) |
| 06 | Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive | [`06-low-latency-cpp-branch-prediction-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/06-low-latency-cpp-branch-prediction-in-10-minutes/) |
| 07 | Why std::vector Is So Fast: Data Structures for Low Latency C++ | [`07-low-latency-cpp-why-std-vector-is-fast-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/07-low-latency-cpp-why-std-vector-is-fast-in-10-minutes/) |
| 08 | Build a Ring Buffer in C++: Low Latency Queue Basics | [`08-low-latency-cpp-ring-buffer-in-10-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/08-low-latency-cpp-ring-buffer-in-10-minutes/) |
| 09 | Inside the CPU: What We Built in Low Latency C++ | [`09-low-latency-cpp-series-summary-in-3-minutes`](Inside-the-CPU-Low-Latency-Cpp-Lab/09-low-latency-cpp-series-summary-in-3-minutes/) |

## 4. Inside the CPU: Memory Lab

Folder: [`Inside-the-CPU-Memory-Lab`](Inside-the-CPU-Memory-Lab/). Topics: addresses and pointers, stack and heap, virtual memory, page tables, caches, alignment and a small allocator.

| # | Episode | Folder |
|---|---|---|
| 01 | Computer Memory in 5 Minutes: From Registers to RAM | [`01-memory-lab-registers-to-ram-in-5-minutes`](Inside-the-CPU-Memory-Lab/01-memory-lab-registers-to-ram-in-5-minutes/) |
| 02 | Memory Addresses and Pointers: What Is Really Stored? | [`02-memory-lab-addresses-and-pointers-in-10-minutes`](Inside-the-CPU-Memory-Lab/02-memory-lab-addresses-and-pointers-in-10-minutes/) |
| 03 | Stack vs Heap: Where Does Your Data Actually Live? | [`03-memory-lab-stack-vs-heap-in-10-minutes`](Inside-the-CPU-Memory-Lab/03-memory-lab-stack-vs-heap-in-10-minutes/) |
| 04 | Virtual Memory in 10 Minutes: How Every Process Gets Its Own Memory | [`04-memory-lab-virtual-memory-in-10-minutes`](Inside-the-CPU-Memory-Lab/04-memory-lab-virtual-memory-in-10-minutes/) |
| 05 | Pages and Page Tables: How Virtual Addresses Reach RAM | [`05-memory-lab-pages-and-page-tables-in-10-minutes`](Inside-the-CPU-Memory-Lab/05-memory-lab-pages-and-page-tables-in-10-minutes/) |
| 06 | CPU Cache Explained: L1, L2, L3 and Cache Lines | [`06-memory-lab-cpu-cache-l1-l2-l3-in-10-minutes`](Inside-the-CPU-Memory-Lab/06-memory-lab-cpu-cache-l1-l2-l3-in-10-minutes/) |
| 07 | Memory Alignment and Locality: Why Data Layout Matters | [`07-memory-lab-alignment-and-locality-in-10-minutes`](Inside-the-CPU-Memory-Lab/07-memory-lab-alignment-and-locality-in-10-minutes/) |
| 08 | Build a Simple Memory Allocator: Understanding malloc and new | [`08-memory-lab-simple-allocator-in-10-minutes`](Inside-the-CPU-Memory-Lab/08-memory-lab-simple-allocator-in-10-minutes/) |
| 09 | Memory Performance: Cache Misses, False Sharing and NUMA | [`09-memory-lab-cache-misses-false-sharing-numa-in-10-minutes`](Inside-the-CPU-Memory-Lab/09-memory-lab-cache-misses-false-sharing-numa-in-10-minutes/) |
| 10 | Inside the CPU: What We Learned About Memory | [`10-memory-lab-series-summary-in-3-minutes`](Inside-the-CPU-Memory-Lab/10-memory-lab-series-summary-in-3-minutes/) |

## 5. Inside the CPU: Storage and Disk Lab

Folder: [`Inside-the-CPU-Storage-and-Disk-Lab`](Inside-the-CPU-Storage-and-Disk-Lab/). Topics: blocks and sectors, filesystems, the read and write system calls, the page cache, SSD and NVMe internals, direct I/O and storage benchmarks.

| # | Episode | Folder |
|---|---|---|
| 01 | Computer Storage in 5 Minutes: HDD, SSD and NVMe | [`01-storage-lab-hdd-ssd-nvme-in-5-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/01-storage-lab-hdd-ssd-nvme-in-5-minutes/) |
| 02 | Blocks, Sectors and Pages: How Storage Is Organized | [`02-storage-lab-blocks-sectors-pages-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/02-storage-lab-blocks-sectors-pages-in-10-minutes/) |
| 03 | How Filesystems Work: From File Name to Disk Blocks | [`03-storage-lab-how-filesystems-work-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/03-storage-lab-how-filesystems-work-in-10-minutes/) |
| 04 | Read and Write in C++: What Happens Behind the System Call | [`04-storage-lab-read-write-system-calls-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/04-storage-lab-read-write-system-calls-in-10-minutes/) |
| 05 | Linux Page Cache: Why Disk I/O Often Never Touches the Disk Immediately | [`05-storage-lab-linux-page-cache-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/05-storage-lab-linux-page-cache-in-10-minutes/) |
| 06 | Inside an SSD: NAND, Pages, Blocks and the Flash Translation Layer | [`06-storage-lab-inside-an-ssd-nand-ftl-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/06-storage-lab-inside-an-ssd-nand-ftl-in-10-minutes/) |
| 07 | Inside NVMe: Submission Queues, Completion Queues and PCIe | [`07-storage-lab-inside-nvme-queues-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/07-storage-lab-inside-nvme-queues-in-10-minutes/) |
| 08 | Buffered I/O vs Direct I/O: How Low Latency Storage Works | [`08-storage-lab-buffered-vs-direct-io-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/08-storage-lab-buffered-vs-direct-io-in-10-minutes/) |
| 09 | Storage Performance: IOPS, Throughput, Latency and Queue Depth | [`09-storage-lab-iops-throughput-latency-queue-depth-in-10-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/09-storage-lab-iops-throughput-latency-queue-depth-in-10-minutes/) |
| 10 | Inside the CPU: What We Learned About Storage | [`10-storage-lab-series-summary-in-3-minutes`](Inside-the-CPU-Storage-and-Disk-Lab/10-storage-lab-series-summary-in-3-minutes/) |

## 6. Inside the CPU: Networking and NIC Lab

Folder: [`Inside-the-CPU-Networking-and-NIC-Lab`](Inside-the-CPU-Networking-and-NIC-Lab/). Topics: Ethernet, IP, TCP and UDP, sockets, the Linux network stack, NIC descriptor rings, polling and kernel bypass.

| # | Episode | Folder |
|---|---|---|
| 01 | Computer Networking in 5 Minutes: How Data Moves Between Machines | [`01-network-lab-how-data-moves-in-5-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/01-network-lab-how-data-moves-in-5-minutes/) |
| 02 | Ethernet Frames in 10 Minutes: MAC Addresses, Headers and Payloads | [`02-network-lab-ethernet-frames-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/02-network-lab-ethernet-frames-in-10-minutes/) |
| 03 | IP, TCP and UDP: What Actually Happens to a Packet | [`03-network-lab-ip-tcp-udp-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/03-network-lab-ip-tcp-udp-in-10-minutes/) |
| 04 | Sockets in C++: Your First Network Program | [`04-network-lab-sockets-in-cpp-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/04-network-lab-sockets-in-cpp-in-10-minutes/) |
| 05 | Inside the Linux Network Stack: From Socket to NIC | [`05-network-lab-linux-network-stack-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/05-network-lab-linux-network-stack-in-10-minutes/) |
| 06 | How a NIC Works: RX, TX, DMA and Interrupts | [`06-network-lab-how-a-nic-works-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/06-network-lab-how-a-nic-works-in-10-minutes/) |
| 07 | NIC Ring Buffers and Descriptor Queues Explained | [`07-network-lab-nic-ring-buffers-descriptor-queues-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/07-network-lab-nic-ring-buffers-descriptor-queues-in-10-minutes/) |
| 08 | Polling vs Interrupts: Why Low Latency Systems Poll | [`08-network-lab-polling-vs-interrupts-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/08-network-lab-polling-vs-interrupts-in-10-minutes/) |
| 09 | Kernel Bypass: DPDK, AF_XDP and Low Latency Networking | [`09-network-lab-kernel-bypass-dpdk-af-xdp-in-10-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/09-network-lab-kernel-bypass-dpdk-af-xdp-in-10-minutes/) |
| 10 | Inside the CPU: What We Learned About Networking and NICs | [`10-network-lab-series-summary-in-3-minutes`](Inside-the-CPU-Networking-and-NIC-Lab/10-network-lab-series-summary-in-3-minutes/) |

## 7. Inside the CPU: Cache and NUMA Lab

Folder: [`Inside-the-CPU-Cache-and-NUMA-Lab`](Inside-the-CPU-Cache-and-NUMA-Lab/). Topics: the memory wall, the cache hierarchy, cache lines, MESI, false sharing, TLBs and huge pages, NUMA placement and pinning.

| # | Episode | Folder |
|---|---|---|
| 01 | Why Memory Is Slower Than Your CPU: The Memory Wall in 6 Minutes | [`01-cache-numa-lab-why-memory-is-slower-in-6-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/01-cache-numa-lab-why-memory-is-slower-in-6-minutes/) |
| 02 | L1, L2 and L3 in 7 Minutes: The Cache Hierarchy | [`02-cache-numa-lab-l1-l2-l3-hierarchy-in-7-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/02-cache-numa-lab-l1-l2-l3-hierarchy-in-7-minutes/) |
| 03 | Cache Lines and Locality in 7 Minutes: Write Cache Friendly Loops | [`03-cache-numa-lab-cache-lines-and-locality-in-7-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/03-cache-numa-lab-cache-lines-and-locality-in-7-minutes/) |
| 04 | Cache Coherence and MESI in 8 Minutes: How Cores Share Data | [`04-cache-numa-lab-cache-coherence-mesi-in-8-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/04-cache-numa-lab-cache-coherence-mesi-in-8-minutes/) |
| 05 | False Sharing in 7 Minutes: When Independent Threads Collide | [`05-cache-numa-lab-false-sharing-in-7-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/05-cache-numa-lab-false-sharing-in-7-minutes/) |
| 06 | TLBs, Page Walks and Huge Pages in 8 Minutes | [`06-cache-numa-lab-tlb-page-walks-huge-pages-in-8-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/06-cache-numa-lab-tlb-page-walks-huge-pages-in-8-minutes/) |
| 07 | NUMA Topology and Memory Placement in 9 Minutes | [`07-cache-numa-lab-numa-topology-memory-placement-in-9-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/07-cache-numa-lab-numa-topology-memory-placement-in-9-minutes/) |
| 08 | CPU Pinning and a Complete Latency Experiment | [`08-cache-numa-lab-cpu-pinning-latency-experiment-in-10-minutes`](Inside-the-CPU-Cache-and-NUMA-Lab/08-cache-numa-lab-cpu-pinning-latency-experiment-in-10-minutes/) |

## 8. Inside the CPU: Scheduler and CPU Affinity Lab

Folder: [`Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/). Topics: the Linux scheduler, context switches, migration, taskset and sched_setaffinity, real time priorities, core isolation, IRQ affinity and jitter.

| # | Episode | Folder |
|---|---|---|
| 01 | The Linux Scheduler in 5 Minutes: Who Runs Next? | [`01-scheduler-lab-linux-scheduler-in-5-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/01-scheduler-lab-linux-scheduler-in-5-minutes/) |
| 02 | Context Switches in 7 Minutes: The Hidden Cost | [`02-scheduler-lab-context-switches-in-7-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/02-scheduler-lab-context-switches-in-7-minutes/) |
| 03 | CPU Migration and Cache Warmth in 7 Minutes | [`03-scheduler-lab-cpu-migration-cache-warmth-in-7-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/03-scheduler-lab-cpu-migration-cache-warmth-in-7-minutes/) |
| 04 | Pinning with taskset in 6 Minutes: One Process, One Core | [`04-scheduler-lab-pinning-with-taskset-in-6-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/04-scheduler-lab-pinning-with-taskset-in-6-minutes/) |
| 05 | CPU Affinity in Code: sched_setaffinity in 8 Minutes | [`05-scheduler-lab-sched-setaffinity-in-8-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/05-scheduler-lab-sched-setaffinity-in-8-minutes/) |
| 06 | Priorities, Real Time Classes and Preemption in 9 Minutes | [`06-scheduler-lab-priorities-real-time-preemption-in-9-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/06-scheduler-lab-priorities-real-time-preemption-in-9-minutes/) |
| 07 | Core Isolation in 9 Minutes: isolcpus and nohz_full | [`07-scheduler-lab-core-isolation-isolcpus-nohz-full-in-9-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/07-scheduler-lab-core-isolation-isolcpus-nohz-full-in-9-minutes/) |
| 08 | IRQ Affinity and Core Hygiene in 8 Minutes | [`08-scheduler-lab-irq-affinity-core-hygiene-in-8-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/08-scheduler-lab-irq-affinity-core-hygiene-in-8-minutes/) |
| 09 | Measure Scheduler Jitter in 9 Minutes: Wakeup Latency and Tails | [`09-scheduler-lab-measure-scheduler-jitter-in-9-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/09-scheduler-lab-measure-scheduler-jitter-in-9-minutes/) |
| 10 | A Repeatable Low Latency Core Recipe in 10 Minutes | [`10-scheduler-lab-low-latency-core-recipe-in-10-minutes`](Inside-the-CPU-Scheduler-and-CPU-Affinity-Lab/10-scheduler-lab-low-latency-core-recipe-in-10-minutes/) |

## 9. Inside the CPU: Interrupts and Timers Lab

Folder: [`Inside-the-CPU-Interrupts-and-Timers-Lab`](Inside-the-CPU-Interrupts-and-Timers-Lab/). Topics: the IRQ path, APIC routing, MSI and MSI-X, interrupt affinity, the kernel tick, TSC and HPET, clock_gettime, busy polling and tail latency.

| # | Episode | Folder |
|---|---|---|
| 01 | Hardware Interrupts in 5 Minutes: From Device to Handler | [`01-interrupts-lab-hardware-interrupts-in-5-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/01-interrupts-lab-hardware-interrupts-in-5-minutes/) |
| 02 | APIC and Interrupt Routing in 7 Minutes | [`02-interrupts-lab-apic-interrupt-routing-in-7-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/02-interrupts-lab-apic-interrupt-routing-in-7-minutes/) |
| 03 | MSI and MSI-X in 7 Minutes: Interrupts as Messages | [`03-interrupts-lab-msi-and-msi-x-in-7-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/03-interrupts-lab-msi-and-msi-x-in-7-minutes/) |
| 04 | Interrupt Affinity in 8 Minutes: Choose Which CPU Takes the IRQ | [`04-interrupts-lab-interrupt-affinity-in-8-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/04-interrupts-lab-interrupt-affinity-in-8-minutes/) |
| 05 | Timer Interrupts and the Kernel Tick in 7 Minutes | [`05-interrupts-lab-timer-interrupts-kernel-tick-in-7-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/05-interrupts-lab-timer-interrupts-kernel-tick-in-7-minutes/) |
| 06 | TSC, HPET and Hardware Time Sources in 8 Minutes | [`06-interrupts-lab-tsc-hpet-time-sources-in-8-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/06-interrupts-lab-tsc-hpet-time-sources-in-8-minutes/) |
| 07 | clock_gettime in 8 Minutes: Measuring Short Events Correctly | [`07-interrupts-lab-clock-gettime-short-events-in-8-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/07-interrupts-lab-clock-gettime-short-events-in-8-minutes/) |
| 08 | Interrupts vs Busy Polling in 8 Minutes | [`08-interrupts-lab-interrupts-vs-busy-polling-in-8-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/08-interrupts-lab-interrupts-vs-busy-polling-in-8-minutes/) |
| 09 | Jitter and Tail Latency: A Measurement Lab in 10 Minutes | [`09-interrupts-lab-jitter-tail-latency-in-10-minutes`](Inside-the-CPU-Interrupts-and-Timers-Lab/09-interrupts-lab-jitter-tail-latency-in-10-minutes/) |

## 10. Inside the CPU: PCIe and DMA Lab

Folder: [`Inside-the-CPU-PCIe-and-DMA-Lab`](Inside-the-CPU-PCIe-and-DMA-Lab/). Topics: PCIe topology, lanes and link width, configuration space, BARs and MMIO, DMA and descriptor rings, the IOMMU, MSI-X queues and NUMA locality.

| # | Episode | Folder |
|---|---|---|
| 01 | PCIe in 5 Minutes: How Devices Reach the CPU | [`01-pcie-lab-pcie-in-5-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/01-pcie-lab-pcie-in-5-minutes/) |
| 02 | PCIe Lanes, Generations and Link Width in 7 Minutes | [`02-pcie-lab-lanes-generations-link-width-in-7-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/02-pcie-lab-lanes-generations-link-width-in-7-minutes/) |
| 03 | PCIe Enumeration and Configuration Space in 7 Minutes | [`03-pcie-lab-enumeration-configuration-space-in-7-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/03-pcie-lab-enumeration-configuration-space-in-7-minutes/) |
| 04 | BARs and MMIO in 8 Minutes: Talking to a Device | [`04-pcie-lab-bars-and-mmio-in-8-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/04-pcie-lab-bars-and-mmio-in-8-minutes/) |
| 05 | DMA in 8 Minutes: Devices Move Data Themselves | [`05-pcie-lab-dma-in-8-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/05-pcie-lab-dma-in-8-minutes/) |
| 06 | IOMMU in 8 Minutes: Translation and Isolation for Devices | [`06-pcie-lab-iommu-in-8-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/06-pcie-lab-iommu-in-8-minutes/) |
| 07 | MSI, MSI-X and Device Queues in 8 Minutes | [`07-pcie-lab-msi-msi-x-device-queues-in-8-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/07-pcie-lab-msi-msi-x-device-queues-in-8-minutes/) |
| 08 | NUMA Aware PCIe in 9 Minutes: NICs, NVMe and GPUs | [`08-pcie-lab-numa-aware-pcie-in-9-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/08-pcie-lab-numa-aware-pcie-in-9-minutes/) |
| 09 | Build an End to End Low Latency I/O Map in 10 Minutes | [`09-pcie-lab-end-to-end-io-map-in-10-minutes`](Inside-the-CPU-PCIe-and-DMA-Lab/09-pcie-lab-end-to-end-io-map-in-10-minutes/) |

## 11. Inside the CPU: GPU and Accelerator Lab

Folder: [`Inside-the-CPU-GPU-and-Accelerator-Lab`](Inside-the-CPU-GPU-and-Accelerator-Lab/). Topics: GPUs, FPGAs, SmartNICs, DPUs and TPUs as system accelerators, the cost of offload, latency against throughput, placement and device selection.

| # | Episode | Folder |
|---|---|---|
| 01 | Accelerators in 5 Minutes: Why the CPU Asks for Help | [`01-accelerator-lab-accelerators-in-5-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/01-accelerator-lab-accelerators-in-5-minutes/) |
| 02 | GPU, FPGA, SmartNIC, DPU or TPU? Device Classes in 9 Minutes | [`02-accelerator-lab-gpu-fpga-smartnic-dpu-tpu-in-9-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/02-accelerator-lab-gpu-fpga-smartnic-dpu-tpu-in-9-minutes/) |
| 03 | GPUs as System Accelerators in 7 Minutes | [`03-accelerator-lab-gpus-as-system-accelerators-in-7-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/03-accelerator-lab-gpus-as-system-accelerators-in-7-minutes/) |
| 04 | FPGAs in 8 Minutes: Pipelines and Deterministic Latency | [`04-accelerator-lab-fpgas-deterministic-latency-in-8-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/04-accelerator-lab-fpgas-deterministic-latency-in-8-minutes/) |
| 05 | SmartNICs and DPUs in 8 Minutes: Moving Infrastructure Off the CPU | [`05-accelerator-lab-smartnics-and-dpus-in-8-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/05-accelerator-lab-smartnics-and-dpus-in-8-minutes/) |
| 06 | TPUs and AI Accelerators in 7 Minutes | [`06-accelerator-lab-tpus-ai-accelerators-in-7-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/06-accelerator-lab-tpus-ai-accelerators-in-7-minutes/) |
| 07 | PCIe, DMA and the Cost of Offload in 9 Minutes | [`07-accelerator-lab-pcie-dma-cost-of-offload-in-9-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/07-accelerator-lab-pcie-dma-cost-of-offload-in-9-minutes/) |
| 08 | Latency vs Throughput in 8 Minutes: The Accelerator Trap | [`08-accelerator-lab-latency-vs-throughput-in-8-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/08-accelerator-lab-latency-vs-throughput-in-8-minutes/) |
| 09 | NUMA, Topology and Heterogeneous Placement in 8 Minutes | [`09-accelerator-lab-numa-topology-placement-in-8-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/09-accelerator-lab-numa-topology-placement-in-8-minutes/) |
| 10 | Choose an Accelerator in 10 Minutes: The Final Design Lab | [`10-accelerator-lab-choose-an-accelerator-in-10-minutes`](Inside-the-CPU-GPU-and-Accelerator-Lab/10-accelerator-lab-choose-an-accelerator-in-10-minutes/) |

## 12. Inside the CPU: GPU Architecture Lab

Folder: [`Inside-the-CPU-GPU-Architecture-Lab`](Inside-the-CPU-GPU-Architecture-Lab/). Topics: SIMD and SIMT, compute units, warps and wavefronts, registers and shared memory, caches and VRAM, scheduling, occupancy, divergence and coalescing.

| # | Episode | Folder |
|---|---|---|
| 01 | CPU vs GPU in 5 Minutes: Latency Against Throughput | [`01-gpu-arch-lab-cpu-vs-gpu-in-5-minutes`](Inside-the-CPU-GPU-Architecture-Lab/01-gpu-arch-lab-cpu-vs-gpu-in-5-minutes/) |
| 02 | SIMD, SIMT and Parallel Execution in 7 Minutes | [`02-gpu-arch-lab-simd-simt-in-7-minutes`](Inside-the-CPU-GPU-Architecture-Lab/02-gpu-arch-lab-simd-simt-in-7-minutes/) |
| 03 | GPU Cores, SMs and Compute Units in 8 Minutes | [`03-gpu-arch-lab-cores-sms-compute-units-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/03-gpu-arch-lab-cores-sms-compute-units-in-8-minutes/) |
| 04 | Warps, Wavefronts and Work Groups in 8 Minutes | [`04-gpu-arch-lab-warps-wavefronts-work-groups-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/04-gpu-arch-lab-warps-wavefronts-work-groups-in-8-minutes/) |
| 05 | GPU Registers and Shared Memory in 8 Minutes | [`05-gpu-arch-lab-registers-shared-local-memory-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/05-gpu-arch-lab-registers-shared-local-memory-in-8-minutes/) |
| 06 | GPU Caches and VRAM in 8 Minutes | [`06-gpu-arch-lab-gpu-caches-and-vram-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/06-gpu-arch-lab-gpu-caches-and-vram-in-8-minutes/) |
| 07 | GPU Scheduling and Latency Hiding in 8 Minutes | [`07-gpu-arch-lab-scheduling-latency-hiding-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/07-gpu-arch-lab-scheduling-latency-hiding-in-8-minutes/) |
| 08 | GPU Occupancy in 8 Minutes: Useful Metric, Not the Goal | [`08-gpu-arch-lab-occupancy-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/08-gpu-arch-lab-occupancy-in-8-minutes/) |
| 09 | Branch Divergence in 7 Minutes: When GPU Threads Disagree | [`09-gpu-arch-lab-branch-divergence-in-7-minutes`](Inside-the-CPU-GPU-Architecture-Lab/09-gpu-arch-lab-branch-divergence-in-7-minutes/) |
| 10 | Memory Coalescing in 8 Minutes: Fewer, Bigger Transactions | [`10-gpu-arch-lab-memory-coalescing-in-8-minutes`](Inside-the-CPU-GPU-Architecture-Lab/10-gpu-arch-lab-memory-coalescing-in-8-minutes/) |
| 11 | PCIe and the GPU Boundary in 7 Minutes | [`11-gpu-arch-lab-pcie-gpu-boundary-in-7-minutes`](Inside-the-CPU-GPU-Architecture-Lab/11-gpu-arch-lab-pcie-gpu-boundary-in-7-minutes/) |
| 12 | Read a GPU Kernel Like Hardware in 10 Minutes | [`12-gpu-arch-lab-read-a-gpu-kernel-like-hardware-in-10-minutes`](Inside-the-CPU-GPU-Architecture-Lab/12-gpu-arch-lab-read-a-gpu-kernel-like-hardware-in-10-minutes/) |

## 13. Inside the CPU: NVIDIA CUDA Lab

Folder: [`Inside-the-CPU-NVIDIA-CUDA-Lab`](Inside-the-CPU-NVIDIA-CUDA-Lab/). Topics: install and verify, the first kernel, grids, blocks and threads, device and unified memory, shared memory and tiling, synchronization, streams, memory coalescing, occupancy, Nsight and an honest CPU against GPU benchmark.

| # | Episode | Folder |
|---|---|---|
| 01 | Install and Verify CUDA in 7 Minutes: Driver, Toolkit and Runtime | [`01-cuda-lab-install-and-verify-cuda-in-7-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/01-cuda-lab-install-and-verify-cuda-in-7-minutes/) |
| 02 | Your First CUDA Kernel in 8 Minutes | [`02-cuda-lab-first-cuda-kernel-in-8-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/02-cuda-lab-first-cuda-kernel-in-8-minutes/) |
| 03 | CUDA Grids, Blocks and Threads in 8 Minutes | [`03-cuda-lab-grids-blocks-threads-in-8-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/03-cuda-lab-grids-blocks-threads-in-8-minutes/) |
| 04 | CUDA Host and Device Memory in 9 Minutes | [`04-cuda-lab-host-and-device-memory-in-9-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/04-cuda-lab-host-and-device-memory-in-9-minutes/) |
| 05 | CUDA Unified Memory in 7 Minutes | [`05-cuda-lab-unified-memory-in-7-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/05-cuda-lab-unified-memory-in-7-minutes/) |
| 06 | CUDA Shared Memory and Tiling in 9 Minutes | [`06-cuda-lab-shared-memory-tiling-in-9-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/06-cuda-lab-shared-memory-tiling-in-9-minutes/) |
| 07 | CUDA Synchronization Without Deadlocks in 8 Minutes | [`07-cuda-lab-synchronization-in-8-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/07-cuda-lab-synchronization-in-8-minutes/) |
| 08 | CUDA Streams and Asynchronous Copies in 10 Minutes | [`08-cuda-lab-streams-async-copies-in-10-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/08-cuda-lab-streams-async-copies-in-10-minutes/) |
| 09 | Memory Coalescing in CUDA in 8 Minutes | [`09-cuda-lab-memory-coalescing-in-8-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/09-cuda-lab-memory-coalescing-in-8-minutes/) |
| 10 | CUDA Occupancy and Launch Configuration in 8 Minutes | [`10-cuda-lab-occupancy-launch-configuration-in-8-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/10-cuda-lab-occupancy-launch-configuration-in-8-minutes/) |
| 11 | Profile CUDA with NVIDIA Nsight in 10 Minutes | [`11-cuda-lab-profile-with-nsight-in-10-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/11-cuda-lab-profile-with-nsight-in-10-minutes/) |
| 12 | CPU vs GPU: An Honest Benchmark in 10 Minutes | [`12-cuda-lab-cpu-vs-gpu-honest-benchmark-in-10-minutes`](Inside-the-CPU-NVIDIA-CUDA-Lab/12-cuda-lab-cpu-vs-gpu-honest-benchmark-in-10-minutes/) |

## Links

- YouTube channel: [youtube.com/@TomJNet](https://www.youtube.com/@TomJNet)

# Inside the CPU: Low Latency C++ Lab

Runnable code from the [Inside the CPU: Low Latency C++ Lab](https://www.youtube.com/@TomJNet) video series.
One folder per episode, one complete C++20 program per idea shown on the slides, plus the shell scripts that inspect it with `perf` and `objdump`. It is the sister series of [Inside the CPU: x86 Assembly Lab](../Inside-the-CPU-x86-Assembly-Lab/): there we wrote the instructions by hand, here we measure what the compiler writes for us.

| Folder | Video |
|---|---|
| `01-low-latency-cpp-what-and-why-in-5-minutes` | Low Latency C++ in 5 Minutes: What It Is and Why It Matters. The slide snippets as full programs. |
| `02-low-latency-cpp-lab-gcc-clang-perf-objdump-in-10-minutes` | Build a Low Latency C++ Lab in 10 Minutes: GCC, Clang, perf, objdump. The slide snippets as full programs, plus the lab scripts. |
| `03-low-latency-cpp-first-benchmark-in-10-minutes` | My First C++ Performance Benchmark: Measure Before You Optimize. The slide snippets as full programs, plus the lab scripts. |
| `04-low-latency-cpp-read-compiler-output-in-10-minutes` | Read Compiler Output in 10 Minutes: C++ to x86 64 Assembly. The slide snippets as full programs, plus the lab scripts. |
| `05-low-latency-cpp-cache-memory-latency-in-10-minutes` | Cache, Memory and Latency in 10 Minutes: Why Data Layout Wins. The slide snippets as full programs, plus the lab scripts. |
| `06-low-latency-cpp-branch-prediction-in-10-minutes` | Branch Prediction in 10 Minutes: Why Some if Statements Are Expensive. The slide snippets as full programs, plus the lab scripts. |
| `07-low-latency-cpp-why-std-vector-is-fast-in-10-minutes` | Why std::vector Is So Fast: Data Structures for Low Latency C++. The slide snippets as full programs, plus the lab scripts. |
| `08-low-latency-cpp-ring-buffer-in-10-minutes` | Build a Ring Buffer in C++: Low Latency Queue Basics. The slide snippets as full programs. |
| `09-low-latency-cpp-series-summary-in-3-minutes` | Inside the CPU: What We Built in Low Latency C++. The slide snippets as full programs. |

## The lab

- C++20 with `g++` and `clang++` on Ubuntu 24.04, x86 64 hardware, Intel syntax for every disassembly.
- Write code anywhere (WSL is fine), take timings on real Linux hardware: a virtual machine shares cores and hides the counters `perf` reads.
- Every timing program prints its own numbers for the machine it runs on and never fails because of them. Run it pinned to one core: `taskset -c 2 ./03_bench`.
- The `.asm` files are typical `g++ -O2 -S -masm=intel` output, trimmed; `inspect.sh` in the same folder regenerates the real one on your compiler.

## Build and run

Ubuntu or WSL Ubuntu:

```bash
sudo apt update
sudo apt install build-essential clang gdb binutils make linux-tools-common linux-tools-generic
```

Every folder has the same Makefile. It picks the compiler by operating system: MSVC on Windows (run from a Developer Command Prompt), g++ on Linux, clang++ on macOS.

```bash
cd 03-low-latency-cpp-first-benchmark-in-10-minutes
make STD=c++20          # build everything
make run STD=c++20      # build and run every sample
make CXX=clang++ STD=c++20
make clean
```

The programs build on Windows too, but `perf`, `taskset` and `objdump` are Linux tools: the `.sh` scripts need Linux.

## License

MIT

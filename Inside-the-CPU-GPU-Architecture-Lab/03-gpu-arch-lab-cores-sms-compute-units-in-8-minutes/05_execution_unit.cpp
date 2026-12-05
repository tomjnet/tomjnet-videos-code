// GPU Cores, SMs and Compute Units in 8 Minutes - slide 5: an execution unit in c++
// Build: make 05_execution_unit
//
// A model, not a driver: a program cannot list the parts inside a GPU, so the two structs describe
// them and the program prints the difference. Every number is a parameter of the model, not a vendor fact.
#include <iostream>

// ---- the slide ----
struct CpuCore {                   // built to finish ONE thread soon
    bool fetch_decode = true;      // its own instruction stream
    bool branch_predictor = true;  // guesses, repairs wrong guesses
    bool out_of_order = true;      // reorders hundreds of instructions
    int  private_cache_kib = 1024; // L1 plus L2, per core
};
struct ExecutionUnit {             // what a GPU "core" count counts
    bool alu = true;               // integer and floating point math
    int  registers = 16;           // the locals of one thread
    bool fetch_decode = false;     // the instruction is issued to it
    bool branch_predictor = false; // no guess: a mask idles the lane
};
// ---- end of the slide ----

static const char* yes_no(bool b) { return b ? "yes" : "no"; }

int main() {
    CpuCore core;
    ExecutionUnit unit;

    std::cout << "feature             CPU core   GPU execution unit\n";
    std::cout << "fetch and decode    " << yes_no(core.fetch_decode) << "        " << yes_no(unit.fetch_decode)
              << "  (the instruction is issued to the group)\n";
    std::cout << "branch predictor    " << yes_no(core.branch_predictor) << "        " << yes_no(unit.branch_predictor)
              << "  (the active mask idles the lane instead)\n";
    std::cout << "out of order        " << yes_no(core.out_of_order) << "        no"
              << "  (the model has no such field at all)\n";
    std::cout << "ALU                 yes        " << yes_no(unit.alu) << "\n";
    std::cout << "private cache KiB   " << core.private_cache_kib << "       0   (caches belong to the compute block)\n";
    std::cout << "registers           (many)     " << unit.registers << "  (a parameter of the model)\n";

    int cpu_control = (core.fetch_decode ? 1 : 0) + (core.branch_predictor ? 1 : 0) + (core.out_of_order ? 1 : 0);
    int gpu_control = (unit.fetch_decode ? 1 : 0) + (unit.branch_predictor ? 1 : 0);
    std::cout << "\ncontrol features: CPU core " << cpu_control << ", GPU execution unit " << gpu_control << "\n";
    std::cout << "a GPU core count counts execution units, so it cannot be compared with a CPU core count\n";
    return (cpu_control == 3 && gpu_control == 0) ? 0 : 1;
}

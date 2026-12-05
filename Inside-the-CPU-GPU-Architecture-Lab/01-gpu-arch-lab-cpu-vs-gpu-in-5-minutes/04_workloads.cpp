// CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 4: three shapes of work
// Build: make 04_workloads
#include <cstdio>

enum class Shape { Serial, TaskParallel, DataParallel };
struct Workload {
    const char* name; Shape shape;
    long items;       // independent pieces of work
    bool branchy;     // control flow depends on the data
};
const Workload jobs[] = {{"parse one request", Shape::Serial, 1, true},
    {"serve 64 requests", Shape::TaskParallel, 64, true},
    {"brighten a 1080p frame", Shape::DataParallel, 2073600, false}};

static const char* shape_name(Shape s) {
    switch (s) {
        case Shape::Serial:       return "serial";
        case Shape::TaskParallel: return "task parallel";
        case Shape::DataParallel: return "data parallel";
    }
    return "unknown";
}

// What the shape means for the hardware: how many units of work can be in flight at the same time,
// and whether they can share one stream of instructions.
static const char* shape_meaning(Shape s) {
    switch (s) {
        case Shape::Serial:       return "a chain: each step needs the result of the previous one";
        case Shape::TaskParallel: return "a few different jobs at the same time, own code path each";
        case Shape::DataParallel: return "the same step on many independent items";
    }
    return "unknown";
}

int main() {
    std::printf("%-24s %-14s %9s %8s\n", "workload", "shape", "items", "branchy");
    for (const Workload& w : jobs)
        std::printf("%-24s %-14s %9ld %8s\n", w.name, shape_name(w.shape), w.items, w.branchy ? "yes" : "no");

    std::printf("\n");
    for (const Workload& w : jobs)
        std::printf("%-14s %s\n", shape_name(w.shape), shape_meaning(w.shape));

    // 1920 x 1080 pixels: where the item count of the frame comes from.
    std::printf("\na 1080p frame has 1920 * 1080 = %ld independent pixels\n", 1920L * 1080L);
    std::printf("next: 05_choose maps each workload to a processor, with a one line reason\n");
    return 0;
}

// CPU vs GPU in 5 Minutes: Latency Against Throughput - slide 5: map each workload to a processor
// Build: make 05_choose
#include <cstdio>

// From slide 4: the description of a workload.
enum class Shape { Serial, TaskParallel, DataParallel };
struct Workload {
    const char* name; Shape shape;
    long items;       // independent pieces of work
    bool branchy;     // control flow depends on the data
};

struct Choice { const char* processor; const char* reason; };
Choice choose(const Workload& w) {
    if (w.shape == Shape::Serial)
        return {"CPU, one core", "a chain of steps: latency helps"};
    if (w.shape == Shape::TaskParallel)
        return {"CPU cores", "different code and branches per task"};
    if (w.items < 160000)         // break even of the slide 3 model
        return {"CPU cores", "copy and launch cost more than the gain"};
    if (w.branchy)
        return {"CPU cores", "threads disagree, execution units idle"};
    return {"GPU", "same step on many items: throughput"};
}

// Seven workloads: the three of slide 4 plus four that exercise every line of choose().
// Add your own row and see if you agree with the answer.
static const Workload table[] = {
    {"parse one request",        Shape::Serial,       1,        true},
    {"walk a linked list",       Shape::Serial,       1,        true},
    {"serve 64 requests",        Shape::TaskParallel, 64,       true},
    {"compile 16 source files",  Shape::TaskParallel, 16,       true},
    {"scale 200 prices",         Shape::DataParallel, 200,      false},
    {"parse 1M log lines",       Shape::DataParallel, 1000000,  true},
    {"brighten a 1080p frame",   Shape::DataParallel, 2073600,  false},
};

static const char* shape_name(Shape s) {
    switch (s) {
        case Shape::Serial:       return "serial";
        case Shape::TaskParallel: return "task parallel";
        case Shape::DataParallel: return "data parallel";
    }
    return "unknown";
}

int main() {
    std::printf("%-25s %-14s %9s %8s   %-14s %s\n", "workload", "shape", "items", "branchy", "processor", "reason");
    int on_gpu = 0;
    for (const Workload& w : table) {
        Choice c = choose(w);
        std::printf("%-25s %-14s %9ld %8s   %-14s %s\n",
                    w.name, shape_name(w.shape), w.items, w.branchy ? "yes" : "no", c.processor, c.reason);
        if (c.processor[0] == 'G') ++on_gpu;
    }
    std::printf("\n%d of %d workloads go to the GPU: large, uniform and independent work only\n",
                on_gpu, static_cast<int>(sizeof(table) / sizeof(table[0])));
    std::printf("the threshold is the break even of the slide 3 model, not a measurement: tune it on your machine\n");
    return 0;
}

// NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 6: the cost of a path
// Build: make 06_path_cost
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

// the graph of slide 5
enum Node { MEM0, CPU0, CPU1, MEM1, SW0, GPU0, NIC0, GPU1, N };
struct Edge { Node a, b; double ns; double gb_s; };
const std::vector<Edge> topo = {
    {CPU0, MEM0,  90, 100},   // local DRAM behind the memory controller
    {CPU1, MEM1,  90, 100},
    {CPU0, CPU1,  60,  20},   // inter socket link: UPI or xGMI
    {CPU0, SW0,  250,  32},   // root port to a PCIe 4.0 x16 switch
    {SW0,  GPU0, 150,  32},
    {SW0,  NIC0, 150,  32},   // GPU0 and NIC0 share one switch
    {CPU1, GPU1, 250,  32},   // a second GPU under the other socket
};

static const char* const kNames[N] = {"MEM0", "CPU0", "CPU1", "MEM1", "SW0", "GPU0", "NIC0", "GPU1"};

struct Path { double ns = 1e18, gb_s = 1e18; };  // sum, narrowest hop
Path path_cost(Node from, Node to) {
    std::vector<Path> best(N);
    best[from].ns = 0;
    for (int round = 0; round < N; ++round)      // O(N * E), tiny here
        for (Edge e : topo)
            for (int dir = 0; dir < 2; ++dir, std::swap(e.a, e.b))
                if (best[e.a].ns + e.ns < best[e.b].ns)
                    best[e.b] = {best[e.a].ns + e.ns,
                                 std::min(best[e.a].gb_s, e.gb_s)};
    return best[to];
}

int main() {
    const std::pair<Node, Node> routes[] = {{NIC0, MEM0}, {NIC0, MEM1}, {NIC0, GPU0}, {NIC0, GPU1},
                                            {GPU0, GPU1}, {MEM0, MEM1}, {CPU0, MEM1}};
    std::printf("%-6s %-6s %10s %20s\n", "from", "to", "sum ns", "narrowest GB per s");
    for (const auto& route : routes) {
        const Path p = path_cost(route.first, route.second);
        std::printf("%-6s %-6s %10.0f %20.0f\n", kNames[route.first], kNames[route.second], p.ns, p.gb_s);
    }
    std::printf("\nevery route that crosses CPU0 to CPU1 inherits the 20 GB per second of the socket link\n");

    // A route costs the same in both directions: the check that makes the program fail if the model breaks.
    int bad = 0;
    for (int a = 0; a < N; ++a)
        for (int b = 0; b < N; ++b) {
            const Path ab = path_cost(static_cast<Node>(a), static_cast<Node>(b));
            const Path ba = path_cost(static_cast<Node>(b), static_cast<Node>(a));
            if (ab.ns != ba.ns || ab.gb_s != ba.gb_s) ++bad;
        }
    std::printf("symmetry check over %d pairs: %s\n", N * N, bad == 0 ? "ok" : "FAILED");
    return bad == 0 ? 0 : 1;
}

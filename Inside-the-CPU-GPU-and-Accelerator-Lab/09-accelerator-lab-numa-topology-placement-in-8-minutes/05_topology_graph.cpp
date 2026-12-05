// NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 5: the topology as a graph
// Build: make 05_topology_graph
#include <cstddef>
#include <cstdio>
#include <vector>

enum Node { MEM0, CPU0, CPU1, MEM1, SW0, GPU0, NIC0, GPU1, N };
struct Edge { Node a, b; double ns; double gb_s; };
// typical costs per hop: edit them, they are not measurements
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

int main() {
    std::printf("dual socket host: %d nodes, %zu edges (typical costs, not measurements)\n\n",
                static_cast<int>(N), topo.size());
    std::printf("%-6s %-6s %10s %12s\n", "from", "to", "hop ns", "GB per s");
    for (const Edge& e : topo)
        std::printf("%-6s %-6s %10.0f %12.0f\n", kNames[e.a], kNames[e.b], e.ns, e.gb_s);

    // Who is connected to what: a device has exactly one way up, the sockets have one link between them.
    std::printf("\nneighbours per node:\n");
    for (int n = 0; n < N; ++n) {
        std::printf("  %-5s:", kNames[n]);
        for (const Edge& e : topo) {
            if (e.a == n) std::printf(" %s", kNames[e.b]);
            if (e.b == n) std::printf(" %s", kNames[e.a]);
        }
        std::printf("\n");
    }

    // N nodes joined by N - 1 edges with no cycle: a tree, so there is one route between any two nodes.
    const Edge* narrowest = &topo.front();
    for (const Edge& e : topo)
        if (e.gb_s < narrowest->gb_s) narrowest = &e;
    std::printf("\n%zu edges for %d nodes: a tree, one route between any two nodes\n",
                topo.size(), static_cast<int>(N));
    std::printf("narrowest edge: %s to %s at %.0f GB per second, the inter socket link\n",
                kNames[narrowest->a], kNames[narrowest->b], narrowest->gb_s);
    return topo.size() == static_cast<std::size_t>(N) - 1 ? 0 : 1;
}

// NUMA, Topology and Heterogeneous Placement in 8 Minutes - slide 7: local, remote and device to device
// Build: make 07_compare_paths
#include <algorithm>
#include <cstdio>
#include <utility>
#include <vector>

// the graph of slide 5 and the path cost of slide 6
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

// one transfer: hop latency plus bytes over the narrowest hop
double transfer_us(Node from, Node to, double bytes = 1 << 20) {
    Path p = path_cost(from, to);
    return p.ns / 1e3 + bytes / (p.gb_s * 1e9) * 1e6;
}

static void report(double bytes, const char* size_name) {
    const double local  = transfer_us(NIC0, MEM0, bytes);
    const double remote = transfer_us(NIC0, MEM1, bytes);
    const double p2p    = transfer_us(NIC0, GPU0, bytes);
    const double bounce = transfer_us(NIC0, MEM0, bytes) + transfer_us(MEM0, GPU0, bytes);
    const double worst  = transfer_us(NIC0, MEM1, bytes) + transfer_us(MEM1, GPU0, bytes);
    std::printf("\n%s leaving NIC0 (model, typical costs):\n", size_name);
    std::printf("  %-36s %10.2f us\n", "local: NIC0 to MEM0", local);
    std::printf("  %-36s %10.2f us  %.2fx local\n", "remote: NIC0 to MEM1", remote, remote / local);
    std::printf("  %-36s %10.2f us\n", "peer to peer: NIC0 to GPU0", p2p);
    std::printf("  %-36s %10.2f us  %.2fx p2p\n", "bounce: NIC0, MEM0, GPU0", bounce, bounce / p2p);
    std::printf("  %-36s %10.2f us  %.2fx p2p\n", "bounce on the wrong node: via MEM1", worst, worst / p2p);
}

int main() {
    double local  = transfer_us(NIC0, MEM0);   // stays on socket 0
    double remote = transfer_us(NIC0, MEM1);   // crosses the socket link
    double p2p    = transfer_us(NIC0, GPU0);   // one switch, no host RAM
    double bounce = transfer_us(NIC0, MEM0) + transfer_us(MEM0, GPU0);
    double worst  = transfer_us(NIC0, MEM1) + transfer_us(MEM1, GPU0);

    std::printf("1 MiB: local %.1f us, remote %.1f us, p2p %.1f us, bounce %.1f us, worst %.1f us\n",
                local, remote, p2p, bounce, worst);

    report(64.0, "64 bytes, the hop count decides,");
    report(1024.0 * 1024.0, "1 MiB, the narrowest link decides,");
    report(64.0 * 1024.0 * 1024.0, "64 MiB, bandwidth only,");

    // peer to peer is only a win under one switch: GPU0 to GPU1 crosses two root complexes and the socket link
    std::printf("\nGPU0 to GPU1, different sockets, 1 MiB: %.1f us against %.1f us under one switch\n",
                transfer_us(GPU0, GPU1), p2p);
    std::printf("real hardware is often worse than this model across sockets, or refuses peer to peer there\n");

    // the model must keep the order the slide claims
    return (p2p <= local && local < remote && remote < bounce && bounce < worst) ? 0 : 1;
}

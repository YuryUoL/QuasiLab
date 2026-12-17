#include "quasilab/graph/Generators.h"
#include <vector>
#include <stdexcept>

namespace QuasiLab::Graph::Generators {

Graph makeCycle(std::size_t n) {
    if (n < 3) throw std::invalid_argument("Cycle graph must have at least 3 vertices.");
    Graph g(n);
    for (VertexId i = 0; i < n; ++i) {
        g.addEdge(i, static_cast<VertexId>((i + 1) % n));
    }
    return g;
}

Graph makePath(std::size_t n) {
    if (n == 0) return Graph(0);
    Graph g(n);
    for (VertexId i = 0; i + 1 < n; ++i) {
        g.addEdge(i, static_cast<VertexId>(i + 1));
    }
    return g;
}

Graph makeComplete(std::size_t n) {
    Graph g(n);
    for (VertexId i = 0; i < n; ++i) {
        for (VertexId j = i + 1; j < n; ++j) {
            g.addEdge(i, j);
        }
    }
    return g;
}

Graph makeCompleteBipartite(std::size_t n1, std::size_t n2) {
    Graph g(n1 + n2);
    for (VertexId i = 0; i < n1; ++i) {
        for (VertexId j = 0; j < n2; ++j) {
            g.addEdge(i, static_cast<VertexId>(n1 + j));
        }
    }
    return g;
}

Graph makePetersen() {
    Graph g(10);
    for (VertexId i = 0; i < 5; ++i) {
        g.addEdge(i, (i + 1) % 5);
    }
    g.addEdge(5, 7);
    g.addEdge(7, 9);
    g.addEdge(9, 6);
    g.addEdge(6, 8);
    g.addEdge(8, 5);
    for (VertexId i = 0; i < 5; ++i) {
        g.addEdge(i, i + 5);
    }
    return g;
}

Graph makeJohnson(std::size_t n, std::size_t k) {
    if (k > n) throw std::invalid_argument("k cannot be larger than n for Johnson graph J(n, k).");
    if (k == 0) return Graph(1);

    std::vector<std::vector<std::size_t>> subsets;
    std::vector<std::size_t> current(k);

    auto generateSubsets = [&](auto& self, std::size_t start, std::size_t depth) -> void {
        if (depth == k) {
            subsets.push_back(current);
            return;
        }
        for (std::size_t i = start; i < n; ++i) {
            current[depth] = i;
            self(self, i + 1, depth + 1);
        }
    };
    generateSubsets(generateSubsets, 0, 0);

    const std::size_t numVerts = subsets.size();
    Graph g(numVerts);

    for (std::size_t i = 0; i < numVerts; ++i) {
        for (std::size_t j = i + 1; j < numVerts; ++j) {
            std::size_t intersectionSize = 0;
            std::size_t a = 0, b = 0;
            while (a < k && b < k) {
                if (subsets[i][a] == subsets[j][b]) {
                    ++intersectionSize;
                    ++a;
                    ++b;
                } else if (subsets[i][a] < subsets[j][b]) {
                    ++a;
                } else {
                    ++b;
                }
            }
            if (intersectionSize == k - 1) {
                g.addEdge(static_cast<VertexId>(i), static_cast<VertexId>(j));
            }
        }
    }
    return g;
}

} // namespace QuasiLab::Graph::Generators
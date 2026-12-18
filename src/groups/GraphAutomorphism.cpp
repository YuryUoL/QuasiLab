#include "quasilab/groups/GraphAutomorphism.h"
#include "quasilab/graph/Graph.h"

#include <format>

namespace QuasiLab::Groups
{

AutomorphismCheckResult verifyGraphAutomorphism(
    const Graph::Graph& graph,
    const Image& permutation)
{
    const std::size_t n = graph.numVertices();
    std::string error;
    if (!isValidPermutation(permutation, n, &error)) {
        return {.valid = false, .reason = "not a valid permutation on the graph vertex set: " + error};
    }

    for (std::size_t v = 0; v < n; ++v) {
        const Graph::VertexId image = permutation[v];
        if (graph.degree(static_cast<Graph::VertexId>(v)) != graph.degree(image)) {
            return {
                .valid = false,
                .reason = std::format("degree not preserved at vertex {}: deg({}) != deg({})",
                                      v, graph.degree(static_cast<Graph::VertexId>(v)),
                                      graph.degree(image))
            };
        }
    }

    for (std::size_t v = 0; v < n; ++v) {
        const Graph::VertexId image = permutation[v];
        if (graph.color(static_cast<Graph::VertexId>(v)) != graph.color(image)) {
            return {
                .valid = false,
                .reason = std::format("vertex colour not preserved at vertex {}: colour {} maps to colour {}",
                                      v, graph.color(static_cast<Graph::VertexId>(v)), graph.color(image))
            };
        }
    }

    for (std::size_t u = 0; u < n; ++u) {
        for (std::size_t v = u + 1; v < n; ++v) {
            const bool hadEdge = graph.hasEdge(static_cast<Graph::VertexId>(u),
                                               static_cast<Graph::VertexId>(v));
            const bool hasImage = graph.hasEdge(permutation[u], permutation[v]);
            if (hadEdge != hasImage) {
                return {
                    .valid = false,
                    .reason = std::format(
                        "adjacency not preserved for edge ({}, {}): {} maps to {}",
                        u, v, hadEdge ? "edge" : "non-edge",
                        hasImage ? "edge" : "non-edge")
                };
            }
        }
    }

    // Self-loops are normally absent, but checking them keeps the test exact
    // for any graph accepted by the Graph representation.
    for (std::size_t v = 0; v < n; ++v) {
        const bool hadLoop = graph.hasEdge(static_cast<Graph::VertexId>(v),
                                           static_cast<Graph::VertexId>(v));
        const bool hasImage = graph.hasEdge(permutation[v], permutation[v]);
        if (hadLoop != hasImage) {
            return {
                .valid = false,
                .reason = std::format("self-loop status not preserved at vertex {}", v)
            };
        }
    }

    return {.valid = true, .reason = {}};
}

} // namespace QuasiLab::Groups

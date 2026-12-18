#pragma once

#include "quasilab/graph/Graph.h"
#include "quasilab/algebra/CoherentConfiguration.h"

#include <vector>
#include <cstdint>
#include <map>

namespace QuasiLab::Algorithms::WL {

/**
 * @brief 2-Dimensional Weisfeiler-Leman refinement algorithm (Coherent Configuration constructor).
 *
 * Refines partitions on V x V.
 * For each pair (u, v), collects multiset of pairs:
 *   sig(u, v) = ( c(u, v), {{ (c(u, w), c(w, v)) : w in V }} )
 */
class TwoWeisfeilerLeman {
public:
    explicit TwoWeisfeilerLeman(const Graph::Graph& graph);

    // Constructs a solver starting from an existing pair-colour matrix.
    // Used by search-tree individualization to refine an already coherent
    // configuration after splitting a diagonal cell.
    TwoWeisfeilerLeman(const Graph::Graph& graph, std::vector<Graph::ColorId> initialPairColors);

    // Advance 2-WL by one iteration. Returns true if partition refined.
    bool step();

    // Run until stabilization. Returns total rounds executed.
    std::size_t runToEquilibrium();

    // Resets to initial atomic coloring (diagonal, edges, non-edges)
    void reset();

    [[nodiscard]] std::size_t currentRound() const noexcept { return m_round; }
    [[nodiscard]] bool isStable() const noexcept { return m_isStable; }
    [[nodiscard]] std::size_t numPairClasses() const noexcept { return m_numClasses; }

    // Generates the final CoherentConfiguration object
    [[nodiscard]] Algebra::CoherentConfiguration toCoherentConfiguration() const;

    // Direct access to the flat n x n pair colors
    [[nodiscard]] const std::vector<Graph::ColorId>& pairColors() const noexcept { return m_pairColors; }

    // Project 2-WL pair partition down to a 1D vertex coloring (from the diagonal c(v, v))
    [[nodiscard]] std::vector<Graph::ColorId> diagonalVertexColors() const;

    // Project 2-WL pair partition down to edge colors for the graph's existing edges
    [[nodiscard]] std::vector<Graph::ColorId> edgeColors() const;

private:
    [[nodiscard]] std::size_t idx(Graph::VertexId u, Graph::VertexId v) const noexcept {
        return static_cast<std::size_t>(u) * m_n + static_cast<std::size_t>(v);
    }

    const Graph::Graph& m_graph;
    std::size_t m_n{0};
    std::size_t m_round{0};
    std::size_t m_numClasses{0};
    bool m_isStable{false};
    std::vector<Graph::ColorId> m_pairColors; // size n * n
};

} // namespace QuasiLab::Algorithms::WL
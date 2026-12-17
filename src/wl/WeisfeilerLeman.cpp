#include "quasilab/wl/WeisfeilerLeman.h"

#include <algorithm>
#include <vector>
#include <map>

namespace QuasiLab::Algorithms::WL {

// Signature representation: (current_color, sorted_vector_of_neighbor_colors)
struct Signature {
    Graph::ColorId selfColor;
    std::vector<Graph::ColorId> neighborColors;

    constexpr auto operator<=>(const Signature&) const = default;
};

ColorRefinement::ColorRefinement(Graph::Graph& graph)
    : m_graph(graph)
{
    // If graph has no colors initialized, set all to 0
    if (m_graph.numColors() == 0 && !m_graph.empty()) {
        reset();
    }
}

void ColorRefinement::reset()
{
    m_round = 0;
    m_isStable = false;
    for (Graph::VertexId i = 0; i < m_graph.numVertices(); ++i) {
        m_graph.setColor(i, 0);
    }
}

std::size_t ColorRefinement::numColorClasses() const
{
    return m_graph.numColors();
}

std::map<Graph::ColorId, std::size_t> ColorRefinement::classDistribution() const
{
    std::map<Graph::ColorId, std::size_t> dist;
    for (Graph::VertexId i = 0; i < m_graph.numVertices(); ++i) {
        dist[m_graph.color(i)]++;
    }
    return dist;
}

bool ColorRefinement::step()
{
    if (m_isStable || m_graph.empty()) {
        return false;
    }

    const std::size_t n = m_graph.numVertices();
    const std::size_t prevNumClasses = numColorClasses();

    // 1. Collect signatures for all vertices
    std::vector<Signature> signatures(n);
    for (Graph::VertexId v = 0; v < n; ++v) {
        signatures[v].selfColor = m_graph.color(v);

        auto nbrs = m_graph.neighbors(v);
        signatures[v].neighborColors.reserve(nbrs.size());
        for (Graph::VertexId u : nbrs) {
            signatures[v].neighborColors.push_back(m_graph.color(u));
        }
        // Multisets must be sorted for canonical lexicographical comparison
        std::sort(signatures[v].neighborColors.begin(), signatures[v].neighborColors.end());
    }

    // 2. Map distinct signatures to canonical contiguous new color IDs (0, 1, 2, ...)
    std::map<Signature, Graph::ColorId> signatureToColor;
    for (Graph::VertexId v = 0; v < n; ++v) {
        const auto& sig = signatures[v];
        if (!signatureToColor.contains(sig)) {
            Graph::ColorId nextColor = static_cast<Graph::ColorId>(signatureToColor.size());
            signatureToColor[sig] = nextColor;
        }
    }

    // 3. Assign new colors to the graph
    for (Graph::VertexId v = 0; v < n; ++v) {
        m_graph.setColor(v, signatureToColor[signatures[v]]);
    }

    ++m_round;
    const std::size_t currentNumClasses = numColorClasses();

    // 4. Equilibrium test:
    // If the number of color classes did not increase, the partition is stable.
    if (currentNumClasses == prevNumClasses) {
        m_isStable = true;
        return false;
    }

    return true;
}

std::size_t ColorRefinement::runToEquilibrium()
{
    std::size_t executedRounds = 0;
    while (!m_isStable) {
        bool refined = step();
        if (refined) {
            ++executedRounds;
        } else {
            break;
        }
    }
    return executedRounds;
}

} // namespace QuasiLab::Algorithms::WL
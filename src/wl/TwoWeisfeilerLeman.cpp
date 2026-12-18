#include "quasilab/wl/TwoWeisfeilerLeman.h"

#include <algorithm>
#include <vector>
#include <map>

namespace QuasiLab::Algorithms::WL {

struct PairSignature {
    Graph::ColorId selfColor;
    std::vector<std::pair<Graph::ColorId, Graph::ColorId>> intermediatePairs;

    constexpr auto operator<=>(const PairSignature&) const = default;
};

TwoWeisfeilerLeman::TwoWeisfeilerLeman(const Graph::Graph& graph)
    : m_graph(graph)
    , m_n(graph.numVertices())
{
    reset();
}

TwoWeisfeilerLeman::TwoWeisfeilerLeman(const Graph::Graph& graph,
                                       std::vector<Graph::ColorId> initialPairColors)
    : m_graph(graph)
    , m_n(graph.numVertices())
    , m_round(0)
    , m_numClasses(0)
    , m_isStable(false)
    , m_pairColors(std::move(initialPairColors))
{
    if (m_pairColors.size() != m_n * m_n) {
        reset();
        return;
    }

    std::map<Graph::ColorId, bool> seen;
    for (Graph::ColorId c : m_pairColors) {
        seen[c] = true;
    }
    m_numClasses = seen.size();
    m_isStable = (m_n == 0);
}

void TwoWeisfeilerLeman::reset()
{
    m_round = 0;
    m_isStable = false;
    m_pairColors.assign(m_n * m_n, 0);

    if (m_n == 0) {
        m_numClasses = 0;
        m_isStable = true;
        return;
    }

    // Pure uncolored 2-WL initialization on simple undirected graph:
    // 0: Non-edges  (u != v, (u, v) not in E)
    // 1: Edges      (u != v, (u, v) in E)
    // 2: Diagonal   (u == v, identity relation R_0)
    for (Graph::VertexId u = 0; u < m_n; ++u) {
        for (Graph::VertexId v = 0; v < m_n; ++v) {
            if (u == v) {
                m_pairColors[idx(u, v)] = 2;
            } else if (m_graph.hasEdge(u, v)) {
                m_pairColors[idx(u, v)] = 1;
            } else {
                m_pairColors[idx(u, v)] = 0;
            }
        }
    }

    std::map<Graph::ColorId, bool> seen;
    for (auto c : m_pairColors) seen[c] = true;
    m_numClasses = seen.size();
}

bool TwoWeisfeilerLeman::step()
{
    if (m_isStable || m_n == 0) return false;

    const std::size_t totalPairs = m_n * m_n;
    std::vector<PairSignature> signatures(totalPairs);

    // 1. Collect 2-WL signature for every pair (u, v)
    for (Graph::VertexId u = 0; u < m_n; ++u) {
        for (Graph::VertexId v = 0; v < m_n; ++v) {
            std::size_t pairIdx = idx(u, v);
            signatures[pairIdx].selfColor = m_pairColors[pairIdx];
            signatures[pairIdx].intermediatePairs.reserve(m_n);

            for (Graph::VertexId w = 0; w < m_n; ++w) {
                Graph::ColorId cUW = m_pairColors[idx(u, w)];
                Graph::ColorId cWV = m_pairColors[idx(w, v)];
                signatures[pairIdx].intermediatePairs.emplace_back(cUW, cWV);
            }

            // Multisets must be canonically sorted for deterministic comparison
            std::sort(signatures[pairIdx].intermediatePairs.begin(),
                      signatures[pairIdx].intermediatePairs.end());
        }
    }

    // 2. Renumber signatures injectively to canonical contiguous color classes: 0, 1, 2, ...
    std::map<PairSignature, Graph::ColorId> sigToColor;
    for (std::size_t i = 0; i < totalPairs; ++i) {
        const auto& sig = signatures[i];
        if (!sigToColor.contains(sig)) {
            Graph::ColorId nextClass = static_cast<Graph::ColorId>(sigToColor.size());
            sigToColor[sig] = nextClass;
        }
    }

    // 3. Assign new pair colors
    for (std::size_t i = 0; i < totalPairs; ++i) {
        m_pairColors[i] = sigToColor[signatures[i]];
    }

    ++m_round;
    std::size_t prevClasses = m_numClasses;
    m_numClasses = sigToColor.size();

    // 4. Equilibrium test
    if (m_numClasses == prevClasses) {
        m_isStable = true;
        return false;
    }

    return true;
}

std::size_t TwoWeisfeilerLeman::runToEquilibrium()
{
    std::size_t rounds = 0;
    while (!m_isStable) {
        if (step()) {
            ++rounds;
        } else {
            break;
        }
    }
    return rounds;
}

Algebra::CoherentConfiguration TwoWeisfeilerLeman::toCoherentConfiguration() const
{
    return Algebra::CoherentConfiguration(m_n, m_pairColors, m_numClasses);
}

std::vector<Graph::ColorId> TwoWeisfeilerLeman::diagonalVertexColors() const
{
    std::vector<Graph::ColorId> diagColors(m_n);
    std::map<Graph::ColorId, Graph::ColorId> renumber;
    for (Graph::VertexId v = 0; v < m_n; ++v) {
        Graph::ColorId raw = m_pairColors[idx(v, v)];
        if (!renumber.contains(raw)) {
            renumber[raw] = static_cast<Graph::ColorId>(renumber.size());
        }
        diagColors[v] = renumber[raw];
    }
    return diagColors;
}

std::vector<Graph::ColorId> TwoWeisfeilerLeman::edgeColors() const
{
    auto edges = m_graph.edges();
    std::vector<Graph::ColorId> colors;
    colors.reserve(edges.size());

    // Symmetrize edge colors for undirected edges:
    // An undirected edge {u, v} represents both (u, v) and (v, u).
    // The canonical undirected relation class is the sorted pair (min, max).
    std::map<std::pair<Graph::ColorId, Graph::ColorId>, Graph::ColorId> symToId;

    for (const auto& edge : edges) {
        Graph::ColorId c1 = m_pairColors[idx(edge.u, edge.v)];
        Graph::ColorId c2 = m_pairColors[idx(edge.v, edge.u)];
        auto symKey = std::minmax(c1, c2);

        if (!symToId.contains(symKey)) {
            Graph::ColorId newId = static_cast<Graph::ColorId>(symToId.size());
            symToId[symKey] = newId;
        }
        colors.push_back(symToId[symKey]);
    }
    return colors;
}

} // namespace QuasiLab::Algorithms::WL
#pragma once

#include "quasilab/graph/Graph.h"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace QuasiLab::Search {

enum class AlgorithmKind {
    WL1,
    WL2
};

inline const char* algorithmName(AlgorithmKind algorithm) noexcept
{
    return algorithm == AlgorithmKind::WL1 ? "1-WL" : "2-WL";
}

struct SearchNode {
    int id{-1};
    int parent{-1};
    std::vector<int> children;
    int depth{0};
    AlgorithmKind algorithm{AlgorithmKind::WL1};

    // Snapshot of the graph and the refined partition at this node.
    Graph::Graph graph;
    std::vector<Graph::ColorId> vertexClasses;
    std::vector<Graph::ColorId> edgeClasses;
    std::vector<Graph::ColorId> pairColors;

    // Pre-refinement state for this node (after individualization, before WL).
    std::vector<Graph::ColorId> initialVertexClasses;
    std::vector<Graph::ColorId> initialPairColors;
    std::size_t numPairClasses{0};
    std::size_t rounds{0};

    std::optional<Graph::VertexId> individualizedVertex;
    bool stable{true};
};

/**
 * @brief Individualization-refinement search tree root and branches.
 *
 * The root is the base graph refined by 1-WL or 2-WL to equilibrium.
 * Individualizing a vertex splits its class by giving that vertex a unique
 * colour/relation and re-refining to equilibrium, creating a child node.
 */
class SearchTree {
public:
    SearchTree() = default;

    void reset(const Graph::Graph& graph, AlgorithmKind algorithm);
    void clear();

    [[nodiscard]] bool empty() const noexcept { return m_nodes.empty(); }
    [[nodiscard]] int rootId() const noexcept { return m_nodes.empty() ? -1 : 0; }
    [[nodiscard]] int currentNodeId() const noexcept { return m_currentNodeId; }
    [[nodiscard]] const std::vector<SearchNode>& nodes() const noexcept { return m_nodes; }
    [[nodiscard]] const SearchNode* node(int id) const noexcept;

    bool setCurrentNode(int id) noexcept;

    // Creates (or returns the existing) child obtained by individualizing vertex.
    [[nodiscard]] int individualize(int nodeId, Graph::VertexId vertex,
                                    std::string* error = nullptr);

    // Creates one child for every vertex of a non-singleton cell. If vertex is
    // given, its cell is used; otherwise the smallest non-singleton cell is
    // selected. The parent must not have children yet.
    [[nodiscard]] std::vector<int> expand(int nodeId,
                                          std::optional<Graph::VertexId> vertex = std::nullopt,
                                          std::string* error = nullptr);

    // Returns the path root -> node inclusive.
    [[nodiscard]] std::vector<int> pathToNode(int nodeId) const;

    [[nodiscard]] AlgorithmKind algorithm() const noexcept { return m_algorithm; }

private:
    [[nodiscard]] int createChild(int parentId, Graph::VertexId vertex,
                                  std::string* error = nullptr);

    std::vector<SearchNode> m_nodes;
    int m_currentNodeId{-1};
    AlgorithmKind m_algorithm{AlgorithmKind::WL1};
};

[[nodiscard]] bool hasNonSingletonClass(const SearchNode& node) noexcept;
[[nodiscard]] std::size_t vertexClassCount(const SearchNode& node) noexcept;

} // namespace QuasiLab::Search

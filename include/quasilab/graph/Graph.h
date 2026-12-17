#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include <span>
#include <string>
#include <optional>
#include <stdexcept>

namespace QuasiLab::Graph {

using VertexId = std::uint32_t;
using ColorId  = std::uint32_t;

struct Edge {
    VertexId u;
    VertexId v;

    constexpr auto operator<=>(const Edge&) const = default;
};

/**
 * @brief Pure C++20 simple undirected colored graph.
 * Zero Qt dependencies. Fast O(1) edge tests + O(deg) neighborhood iteration.
 */
class Graph {
public:
    explicit Graph(std::size_t numVertices = 0);

    // Structural properties
    [[nodiscard]] std::size_t numVertices() const noexcept { return m_numVertices; }
    [[nodiscard]] std::size_t numEdges() const noexcept { return m_numEdges; }
    [[nodiscard]] bool empty() const noexcept { return m_numVertices == 0; }

    // Edge operations
    bool addEdge(VertexId u, VertexId v);
    [[nodiscard]] bool hasEdge(VertexId u, VertexId v) const noexcept;
    [[nodiscard]] std::span<const VertexId> neighbors(VertexId v) const;
    [[nodiscard]] std::size_t degree(VertexId v) const;
    [[nodiscard]] std::vector<Edge> edges() const;

    // Coloring / partition labels (crucial for Weisfeiler-Leman)
    [[nodiscard]] ColorId color(VertexId v) const;
    void setColor(VertexId v, ColorId color);
    [[nodiscard]] const std::vector<ColorId>& colors() const noexcept { return m_colors; }
    void setColors(std::vector<ColorId> colors);
    [[nodiscard]] std::size_t numColors() const;

    // Structural analysis
    [[nodiscard]] bool isRegular() const;
    [[nodiscard]] std::optional<std::size_t> regularDegree() const;
    [[nodiscard]] std::vector<std::vector<VertexId>> connectedComponents() const;
    [[nodiscard]] bool isConnected() const;

    void resize(std::size_t numVertices);
    void clear();

private:
    [[nodiscard]] std::size_t matrixIndex(VertexId u, VertexId v) const noexcept {
        return static_cast<std::size_t>(u) * m_numVertices + static_cast<std::size_t>(v);
    }
    void validateVertex(VertexId v) const;

    std::size_t m_numVertices{0};
    std::size_t m_numEdges{0};

    std::vector<std::vector<VertexId>> m_adjList;
    std::vector<std::uint8_t> m_adjMatrix; // 1 byte per vertex pair for O(1) checks
    std::vector<ColorId> m_colors;
};

} // namespace QuasiLab::Graph
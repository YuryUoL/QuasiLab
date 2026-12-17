#include "quasilab/graph/Graph.h"

#include <algorithm>
#include <queue>
#include <unordered_set>
#include <format>

namespace QuasiLab::Graph {

Graph::Graph(std::size_t numVertices) {
    resize(numVertices);
}

void Graph::resize(std::size_t numVertices) {
    m_numVertices = numVertices;
    m_numEdges = 0;
    m_adjList.assign(numVertices, {});
    m_adjMatrix.assign(numVertices * numVertices, 0);
    m_colors.assign(numVertices, 0);
}

void Graph::clear() {
    m_numVertices = 0;
    m_numEdges = 0;
    m_adjList.clear();
    m_adjMatrix.clear();
    m_colors.clear();
}

void Graph::validateVertex(VertexId v) const {
    if (v >= m_numVertices) {
        throw std::out_of_range(
            std::format("Vertex ID {} is out of range for graph with {} vertices.", v, m_numVertices)
        );
    }
}

bool Graph::addEdge(VertexId u, VertexId v) {
    validateVertex(u);
    validateVertex(v);

    if (u == v || hasEdge(u, v)) {
        return false;
    }

    m_adjMatrix[matrixIndex(u, v)] = 1;
    m_adjMatrix[matrixIndex(v, u)] = 1;

    m_adjList[u].push_back(v);
    m_adjList[v].push_back(u);

    std::sort(m_adjList[u].begin(), m_adjList[u].end());
    std::sort(m_adjList[v].begin(), m_adjList[v].end());

    ++m_numEdges;
    return true;
}

bool Graph::hasEdge(VertexId u, VertexId v) const noexcept {
    if (u >= m_numVertices || v >= m_numVertices) return false;
    return m_adjMatrix[matrixIndex(u, v)] != 0;
}

std::span<const VertexId> Graph::neighbors(VertexId v) const {
    validateVertex(v);
    return m_adjList[v];
}

std::size_t Graph::degree(VertexId v) const {
    validateVertex(v);
    return m_adjList[v].size();
}

std::vector<Edge> Graph::edges() const {
    std::vector<Edge> result;
    result.reserve(m_numEdges);

    for (VertexId u = 0; u < m_numVertices; ++u) {
        for (VertexId v : m_adjList[u]) {
            if (u < v) {
                result.push_back(Edge{u, v});
            }
        }
    }
    return result;
}

ColorId Graph::color(VertexId v) const {
    validateVertex(v);
    return m_colors[v];
}

void Graph::setColor(VertexId v, ColorId color) {
    validateVertex(v);
    m_colors[v] = color;
}

void Graph::setColors(std::vector<ColorId> colors) {
    if (colors.size() != m_numVertices) {
        throw std::invalid_argument(
            std::format("Colors vector size ({}) must match vertex count ({}).", colors.size(), m_numVertices)
        );
    }
    m_colors = std::move(colors);
}

std::size_t Graph::numColors() const {
    if (m_colors.empty()) return 0;
    std::unordered_set<ColorId> uniqueColors(m_colors.begin(), m_colors.end());
    return uniqueColors.size();
}

bool Graph::isRegular() const {
    return regularDegree().has_value();
}

std::optional<std::size_t> Graph::regularDegree() const {
    if (m_numVertices == 0) return std::nullopt;

    const std::size_t d = m_adjList[0].size();
    for (std::size_t i = 1; i < m_numVertices; ++i) {
        if (m_adjList[i].size() != d) {
            return std::nullopt;
        }
    }
    return d;
}

std::vector<std::vector<VertexId>> Graph::connectedComponents() const {
    std::vector<std::vector<VertexId>> components;
    std::vector<bool> visited(m_numVertices, false);

    for (VertexId start = 0; start < m_numVertices; ++start) {
        if (visited[start]) continue;

        std::vector<VertexId> comp;
        std::queue<VertexId> queue;

        visited[start] = true;
        queue.push(start);

        while (!queue.empty()) {
            VertexId curr = queue.front();
            queue.pop();
            comp.push_back(curr);

            for (VertexId nbr : m_adjList[curr]) {
                if (!visited[nbr]) {
                    visited[nbr] = true;
                    queue.push(nbr);
                }
            }
        }

        std::sort(comp.begin(), comp.end());
        components.push_back(std::move(comp));
    }

    return components;
}

bool Graph::isConnected() const {
    if (m_numVertices <= 1) return true;
    return connectedComponents().size() == 1;
}

} // namespace QuasiLab::Graph
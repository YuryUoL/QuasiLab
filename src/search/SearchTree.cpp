#include "quasilab/search/SearchTree.h"

#include "quasilab/wl/TwoWeisfeilerLeman.h"
#include "quasilab/wl/WeisfeilerLeman.h"

#include <algorithm>
#include <format>
#include <map>
#include <utility>

namespace QuasiLab::Search {

namespace {

void setError(std::string* error, std::string message)
{
    if (error != nullptr)
        *error = std::move(message);
}

std::vector<Graph::VertexId> verticesInClass(const SearchNode& node, Graph::ColorId classId)
{
    std::vector<Graph::VertexId> result;
    for (std::size_t i = 0; i < node.vertexClasses.size(); ++i) {
        if (node.vertexClasses[i] == classId)
            result.push_back(static_cast<Graph::VertexId>(i));
    }
    return result;
}

} // namespace

void SearchTree::clear()
{
    m_nodes.clear();
    m_currentNodeId = -1;
    m_algorithm = AlgorithmKind::WL1;
}

void SearchTree::reset(const Graph::Graph& graph, AlgorithmKind algorithm)
{
    clear();
    m_algorithm = algorithm;

    SearchNode root;
    root.id = 0;
    root.parent = -1;
    root.depth = 0;
    root.algorithm = algorithm;
    root.graph = graph;

    const std::size_t n = graph.numVertices();
    if (algorithm == AlgorithmKind::WL1) {
        if (n > 0) {
            root.initialVertexClasses.assign(n, 0);
            root.graph.setColors(root.initialVertexClasses);
            Algorithms::WL::ColorRefinement refinement(root.graph);
            refinement.runToEquilibrium();
            root.vertexClasses = root.graph.colors();
            root.rounds = refinement.currentRound();
        }
    } else {
        if (n > 0) {
            Algorithms::WL::TwoWeisfeilerLeman solver(root.graph);
            root.initialPairColors = solver.pairColors();
            solver.runToEquilibrium();
            root.pairColors = solver.pairColors();
            root.vertexClasses = solver.diagonalVertexColors();
            root.edgeClasses = solver.edgeColors();
            root.numPairClasses = solver.numPairClasses();
            root.rounds = solver.currentRound();
        }
    }

    root.stable = true;
    m_nodes.push_back(std::move(root));
    m_currentNodeId = 0;
}

const SearchNode* SearchTree::node(int id) const noexcept
{
    if (id < 0 || static_cast<std::size_t>(id) >= m_nodes.size())
        return nullptr;
    return &m_nodes[static_cast<std::size_t>(id)];
}

bool SearchTree::setCurrentNode(int id) noexcept
{
    if (node(id) == nullptr)
        return false;
    m_currentNodeId = id;
    return true;
}

bool hasNonSingletonClass(const SearchNode& node) noexcept
{
    std::map<Graph::ColorId, std::size_t> counts;
    for (Graph::ColorId c : node.vertexClasses)
        ++counts[c];
    for (const auto& [classId, count] : counts) {
        (void)classId;
        if (count > 1)
            return true;
    }
    return false;
}

std::size_t vertexClassCount(const SearchNode& node) noexcept
{
    std::map<Graph::ColorId, std::size_t> counts;
    for (Graph::ColorId c : node.vertexClasses)
        ++counts[c];
    return counts.size();
}

std::vector<int> SearchTree::pathToNode(int nodeId) const
{
    std::vector<int> path;
    const SearchNode* current = node(nodeId);
    while (current != nullptr) {
        path.push_back(current->id);
        if (current->parent < 0)
            break;
        current = node(current->parent);
    }
    std::reverse(path.begin(), path.end());
    return path;
}

int SearchTree::individualize(int nodeId, Graph::VertexId vertex, std::string* error)
{
    const SearchNode* parent = node(nodeId);
    if (parent == nullptr) {
        setError(error, std::format("Search node #{} does not exist.", nodeId));
        return -1;
    }

    const std::size_t n = parent->graph.numVertices();
    if (static_cast<std::size_t>(vertex) >= n) {
        setError(error, std::format("Vertex {} is out of range (|V|={}).", vertex, n));
        return -1;
    }

    const Graph::ColorId classId = parent->vertexClasses[vertex];
    const auto cell = verticesInClass(*parent, classId);
    if (cell.size() <= 1) {
        setError(error, std::format("Vertex {} is already in singleton class {}.",
                                    vertex, classId));
        return -1;
    }

    for (int childId : parent->children) {
        const SearchNode* child = node(childId);
        if (child != nullptr && child->individualizedVertex.has_value() &&
            *child->individualizedVertex == vertex) {
            return childId;
        }
    }

    return createChild(nodeId, vertex, error);
}

std::vector<int> SearchTree::expand(int nodeId, std::optional<Graph::VertexId> vertex,
                                    std::string* error)
{
    const SearchNode* parent = node(nodeId);
    if (parent == nullptr) {
        setError(error, std::format("Search node #{} does not exist.", nodeId));
        return {};
    }

    if (!parent->children.empty()) {
        setError(error, std::format(
            "Search node #{} is already expanded. Navigate to a leaf node first.", nodeId));
        return {};
    }

    const std::size_t n = parent->graph.numVertices();
    if (n == 0) {
        setError(error, "Cannot expand a node with an empty graph.");
        return {};
    }

    std::vector<Graph::VertexId> candidates;
    if (vertex.has_value()) {
        if (static_cast<std::size_t>(*vertex) >= n) {
            setError(error, std::format("Vertex {} is out of range (|V|={}).", *vertex, n));
            return {};
        }
        const Graph::ColorId classId = parent->vertexClasses[*vertex];
        candidates = verticesInClass(*parent, classId);
    } else {
        std::map<Graph::ColorId, std::vector<Graph::VertexId>> cells;
        for (std::size_t i = 0; i < parent->vertexClasses.size(); ++i) {
            cells[parent->vertexClasses[i]].push_back(static_cast<Graph::VertexId>(i));
        }

        std::size_t bestSize = 0;
        for (const auto& [classId, members] : cells) {
            (void)classId;
            if (members.size() <= 1)
                continue;
            if (candidates.empty() || members.size() < bestSize) {
                candidates = members;
                bestSize = members.size();
            }
        }
    }

    if (candidates.size() <= 1) {
        setError(error, "Partition is discrete: no non-singleton class remains to individualize.");
        return {};
    }

    std::sort(candidates.begin(), candidates.end());
    std::vector<int> created;
    created.reserve(candidates.size());
    for (Graph::VertexId v : candidates) {
        const int childId = createChild(nodeId, v, error);
        if (childId < 0)
            return created;
        created.push_back(childId);
    }
    return created;
}

int SearchTree::createChild(int parentId, Graph::VertexId vertex, std::string* error)
{
    const SearchNode* parent = node(parentId);
    if (parent == nullptr) {
        setError(error, std::format("Search node #{} does not exist.", parentId));
        return -1;
    }

    const std::size_t n = parent->graph.numVertices();
    if (static_cast<std::size_t>(vertex) >= n) {
        setError(error, std::format("Vertex {} is out of range (|V|={}).", vertex, n));
        return -1;
    }

    SearchNode child;
    child.id = static_cast<int>(m_nodes.size());
    child.parent = parentId;
    child.depth = parent->depth + 1;
    child.algorithm = parent->algorithm;
    child.individualizedVertex = vertex;
    child.graph = parent->graph;

    if (parent->algorithm == AlgorithmKind::WL1) {
        Graph::ColorId maxColor = 0;
        for (Graph::ColorId c : parent->vertexClasses)
            maxColor = std::max(maxColor, c);

        child.initialVertexClasses = parent->vertexClasses;
        child.initialVertexClasses[vertex] = maxColor + 1;
        child.graph.setColors(child.initialVertexClasses);

        Algorithms::WL::ColorRefinement refinement(child.graph);
        refinement.runToEquilibrium();
        child.vertexClasses = child.graph.colors();
        child.rounds = refinement.currentRound();
    } else {
        if (parent->pairColors.size() != n * n) {
            setError(error, "Internal error: 2-WL pair matrix is missing from search node.");
            return -1;
        }

        std::vector<Graph::ColorId> pairColors = parent->pairColors;
        Graph::ColorId maxRelation = 0;
        for (Graph::ColorId c : pairColors)
            maxRelation = std::max(maxRelation, c);

        const std::size_t diagonalIndex =
            static_cast<std::size_t>(vertex) * n + static_cast<std::size_t>(vertex);
        pairColors[diagonalIndex] = maxRelation + 1;
        child.initialPairColors = pairColors;

        Algorithms::WL::TwoWeisfeilerLeman solver(child.graph, std::move(pairColors));
        solver.runToEquilibrium();
        child.pairColors = solver.pairColors();
        child.vertexClasses = solver.diagonalVertexColors();
        child.edgeClasses = solver.edgeColors();
        child.numPairClasses = solver.numPairClasses();
        child.rounds = solver.currentRound();
    }

    child.stable = true;
    const int newId = child.id;
    m_nodes.push_back(std::move(child));
    m_nodes[static_cast<std::size_t>(parentId)].children.push_back(newId);
    return newId;
}

} // namespace QuasiLab::Search

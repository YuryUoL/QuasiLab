#include "quasilab/ui/commands/TreeCommands.h"
#include "quasilab/search/SearchTree.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace QuasiLab::UI::Commands {

using Execution::CommandContext;
using Execution::CommandResult;

namespace {

std::optional<int> parseNonNegativeInt(const std::string& text)
{
    try {
        std::size_t pos = 0;
        const long long value = std::stoll(text, &pos);
        if (pos != text.size() || value < 0 ||
            value > static_cast<long long>(std::numeric_limits<int>::max())) {
            return std::nullopt;
        }
        return static_cast<int>(value);
    } catch (...) {
        return std::nullopt;
    }
}

std::optional<Graph::VertexId> parseVertex(const std::string& text)
{
    try {
        std::size_t pos = 0;
        const unsigned long long value = std::stoull(text, &pos);
        if (pos != text.size() ||
            value > static_cast<unsigned long long>(std::numeric_limits<Graph::VertexId>::max())) {
            return std::nullopt;
        }
        return static_cast<Graph::VertexId>(value);
    } catch (...) {
        return std::nullopt;
    }
}

std::string nodeTitle(const Search::SearchNode& node)
{
    if (!node.individualizedVertex.has_value())
        return "root";
    return std::format("I(v{})", *node.individualizedVertex);
}

std::string statusText(const Search::SearchNode& node)
{
    if (!node.children.empty())
        return "expanded";
    if (Search::hasNonSingletonClass(node))
        return "open";
    return "discrete";
}

std::string nodeLine(const Search::SearchNode& node, bool current)
{
    std::string out = std::format("#{} {}", node.id, nodeTitle(node));
    out += std::format(" | {} | depth {} | classes {}",
                       Search::algorithmName(node.algorithm),
                       node.depth,
                       Search::vertexClassCount(node));
    if (node.algorithm == Search::AlgorithmKind::WL2)
        out += std::format(" | pair-relations {}", node.numPairClasses);
    if (node.individualizedVertex.has_value())
        out += std::format(" | individualized v{}", *node.individualizedVertex);
    out += std::format(" | rounds {} | {}", node.rounds, statusText(node));
    if (current)
        out += "  <-- current";
    return out;
}

void appendSubtree(const Search::SearchTree& tree,
                   int nodeId,
                   const std::string& prefix,
                   bool isRoot,
                   bool isLast,
                   int currentId,
                   std::string& out)
{
    const Search::SearchNode* node = tree.node(nodeId);
    if (node == nullptr)
        return;

    const std::string connector = isRoot ? "" : (isLast ? "`-- " : "|-- ");
    out += prefix + connector + nodeLine(*node, node->id == currentId) + "\n";

    const std::string childPrefix = prefix + (isRoot ? "" : (isLast ? "    " : "|   "));
    for (std::size_t i = 0; i < node->children.size(); ++i) {
        const bool last = (i + 1 == node->children.size());
        appendSubtree(tree, node->children[i], childPrefix, false, last, currentId, out);
    }
}

std::string formatTree(const Search::SearchTree& tree)
{
    std::string out;
    if (tree.empty())
        return out;
    appendSubtree(tree, tree.rootId(), "", true, true, tree.currentNodeId(), out);
    return out;
}

std::string joinInts(const std::vector<int>& values, std::string_view separator = ", ")
{
    std::string out;
    for (std::size_t i = 0; i < values.size(); ++i) {
        if (i > 0)
            out += separator;
        out += std::format("#{}", values[i]);
    }
    return out;
}

std::string formatPartition(const Search::SearchNode& node)
{
    std::map<Graph::ColorId, std::vector<Graph::VertexId>> classes;
    for (std::size_t i = 0; i < node.vertexClasses.size(); ++i)
        classes[node.vertexClasses[i]].push_back(static_cast<Graph::VertexId>(i));

    std::string out = "  Vertex partition:\n";
    if (classes.empty()) {
        out += "    (empty)\n";
        return out;
    }

    for (const auto& [classId, members] : classes) {
        out += std::format("    Class {} (size {}): {{", classId, members.size());
        for (std::size_t i = 0; i < members.size(); ++i) {
            if (i > 0)
                out += ", ";
            out += std::to_string(members[i]);
        }
        out += "}\n";
    }
    return out;
}

std::string formatEdgeRelations(const Search::SearchNode& node)
{
    if (node.algorithm != Search::AlgorithmKind::WL2)
        return {};

    std::map<Graph::ColorId, std::vector<std::string>> relations;
    const auto edges = node.graph.edges();
    for (std::size_t i = 0; i < edges.size() && i < node.edgeClasses.size(); ++i) {
        relations[node.edgeClasses[i]].push_back(
            std::format("({},{})", edges[i].u, edges[i].v));
    }

    std::string out = "  Edge relations (2-WL):\n";
    if (relations.empty()) {
        out += "    (no edges)\n";
        return out;
    }

    for (const auto& [relationId, members] : relations) {
        out += std::format("    R_{} (size {}): {{", relationId, members.size());
        for (std::size_t i = 0; i < members.size(); ++i) {
            if (i > 0)
                out += ", ";
            out += members[i];
        }
        out += "}\n";
    }
    return out;
}

std::string formatNodeInfo(const Search::SearchTree& tree, const Search::SearchNode& node)
{
    std::string out = std::format("Search Node #{} ({})\n", node.id, nodeTitle(node));
    out += std::format("  Algorithm: {}\n", Search::algorithmName(node.algorithm));
    out += std::format("  Parent: {}\n",
                       node.parent >= 0 ? std::format("#{}", node.parent) : std::string("none"));
    out += std::format("  Children: {}\n",
                       node.children.empty() ? std::string("none") : joinInts(node.children));
    out += std::format("  Depth: {}\n", node.depth);

    const std::vector<int> path = tree.pathToNode(node.id);
    out += "  Path: ";
    for (std::size_t i = 0; i < path.size(); ++i) {
        if (i > 0)
            out += " -> ";
        const Search::SearchNode* step = tree.node(path[i]);
        if (step != nullptr)
            out += std::format("#{}:{}", step->id, nodeTitle(*step));
    }
    out += "\n";

    if (node.individualizedVertex.has_value())
        out += std::format("  Individualized vertex: {}\n", *node.individualizedVertex);
    else
        out += "  Individualized vertex: none (root)\n";

    out += std::format("  Refinement rounds to equilibrium: {}\n", node.rounds);
    out += std::format("  Vertex classes: {}\n", Search::vertexClassCount(node));
    if (node.algorithm == Search::AlgorithmKind::WL2)
        out += std::format("  Pair/relation classes: {}\n", node.numPairClasses);
    out += std::format("  Status: {}\n", statusText(node));

    out += formatPartition(node);
    out += formatEdgeRelations(node);

    out += "  Vertex colours:";
    for (std::size_t i = 0; i < node.vertexClasses.size(); ++i)
        out += std::format(" v{}={}", i, node.vertexClasses[i]);
    out += "\n";

    return out;
}

} // namespace

TreeCommands::TreeCommands(Search::SearchTree& tree, Context context)
    : m_tree(&tree)
    , m_context(std::move(context))
{
}

void TreeCommands::registerInto(Execution::CommandDispatcher& dispatcher) const
{
    dispatcher.registerCommand(
        "tree",
        "tree <show|status|info [id]|goto <id>|root|parent|child <n>|next|prev|individualize <v>|expand [v]|reset>",
        "Inspects and navigates the individualization-refinement search tree.",
        "Subcommands:\n"
        "  tree                     - Show the full search tree and current node\n"
        "  tree show                - Same as 'tree'\n"
        "  tree status              - Show summary of the current node\n"
        "  tree info [id]           - Show detailed partition/colouring info for a node\n"
        "  tree goto <id>           - Select node and display its graph in the canvas\n"
        "  tree root                - Jump to the root node\n"
        "  tree parent              - Move to the parent of the current node\n"
        "  tree child <n>           - Move to the n-th child (1-based) of the current node\n"
        "  tree next / tree prev    - Move to the next/previous sibling\n"
        "  tree individualize <v>   - Individualize vertex v in the current node,\n"
        "                             refine to equilibrium, and select the new child\n"
        "  tree expand [v]          - Branch over the non-singleton cell containing v\n"
        "                             (or the smallest non-singleton cell if omitted)\n"
        "  tree reset               - Rebuild the tree root from the active graph and\n"
        "                             active 1-WL/2-WL algorithm, then view the root\n"
        "\n"
        "Notes:\n"
        "  - The root is the active graph after 1-WL or 2-WL converges.\n"
        "  - Individualizing a vertex gives it a unique class and re-refines the graph.\n"
        "  - Changing graph, algorithm mode, or resetting the algorithm resets the tree.",
        [this](const CommandContext& ctx) { return handleTree(ctx); });
}

CommandResult TreeCommands::handleTree(const CommandContext& ctx) const
{
    if (m_tree == nullptr)
        return CommandResult::error("Search tree is not initialized.");

    const std::string sub = ctx.args.empty() ? "show" : ctx.args[0];

    if (sub == "reset") {
        if (ctx.args.size() > 1)
            return CommandResult::error("Usage: tree reset");
        m_context.resetTree();
        if (m_tree->empty())
            return CommandResult::error("No active graph to build a search tree from.");
        return CommandResult::ok(std::format("Search tree reset to root #{} ({}).",
                                             m_tree->rootId(),
                                             Search::algorithmName(m_tree->algorithm())));
    }

    if (m_tree->empty())
        return CommandResult::error("Search tree is empty. Select a graph or run 'tree reset'.");

    if (sub == "show" || sub == "list") {
        if (ctx.args.size() > 1)
            return CommandResult::error("Usage: tree show");
        return CommandResult::ok(std::format(
            "Search tree ({}): {} node(s), current #{}\n{}",
            Search::algorithmName(m_tree->algorithm()),
            m_tree->nodes().size(),
            m_tree->currentNodeId(),
            formatTree(*m_tree)));
    }

    if (sub == "status") {
        if (ctx.args.size() > 1)
            return CommandResult::error("Usage: tree status");
        const Search::SearchNode* node = m_tree->node(m_tree->currentNodeId());
        if (node == nullptr)
            return CommandResult::error("No current search node.");
        return CommandResult::ok(nodeLine(*node, true));
    }

    if (sub == "info") {
        int targetId = m_tree->currentNodeId();
        if (ctx.args.size() >= 2) {
            const auto parsed = parseNonNegativeInt(ctx.args[1]);
            if (!parsed.has_value())
                return CommandResult::error(std::format("Invalid node id '{}'.", ctx.args[1]));
            targetId = *parsed;
        }
        if (ctx.args.size() > 2)
            return CommandResult::error("Usage: tree info [node_id]");
        const Search::SearchNode* node = m_tree->node(targetId);
        if (node == nullptr)
            return CommandResult::error(std::format("Search node #{} does not exist.", targetId));
        return CommandResult::ok(formatNodeInfo(*m_tree, *node));
    }

    if (sub == "goto" || sub == "select" || sub == "view") {
        if (ctx.args.size() != 2)
            return CommandResult::error("Usage: tree goto <node_id>");
        const auto parsed = parseNonNegativeInt(ctx.args[1]);
        if (!parsed.has_value())
            return CommandResult::error(std::format("Invalid node id '{}'.", ctx.args[1]));
        const Search::SearchNode* target = m_tree->node(*parsed);
        if (target == nullptr)
            return CommandResult::error(std::format("Search node #{} does not exist.", *parsed));
        const int targetId = target->id;
        m_context.viewNode(targetId);
        return CommandResult::ok(std::format("Viewing search node #{} ({}).",
                                             targetId, nodeTitle(*target)));
    }

    if (sub == "root") {
        if (ctx.args.size() > 1)
            return CommandResult::error("Usage: tree root");
        const int rootId = m_tree->rootId();
        m_context.viewNode(rootId);
        return CommandResult::ok(std::format("Viewing search tree root #{}.",
                                             rootId));
    }

    if (sub == "parent") {
        if (ctx.args.size() > 1)
            return CommandResult::error("Usage: tree parent");
        const Search::SearchNode* current = m_tree->node(m_tree->currentNodeId());
        if (current == nullptr)
            return CommandResult::error("No current search node.");
        if (current->parent < 0)
            return CommandResult::error(std::format("Node #{} is already the root.", current->id));
        const int parentId = current->parent;
        m_context.viewNode(parentId);
        return CommandResult::ok(std::format("Viewing parent node #{}.", parentId));
    }

    if (sub == "child") {
        if (ctx.args.size() != 2)
            return CommandResult::error("Usage: tree child <n> (1-based index)");
        const auto parsed = parseNonNegativeInt(ctx.args[1]);
        if (!parsed.has_value() || *parsed < 1)
            return CommandResult::error(std::format("Invalid child index '{}'. Use a 1-based positive integer.", ctx.args[1]));
        const Search::SearchNode* current = m_tree->node(m_tree->currentNodeId());
        if (current == nullptr)
            return CommandResult::error("No current search node.");
        if (current->children.empty())
            return CommandResult::error(std::format(
                "Node #{} has no children. Use 'tree individualize <v>' or 'tree expand'.",
                current->id));
        if (static_cast<std::size_t>(*parsed) > current->children.size())
            return CommandResult::error(std::format(
                "Child index {} out of range (node #{} has {} child(ren)).",
                *parsed, current->id, current->children.size()));
        const int childId = current->children[static_cast<std::size_t>(*parsed - 1)];
        m_context.viewNode(childId);
        return CommandResult::ok(std::format("Viewing child node #{} ({} of {}).",
                                             childId, *parsed, current->children.size()));
    }

    if (sub == "next" || sub == "prev") {
        if (ctx.args.size() > 1)
            return CommandResult::error(std::format("Usage: tree {}", sub));
        const Search::SearchNode* current = m_tree->node(m_tree->currentNodeId());
        if (current == nullptr)
            return CommandResult::error("No current search node.");
        if (current->parent < 0)
            return CommandResult::error("Root node has no siblings.");
        const Search::SearchNode* parent = m_tree->node(current->parent);
        if (parent == nullptr)
            return CommandResult::error("Current node has no parent.");
        const auto& siblings = parent->children;
        const auto it = std::find(siblings.begin(), siblings.end(), current->id);
        if (it == siblings.end())
            return CommandResult::error("Current node is not in its parent's child list.");
        const std::size_t index = static_cast<std::size_t>(it - siblings.begin());
        if (sub == "next") {
            if (index + 1 >= siblings.size())
                return CommandResult::error("Current node is already the last sibling.");
            const int siblingId = siblings[index + 1];
            m_context.viewNode(siblingId);
            return CommandResult::ok(std::format("Viewing next sibling #{} ({} of {}).",
                                                 siblingId, index + 2, siblings.size()));
        }
        if (index == 0)
            return CommandResult::error("Current node is already the first sibling.");
        const int siblingId = siblings[index - 1];
        m_context.viewNode(siblingId);
        return CommandResult::ok(std::format("Viewing previous sibling #{} ({} of {}).",
                                             siblingId, index, siblings.size()));
    }

    if (sub == "individualize" || sub == "split") {
        if (ctx.args.size() != 2)
            return CommandResult::error("Usage: tree individualize <vertex>");
        const auto vertex = parseVertex(ctx.args[1]);
        if (!vertex.has_value())
            return CommandResult::error(std::format("Invalid vertex id '{}'.", ctx.args[1]));
        const int parentId = m_tree->currentNodeId();
        std::string error;
        const int childId = m_tree->individualize(parentId, *vertex, &error);
        if (childId < 0)
            return CommandResult::error(error);
        m_context.viewNode(childId);
        const Search::SearchNode* child = m_tree->node(childId);
        return CommandResult::ok(std::format(
            "Individualized vertex {} in node #{} -> node #{} ({} vertex classes).",
            *vertex, parentId, childId,
            child != nullptr ? Search::vertexClassCount(*child) : 0));
    }

    if (sub == "expand") {
        if (ctx.args.size() > 2)
            return CommandResult::error("Usage: tree expand [vertex]");
        std::optional<Graph::VertexId> vertex;
        if (ctx.args.size() == 2) {
            vertex = parseVertex(ctx.args[1]);
            if (!vertex.has_value())
                return CommandResult::error(std::format("Invalid vertex id '{}'.", ctx.args[1]));
        }
        const int parentId = m_tree->currentNodeId();
        std::string error;
        const std::vector<int> created = m_tree->expand(parentId, vertex, &error);
        if (created.empty())
            return CommandResult::error(error.empty() ? "Nothing expanded." : error);
        m_context.refreshDock();

        std::string listed;
        for (std::size_t i = 0; i < created.size(); ++i) {
            if (i > 0)
                listed += ", ";
            const Search::SearchNode* child = m_tree->node(created[i]);
            const auto v = child != nullptr ? child->individualizedVertex.value_or(0) : 0;
            listed += std::format("#{} (v{})", created[i], v);
        }
        return CommandResult::ok(std::format(
            "Expanded node #{} into {} child(ren): {}.\n"
            "Use 'tree goto <id>' or 'tree child <n>' to view a branch.",
            parentId, created.size(), listed));
    }

    return CommandResult::error(std::format(
        "Unknown tree subcommand '{}'. Type 'help tree' for usage.", sub));
}

} // namespace QuasiLab::UI::Commands

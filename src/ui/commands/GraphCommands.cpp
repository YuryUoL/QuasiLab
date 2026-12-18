#include "quasilab/ui/commands/GraphCommands.h"

#include "quasilab/graph/Generators.h"
#include "quasilab/io/GraphJson.h"

#include <filesystem>
#include <format>

namespace QuasiLab::UI::Commands {

using Execution::CommandContext;
using Execution::CommandResult;

GraphCommands::GraphCommands(Context context)
    : m_context(std::move(context))
{
}

void GraphCommands::registerInto(Execution::CommandDispatcher& dispatcher) const
{
    dispatcher.registerCommand(
        "info", "info",
        "Displays graph invariants for the active graph.",
        "Prints vertices count |V|, edge count |E|, regularity, and connectivity.",
        [this](const CommandContext& ctx) { return handleInfo(ctx); });

    dispatcher.registerCommand(
        "delete", "delete [id]",
        "Deletes a graph from memory and the Explorer.",
        "If [id] is omitted, deletes the currently active graph.",
        [this](const CommandContext& ctx) { return handleDelete(ctx); });

    dispatcher.registerCommand(
        "clique", "clique <n>",
        "Generates a complete graph K_n.",
        "Parameters:\n  n : Number of vertices (2 <= n <= 50).",
        [this](const CommandContext& ctx) { return handleClique(ctx); });

    dispatcher.registerCommand(
        "addgraph",
        "addgraph <custom <name> <n> [u,v ...] | cycle <n> | path <n> | petersen | johnson <n> <k>>",
        "Creates a custom graph or a named graph type.",
        "Forms:\n"
        "  addgraph <name> <n> <u1,v1> [u2,v2 ...]  - Custom graph (legacy form)\n"
        "  addgraph custom <name> <n> <u1,v1> ...   - Explicit custom graph\n"
        "  addgraph cycle <n>                       - Cycle graph C_n (3 <= n <= 100)\n"
        "  addgraph path <n>                        - Path graph P_n (2 <= n <= 100)\n"
        "  addgraph petersen                        - Petersen graph (srg(10, 3, 0, 1))\n"
        "  addgraph johnson <n> <k>                 - Johnson graph J(n, k), 1 <= k <= n\n"
        "Examples:\n"
        "  addgraph bowtie 5 0,1 0,2 1,2 2,3 2,4 3,4\n"
        "  addgraph cycle 8\n"
        "  addgraph johnson 5 2",
        [this](const CommandContext& ctx) { return handleAddGraph(ctx); });

    dispatcher.registerCommand(
        "load", "load <file_path>",
        "Loads a graph from a JSON file.",
        "Reads a graph definition file formatted as JSON.",
        [this](const CommandContext& ctx) { return handleLoad(ctx); });

    dispatcher.registerCommand(
        "save", "save <file_path>",
        "Saves the currently active graph to a JSON file.",
        "Writes JSON containing vertex count and edge list.",
        [this](const CommandContext& ctx) { return handleSave(ctx); });
}

CommandResult GraphCommands::handleInfo(const CommandContext&) const
{
    const std::string id = m_context.activeGraphId();
    const auto* g = m_context.findGraph(id);
    if (g == nullptr)
        return CommandResult::error("No active graph loaded.");

    return CommandResult::ok(std::format(
        "Graph [{}]: |V|={}, |E|={}, Regular={}, Connected={}",
        id, g->numVertices(), g->numEdges(),
        g->isRegular() ? "Yes" : "No", g->isConnected() ? "Yes" : "No"));
}

CommandResult GraphCommands::handleDelete(const CommandContext& ctx) const
{
    const std::string target = ctx.args.empty() ? m_context.activeGraphId() : ctx.args[0];
    if (target.empty() || m_context.findGraph(target) == nullptr)
    {
        return CommandResult::error(std::format("Graph '{}' not found.", target));
    }
    m_context.deleteGraph(target);
    return CommandResult::ok(std::format("Deleted graph '{}'.", target));
}

CommandResult GraphCommands::handleClique(const CommandContext& ctx) const
{
    if (ctx.args.empty())
        return CommandResult::error("Missing parameter <n>.");
    int n = std::stoi(ctx.args[0]);
    if (n < 2 || n > 50)
        return CommandResult::error("n must be between 2 and 50.");
    m_context.setActiveGraph(std::format("k_{}", n), std::format("Clique K_{}", n),
                             Graph::Generators::makeComplete(static_cast<std::size_t>(n)));
    return CommandResult::ok(std::format("Constructed Complete Graph K_{}.", n));
}

CommandResult GraphCommands::handleAddGraph(const CommandContext& ctx) const
{
    if (ctx.args.empty())
        return CommandResult::error(
            "Usage: addgraph <custom <name> <n> [u,v ...] | cycle <n> | path <n> | petersen | johnson <n> <k>>");

    const std::string& type = ctx.args[0];
    if (type == "cycle")
        return addCycleGraph(ctx.args, 1);
    if (type == "path")
        return addPathGraph(ctx.args, 1);
    if (type == "petersen")
        return addPetersenGraph(ctx.args, 1);
    if (type == "johnson")
        return addJohnsonGraph(ctx.args, 1);
    if (type == "custom")
        return addCustomGraph(ctx.args, 1);
    return addCustomGraph(ctx.args, 0);
}

CommandResult GraphCommands::addCycleGraph(const std::vector<std::string>& args, std::size_t offset) const
{
    if (args.size() <= offset)
        return CommandResult::error("Missing parameter <n>.");
    int n = std::stoi(args[offset]);
    if (n < 3 || n > 100)
        return CommandResult::error("n must be between 3 and 100.");
    m_context.setActiveGraph(std::format("c_{}", n), std::format("Cycle C_{}", n),
                             Graph::Generators::makeCycle(static_cast<std::size_t>(n)));
    return CommandResult::ok(std::format("Constructed Cycle C_{}.", n));
}

CommandResult GraphCommands::addPathGraph(const std::vector<std::string>& args, std::size_t offset) const
{
    if (args.size() <= offset)
        return CommandResult::error("Missing parameter <n>.");
    int n = std::stoi(args[offset]);
    if (n < 2 || n > 100)
        return CommandResult::error("n must be between 2 and 100.");
    m_context.setActiveGraph(std::format("p_{}", n), std::format("Path P_{}", n),
                             Graph::Generators::makePath(static_cast<std::size_t>(n)));
    return CommandResult::ok(std::format("Constructed Path P_{}.", n));
}

CommandResult GraphCommands::addPetersenGraph(const std::vector<std::string>&, std::size_t) const
{
    m_context.setActiveGraph("petersen", "Petersen Graph", Graph::Generators::makePetersen());
    return CommandResult::ok("Constructed Petersen Graph (n=10, d=3).");
}

CommandResult GraphCommands::addJohnsonGraph(const std::vector<std::string>& args, std::size_t offset) const
{
    if (args.size() < offset + 2)
        return CommandResult::error("Usage: addgraph johnson <n> <k>");
    int n = std::stoi(args[offset]);
    int k = std::stoi(args[offset + 1]);
    if (k < 1 || k > n)
        return CommandResult::error("Must satisfy 1 <= k <= n.");
    m_context.setActiveGraph(std::format("j_{}_{}", n, k), std::format("Johnson J({}, {})", n, k),
                             Graph::Generators::makeJohnson(static_cast<std::size_t>(n), static_cast<std::size_t>(k)));
    return CommandResult::ok(std::format("Constructed Johnson J({}, {}).", n, k));
}

CommandResult GraphCommands::addCustomGraph(const std::vector<std::string>& args, std::size_t offset) const
{
    if (args.size() < offset + 2)
        return CommandResult::error("Usage: addgraph <name> <n> <u1,v1> ...");
    const std::string name = args[offset];
    int n = std::stoi(args[offset + 1]);
    if (n <= 0 || n > 2000)
        return CommandResult::error("n must be between 1 and 2000.");
    Graph::Graph g(static_cast<std::size_t>(n));
    for (std::size_t i = offset + 2; i < args.size(); ++i)
    {
        const auto& edgeStr = args[i];
        auto pos = edgeStr.find(',');
        if (pos == std::string::npos)
            return CommandResult::error("Invalid edge format. Expected u,v.");
        int u = std::stoi(edgeStr.substr(0, pos));
        int v = std::stoi(edgeStr.substr(pos + 1));
        if (u < 0 || u >= n || v < 0 || v >= n)
            return CommandResult::error("Edge out of bounds.");
        g.addEdge(static_cast<Graph::VertexId>(u), static_cast<Graph::VertexId>(v));
    }
    m_context.setActiveGraph(name, name, std::move(g));
    return CommandResult::ok(std::format("Graph '{}' created (|V|={}, |E|={}).", name, n, args.size() - offset - 2));
}

CommandResult GraphCommands::handleLoad(const CommandContext& ctx) const
{
    if (ctx.args.empty())
        return CommandResult::error("Missing <file_path>.");
    const std::string path = ctx.args[0];
    std::string err;
    auto g = IO::GraphJson::loadFromFile(path, &err);
    if (!g)
        return CommandResult::error(std::format("Failed to load: {}", err));

    const std::size_t numVertices = g->numVertices();
    const std::size_t numEdges = g->numEdges();
    std::filesystem::path p(path);
    std::string stem = p.stem().string();
    m_context.setActiveGraph(stem, stem, std::move(*g));
    return CommandResult::ok(std::format("Loaded '{}' (|V|={}, |E|={}).", path, numVertices, numEdges));
}

CommandResult GraphCommands::handleSave(const CommandContext& ctx) const
{
    if (ctx.args.empty())
        return CommandResult::error("Missing <file_path>.");
    const std::string id = m_context.activeGraphId();
    const auto* g = m_context.findGraph(id);
    if (g == nullptr)
        return CommandResult::error("No active graph loaded.");

    const std::string path = ctx.args[0];
    std::string err;
    if (!IO::GraphJson::saveToFile(*g, path, &err))
    {
        return CommandResult::error(std::format("Failed to save: {}", err));
    }
    return CommandResult::ok(std::format("Active graph '{}' saved to '{}'.", id, path));
}

} // namespace QuasiLab::UI::Commands

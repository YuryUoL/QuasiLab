#pragma once

#include "quasilab/execution/CommandDispatcher.h"
#include "quasilab/graph/Graph.h"

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

namespace QuasiLab::UI::Commands {

/**
 * @brief Registers graph-generation, inspection, deletion and IO commands.
 *
 * All graph-state access goes through the supplied context callbacks so the
 * command layer does not depend on MainWindow or Qt widgets.
 */
class GraphCommands {
public:
    struct Context {
        std::function<std::string()> activeGraphId;
        std::function<const Graph::Graph*(const std::string&)> findGraph;
        std::function<void(std::string, std::string, Graph::Graph)> setActiveGraph;
        std::function<void(const std::string&)> deleteGraph;
    };

    explicit GraphCommands(Context context);

    void registerInto(Execution::CommandDispatcher& dispatcher) const;

private:
    Execution::CommandResult handleInfo(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleDelete(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleClique(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleAddGraph(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleLoad(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleSave(const Execution::CommandContext& ctx) const;

    Execution::CommandResult addCycleGraph(const std::vector<std::string>& args, std::size_t offset) const;
    Execution::CommandResult addPathGraph(const std::vector<std::string>& args, std::size_t offset) const;
    Execution::CommandResult addPetersenGraph(const std::vector<std::string>& args, std::size_t offset) const;
    Execution::CommandResult addJohnsonGraph(const std::vector<std::string>& args, std::size_t offset) const;
    Execution::CommandResult addCustomGraph(const std::vector<std::string>& args, std::size_t offset) const;

    Context m_context;
};

} // namespace QuasiLab::UI::Commands

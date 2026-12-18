#pragma once

#include "quasilab/execution/CommandDispatcher.h"

#include <functional>

namespace QuasiLab::UI::Commands {

/**
 * @brief Registers console and canvas-view commands.
 */
class UiCommands {
public:
    struct Context {
        std::function<void()> clearConsole;
        std::function<bool()> variableVertexSize;
        std::function<void(bool)> setVariableVertexSize;
        std::function<void(double)> setVertexRadius;
        std::function<double()> vertexRadius;
        std::function<void(double)> setEdgeThickness;
        std::function<double()> edgeThickness;
    };

    explicit UiCommands(Context context);

    void registerInto(Execution::CommandDispatcher& dispatcher) const;

private:
    Execution::CommandResult handleClear(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleStyle(const Execution::CommandContext& ctx) const;

    Context m_context;
};

} // namespace QuasiLab::UI::Commands

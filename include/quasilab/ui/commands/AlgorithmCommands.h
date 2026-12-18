#pragma once

#include "quasilab/execution/CommandDispatcher.h"

#include <functional>

namespace QuasiLab::UI::Commands {

/**
 * @brief Registers algorithm selection and execution-control commands.
 */
class AlgorithmCommands {
public:
    struct Context {
        std::function<void(int)> selectMode;
        std::function<void()> step;
        std::function<void()> run;
        std::function<void()> reset;
    };

    explicit AlgorithmCommands(Context context);

    void registerInto(Execution::CommandDispatcher& dispatcher) const;

private:
    Execution::CommandResult handleAlgorithm(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleStep(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleRun(const Execution::CommandContext& ctx) const;
    Execution::CommandResult handleReset(const Execution::CommandContext& ctx) const;

    Context m_context;
};

} // namespace QuasiLab::UI::Commands

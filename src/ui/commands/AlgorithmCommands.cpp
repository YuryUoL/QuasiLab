#include "quasilab/ui/commands/AlgorithmCommands.h"

#include <string>

namespace QuasiLab::UI::Commands {

using Execution::CommandContext;
using Execution::CommandResult;

AlgorithmCommands::AlgorithmCommands(Context context)
    : m_context(std::move(context))
{
}

void AlgorithmCommands::registerInto(Execution::CommandDispatcher& dispatcher) const
{
    dispatcher.registerCommand(
        "algo", "algo <1wl|2wl>",
        "Switches between 1-WL (vertex coloring) and 2-WL (coherent configuration).",
        "Parameters:\n  1wl : 1-Dimensional Weisfeiler-Leman\n  2wl : 2-Dimensional Weisfeiler-Leman",
        [this](const CommandContext& ctx) { return handleAlgorithm(ctx); });

    dispatcher.registerCommand(
        "step", "step",
        "Advances the active algorithm (1-WL or 2-WL) by one iteration.",
        "Executes 1 step on the active partition.",
        [this](const CommandContext& ctx) { return handleStep(ctx); });

    dispatcher.registerCommand(
        "run", "run",
        "Runs active algorithm to equilibrium.",
        "Refines until no new classes emerge.",
        [this](const CommandContext& ctx) { return handleRun(ctx); });

    dispatcher.registerCommand(
        "reset", "reset",
        "Resets partition colors of active algorithm.",
        "Restores graph to initial atomic state.",
        [this](const CommandContext& ctx) { return handleReset(ctx); });
}

CommandResult AlgorithmCommands::handleAlgorithm(const CommandContext& ctx) const
{
    if (ctx.args.empty())
        return CommandResult::error("Specify '1wl' or '2wl'.");
    const std::string& choice = ctx.args[0];
    if (choice == "1wl" || choice == "1")
    {
        m_context.selectMode(0);
        return CommandResult::ok("Active algorithm switched to 1-WL.");
    }
    if (choice == "2wl" || choice == "2")
    {
        m_context.selectMode(1);
        return CommandResult::ok("Active algorithm switched to 2-WL.");
    }
    return CommandResult::error("Unknown mode. Choose '1wl' or '2wl'.");
}

CommandResult AlgorithmCommands::handleStep(const CommandContext&) const
{
    m_context.step();
    return CommandResult::ok();
}

CommandResult AlgorithmCommands::handleRun(const CommandContext&) const
{
    m_context.run();
    return CommandResult::ok();
}

CommandResult AlgorithmCommands::handleReset(const CommandContext&) const
{
    m_context.reset();
    return CommandResult::ok("Algorithm partition reset.");
}

} // namespace QuasiLab::UI::Commands

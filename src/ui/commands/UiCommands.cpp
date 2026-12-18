#include "quasilab/ui/commands/UiCommands.h"

#include <format>
#include <string>

namespace QuasiLab::UI::Commands {

using Execution::CommandContext;
using Execution::CommandResult;

UiCommands::UiCommands(Context context)
    : m_context(std::move(context))
{
}

void UiCommands::registerInto(Execution::CommandDispatcher& dispatcher) const
{
    dispatcher.registerCommand(
        "clear", "clear",
        "Clears the text in the mathematical console.",
        "Clears output history buffer.",
        [this](const CommandContext& ctx) { return handleClear(ctx); });

    dispatcher.registerCommand(
        "style", "style <varsize on|off|toggle | vertex <radius> | edge <width>>",
        "Controls vertex scaling, circle radius, and edge line thickness on the canvas.",
        "Examples:\n"
        "  style varsize on\n"
        "  style vertex 22\n"
        "  style edge 4.0",
        [this](const CommandContext& ctx) { return handleStyle(ctx); });
}

CommandResult UiCommands::handleClear(const CommandContext&) const
{
    m_context.clearConsole();
    return CommandResult::ok();
}

CommandResult UiCommands::handleStyle(const CommandContext& ctx) const
{
    if (ctx.args.empty())
    {
        return CommandResult::error("Usage: style <varsize on|off|toggle | vertex <radius> | edge <width>>");
    }

    const std::string& sub = ctx.args[0];
    if (sub == "varsize")
    {
        if (ctx.args.size() < 2)
        {
            return CommandResult::error("Usage: style varsize <on|off|toggle>");
        }
        bool nextState = m_context.variableVertexSize();
        if (ctx.args[1] == "on" || ctx.args[1] == "1" || ctx.args[1] == "true")
        {
            nextState = true;
        }
        else if (ctx.args[1] == "off" || ctx.args[1] == "0" || ctx.args[1] == "false")
        {
            nextState = false;
        }
        else if (ctx.args[1] == "toggle")
        {
            nextState = !nextState;
        }
        else
        {
            return CommandResult::error("Expected 'on', 'off', or 'toggle'.");
        }
        m_context.setVariableVertexSize(nextState);
        return CommandResult::ok(std::format("Variable vertex size: {}", nextState ? "ON" : "OFF"));
    }

    if (sub == "vertex")
    {
        if (ctx.args.size() < 2)
        {
            return CommandResult::error("Usage: style vertex <radius>");
        }
        double r = std::stod(ctx.args[1]);
        m_context.setVertexRadius(r);
        return CommandResult::ok(std::format("Vertex base radius set to {}.", m_context.vertexRadius()));
    }

    if (sub == "edge")
    {
        if (ctx.args.size() < 2)
        {
            return CommandResult::error("Usage: style edge <width>");
        }
        double w = std::stod(ctx.args[1]);
        m_context.setEdgeThickness(w);
        return CommandResult::ok(std::format("Edge thickness set to {}.", m_context.edgeThickness()));
    }

    return CommandResult::error(std::format("Unknown style subcommand '{}'.", sub));
}

} // namespace QuasiLab::UI::Commands

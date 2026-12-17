#include "quasilab/execution/CommandDispatcher.h"

#include <sstream>
#include <iomanip>
#include <algorithm>
#include <format>

namespace QuasiLab::Execution {

CommandDispatcher::CommandDispatcher() {
    // Register built-in help command
    registerCommand(
        "help",
        "help [command]",
        "Displays list of commands or detailed help for a specific command.",
        "Usage:\n"
        "  help           - Lists all registered commands with brief summaries.\n"
        "  help <command> - Shows in-depth syntax and description for <command>.",
        [this](const CommandContext& ctx) -> CommandResult {
            if (ctx.args.empty()) {
                return CommandResult::ok(generateOverviewHelp());
            }

            const std::string& targetCmd = ctx.args[0];
            auto detailed = generateDetailedHelp(targetCmd);
            if (detailed.has_value()) {
                return CommandResult::ok(*detailed);
            }
            return CommandResult::error(std::format("Unknown command '{}' for help.", targetCmd));
        }
    );
}

void CommandDispatcher::registerCommand(CommandDescriptor desc) {
    std::string key = desc.name;
    m_commands[key] = std::move(desc);
}

void CommandDispatcher::registerCommand(std::string name,
                                         std::string syntax,
                                         std::string summary,
                                         std::string detailedHelp,
                                         CommandHandler handler) {
    registerCommand(CommandDescriptor{
        .name = std::move(name),
        .syntax = std::move(syntax),
        .summary = std::move(summary),
        .detailedHelp = std::move(detailedHelp),
        .handler = std::move(handler)
    });
}

bool CommandDispatcher::hasCommand(std::string_view name) const {
    return m_commands.contains(name);
}

std::vector<std::string> CommandDispatcher::tokenize(std::string_view input) {
    std::vector<std::string> tokens;
    std::string current;
    bool inQuotes = false;

    for (char ch : input) {
        if (ch == '"' || ch == '\'') {
            inQuotes = !inQuotes;
        } else if (std::isspace(static_cast<unsigned char>(ch)) && !inQuotes) {
            if (!current.empty()) {
                tokens.push_back(current);
                current.clear();
            }
        } else {
            current += ch;
        }
    }
    if (!current.empty()) {
        tokens.push_back(current);
    }
    return tokens;
}

CommandResult CommandDispatcher::dispatch(std::string_view rawInput) {
    auto tokens = tokenize(rawInput);
    if (tokens.empty()) {
        return CommandResult::ok();
    }

    const std::string& cmdName = tokens[0];
    auto it = m_commands.find(cmdName);
    if (it == m_commands.end()) {
        return CommandResult::error(
            std::format("Unknown command '{}'. Type 'help' for a list of available commands.", cmdName)
        );
    }

    CommandContext ctx{
        .commandName = cmdName,
        .args = {tokens.begin() + 1, tokens.end()}
    };

    try {
        return it->second.handler(ctx);
    } catch (const std::exception& ex) {
        return CommandResult::error(std::format("Exception during '{}': {}", cmdName, ex.what()));
    }
}

std::string CommandDispatcher::generateOverviewHelp() const {
    std::ostringstream oss;
    oss << "=== QuasiLab Registered Commands ===\n\n";

    // Align column width
    std::size_t maxSyntaxLen = 0;
    for (const auto& [name, desc] : m_commands) {
        maxSyntaxLen = std::max(maxSyntaxLen, desc.syntax.size());
    }

    for (const auto& [name, desc] : m_commands) {
        oss << "  " << std::left << std::setw(static_cast<int>(maxSyntaxLen + 4)) << desc.syntax
            << desc.summary << "\n";
    }

    oss << "\nType 'help <command>' for in-depth documentation on parameters.";
    return oss.str();
}

std::optional<std::string> CommandDispatcher::generateDetailedHelp(std::string_view cmdName) const {
    auto it = m_commands.find(cmdName);
    if (it == m_commands.end()) {
        return std::nullopt;
    }

    const auto& desc = it->second;
    std::ostringstream oss;
    oss << "Command:     " << desc.name << "\n";
    oss << "Syntax:      " << desc.syntax << "\n";
    oss << "Summary:     " << desc.summary << "\n\n";
    oss << "Description:\n" << desc.detailedHelp;
    return oss.str();
}

} // namespace QuasiLab::Execution
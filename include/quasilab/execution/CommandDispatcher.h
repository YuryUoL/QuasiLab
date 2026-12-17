#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <span>
#include <map>
#include <functional>
#include <optional>

namespace QuasiLab::Execution {

/**
 * @brief Context passed to command handlers, including parsed arguments.
 */
struct CommandContext {
    std::string_view commandName;
    std::vector<std::string> args;
};

/**
 * @brief Result returned by a command execution.
 */
struct CommandResult {
    bool success{true};
    std::string output;

    static CommandResult ok(std::string msg = "") {
        return CommandResult{.success = true, .output = std::move(msg)};
    }
    static CommandResult error(std::string msg) {
        return CommandResult{.success = false, .output = std::move(msg)};
    }
};

using CommandHandler = std::function<CommandResult(const CommandContext&)>;

/**
 * @brief Metadata and execution descriptor for a single command.
 */
struct CommandDescriptor {
    std::string name;
    std::string syntax;            // e.g. "cycle <n>"
    std::string summary;           // e.g. "Generates cycle graph C_n"
    std::string detailedHelp;      // Detailed description and parameter bounds
    CommandHandler handler;
};

/**
 * @brief Self-contained command registry and execution engine.
 *
 * Provides:
 *  - Automatic 'help' and 'help <command>' synthesis.
 *  - Tokenization of command strings with basic quote-handling.
 *  - Clean separation from GUI/Qt code.
 */
class CommandDispatcher {
public:
    CommandDispatcher();

    // Register a command with full documentation
    void registerCommand(CommandDescriptor desc);

    // Convenience overload for concise registration
    void registerCommand(std::string name,
                         std::string syntax,
                         std::string summary,
                         std::string detailedHelp,
                         CommandHandler handler);

    // Executes a raw command line input string
    [[nodiscard]] CommandResult dispatch(std::string_view rawInput);

    // Help inspection
    [[nodiscard]] std::string generateOverviewHelp() const;
    [[nodiscard]] std::optional<std::string> generateDetailedHelp(std::string_view cmdName) const;

    [[nodiscard]] bool hasCommand(std::string_view name) const;

private:
    [[nodiscard]] static std::vector<std::string> tokenize(std::string_view input);

    std::map<std::string, CommandDescriptor, std::less<>> m_commands;
};

} // namespace QuasiLab::Execution
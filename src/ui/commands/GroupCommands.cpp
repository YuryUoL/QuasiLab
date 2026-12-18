#include "quasilab/ui/commands/GroupCommands.h"

#include "quasilab/graph/Graph.h"
#include "quasilab/groups/GraphAutomorphism.h"

#include <charconv>
#include <format>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace QuasiLab::UI::Commands
{

using Execution::CommandContext;
using Execution::CommandResult;

namespace
{

std::string joinArgs(const std::vector<std::string>& args, std::size_t start)
{
    std::string out;
    for (std::size_t i = start; i < args.size(); ++i) {
        if (i > start)
            out += ' ';
        out += args[i];
    }
    return out;
}

std::optional<std::size_t> parseSize(const std::string& text)
{
    unsigned long long value = 0;
    const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
    if (result.ec != std::errc{} || result.ptr != text.data() + text.size())
        return std::nullopt;
    if (value > static_cast<unsigned long long>(std::numeric_limits<std::size_t>::max()))
        return std::nullopt;
    return static_cast<std::size_t>(value);
}

std::optional<Groups::Point> parsePoint(const std::string& text)
{
    const auto value = parseSize(text);
    if (!value.has_value() ||
        *value > static_cast<std::size_t>(std::numeric_limits<Groups::Point>::max())) {
        return std::nullopt;
    }
    return static_cast<Groups::Point>(*value);
}

std::string joinPoints(const std::vector<Groups::Point>& points)
{
    std::string out;
    for (std::size_t i = 0; i < points.size(); ++i) {
        if (i > 0)
            out += ", ";
        out += std::to_string(points[i]);
    }
    return out;
}

std::string formatOrbits(const std::vector<std::vector<Groups::Point>>& orbits)
{
    std::string out;
    for (std::size_t i = 0; i < orbits.size(); ++i) {
        if (i > 0)
            out += ", ";
        out += "{";
        out += joinPoints(orbits[i]);
        out += "}";
    }
    return out;
}

std::string formatPointVector(const std::vector<Groups::Point>& points)
{
    std::string out = "[";
    out += joinPoints(points);
    out += "]";
    return out;
}

std::string formatOrbitsMultiLine(const std::vector<std::vector<Groups::Point>>& orbits)
{
    if (orbits.empty())
        return "    (none)\n";
    std::string out;
    for (std::size_t i = 0; i < orbits.size(); ++i) {
        out += std::format("    O{} = {{{}}} (size {})\n",
                           i, joinPoints(orbits[i]), orbits[i].size());
    }
    return out;
}

std::string formatStrongGeneratorList(const std::vector<Groups::Image>& generators)
{
    if (generators.empty())
        return "()";
    std::string out;
    for (std::size_t i = 0; i < generators.size(); ++i) {
        if (i > 0)
            out += ", ";
        out += Groups::formatCycleNotation(generators[i]);
    }
    return out;
}

std::string generatorVerificationText(
    const Groups::GroupSession& session,
    const Groups::GeneratorRecord& record)
{
    if (!session.activeGraph().hasGraph()) {
        if (record.origin.graphId.empty())
            return "unverified abstract generator (no active graph)";
        return std::format("previously verified for [{}], no active graph",
                           record.origin.graphId);
    }
    if (session.isGeneratorVerifiedForActiveGraph(record))
        return std::format("verified automorphism of active graph '{}' [{}]",
                           session.activeGraph().name, session.activeGraph().id);
    if (!record.origin.graphId.empty())
        return std::format("unverified for active graph (verified for previous graph [{}]; invalidated)",
                           record.origin.graphId);
    return std::format("unverified for active graph '{}' [{}]",
                       session.activeGraph().name, session.activeGraph().id);
}

std::string helpText()
{
    return
        "Usage: group <subcommand> [...]\n"
        "Subcommands:\n"
        "  group create <degree> [name]     Create a trivial group on {0,...,degree-1}\n"
        "  group add <cycle notation>       Transactionally add a generator, e.g. group add (0 1 2)\n"
        "  group info                       Show overview, order, orbits, verification state\n"
        "  group generators                 List original generators with provenance and status\n"
        "  group order                      Print exact group order (arbitrary precision)\n"
        "  group orbits                     List point orbits\n"
        "  group check <cycle notation>     Check validity, group membership and graph automorphism\n"
        "  group stabilizer <point>         Inspect point stabilizer and orbit-stabilizer identity\n"
        "  group base [show|add <p>|undo|clear]\n"
        "                                   Inspect/update the manual stabilizer chain\n"
        "  group bsgs                       Inspect Permutalib's automatic BSGS base/strong generators\n"
        "  group demo                       Create S3 on 3 points (works when no incompatible graph is active)\n"
        "\n"
        "Conventions:\n"
        "  - Cycle notation: disjoint cycles, e.g. (0 1 2)(3 4); '()', 'id', 'identity' are identity.\n"
        "  - Composition: permutations act on the right; (p*q)(i) = q(p(i)), matching Permutalib.\n"
        "  - When an active graph exists, every inserted generator is checked as an exact\n"
        "    color-preserving graph automorphism. If no graph is active, abstract groups are allowed\n"
        "    and clearly marked unverified.\n"
        "  - Group verification only ever claims a verified subgroup, never the full automorphism group.\n";
}

} // namespace

GroupCommands::GroupCommands(Context context)
    : m_context(std::move(context))
{
}

void GroupCommands::registerInto(Execution::CommandDispatcher& dispatcher) const
{
    dispatcher.registerCommand(
        "group",
        "group <create|add|info|generators|order|orbits|check|stabilizer|base|bsgs|demo|help> ...",
        "Constructs and explores permutation groups with Permutalib.",
        helpText(),
        [this](const CommandContext& ctx) { return handleGroup(ctx); });
}

CommandResult GroupCommands::handleGroup(const CommandContext& ctx) const
{
    if (m_context.session == nullptr)
        return CommandResult::error("Group session is not initialized.");

    Groups::GroupSession& session = *m_context.session;
    auto refresh = [this]()
    {
        if (m_context.refreshUi)
            m_context.refreshUi();
    };

    if (ctx.args.empty() || ctx.args[0] == "help")
        return CommandResult::ok(helpText());

    const std::string& sub = ctx.args[0];

    if (sub == "create")
    {
        if (ctx.args.size() < 2)
            return CommandResult::error("Usage: group create <degree> [name]");
        const auto degree = parseSize(ctx.args[1]);
        if (!degree.has_value())
            return CommandResult::error(std::format("Invalid degree '{}'.", ctx.args[1]));
        if (*degree > 4096)
            return CommandResult::error("Degree too large for interactive construction (max 4096).");
        const std::string name = ctx.args.size() >= 3 ? joinArgs(ctx.args, 2) : std::string{};
        session.createGroup(*degree, name);
        refresh();
        return CommandResult::ok(std::format(
            "Created group '{}' of degree {}. Verification: {}",
            session.groupName(), session.group().degree(),
            session.graphVerificationDescription()));
    }

    if (sub == "demo")
    {
        if (session.activeGraph().hasGraph() &&
            session.activeGraph().graph->numVertices() != 3) {
            return CommandResult::error(std::format(
                "S3 demo needs degree 3, but active graph '{}' [{}] has {} vertices. "
                "Delete the active graph or select a 3-vertex graph first.",
                session.activeGraph().name, session.activeGraph().id,
                session.activeGraph().graph->numVertices()));
        }
        session.createGroup(3, "S3");
        std::string output = "Created group 'S3' of degree 3.\n";
        const auto first = session.addGeneratorText("(0 1)");
        output += std::format("[{}] {}\n", Groups::insertionStatusName(first.status), first.message);
        if (!first.accepted()) {
            refresh();
            return CommandResult::error(output);
        }
        const auto second = session.addGeneratorText("(1 2)");
        output += std::format("[{}] {}", Groups::insertionStatusName(second.status), second.message);
        refresh();
        if (!second.accepted())
            return CommandResult::error(output);
        output += std::format("\nOrder: {}, Orbits: {}",
                              session.group().orderString(),
                              formatOrbits(session.group().orbits()));
        return CommandResult::ok(output);
    }

    if (sub == "add")
    {
        if (ctx.args.size() < 2)
            return CommandResult::error("Usage: group add <cycle notation>");
        const std::string text = joinArgs(ctx.args, 1);
        const auto outcome = session.addGeneratorText(text);
        refresh();
        const std::string output = std::format("[{}] {}",
                                               Groups::insertionStatusName(outcome.status),
                                               outcome.message);
        return outcome.accepted() ? CommandResult::ok(output) : CommandResult::error(output);
    }

    if (!session.hasGroup())
        return CommandResult::error("No group active. Use 'group create <degree> [name]' first.");

    const auto& group = session.group();

    if (sub == "info")
    {
        const auto orbits = group.orbits();
        const auto bsgs = group.bsgsInfo();
        std::size_t redundantCount = 0;
        for (const auto& record : group.originalGenerators()) {
            if (record.redundant)
                ++redundantCount;
        }

        std::string out;
        out += std::format("Group: {}\n", session.groupName());
        out += std::format("Degree: {}\n", group.degree());
        out += std::format("Original generators: {} ({} redundant)\n",
                           group.originalGenerators().size(), redundantCount);
        out += std::format("Strong generators (Permutalib): {}\n", group.strongGenerators().size());
        out += std::format("Order: {}\n", group.orderString());
        out += std::format("Orbits: {} — {}\n", orbits.size(), formatOrbits(orbits));
        out += std::format("Trivial: {}\n", group.isTrivial() ? "yes" : "no");
        out += std::format("Manual base: {} — is base: {}\n",
                           formatPointVector(session.manualBase()),
                           session.manualChainIsBase() ? "yes" : "no");
        out += std::format("BSGS base (Permutalib): {}\n", formatPointVector(bsgs.base));
        out += std::format("Graph verification: {} — {}\n",
                           Groups::graphVerificationStateName(session.graphVerificationState()),
                           session.graphVerificationDescription());
        return CommandResult::ok(out);
    }

    if (sub == "generators")
    {
        const auto& records = group.originalGenerators();
        std::string out = std::format("Original generators of '{}' (degree {}):\n",
                                      session.groupName(), group.degree());
        if (records.empty()) {
            out += "  (none — trivial subgroup)\n";
        } else {
            for (std::size_t i = 0; i < records.size(); ++i) {
                const auto& record = records[i];
                const auto moved = Groups::movedPoints(record.permutation);
                const auto fixed = Groups::fixedPoints(record.permutation);
                out += std::format("  #{}: {} | moved {{{}}} | fixed {{{}}}",
                                   i, Groups::formatCycleNotation(record.permutation),
                                   joinPoints(moved), joinPoints(fixed));
                if (record.redundant)
                    out += " | redundant";
                out += std::format("\n      origin: {}\n      status: {}\n",
                                   record.origin.describe(),
                                   generatorVerificationText(session, record));
            }
        }
        out += std::format("Strong generators: {}\n",
                           formatStrongGeneratorList(group.strongGenerators()));
        const auto bsgs = group.bsgsInfo();
        out += std::format("BSGS base: {}\n", formatPointVector(bsgs.base));
        return CommandResult::ok(out);
    }

    if (sub == "order")
        return CommandResult::ok(std::format("Order: {}", group.orderString()));

    if (sub == "orbits")
    {
        const auto orbits = group.orbits();
        std::string out = std::format("Orbits of '{}' (degree {}, {} orbit(s)):\n",
                                      session.groupName(), group.degree(), orbits.size());
        out += formatOrbitsMultiLine(orbits);
        return CommandResult::ok(out);
    }

    if (sub == "check")
    {
        if (ctx.args.size() < 2)
            return CommandResult::error("Usage: group check <cycle notation>");
        std::string parseError;
        const auto parsed = Groups::parseCycleNotation(joinArgs(ctx.args, 1),
                                                       group.degree(), &parseError);
        if (!parsed.has_value())
            return CommandResult::error("Invalid permutation: " + parseError + ".");

        const bool member = group.contains(*parsed);
        std::string out = std::format("Permutation: {}\n", Groups::formatCycleNotation(*parsed));
        out += std::format("Moved points: {{{}}}  Fixed points: {{{}}}\n",
                           joinPoints(Groups::movedPoints(*parsed)),
                           joinPoints(Groups::fixedPoints(*parsed)));
        out += std::format("Member of '{}': {}\n", session.groupName(), member ? "yes" : "no");

        if (session.activeGraph().hasGraph()) {
            const auto graphCheck = Groups::verifyGraphAutomorphism(
                *session.activeGraph().graph, *parsed);
            out += std::format("Automorphism of active graph '{}' [{}]: {}",
                               session.activeGraph().name, session.activeGraph().id,
                               graphCheck.valid ? "yes" : "no");
            if (!graphCheck.valid)
                out += std::format(" ({})", graphCheck.reason);
            out += "\n";
        } else {
            out += "Automorphism of active graph: not applicable (no active graph; abstract group)\n";
        }
        return CommandResult::ok(out);
    }

    if (sub == "stabilizer")
    {
        if (ctx.args.size() != 2)
            return CommandResult::error("Usage: group stabilizer <point>");
        const auto point = parsePoint(ctx.args[1]);
        if (!point.has_value())
            return CommandResult::error(std::format("Invalid point '{}'.", ctx.args[1]));
        std::string error;
        const auto info = session.pointStabilizer(*point, &error);
        if (!info.has_value())
            return CommandResult::error(error);
        std::string out = std::format("Stabilizer of point {} in '{}':\n",
                                      info->point, session.groupName());
        out += std::format("  |G| = {}\n", info->order);
        out += std::format("  Orbit of {} in G: size {}\n", info->point, info->orbitSize);
        out += std::format("  |Stab_G({})| = {}\n", info->point, info->stabilizerOrder);
        out += std::format("  Orbit-stabilizer: {} [{}]\n",
                           info->orbitStabilizerIdentity,
                           info->orbitStabilizerHolds ? "verified" : "FAILED");
        out += std::format("  Stabilizer trivial: {}\n", info->trivial ? "yes" : "no");
        out += "  Stabilizer orbits:\n";
        out += formatOrbitsMultiLine(info->stabilizerOrbits);
        return CommandResult::ok(out);
    }

    if (sub == "base")
    {
        const std::string action = ctx.args.size() >= 2 ? ctx.args[1] : "show";
        if (action == "show" || action == "list") {
            if (ctx.args.size() > 2)
                return CommandResult::error("Usage: group base show");
            const auto chain = session.manualChain();
            std::string out = "Manual stabilizer chain (base selected by user; distinct from Permutalib BSGS base)\n";
            out += std::format("Manual base sequence: {}\n", formatPointVector(session.manualBase()));
            for (const auto& level : chain) {
                if (level.index == 0) {
                    out += std::format("Level 0: G, order {}\n", level.order);
                    out += std::format("  Trivial: {}\n", level.trivial ? "yes" : "no");
                    out += "  Orbits:\n";
                    out += formatOrbitsMultiLine(level.orbits);
                } else {
                    out += std::format("Level {}: Stab of base point {}\n",
                                       level.index, level.basePoint.value_or(0));
                    out += std::format("  Order: {}  Trivial: {}\n",
                                       level.order, level.trivial ? "yes" : "no");
                    out += std::format("  Orbit of {} in previous level: {{{}}} (size {})\n",
                                       level.basePoint.value_or(0),
                                       joinPoints(level.previousOrbit),
                                       level.orbitSize);
                    out += std::format("  Orbit-stabilizer: {} [{}]\n",
                                       level.orbitStabilizerIdentity,
                                       level.orbitStabilizerHolds ? "verified" : "FAILED");
                    out += "  Orbits:\n";
                    out += formatOrbitsMultiLine(level.orbits);
                }
            }
            out += std::format("Manual sequence is a base: {} ({})\n",
                               session.manualChainIsBase() ? "yes" : "no",
                               session.manualChainIsBase()
                                   ? "final stabilizer is trivial"
                                   : "final stabilizer is still non-trivial");
            return CommandResult::ok(out);
        }

        if (action == "add" || action == "push") {
            if (ctx.args.size() != 3)
                return CommandResult::error("Usage: group base add <point>");
            const auto point = parsePoint(ctx.args[2]);
            if (!point.has_value())
                return CommandResult::error(std::format("Invalid point '{}'.", ctx.args[2]));
            std::string error;
            if (!session.addBasePoint(*point, &error))
                return CommandResult::error(error);
            refresh();
            const auto chain = session.manualChain();
            return CommandResult::ok(std::format(
                "Added base point {}. Manual base: {} | final order: {} | is base: {}",
                *point, formatPointVector(session.manualBase()),
                chain.empty() ? std::string("?") : chain.back().order,
                session.manualChainIsBase() ? "yes" : "no"));
        }

        if (action == "undo" || action == "remove" || action == "pop") {
            if (ctx.args.size() > 2)
                return CommandResult::error("Usage: group base undo");
            std::string error;
            if (!session.removeLastBasePoint(&error))
                return CommandResult::error(error);
            refresh();
            return CommandResult::ok(std::format(
                "Removed last base point. Manual base: {} | is base: {}",
                formatPointVector(session.manualBase()),
                session.manualChainIsBase() ? "yes" : "no"));
        }

        if (action == "clear" || action == "reset") {
            if (ctx.args.size() > 2)
                return CommandResult::error("Usage: group base clear");
            session.clearManualBase();
            refresh();
            return CommandResult::ok("Cleared manual base.");
        }

        return CommandResult::error(std::format(
            "Unknown base action '{}'. Use show|add <point>|undo|clear.", action));
    }

    if (sub == "bsgs")
    {
        const auto info = session.bsgsInfo();
        std::string out = "Automatic Permutalib BSGS inspection (base may differ from manual base)\n";
        out += std::format("Order: {}\n", info.order);
        out += std::format("Base: {}\n", formatPointVector(info.base));
        out += std::format("Strong generators: {}\n",
                           formatStrongGeneratorList(info.strongGenerators));
        if (info.levels.empty()) {
            out += "Stabilizer chain has no non-trivial orbit levels (trivial group).\n";
        } else {
            for (const auto& level : info.levels) {
                out += std::format("Level {}: base point {}, orbit {{{}}} (size {}), level order {}\n",
                                   level.index, level.basePoint, joinPoints(level.orbit),
                                   level.orbit.size(), level.levelOrder);
                out += std::format("  level strong generators: {}\n",
                                   formatStrongGeneratorList(level.generators));
            }
            const auto& top = info.levels.front();
            out += std::format("Product of orbit sizes along chain (level 0): {} | matches |G|: {}\n",
                               top.levelOrder, top.levelOrder == info.order ? "yes" : "no");
        }
        return CommandResult::ok(out);
    }

    return CommandResult::error(std::format(
        "Unknown group subcommand '{}'. Try 'group help'.", sub));
}

} // namespace QuasiLab::UI::Commands

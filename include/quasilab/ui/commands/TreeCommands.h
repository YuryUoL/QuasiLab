#pragma once

#include "quasilab/execution/CommandDispatcher.h"

#include <functional>

namespace QuasiLab::Search {
class SearchTree;
}

namespace QuasiLab::UI::Commands {

/**
 * @brief Registers `tree` commands for navigating and expanding the
 *        individualization-refinement search tree.
 */
class TreeCommands {
public:
    struct Context {
        std::function<void()> resetTree;
        std::function<void()> refreshDock;
        std::function<void(int)> viewNode;
    };

    TreeCommands(Search::SearchTree& tree, Context context);

    void registerInto(Execution::CommandDispatcher& dispatcher) const;

private:
    Execution::CommandResult handleTree(const Execution::CommandContext& ctx) const;

    Search::SearchTree* m_tree{nullptr};
    Context m_context;
};

} // namespace QuasiLab::UI::Commands

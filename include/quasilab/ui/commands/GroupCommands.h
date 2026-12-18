#pragma once

#include "quasilab/execution/CommandDispatcher.h"
#include "quasilab/groups/GroupSession.h"

#include <functional>

namespace QuasiLab::UI::Commands
{

/**
 * @brief Registers permutation-group commands backed by a shared GroupSession.
 *
 * The session is owned by MainWindow so console commands and the Algebra View
 * always manipulate the same group, manual base, and graph verification state.
 */
class GroupCommands
{
public:
    struct Context
    {
        Groups::GroupSession* session{nullptr};
        std::function<void()> refreshUi;
    };

    explicit GroupCommands(Context context);

    void registerInto(Execution::CommandDispatcher& dispatcher) const;

private:
    Execution::CommandResult handleGroup(const Execution::CommandContext& ctx) const;

    Context m_context;
};

} // namespace QuasiLab::UI::Commands

#pragma once

#include "Oryx/Dashboard/Feed/ReplayLog.h"
#include "Oryx/Game/IGame.h"

namespace oryx
{

constexpr uint64_t k_no_record = std::numeric_limits<uint64_t>::max();

// The game state a replay shows: rebuilt from the log's header (game, params, prefix) and the chosen actions before the playhead, with the last state cached so a step is one apply or undo.
struct ReplayPosition
{
    UniquePtr<IGame> game;
    UniquePtr<IState> state;
    std::vector<ActionId> prefix;
    // Everything applied to `state` since the match's first position, prefix included.
    std::vector<ActionId> applied;
    uint64_t match = k_no_record;
    uint64_t match_first = 0;
    // The applied count that could not be reached, or k_no_record.
    uint64_t failed_at = k_no_record;
    // Bumps whenever `state` changes.
    uint64_t revision = 0;
    std::string status;
};

// Never throws: an unknown game, bad params or an illegal prefix leave the position without a state and say why in `status`.
void replay_position_open(ReplayPosition& position, const ReplayHeader& header);
void replay_position_close(ReplayPosition& position);
// Shows the position before decision `index`, or with `after` the one it leads to (a match's result included). An action that does not fit (illegal, wrong player, chance outcome not in the log, a move taken back) stops at the last good position and sets `status`.
void replay_position_seek(ReplayPosition& position, ReplayLog& log, uint64_t index, bool after = false);

[[nodiscard]] inline const IState* replay_position_state(const ReplayPosition& position) { return position.state.get(); }
[[nodiscard]] inline bool replay_position_degraded(const ReplayPosition& position) { return !position.status.empty(); }

} // namespace oryx

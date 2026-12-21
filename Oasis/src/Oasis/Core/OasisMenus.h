#pragma once

#include "Options.h"
#include "RecordingObserver.h"

#ifdef OX_ENABLE_GRAPHICS

namespace oasis
{

// A request to change game or opponent that waits for the person to confirm when a match is under way.
struct SwitchState
{
    bool pending = false;
    // The confirm dialog still has to be opened (ids are scoped, so that happens at the top level, not inside the menu that asked).
    bool confirm_requested = false;
    std::string game;
    std::string opponent;
    // Start Recording was chosen mid-match and waits for "record from here" or "restart the match".
    bool record_pending = false;
    bool record_requested = false;
};

// File menu of the menu bar being built: opens a replay through the dashboard's dialog and closes it.
// Open/Close Replay and Start/Stop Recording; a recording goes to replay.dir as game-opponent-time.jsonl.
// Starting a recording mid-match asks (answer_record) whether to record from the current position or restart the match first; no recording starts while a replay is open.
void file_menu(oryx::Dashboard& dashboard, RecordingObserver& recorder, SwitchState& state, const oryx::BoardLayer* board);
// Game and Opponent menus of the menu bar being built: a pick asks for a switch, which starts at once without a move played and otherwise waits in `state` for answer_switch. Disabled while `locked` (a replay owns the board).
void game_menu(SwitchState& state, const oryx::BoardLayer* board, oryx::DashboardFeed& feed, bool locked);
void opponent_menu(SwitchState& state, const oryx::BoardLayer* board, oryx::DashboardFeed& feed, bool locked);
// Draws the confirm dialog while a switch waits and carries out the answer; call at the top level of the frame.
void answer_switch(SwitchState& state, oryx::DashboardFeed& feed);
// Draws the mid-match recording question and carries out the answer; call at the top level of the frame.
void answer_record(SwitchState& state, RecordingObserver& recorder, const oryx::BoardLayer* board, oryx::DashboardFeed& feed);

} // namespace oasis

#endif

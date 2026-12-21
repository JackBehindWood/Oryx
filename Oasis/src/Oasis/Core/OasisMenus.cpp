#include "OasisMenus.h"

#ifdef OX_ENABLE_GRAPHICS

namespace oasis
{

namespace
{

using namespace oryx;

constexpr const char* k_confirm = "Switch match?";
constexpr const char* k_record_question = "Start recording?";

void start_recording(RecordingObserver& recorder, const BoardLayer* board)
{
    try
    {
        const std::string name = replay_file_name(board != nullptr ? board->game_name() : std::string(), board != nullptr ? board->opponent_name() : std::string(), std::time(nullptr));
        recorder.start((settings_of<ReplaySettings>().dir / name).string());
    }
    catch (const Error& error)
    {
        error.log();
    }
}

void dispatch_switch(SwitchState& state, DashboardFeed& feed)
{
    feed.clear_at_next_match();
    StartMatchEvent request(state.game, state.opponent);
    Application::Get().post_event(request);
}

void request_switch(SwitchState& state, const BoardLayer* board, DashboardFeed& feed, const std::string& game, const std::string& opponent)
{
    if (board == nullptr || ((game.empty() || game == board->game_name()) && (opponent.empty() || opponent == board->opponent_name())))
    {
        return;
    }
    state.game = game;
    state.opponent = opponent;
    if (!board->match_in_progress())
    {
        dispatch_switch(state, feed);
        return;
    }
    state.pending = true;
    state.confirm_requested = true;
}

} // namespace

void file_menu(Dashboard& dashboard, RecordingObserver& recorder, SwitchState& state, const BoardLayer* board)
{
    if (!gui::begin_menu("File"))
    {
        return;
    }
    if (gui::menu_item("Open Replay...").clicked)
    {
        dashboard.prompt_open_replay();
    }
    {
        gui::DisabledScope none_open(!dashboard.replaying());
        if (gui::menu_item("Close Replay").clicked)
        {
            dashboard.close_replay();
        }
    }
    gui::separator();
    {
        gui::DisabledScope locked(dashboard.replaying() && !recorder.recording());
        if (gui::menu_item(recorder.recording() ? "Stop Recording" : "Start Recording").clicked)
        {
            if (recorder.recording())
            {
                recorder.stop();
            }
            else if (board != nullptr && board->match_in_progress())
            {
                state.record_pending = true;
                state.record_requested = true;
            }
            else
            {
                start_recording(recorder, board);
            }
        }
    }
    gui::end_menu();
}

void game_menu(SwitchState& state, const BoardLayer* board, DashboardFeed& feed, bool locked)
{
    gui::DisabledScope disabled(locked);
    if (!gui::begin_menu("Game"))
    {
        return;
    }
    for (const std::string& name : selection::creatable_games())
    {
        if (gui::menu_item(name, board != nullptr && name == board->game_name()).clicked)
        {
            request_switch(state, board, feed, name, std::string());
        }
    }
    gui::end_menu();
}

void opponent_menu(SwitchState& state, const BoardLayer* board, DashboardFeed& feed, bool locked)
{
    gui::DisabledScope disabled(locked);
    if (!gui::begin_menu("Opponent"))
    {
        return;
    }
    if (board != nullptr)
    {
        for (const std::string& name : selection::opponents_for(board->game_name()))
        {
            if (gui::menu_item(name, name == board->opponent_name()).clicked)
            {
                request_switch(state, board, feed, std::string(), name);
            }
        }
    }
    gui::end_menu();
}

void answer_switch(SwitchState& state, DashboardFeed& feed)
{
    if (!state.pending)
    {
        return;
    }
    if (state.confirm_requested)
    {
        state.confirm_requested = false;
        gui::open_modal(k_confirm);
    }
    const std::string& target = state.game.empty() ? state.opponent : state.game;
    const gui::ModalChoice choice = gui::confirm(k_confirm, gui::context().arena().format("Switching to %s ends the current match and its progress is lost.", target.c_str()), "Switch", "Cancel");
    if (choice == gui::ModalChoice::None)
    {
        return;
    }
    state.pending = false;
    if (choice == gui::ModalChoice::Confirmed)
    {
        dispatch_switch(state, feed);
    }
}

void answer_record(SwitchState& state, RecordingObserver& recorder, const BoardLayer* board, DashboardFeed& feed)
{
    if (!state.record_pending)
    {
        return;
    }
    if (state.record_requested)
    {
        state.record_requested = false;
        gui::open_modal(k_record_question);
    }
    bool open = gui::begin_modal(k_record_question);
    if (!open)
    {
        state.record_pending = false;
        return;
    }
    gui::label("A match is under way. Record from the current position, or restart the match so the recording starts from the beginning?");
    gui::begin_row("buttons", gui::RowOptions{ grow(), fit(), {}, gui::context().gui_theme().spacing, Align::End });
    bool here = gui::button("Record from here").clicked;
    bool restart = gui::button("Restart match").clicked;
    bool cancel = gui::button("Cancel").clicked;
    gui::end_row();
    if (here || restart || cancel)
    {
        gui::close_current_modal();
        state.record_pending = false;
    }
    gui::end_modal();
    if (here || restart)
    {
        start_recording(recorder, board);
    }
    if (restart && board != nullptr)
    {
        state.game = board->game_name();
        state.opponent = board->opponent_name();
        dispatch_switch(state, feed);
    }
}

} // namespace oasis

#endif

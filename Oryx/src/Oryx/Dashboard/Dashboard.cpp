#include "oxpch.h"
#include "Oryx/Dashboard/Dashboard.h"

#include "Oryx/Board/Graphics/DecisionAnnotations.h"
#include "Oryx/Board/Graphics/PresenterActionDescriber.h"
#include "Oryx/Interface/Workbench/Workbenches.h"

namespace oryx
{

namespace
{

constexpr float k_view_min_width = 160.0f;
constexpr float k_view_min_height = 96.0f;
constexpr float k_board_min_width = 200.0f;
constexpr float k_board_min_height = 120.0f;
constexpr const char* k_open_prompt = "Open replay";
constexpr size_t k_listed_recordings = 8;
constexpr float k_open_prompt_width = 480.0f;

struct TransportCommand
{
    const char* id;
    const char* label;
};

constexpr TransportCommand k_transport[] = {
    { "replay_play_pause", "Replay: play / pause" },
    { "replay_step_back", "Replay: step back" },
    { "replay_step_forward", "Replay: step forward" },
    { "replay_previous_match", "Replay: previous match" },
    { "replay_next_match", "Replay: next match" },
    { "replay_to_start", "Replay: first decision" },
    { "replay_to_end", "Replay: last decision" },
};

std::string slug_of(std::string_view title)
{
    std::string slug;
    for (const char c : title)
    {
        slug += std::isalnum(static_cast<unsigned char>(c)) ? static_cast<char>(std::tolower(static_cast<unsigned char>(c))) : '-';
    }
    return slug;
}

AnnotationFlags flags_of(const DashboardSettings& settings)
{
    AnnotationFlags flags;
    for (const std::string& name : settings.annotations)
    {
        flags.heat = flags.heat || name == "heat";
        flags.chosen = flags.chosen || name == "chosen";
        flags.value = flags.value || name == "value";
    }
    return flags;
}

std::string cleaned_path(std::string_view raw)
{
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.front())))
    {
        raw.remove_prefix(1);
    }
    while (!raw.empty() && std::isspace(static_cast<unsigned char>(raw.back())))
    {
        raw.remove_suffix(1);
    }
    if (raw.size() >= 2 && (raw.front() == '"' || raw.front() == '\'') && raw.back() == raw.front())
    {
        raw = raw.substr(1, raw.size() - 2);
    }
    std::string path;
    for (size_t i = 0; i < raw.size(); ++i)
    {
        // A terminal escapes spaces in a dragged path.
        if (raw[i] == '\\' && i + 1 < raw.size() && raw[i + 1] == ' ')
        {
            continue;
        }
        path += raw[i];
    }
    return path;
}

FeedOptions feed_options(const DashboardSettings& settings)
{
    FeedOptions options;
    options.capacity = settings.history;
    options.max_tree_nodes = settings.max_tree_nodes;
    return options;
}

} // namespace

Dashboard::Dashboard()
    : Workbench("dashboard", WorkbenchOptions{ .always_update = true })
    , m_feed(feed_options(settings_of<DashboardSettings>()))
    , m_settings(settings_of<DashboardSettings>())
    , m_replay_settings(settings_of<ReplaySettings>())
{
    m_replay_subscription = on_settings_changed<ReplaySettings>([this](const ReplaySettings& changed) { m_replay_settings = changed; });
    m_model.feed = &m_feed;
    m_flags = flags_of(m_settings);
    m_pushed_flags = m_flags;
    m_saved.heat = m_flags.heat;
    m_saved.chosen = m_flags.chosen;
    m_saved.value = m_flags.value;
    persist(m_saved);
    m_subscription = on_settings_changed<DashboardSettings>(
        [this](const DashboardSettings& changed)
        {
            m_settings = changed;
            m_settings_dirty = true;
        });
}

Dashboard::~Dashboard() noexcept = default;

void Dashboard::declare_panels()
{
    gui::PanelOptions board;
    board.title = "Board";
    board.kind = gui::PanelKind::Viewport;
    board.min_w = k_board_min_width;
    board.min_h = k_board_min_height;
    board.toolbar = true;
    if (!gui::register_panel(k_viewport_panel, board))
    {
        throw Error("the board's viewport panel could not be registered");
    }
    m_open_command = add_command({ "open_replay", "Open replay..." });
    m_close_command = add_command({ "close_replay", "Close replay" });
    set_command_enabled(m_close_command, false);
    for (size_t i = 0; i < std::size(k_transport); ++i)
    {
        m_transport_commands[i] = add_command({ k_transport[i].id, k_transport[i].label });
        set_command_enabled(m_transport_commands[i], false);
    }
}

void Dashboard::add_view(const std::string& id)
{
    UniquePtr<IDashboardView> view = DashboardViewRegistry::create(id);
    if (view == nullptr)
    {
        OX_WARN("Dashboard view '{}' is not registered", id);
        return;
    }
    add_view(std::move(view));
}

void Dashboard::add_view(UniquePtr<IDashboardView> view)
{
    const DashboardViewPlacement placement = view->placement();
    const size_t side = static_cast<size_t>(placement.side);
    gui::PanelOptions options;
    options.min_w = k_view_min_width;
    options.min_h = k_view_min_height;
    options.initial_open = placement.starts_open;
    options.dock_near = placement.beside_board ? std::string_view(k_viewport_panel) : std::string_view();
    options.dock_side = placement.side;
    options.dock_size = placement.size;
    options.order = static_cast<int32_t>(m_views.size()) + 1;
    if (!m_side_anchor[side].empty())
    {
        options.dock_tabbed_with = m_side_anchor[side];
    }
    const PanelHandle handle = add_panel(slug_of(view->title()), view->title(), options);
    if (!placement.starts_open)
    {
        m_on_demand_panels.emplace_back(panel_name(handle));
    }
    if (m_side_anchor[side].empty())
    {
        m_side_anchor[side] = std::string(panel_name(handle));
    }
    m_views.push_back(std::move(view));
}

void Dashboard::draw()
{
    Workbench::draw();
    draw_board_toolbar();
}

void Dashboard::draw_board_toolbar()
{
    if (gui::PanelToolbarScope bar(k_viewport_panel); bar.visible())
    {
        context().workbenches.toolbar();
    }
}

void Dashboard::toolbar()
{
    if (replaying() && !m_on_demand_panels.empty())
    {
        bool shown = gui::is_panel_open(m_on_demand_panels.front());
        if (gui::icon_toggle("Replay", Icon::Play, shown, "Show the replay controls"))
        {
            static_cast<void>(gui::set_panel_open(m_on_demand_panels.front(), shown));
        }
    }
    gui::icon_toggle("Heat", Icon::Heat, m_flags.heat, "Shade each move by how likely the strategy was to play it");
    gui::icon_toggle("Chosen", Icon::Target, m_flags.chosen, "Mark the move the strategy chose");
    gui::icon_toggle("Values", Icon::Values, m_flags.value, "Show each move's estimated value");
}

void Dashboard::draw_panel(PanelHandle panel, const PanelFrame& frame)
{
    sanitise_selection(m_model);
    m_model.keyboard_focus = frame.keyboard_ok;
    m_views[panel.index]->draw(m_model);
}

void Dashboard::state_loaded()
{
    m_flags = AnnotationFlags{ m_saved.heat, m_saved.chosen, m_saved.value };
}

void Dashboard::apply_settings()
{
    if (m_settings_dirty)
    {
        m_settings_dirty = false;
        m_flags = flags_of(m_settings);
    }
}

void Dashboard::tick(const WorkbenchFrame& frame)
{
    m_model.hovered_action = INVALID_ACTION;
    apply_settings();
    if (replaying())
    {
        replay_tick(m_player, static_cast<double>(frame.delta_time));
        replay_position_seek(m_position, *m_replay_log, m_model.selected_sequence, m_player.show_result);
    }
    set_command_enabled(m_close_command, replaying());
    for (const CommandHandle& transport : m_transport_commands)
    {
        set_command_enabled(transport, replaying());
    }
    sync_board();
    m_saved.heat = m_flags.heat;
    m_saved.chosen = m_flags.chosen;
    m_saved.value = m_flags.value;
}

void Dashboard::set_replay_panels(bool open)
{
    for (const std::string& name : m_on_demand_panels)
    {
        static_cast<void>(gui::set_panel_open(name, open));
    }
    if (open && !m_on_demand_panels.empty())
    {
        gui::focus_panel(m_on_demand_panels.front());
    }
}

bool Dashboard::open_replay(const std::string& raw_path)
{
    const std::string path = cleaned_path(raw_path);
    UniquePtr<ReplayLog> log = create_unique<ReplayLog>();
    ReplayOptions options;
    options.max_records = static_cast<uint64_t>(m_replay_settings.max_records);
    try
    {
        log->open(path, options);
    }
    catch (const Error& error)
    {
        error.log();
        m_replay_status = error.what();
        return false;
    }
    if (!replaying())
    {
        m_saved_follow = m_model.follow_latest;
    }
    m_replay_log = std::move(log);
    m_player.rate = static_cast<double>(m_replay_settings.rate);
    m_player.speed = static_cast<double>(m_replay_settings.speed);
    m_player.loop = m_replay_settings.loop;
    replay_open(m_player, *m_replay_log, m_feed, m_model, ReplayLimits{ m_replay_settings.window, m_settings.max_tree_nodes });
    replay_position_open(m_position, m_replay_log->header());
    m_model.replay = &m_player;
    m_model.pinned_action = INVALID_ACTION;
    m_model.board_hovered_action = INVALID_ACTION;
    m_annotations.items.clear();
    m_replay_name = std::filesystem::path(path).filename().string();
    m_replay_path = path;
    m_replay_status.clear();
    m_saved.last_replay = path;
    set_replay_panels(true);
    return true;
}

void Dashboard::close_replay()
{
    if (!replaying())
    {
        return;
    }
    m_model.replay = nullptr;
    m_player.log = nullptr;
    m_player.playing = false;
    m_feed.reset(feed_options(m_settings));
    replay_position_close(m_position);
    m_board_error.clear();
    m_replay_log.reset();
    m_model.follow_latest = m_saved_follow;
    m_model.pinned_action = INVALID_ACTION;
    m_annotations.items.clear();
    m_replay_status.clear();
    set_replay_panels(false);
}

void Dashboard::prompt_open_replay()
{
    std::snprintf(m_prompt_path, sizeof(m_prompt_path), "%s", m_saved.last_replay.c_str());
    m_files = list_replay_files(m_replay_settings.dir);
    m_delete_pending.clear();
    m_prompt_error.clear();
    m_replay_status.clear();
    m_prompt_requested = true;
}

void Dashboard::overlay()
{
    if (m_prompt_requested)
    {
        m_prompt_requested = false;
        m_prompt_focus = true;
        gui::open_modal(k_open_prompt);
    }
    draw_open_prompt();
}

void Dashboard::draw_open_prompt()
{
    // A fixed width: a long path or error must not stretch the dialog.
    LayoutStyle box = im::widget_box(gui::context().role_style({}, &GuiTheme::overlay), {});
    box.width = fixed(k_open_prompt_width);
    box.direction = Direction::Column;
    box.gap = gui::theme().spacing;
    box.align_x = Align::Start;
    box.align_y = Align::Start;
    gui::WidgetOptions options;
    options.layout = &box;
    gui::ModalScope modal(k_open_prompt, options);
    if (!modal)
    {
        return;
    }
    gui::title("Open replay");
    gui::caption("A trace log written with --record");
    if (m_prompt_focus)
    {
        m_prompt_focus = false;
        gui::request_text_focus("path");
    }
    bool open = gui::text_input_hint("path", m_prompt_path, sizeof(m_prompt_path), "/path/to/log.jsonl").submitted;
    if (!m_prompt_error.empty())
    {
        gui::label_ellipsis(m_prompt_error, gui::WidgetOptions{ "danger" });
    }
    draw_recordings();
    gui::begin_row("buttons", gui::RowOptions{ grow(), fit(), {}, gui::theme().spacing, Align::End });
    open = gui::button("Open").clicked || open;
    const bool cancel = gui::button("Cancel").clicked;
    gui::end_row();
    if (open && open_replay(m_prompt_path))
    {
        gui::close_current_modal();
    }
    else if (open)
    {
        m_prompt_error = m_replay_status;
    }
    else if (cancel)
    {
        gui::close_current_modal();
    }
}

void Dashboard::draw_recordings()
{
    FrameArena& arena = gui::context().arena();
    if (m_files.empty())
    {
        gui::label_ellipsis(arena.format("No recordings in %s yet", m_replay_settings.dir.string().c_str()));
        return;
    }
    gui::label_ellipsis(arena.format("Recordings in %s", m_replay_settings.dir.string().c_str()));
    std::string chosen;
    std::string removed;
    const size_t shown = math::min(m_files.size(), k_listed_recordings);
    for (size_t i = 0; i < shown; ++i)
    {
        const ReplayFileInfo& file = m_files[i];
        const std::string path = file.path.string();
        gui::push_id(arena.format("%zu", i));
        gui::begin_row("recording");
        if (m_delete_pending == path)
        {
            gui::label_ellipsis(file.name);
            gui::spacer();
            if (gui::button("Delete").clicked)
            {
                removed = path;
            }
            if (gui::button("Keep").clicked)
            {
                m_delete_pending.clear();
            }
        }
        else
        {
            if (gui::button(file.name).clicked)
            {
                chosen = path;
            }
            gui::spacer();
            gui::caption(format_file_size(file.bytes));
            const ItemState remove = gui::icon_button("delete", Icon::Cross);
            gui::tooltip(remove, "Delete this recording");
            if (remove.clicked)
            {
                m_delete_pending = path;
            }
        }
        gui::end_row();
        gui::pop_id();
    }
    if (m_files.size() > shown)
    {
        gui::caption(arena.format("and %zu older", m_files.size() - shown));
    }
    if (!removed.empty())
    {
        delete_recording(removed);
    }
    else if (!chosen.empty())
    {
        std::snprintf(m_prompt_path, sizeof(m_prompt_path), "%s", chosen.c_str());
        if (open_replay(chosen))
        {
            gui::close_current_modal();
        }
        else
        {
            m_prompt_error = m_replay_status;
        }
    }
}

void Dashboard::delete_recording(const std::string& path)
{
    std::error_code error;
    if (replaying() && std::filesystem::equivalent(path, m_replay_path, error))
    {
        close_replay();
    }
    if (!delete_replay_file(path))
    {
        m_prompt_error = "Could not delete " + path;
    }
    m_delete_pending.clear();
    m_files = list_replay_files(m_replay_settings.dir);
}

void Dashboard::command(CommandHandle command, const CommandArgs& args)
{
    for (size_t i = 0; i < std::size(k_transport); ++i)
    {
        if (command == m_transport_commands[i] && replaying())
        {
            switch (i)
            {
                case 0: replay_toggle(m_player); break;
                case 1: replay_step(m_player, -1); break;
                case 2: replay_step(m_player, 1); break;
                case 3: replay_previous_match(m_player); break;
                case 4: replay_next_match(m_player); break;
                case 5: replay_to_start(m_player); break;
                default: replay_to_end(m_player); break;
            }
            return;
        }
    }
    if (command == m_open_command)
    {
        if (args.count > 0)
        {
            static_cast<void>(open_replay(std::string(args.values[0])));
        }
        else
        {
            prompt_open_replay();
        }
    }
    else if (command == m_close_command)
    {
        close_replay();
    }
}

void Dashboard::board_created(IGraphicsBoard& board, const std::string& game)
{
    m_graphics_board = &board;
    m_synced_board = nullptr;
    m_pushed_flags = board.annotation_flags();
    m_feed.set_describer(make_presenter_describer(game));
    m_model.pinned_action = INVALID_ACTION;
    m_model.board_hovered_action = INVALID_ACTION;
    m_annotations.items.clear();
}

void Dashboard::set_replay_board(IGraphicsBoard* board)
{
    m_replay_board = board;
}

void Dashboard::board_released(IGraphicsBoard& board)
{
    if (m_graphics_board == &board)
    {
        m_graphics_board = nullptr;
        m_synced_board = nullptr;
    }
}

void Dashboard::sync_board()
{
    IGraphicsBoard* board = target_board();
    if (board == nullptr)
    {
        return;
    }
    if (board != m_synced_board)
    {
        m_synced_board = board;
        m_pushed_flags = board->annotation_flags();
    }
    const AnnotationFlags on_board = board->annotation_flags();
    if (!(on_board == m_pushed_flags))
    {
        m_flags = on_board;
    }
    const bool enabled = open();
    if (m_feed.match_index() != m_seen_match)
    {
        m_seen_match = m_feed.match_index();
        if (!replaying())
        {
            m_model.pinned_action = INVALID_ACTION;
            follow_latest_record(m_model);
        }
    }
    sanitise_selection(m_model);
    RecordView selected = selected_view(m_model);
    // A restart leaves the last decision of the finished match as the newest record; nothing of it belongs on the fresh board.
    if (!replaying() && selected.valid && selected.record->match_index != m_feed.match_index())
    {
        selected = RecordView{};
    }
    // The position stopped following the log, so the decision on show no longer sits on the board.
    if (replaying() && (replay_state() == nullptr || m_replay_board == nullptr || m_player.show_result))
    {
        selected = RecordView{};
    }
    annotate_decision(selected, m_annotations);
    const bool ghost = enabled && selected.valid && !replaying() && m_feed.size() > 0 && selected.record->sequence != m_feed.view(m_feed.size() - 1).record->sequence;
    m_legend.clear();
    if (enabled && selected.valid)
    {
        char text[96];
        const std::string opponent = legend_name();
        std::snprintf(text, sizeof(text), "Ply %u \xC2\xB7 Player %d%s%s", selected.record->decision_index + 1, static_cast<int32_t>(selected.record->player) + 1, opponent.empty() ? "" : " \xC2\xB7 ", opponent.c_str());
        m_legend = text;
    }
    m_model.board_hovered_action = enabled ? action_ending_at(selected, board->hovered_space()) : INVALID_ACTION;
    BoardAnnotationRequest request;
    request.annotations = enabled ? &m_annotations : nullptr;
    request.flags = enabled ? m_flags : AnnotationFlags{};
    request.controls = enabled;
    request.chips = false;
    request.legend = m_legend;
    request.ghost = ghost;
    request.linked = enabled ? action_destination(selected, linked_action(m_model)) : k_no_space;
    board->set_annotations(request);
    m_pushed_flags = request.flags;
}

std::string Dashboard::legend_name() const
{
    return !replaying() && m_board != nullptr ? m_board->opponent_name() : std::string();
}

void Dashboard::status()
{
    if (!m_replay_status.empty())
    {
        gui::label(m_replay_status);
        return;
    }
    if (replaying())
    {
        const uint64_t length = replay_length(m_player);
        const std::string& note = !m_position.status.empty() ? m_position.status : m_board_error;
        gui::label(gui::context().arena().format("Replay %s \xC2\xB7 %llu/%llu%s%s", m_replay_name.c_str(), static_cast<unsigned long long>(length == 0 ? 0 : m_player.playhead + 1), static_cast<unsigned long long>(length), note.empty() ? "" : " \xC2\xB7 ", note.c_str()));
        return;
    }
    const uint32_t decisions = static_cast<uint32_t>(m_feed.size());
    gui::label(gui::context().arena().format("Match %u \xC2\xB7 %u %s", m_feed.match_index() + 1, decisions, decisions == 1 ? "decision" : "decisions"));
}

void Dashboard::menu()
{
    gui::separator();
    if (gui::menu_item("Board heat", m_flags.heat).clicked)
    {
        m_flags.heat = !m_flags.heat;
    }
    if (gui::menu_item("Chosen move", m_flags.chosen).clicked)
    {
        m_flags.chosen = !m_flags.chosen;
    }
    if (gui::menu_item("Move values", m_flags.value).clicked)
    {
        m_flags.value = !m_flags.value;
    }
    gui::separator();
}

} // namespace oryx

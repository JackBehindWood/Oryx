#pragma once

#include "Oryx/Board/BoardAnnotation.h"
#include "Oryx/Board/BoardLayer.h"
#include "Oryx/Board/Graphics/IGraphicsBoard.h"
#include "Oryx/Dashboard/DashboardSettings.h"
#include "Oryx/Dashboard/ReplaySettings.h"
#include "Oryx/Dashboard/Feed/DashboardFeed.h"
#include "Oryx/Dashboard/Feed/DashboardModel.h"
#include "Oryx/Dashboard/Feed/ReplayFiles.h"
#include "Oryx/Dashboard/Feed/ReplayPosition.h"
#include "Oryx/Dashboard/Feed/ReplayPlayer.h"
#include "Oryx/Dashboard/View/DashboardViewRegistry.h"
#include "Oryx/Interface/Workbench/Workbench.h"

namespace oryx
{

// The board's viewport panel: it sits outside the dashboard's group, so closing the dashboard leaves the board.
inline constexpr const char* k_viewport_panel = "viewport/0";

struct DashboardState
{
    bool heat = false;
    bool chosen = false;
    bool value = false;
    std::string last_replay;
};

template<typename Visitor>
void reflect(Visitor& v, DashboardState& state)
{
    v.field("heat", state.heat);
    v.field("chosen", state.chosen);
    v.field("value", state.value);
    v.field("last_replay", state.last_replay);
}

// The strategy dashboard as a workbench: one panel per view over a feed the board layer fills with every decision, and the link that shows the selected decision on the board and the board's pointer in the views.
//   Dashboard& dashboard = workbenches.add<Dashboard>();
//   dashboard.add_view("trace");            // by registry id
//   dashboard.add_view<MyView>(arguments);  // or in place
// Add views before the first frame: each registers its panel with placement hints, which a saved layout overrides. Always updates, so a closed dashboard still takes its annotations off the board.
class Dashboard : public Workbench
{
public:
    Dashboard();
    ~Dashboard() noexcept override;

    // The view registered as `id`; an unknown id is logged and skipped.
    void add_view(const std::string& id);
    template<typename V, typename... Args>
    void add_view(Args&&... args)
    {
        static_assert(std::is_base_of_v<IDashboardView, V>, "a dashboard view implements IDashboardView");
        add_view(create_unique<V>(std::forward<Args>(args)...));
    }
    void add_view(UniquePtr<IDashboardView> view);

    // The board layer whose opponent the legend names.
    void bind(const BoardLayer& layer) { m_board = &layer; }
    // A match's board was created or is being released: the dashboard teaches the feed the game's action names and talks annotations to the board.
    void board_created(IGraphicsBoard& board, const std::string& game);
    void board_released(IGraphicsBoard& board);

    // Shows a trace log through the views, replacing any replay already open; a log that cannot be opened is reported in replay_status() and leaves the current state alone.
    bool open_replay(const std::string& path);
    // Back to the live feed with the capacity and follow state it had.
    void close_replay();
    // Opens the dialog that asks for a log's path (drawn by overlay()).
    void prompt_open_replay();
    [[nodiscard]] bool replaying() const { return m_model.replay != nullptr; }
    [[nodiscard]] ReplayPlayer& player() { return m_player; }
    [[nodiscard]] const std::string& replay_status() const { return m_replay_status; }
    // The game state under the playhead, or null while no replay is open or its game cannot be rebuilt (replay_board_status() says why); revision changes with it.
    [[nodiscard]] const IState* replay_state() const { return replaying() ? replay_position_state(m_position) : nullptr; }
    [[nodiscard]] uint64_t replay_revision() const { return m_position.revision; }
    [[nodiscard]] const std::string& replay_board_status() const { return m_position.status; }
    [[nodiscard]] const std::string& replay_game() const { return m_replay_log->header().game; }
    // The board that shows the replay (the application owns it); null falls back to the live board.
    void set_replay_board(IGraphicsBoard* board);
    // Why the replay has no board of its own ("" when it has one); shown in the status line.
    void set_replay_board_error(std::string text) { m_board_error = std::move(text); }

    void draw() override;
    void status() override;
    void menu() override;
    void toolbar() override;
    void overlay() override;
    void command(CommandHandle command, const CommandArgs& args) override;

    [[nodiscard]] DashboardFeed& feed() { return m_feed; }
    [[nodiscard]] DashboardModel& model() { return m_model; }
    [[nodiscard]] const AnnotationFlags& annotation_flags() const { return m_flags; }
    [[nodiscard]] const BoardAnnotations& annotations() const { return m_annotations; }
    [[nodiscard]] size_t view_count() const { return m_views.size(); }

protected:
    void declare_panels() override;
    void draw_panel(PanelHandle panel, const PanelFrame& frame) override;
    void draw_board_toolbar();
    void tick(const WorkbenchFrame& frame) override;
    void state_loaded() override;

private:
    void sync_board();
    [[nodiscard]] std::string legend_name() const;
    [[nodiscard]] IGraphicsBoard* target_board() const { return m_replay_board != nullptr && replaying() ? m_replay_board : m_graphics_board; }
    void apply_settings();
    void set_replay_panels(bool open);
    void draw_open_prompt();
    void draw_recordings();
    void delete_recording(const std::string& path);

    const BoardLayer* m_board = nullptr;
    DashboardFeed m_feed;
    DashboardModel m_model;
    IGraphicsBoard* m_graphics_board = nullptr;
    BoardAnnotations m_annotations;
    AnnotationFlags m_flags;
    AnnotationFlags m_pushed_flags;
    DashboardState m_saved;
    std::string m_legend;
    uint32_t m_seen_match = 0;
    std::vector<UniquePtr<IDashboardView>> m_views;
    std::string m_side_anchor[5];
    SettingsSubscription m_subscription;
    SettingsSubscription m_replay_subscription;
    ReplaySettings m_replay_settings;
    DashboardSettings m_settings;
    bool m_settings_dirty = false;
    UniquePtr<ReplayLog> m_replay_log;
    ReplayPlayer m_player;
    ReplayPosition m_position;
    IGraphicsBoard* m_replay_board = nullptr;
    IGraphicsBoard* m_synced_board = nullptr;
    std::string m_board_error;
    std::string m_replay_status;
    std::string m_replay_name;
    std::vector<std::string> m_on_demand_panels;
    CommandHandle m_open_command;
    CommandHandle m_close_command;
    CommandHandle m_transport_commands[7];
    std::vector<ReplayFileInfo> m_files;
    std::string m_delete_pending;
    std::string m_replay_path;
    char m_prompt_path[512] = {};
    std::string m_prompt_error;
    bool m_prompt_requested = false;
    bool m_prompt_focus = false;
    bool m_saved_follow = true;
};

} // namespace oryx

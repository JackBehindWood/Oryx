#include "RecordingObserver.h"

namespace oasis
{

RecordingObserver::RecordingObserver(std::string path)
{
    if (!path.empty())
    {
        start(std::move(path));
    }
}

void RecordingObserver::start(std::string path)
{
    stop();
    const std::filesystem::path parent = std::filesystem::path(path).parent_path();
    std::error_code error;
    if (!parent.empty())
    {
        std::filesystem::create_directories(parent, error);
    }
    if (error)
    {
        throw oryx::Error("cannot create '" + parent.string() + "': " + error.message());
    }
    m_path = std::move(path);
    m_segment = 0;
    m_current_path.clear();
}

void RecordingObserver::stop()
{
    m_writer.reset();
    m_file.close();
    m_path.clear();
}

void RecordingObserver::begin_game(const std::string& game, oryx::SharedPtr<const oryx::IActionDescriber> describer)
{
    m_writer.reset();
    m_file.close();
    m_history.clear();
    m_game = game;
    m_describer = std::move(describer);
}

void RecordingObserver::open_segment()
{
    std::filesystem::path path(m_path);
    if (m_segment > 0)
    {
        path.replace_filename(path.stem().string() + "-" + std::to_string(m_segment + 1) + path.extension().string());
    }
    m_file.open(path, std::ios::out | std::ios::trunc);
    if (!m_file)
    {
        throw oryx::Error("--record: cannot open '" + path.string() + "'");
    }
    ++m_segment;
    m_current_path = path.string();

    oryx::TraceOptions options;
    options.header.game = m_game;
    options.header.players = { "player", m_opponent };
    options.header.build = oryx::build_info().version + " " + oryx::build_info().git_hash + " " + oryx::build_info().profile;
    options.describer = m_describer;
    options.header.prefix = m_history;
    options.record_time = true;
    m_writer = oryx::create_unique<oryx::JsonLinesWriter>(m_file, std::move(options));
}

void RecordingObserver::on_decision(const oryx::IState& state, const oryx::Decision& decision)
{
    if (recording())
    {
        if (m_writer == nullptr)
        {
            open_segment();
        }
        m_writer->on_decision(state, decision);
        m_file.flush();
    }
    if (oryx::is_game_action(decision.chosen))
    {
        m_history.push_back(decision.chosen);
    }
}

void RecordingObserver::on_undo()
{
    if (!m_history.empty())
    {
        m_history.pop_back();
    }
}

void RecordingObserver::on_match_start()
{
    m_history.clear();
    if (m_writer != nullptr)
    {
        m_file.flush();
        m_writer->on_match_start();
    }
}

void RecordingObserver::on_match_end(const oryx::Outcome& outcome)
{
    if (m_writer != nullptr)
    {
        m_writer->on_match_end(outcome);
        m_file.flush();
    }
}

} // namespace oasis

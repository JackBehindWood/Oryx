#include "oxpch.h"
#include "Oryx/Dashboard/Feed/ReplayFiles.h"

namespace oryx
{

namespace
{

std::string sanitised(std::string_view text)
{
    std::string out;
    for (const char c : text)
    {
        out += std::isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_' ? c : '-';
    }
    return out;
}

} // namespace

std::vector<ReplayFileInfo> list_replay_files(const std::filesystem::path& dir)
{
    std::vector<ReplayFileInfo> files;
    std::error_code error;
    for (std::filesystem::directory_iterator it(dir, error), end; !error && it != end; it.increment(error))
    {
        std::error_code entry_error;
        if (!it->is_regular_file(entry_error) || it->path().extension() != ".jsonl")
        {
            continue;
        }
        ReplayFileInfo info;
        info.path = it->path();
        info.name = it->path().filename().string();
        info.bytes = static_cast<uint64_t>(it->file_size(entry_error));
        const std::filesystem::file_time_type written = it->last_write_time(entry_error);
        info.modified = entry_error ? 0 : std::chrono::duration_cast<std::chrono::seconds>(written.time_since_epoch()).count();
        files.push_back(std::move(info));
    }
    std::sort(files.begin(), files.end(), [](const ReplayFileInfo& a, const ReplayFileInfo& b) { return a.modified != b.modified ? a.modified > b.modified : a.name > b.name; });
    return files;
}

std::string replay_file_name(std::string_view game, std::string_view opponent, std::time_t when)
{
    std::tm local{};
#if defined(_WIN32)
    localtime_s(&local, &when);
#else
    localtime_r(&when, &local);
#endif
    char stamp[24];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
    std::string name = sanitised(game.empty() ? "game" : game);
    if (!opponent.empty())
    {
        name += "-" + sanitised(opponent);
    }
    return name + "-" + stamp + ".jsonl";
}

bool delete_replay_file(const std::filesystem::path& path)
{
    std::error_code error;
    return std::filesystem::remove(path, error) && !error;
}

std::string format_file_size(uint64_t bytes)
{
    char text[32];
    if (bytes < 1024)
    {
        std::snprintf(text, sizeof(text), "%llu B", static_cast<unsigned long long>(bytes));
    }
    else if (bytes < 1024 * 1024)
    {
        std::snprintf(text, sizeof(text), "%.0f KB", static_cast<double>(bytes) / 1024.0);
    }
    else
    {
        std::snprintf(text, sizeof(text), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
    }
    return text;
}

} // namespace oryx

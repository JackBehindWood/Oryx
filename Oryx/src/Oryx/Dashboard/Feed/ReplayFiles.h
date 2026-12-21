#pragma once

namespace oryx
{

struct ReplayFileInfo
{
    std::filesystem::path path;
    std::string name;
    uint64_t bytes = 0;
    // Seconds since the Unix epoch.
    int64_t modified = 0;
};

// The `.jsonl` files directly in `dir`, newest first; a missing or unreadable directory lists nothing.
[[nodiscard]] std::vector<ReplayFileInfo> list_replay_files(const std::filesystem::path& dir);

// `game-opponent-YYYYMMDD-HHMMSS.jsonl` in local time, with anything outside letters, digits, '-' and '_' in game and opponent turned into '-'.
[[nodiscard]] std::string replay_file_name(std::string_view game, std::string_view opponent, std::time_t when);

// False when the file is not there or cannot be removed.
bool delete_replay_file(const std::filesystem::path& path);

// "3 KB", "1.2 MB" for the open dialog.
[[nodiscard]] std::string format_file_size(uint64_t bytes);

} // namespace oryx

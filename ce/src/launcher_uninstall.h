#pragma once

// What "Remove mod" and "Remove the Russian translation" change (task 234).
// Plain text and name lists only, no windows: the launcher does the file work
// and tests/launcher_progress/launcher_uninstall_test.cc checks this part.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <filesystem>
#include <cwctype>
#include <fstream>
#include <string>
#include <vector>

namespace launcher_uninstall {

inline std::wstring normalizedPath(const std::filesystem::path& path)
{
    std::wstring value = path.lexically_normal().wstring();
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) { return static_cast<wchar_t>(std::towlower(ch)); });
    return value;
}

inline bool samePath(const std::filesystem::path& left, const std::filesystem::path& right)
{
    return !left.empty() && !right.empty() && normalizedPath(left) == normalizedPath(right);
}

inline std::filesystem::path settingsDirectory(const std::filesystem::path& roamingAppData)
{
    return roamingAppData / "Fallout2Reimagined";
}

inline bool removeLauncherSettings(const std::filesystem::path& roamingAppData, bool* removed,
    std::error_code* error)
{
    if (removed != nullptr) *removed = false;
    error->clear();
    std::filesystem::path directory = settingsDirectory(roamingAppData);
    if (std::filesystem::remove(directory / "launcher.ini", *error) && removed != nullptr) *removed = true;
    if (*error) return false;
    // Windows can report access denied when removing a nonempty directory.
    if (std::filesystem::is_directory(directory, *error) && std::filesystem::is_empty(directory, *error))
        std::filesystem::remove(directory, *error);
    if (*error == std::errc::no_such_file_or_directory
        || *error == std::errc::directory_not_empty) error->clear();
    return !*error;
}

// Files the installer put in the game folder, besides the launcher itself
// (that one goes last, it may be the running program).
inline const std::vector<std::string>& installedFiles()
{
    static const std::vector<std::string> names = {"fallout2-ce.exe", "ce.dat", "scene-exporter.exe", "version.txt"};
    return names;
}

// The wide menu picture the game draws; without it the menu falls back to the narrow art.
inline constexpr const char* kWideMenuArt =
    "user-assets/fullscreen-20261028/wallpapers-selected/hires/menu/art__intrface__hr_mainmenu__d0_f0_21-9.png";

// Private folders created by the scene exporter and updater.
inline const std::vector<std::string>& installedFolders()
{
    static const std::vector<std::string> names = {"mod-cache", "f2reimagined-backups"};
    return names;
}

// Backup folders an update no longer needs: all but `kept`, the one this update made.
// Empty `kept` (a first install made no backup) leaves every folder alone.
inline std::vector<std::filesystem::path> staleBackups(const std::filesystem::path& backupRoot, const std::string& kept)
{
    std::vector<std::filesystem::path> stale;
    std::error_code error;
    if (kept.empty()) return stale;
    for (std::filesystem::directory_iterator it(backupRoot, error), end; !error && it != end; it.increment(error)) {
        if (it->is_directory(error) && it->path().filename().string() != kept) stale.push_back(it->path());
    }
    return stale;
}

inline std::string lowered(std::string text)
{
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return text;
}

inline std::string trimmed(const std::string& text)
{
    size_t begin = text.find_first_not_of(" \t\r\n");
    if (begin == std::string::npos) return std::string();
    return text.substr(begin, text.find_last_not_of(" \t\r\n") - begin + 1);
}

inline std::string normalizedModName(const std::string& line)
{
    if (line.find_first_of(";#") != std::string::npos) return {};
    std::string name = lowered(trimmed(line));
    while (name.size() >= 2 && name[0] == '.' && (name[1] == '/' || name[1] == '\\')) name.erase(0, 2);
    return name;
}

inline std::string removeModLine(const std::string& text, const std::string& name, bool* removed = nullptr)
{
    std::string out;
    bool any = false;
    for (size_t begin = 0; begin < text.size();) {
        size_t end = text.find('\n', begin);
        end = end == std::string::npos ? text.size() : end + 1;
        std::string line = text.substr(begin, end - begin);
        if (normalizedModName(line) == lowered(name)) any = true;
        else out += line;
        begin = end;
    }
    if (removed) *removed = any;
    return out;
}

// The text without the lines that are exactly `name` (any case); other lines and their endings stay as they were.
inline std::string removeLine(const std::string& text, const std::string& name, bool* removed = nullptr)
{
    std::string out;
    bool any = false;
    size_t begin = 0;
    while (begin < text.size()) {
        size_t end = text.find('\n', begin);
        end = end == std::string::npos ? text.size() : end + 1;
        std::string line = text.substr(begin, end - begin);
        if (lowered(trimmed(line)) == lowered(name)) any = true;
        else out += line;
        begin = end;
    }
    if (removed != nullptr) *removed = any;
    return out;
}

// True when some line has text on it.
inline bool hasContent(const std::string& text)
{
    return !trimmed(text).empty();
}

inline void updateSystemSection(const std::string& line, bool* inSystem)
{
    size_t first = line.find_first_not_of(" \t");
    if (first == std::string::npos || line[first] != '[') return;
    size_t close = line.find(']', first);
    if (close != std::string::npos)
        *inSystem = lowered(trimmed(line.substr(first + 1, close - first - 1))) == "system";
}

// The text with [system] language= set to `language`; *found tells whether the key was there.
inline std::string withLanguage(const std::string& input, const std::string& language, bool* found = nullptr)
{
    std::string output;
    bool inSystem = false;
    bool any = false;
    size_t begin = 0;
    while (begin < input.size()) {
        size_t end = input.find('\n', begin);
        end = end == std::string::npos ? input.size() : end + 1;
        std::string line = input.substr(begin, end - begin);
        std::string content = line;
        while (!content.empty() && (content.back() == '\r' || content.back() == '\n')) content.pop_back();
        updateSystemSection(content, &inSystem);
        if (inSystem && content.rfind("language=", 0) == 0) {
            line = "language=" + language + line.substr(content.size());
            any = true;
        }
        output += line;
        begin = end;
    }
    if (found != nullptr) *found = any;
    return output;
}

// [system] language= of a config text, empty when there is none.
inline std::string languageOf(const std::string& input)
{
    bool inSystem = false;
    size_t begin = 0;
    while (begin < input.size()) {
        size_t end = input.find('\n', begin);
        end = end == std::string::npos ? input.size() : end + 1;
        std::string content = trimmed(input.substr(begin, end - begin));
        updateSystemSection(content, &inSystem);
        if (inSystem && content.rfind("language=", 0) == 0) return lowered(trimmed(content.substr(9)));
        begin = end;
    }
    return std::string();
}

// Write `content` over `path` without ever leaving it half written (292): the
// bytes land in a temporary file next to the target, and only a full write
// renames it over the old file. False when either step failed; the old file
// then still stands.
inline bool writeFileAtomic(const std::filesystem::path& path, const std::string& content,
    std::string* error = nullptr)
{
    std::filesystem::path staging = path;
    staging += ".tmp-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    std::error_code error_code;
    if (!std::filesystem::create_directory(staging, error_code)) {
        if (error != nullptr) *error = "cannot create the temporary config directory";
        return false;
    }
    auto temp = staging / path.filename();
    std::ofstream out(temp, std::ios::binary);
    if (out) {
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
    }
    if (out) std::filesystem::rename(temp, path, error_code);
    if ((!out || error_code) && error != nullptr)
        *error = error_code ? error_code.message() : "cannot write the temporary config file";
    std::error_code ignored;
    std::filesystem::remove(temp, ignored);
    std::filesystem::remove(staging, ignored);
    return out && !error_code;
}

} // namespace launcher_uninstall

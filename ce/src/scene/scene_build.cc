#include "scene_build.h"

#include <chrono>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <system_error>
#include <string_view>
#include <vector>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace fallout {
namespace scene_build {

// export.py writes this into every provenance.json it produces; the sync
// test keeps the pair together.
const char kExpectedExporterVersion[] = "1.14.0";

// One map export takes seconds to a minute; the launcher's full first
// install (every map) is the only thing measured in tens of minutes.
constexpr unsigned kBuildTimeoutMs = 600000;

namespace {

long long steadyNowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// Provenance can contain large nested resource lists. The version must be a
// top-level string in a complete JSON object, including after an interrupted write.
class ProvenanceReader {
public:
    explicit ProvenanceReader(std::string_view data) : _data(data) { }

    std::string version()
    {
        if (!object(0)) return {};
        whitespace();
        return _data.empty() ? std::string(_version) : std::string();
    }

private:
    void whitespace()
    {
        while (!_data.empty() && std::string_view(" \t\r\n").find(_data.front()) != std::string_view::npos) {
            _data.remove_prefix(1);
        }
    }

    bool take(char ch)
    {
        whitespace();
        if (_data.empty() || _data.front() != ch) return false;
        _data.remove_prefix(1);
        return true;
    }

    bool string(std::string_view& raw)
    {
        if (!take('"')) return false;
        for (size_t end = 0; end < _data.size(); ++end) {
            const unsigned char ch = _data[end];
            if (ch == '"') {
                raw = _data.substr(0, end);
                _data.remove_prefix(end + 1);
                return true;
            }
            if (ch < 0x20) return false;
            if (ch != '\\') continue;
            if (++end == _data.size()) return false;
            if (_data[end] == 'u') {
                for (int digit = 0; digit < 4; ++digit) {
                    if (++end == _data.size()
                        || std::string_view("0123456789abcdefABCDEF").find(_data[end]) == std::string_view::npos) {
                        return false;
                    }
                }
            } else if (std::string_view("\\\"/bfnrt").find(_data[end]) == std::string_view::npos) {
                return false;
            }
        }
        return false;
    }

    bool object(int depth)
    {
        if (!take('{')) return false;
        if (take('}')) return true;
        do {
            std::string_view key;
            if (!string(key) || !take(':')) return false;
            if (depth == 0 && key == "exporter_version") {
                if (_seenVersion || !string(_version)) return false;
                _seenVersion = true;
            } else if (!value(depth + 1)) {
                return false;
            }
        } while (take(','));
        return take('}');
    }

    bool digits()
    {
        const size_t count = _data.find_first_not_of("0123456789");
        if (count == 0 || _data.empty()) return false;
        _data.remove_prefix(count == std::string_view::npos ? _data.size() : count);
        return true;
    }

    bool takeRaw(char ch)
    {
        if (_data.empty() || _data.front() != ch) return false;
        _data.remove_prefix(1);
        return true;
    }

    bool value(int depth)
    {
        if (depth > 64) return false;
        whitespace();
        if (_data.empty()) return false;
        const char next = _data.front();
        if (next == '{') return object(depth);
        if (next == '"') {
            std::string_view unused;
            return string(unused);
        }
        if (take('[')) {
            if (take(']')) return true;
            do {
                if (!value(depth + 1)) return false;
            } while (take(','));
            return take(']');
        }
        for (std::string_view literal : { std::string_view("true"), std::string_view("false"), std::string_view("null") }) {
            if (_data.substr(0, literal.size()) == literal) {
                _data.remove_prefix(literal.size());
                return true;
            }
        }
        takeRaw('-');
        if (!takeRaw('0') && !digits()) return false;
        if (takeRaw('.') && !digits()) return false;
        if (takeRaw('e') || takeRaw('E')) {
            if (!takeRaw('+')) takeRaw('-');
            if (!digits()) return false;
        }
        return true;
    }

    std::string_view _data;
    std::string_view _version;
    bool _seenVersion = false;
};

} // namespace

std::string readExporterVersion(const std::filesystem::path& cacheDirectory)
{
    std::error_code error;
    if (!std::filesystem::is_directory(cacheDirectory, error)) return "";
    const auto path = cacheDirectory / "provenance.json";
    constexpr uintmax_t maxProvenanceBytes = 8 * 1024 * 1024;
    const auto size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > maxProvenanceBytes) return "";
    std::ifstream file(path, std::ios::binary);
    std::string text(static_cast<size_t>(size), '\0');
    if (!file.read(text.data(), static_cast<std::streamsize>(text.size()))) return "";
    if (file.peek() != std::char_traits<char>::eof()) return "";
    return ProvenanceReader(text).version();
}

CacheState cacheState(const std::filesystem::path& cacheDirectory)
{
    std::error_code error;
    if (!std::filesystem::is_directory(cacheDirectory, error)) return CacheState::Missing;
    const std::string version = readExporterVersion(cacheDirectory);
    if (version.empty()) return CacheState::StaleVersion;
    if (version != kExpectedExporterVersion) return CacheState::StaleVersion;
    return CacheState::Current;
}

std::filesystem::path exporterPath()
{
#if defined(_WIN32)
    wchar_t module[32768];
    const DWORD length = GetModuleFileNameW(nullptr, module, static_cast<DWORD>(std::size(module)));
    if (length == 0 || length >= std::size(module)) return {};
    return std::filesystem::path(module).parent_path() / "scene-exporter.exe";
#else
    // The exporter ships with the Windows install layout; other platforms
    // have none beside the binary and the caller keeps its fallback.
    return {};
#endif
}

std::string exporterCommand(const std::filesystem::path& exporter,
    const std::filesystem::path& gameRoot, const std::filesystem::path& cacheRoot,
    const std::string& map, bool force)
{
    std::string command = "\"" + exporter.string() + "\" --game-root \"" + gameRoot.string()
        + "\" --cache-root \"" + cacheRoot.string() + "\" --maps " + map;
    if (force) command += " --force";
    return command;
}

bool SceneBuild::start(const std::string& map, const std::filesystem::path& exporter,
    const std::filesystem::path& gameRoot, const std::filesystem::path& cacheRoot, bool force)
{
    if (_status == Status::Running) return false;
    if (map.empty()) return false;
    std::error_code error;
    if (!std::filesystem::is_regular_file(exporter, error)) return false;
#if defined(_WIN32)
    // The command line buffer belongs to CreateProcessW: it mutates it.
    std::wstring wide = L"\"";
    wide += exporter.wstring();
    wide += L"\" --game-root \"";
    wide += gameRoot.wstring();
    wide += L"\" --cache-root \"";
    wide += cacheRoot.wstring();
    wide += L"\" --maps ";
    for (const char ch : map) wide += static_cast<wchar_t>(ch);
    if (force) wide += L" --force";
    std::vector<wchar_t> mutableCommand(wide.begin(), wide.end());
    mutableCommand.push_back(L'\0');
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    if (!CreateProcessW(nullptr, mutableCommand.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process)) {
        return false;
    }
    CloseHandle(process.hThread);
    _process = process.hProcess;
    _map = map;
    _status = Status::Running;
    _elapsedMs = 0;
    _startedSteadyMs = steadyNowMs();
    return true;
#else
    (void)gameRoot;
    (void)cacheRoot;
    (void)force;
    return false;
#endif
}

SceneBuild::Status SceneBuild::poll()
{
    if (_status != Status::Running) return _status;
    _elapsedMs = static_cast<unsigned>(steadyNowMs() - _startedSteadyMs);
#if defined(_WIN32)
    HANDLE process = static_cast<HANDLE>(_process);
    if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0) {
        DWORD code = STILL_ACTIVE;
        GetExitCodeProcess(process, &code);
        CloseHandle(process);
        _process = nullptr;
        _status = code == 0 ? Status::Succeeded : Status::Failed;
        return _status;
    }
    if (_elapsedMs >= kBuildTimeoutMs) {
        TerminateProcess(process, 1);
        WaitForSingleObject(process, 5000);
        CloseHandle(process);
        _process = nullptr;
        _status = Status::Failed;
        return _status;
    }
    return Status::Running;
#else
    _status = Status::Failed;
    return _status;
#endif
}

} // namespace scene_build
} // namespace fallout

#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <shobjidl.h>

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "launcher_progress.h"
#include "launcher_worker.h"
#include "launcher_uninstall.h"
#include "launcher_update.h"
#include "launcher_voices.h"
#include "launcher_translation_urls.h"

namespace fs = std::filesystem;

std::string findGameRootForUi();
std::string ownGameRoot();
bool supportedVoiceRp(const fs::path& root);
bool translationRecoveryPending(const fs::path& root);
bool knownActiveManualVoice(const fs::path& root);

namespace {

constexpr UINT WM_RELEASE_INFO = WM_APP + 1;
constexpr UINT WM_LOG_LINE = WM_APP + 2;
constexpr UINT WM_OPERATION_DONE = WM_APP + 3;
constexpr int ID_LANGUAGE = 1001;
constexpr int ID_GAME_ROOT = 1002;
constexpr int ID_BROWSE = 1003;
constexpr int ID_RUSSIAN = 1004;
constexpr int ID_RP = 1005;
constexpr int ID_AUTO_UPDATE = 1006;
constexpr int ID_PROGRESS = 1007;
constexpr int ID_STATUS = 1008;
constexpr int ID_RELEASE = 1009;
constexpr int ID_NOTES = 1010;
constexpr int ID_LOG = 1011;
constexpr int ID_INSTALL = 1012;
constexpr int ID_REMOVE = 1013;
constexpr int ID_PLAY = 1014;
constexpr int ID_LOG_SCROLL = 1015;
constexpr int ID_PATH_HINT = 1016;
constexpr int ID_VOICE = 1017;
constexpr int ID_TEXT_LABEL = 1018;
constexpr int ID_VOICE_LABEL = 1019;
constexpr int ID_VOICE_WARNING = 1020;
constexpr WORD IDB_LAUNCHER_LOGO = 201;

enum class Operation { Install, Uninstall, RemoveRussian, RemoveRp, ChangeText, ChangeVoice, RecoverText, RecoverBuild };

struct UiArgs {
    std::wstring gameRoot;
    std::wstring updateUrl;
    std::wstring releaseInfoUrl;
    std::wstring settingsFile;
    bool noActivate = false;
};

struct ReleaseInfo {
    unsigned request = 0;
    std::wstring version;
    std::wstring notes;
    std::wstring launcherHash;
    std::wstring installedLauncherHash;
    bool online = false;
    std::wstring error; // why every route failed
};

HWND g_window = nullptr;
HWND g_language = nullptr;
HWND g_root = nullptr;
HWND g_browse = nullptr;
HWND g_russian = nullptr;
HWND g_voice = nullptr;
HWND g_rp = nullptr;
HWND g_autoUpdate = nullptr;
HWND g_progress = nullptr;
HWND g_status = nullptr;
HWND g_release = nullptr;
HWND g_notes = nullptr;
HWND g_log = nullptr;
HWND g_install = nullptr;
HWND g_remove = nullptr;
HWND g_play = nullptr;
HWND g_logScroll = nullptr;
HWND g_pathHint = nullptr;
WNDPROC g_logOriginalProc = nullptr;
HBITMAP g_logo = nullptr;
HFONT g_font = nullptr;
HFONT g_headingFont = nullptr;
HBRUSH g_background = nullptr;
HBRUSH g_editBackground = nullptr;
UiArgs g_args;
std::wstring g_settingsPath;
std::wstring g_uiLanguage;
std::wstring g_releaseVersion;
std::wstring g_releaseNotes;
std::wstring g_releaseLauncherHash;
std::wstring g_installedLauncherHash;
bool g_autoUpdates = false;
bool g_russianInstall = false;
// The player's own wish for the translation (task 238): -1 not chosen yet (the box follows the disk), 0 no, 1 yes.
int g_russianWish = -1;
std::wstring g_textChoice;
std::wstring g_textWish;
std::wstring g_voiceChoice;
std::wstring g_voiceWish;
bool g_voicePendingRp = false;
// The Restoration Project box follows disk after removal, otherwise the player's wish.
bool g_rpInstall = false;
int g_rpWish = -1;
// The last Install put the game in but could not get the translation; it is tried again next time.
bool g_translationFailed = false;
bool g_logDragging = false;
bool g_busy = false;
bool g_haveRelease = false;
unsigned g_releaseRequest = 0;
std::wstring g_releaseError;
bool g_installed = false;
bool g_operationCompleted = false;
bool g_uninstalling = false;
bool g_closeAfterUninstall = false;
bool g_rootBusy = false;
Operation g_lastOperation = Operation::Install;
int g_progressValue = 0;
launcher_progress::Tracker g_tracker;

int logVisibleLines()
{
    RECT rect = {};
    SendMessageW(g_log, EM_GETRECT, 0, reinterpret_cast<LPARAM>(&rect));
    TEXTMETRICW metrics = {};
    HDC dc = GetDC(g_log);
    HGDIOBJ oldFont = SelectObject(dc, g_font);
    GetTextMetricsW(dc, &metrics);
    SelectObject(dc, oldFont);
    ReleaseDC(g_log, dc);
    return metrics.tmHeight > 0 ? std::max(1, static_cast<int>((rect.bottom - rect.top) / metrics.tmHeight)) : 1;
}

void updateLogScroll()
{
    if (g_log == nullptr || g_logScroll == nullptr) return;
    int lines = static_cast<int>(SendMessageW(g_log, EM_GETLINECOUNT, 0, 0));
    int visible = logVisibleLines();
    ShowWindow(g_logScroll, lines > visible ? SW_SHOW : SW_HIDE);
    InvalidateRect(g_logScroll, nullptr, TRUE);
}

LRESULT CALLBACK logEditProc(HWND control, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_MOUSEWHEEL) {
        const int delta = GET_WHEEL_DELTA_WPARAM(wParam);
        UINT wheelLines = 3;
        SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &wheelLines, 0);
        const int lines = std::max(1, static_cast<int>(wheelLines));
        const int steps = delta / WHEEL_DELTA;
        if (steps != 0) SendMessageW(control, EM_LINESCROLL, 0, -steps * lines);
        updateLogScroll();
        return 0;
    }
    return CallWindowProcW(g_logOriginalProc, control, message, wParam, lParam);
}

LRESULT CALLBACK logScrollProc(HWND control, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_PAINT) {
        PAINTSTRUCT paint = {};
        HDC dc = BeginPaint(control, &paint);
        RECT bounds = {};
        GetClientRect(control, &bounds);
        FillRect(dc, &bounds, g_editBackground);
        int lines = static_cast<int>(SendMessageW(g_log, EM_GETLINECOUNT, 0, 0));
        int visible = logVisibleLines();
        int range = std::max(0, lines - visible);
        if (range > 0) {
            int height = bounds.bottom - bounds.top;
            int thumbHeight = std::max(18, height * visible / lines);
            int first = static_cast<int>(SendMessageW(g_log, EM_GETFIRSTVISIBLELINE, 0, 0));
            int top = bounds.top + (height - thumbHeight) * std::min(first, range) / range;
            HBRUSH thumb = CreateSolidBrush(RGB(236, 190, 91));
            HGDIOBJ old = SelectObject(dc, thumb);
            SelectObject(dc, GetStockObject(NULL_PEN));
            RoundRect(dc, bounds.left + 3, top, bounds.right - 3, top + thumbHeight, 8, 8);
            SelectObject(dc, old);
            DeleteObject(thumb);
        }
        EndPaint(control, &paint);
        return 0;
    }
    if (message == WM_MOUSEWHEEL) {
        SendMessageW(g_log, message, wParam, lParam);
        updateLogScroll();
        return 0;
    }
    if (message == WM_LBUTTONDOWN || (message == WM_MOUSEMOVE && g_logDragging) || message == WM_LBUTTONUP) {
        const bool wasDragging = g_logDragging;
        if (message == WM_LBUTTONDOWN) { g_logDragging = true; SetCapture(control); }
        if (message == WM_LBUTTONUP) g_logDragging = false;
        if (g_logDragging || wasDragging) {
            RECT bounds = {};
            GetClientRect(control, &bounds);
            int lines = static_cast<int>(SendMessageW(g_log, EM_GETLINECOUNT, 0, 0));
            int visible = logVisibleLines();
            int range = std::max(0, lines - visible);
            int height = std::max(1, static_cast<int>(bounds.bottom - bounds.top));
            int y = static_cast<int>(GET_Y_LPARAM(lParam)) - bounds.top;
            int first = std::clamp(y * range / height, 0, range);
            int current = static_cast<int>(SendMessageW(g_log, EM_GETFIRSTVISIBLELINE, 0, 0));
            SendMessageW(g_log, EM_LINESCROLL, 0, first - current);
            updateLogScroll();
        }
        if (message == WM_LBUTTONUP) ReleaseCapture();
        return 0;
    }
    return DefWindowProcW(control, message, wParam, lParam);
}

std::wstring utf8ToWide(const std::string& text)
{
    if (text.empty()) return {};
    int size = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    if (size <= 1) return {};
    std::wstring out(static_cast<size_t>(size), L'\0');
    if (MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out.data(), size) == 0) return {};
    out.resize(static_cast<size_t>(size - 1));
    return out;
}

std::string wideToUtf8(const std::wstring& text)
{
    if (text.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (size <= 1) return {};
    std::string out(static_cast<size_t>(size), '\0');
    if (WideCharToMultiByte(CP_UTF8, 0, text.c_str(), -1, out.data(), size, nullptr, nullptr) == 0) return {};
    out.resize(static_cast<size_t>(size - 1));
    return out;
}

std::wstring tr(const wchar_t* english, const wchar_t* russian)
{
    return g_uiLanguage == L"ru" ? russian : english;
}

std::wstring appDataSettingsPath()
{
    wchar_t path[MAX_PATH] = {};
    DWORD size = GetEnvironmentVariableW(L"APPDATA", path, MAX_PATH);
    if (size == 0 || size >= MAX_PATH) return L"launcher.ini";
    return (fs::path(path) / L"Fallout2Reimagined" / L"launcher.ini").wstring();
}

bool validGameRoot(const fs::path& root);
void setStatus(const std::wstring& text);

std::wstring gameFolderBusyStatus()
{
    return tr(L"Game folder is busy. Try again when the other launcher finishes.",
        L"Папка игры занята. Повторите, когда другой установщик закончит.");
}

void saveSettings()
{
    // The INI normally lives in AppData, but a redirected INI can live in
    // an installation, even when the selected game path is elsewhere.
    fs::path ini = g_settingsPath;
    if (!ini.is_absolute()) {
        wchar_t windowsDir[MAX_PATH] = {};
        DWORD length = GetWindowsDirectoryW(windowsDir, MAX_PATH);
        if (length == 0 || length >= MAX_PATH) return;
        ini = fs::path(windowsDir) / ini.relative_path();
    }
    std::error_code error;
    const fs::path resolved = fs::weakly_canonical(ini, error);
    if (error) return;
    std::optional<RootWriterLock> lock;
    for (fs::path dir = resolved.parent_path(); !dir.empty(); dir = dir.parent_path()) {
        if (validGameRoot(dir)) {
            lock.emplace(dir);
            if (lock->error() == ERROR_SHARING_VIOLATION) setStatus(gameFolderBusyStatus());
            if (lock->error() != ERROR_SUCCESS) return;
            break;
        }
        if (dir == dir.root_path()) break;
    }
    if (g_args.settingsFile.empty() && fs::path(g_settingsPath).is_absolute()) {
        fs::create_directories(ini.parent_path(), error);
        if (error) return;
    }
    WritePrivateProfileStringW(L"launcher", L"language", g_uiLanguage.c_str(), g_settingsPath.c_str());
    WritePrivateProfileStringW(L"launcher", L"auto_updates", g_autoUpdates ? L"1" : L"0", g_settingsPath.c_str());
    if (!g_textWish.empty()) WritePrivateProfileStringW(L"launcher", L"text_choice", g_textWish.c_str(), g_settingsPath.c_str());
    if (!g_voiceWish.empty()) WritePrivateProfileStringW(L"launcher", L"voice_choice", g_voiceWish.c_str(), g_settingsPath.c_str());
    if (g_russianWish >= 0) {
        WritePrivateProfileStringW(L"launcher", L"russian_wish", g_russianWish != 0 ? L"1" : L"0", g_settingsPath.c_str());
    }
    if (g_rpWish >= 0) {
        WritePrivateProfileStringW(L"launcher", L"rp_wish", g_rpWish != 0 ? L"1" : L"0", g_settingsPath.c_str());
    }
    if (g_root != nullptr) {
        wchar_t value[32768] = {};
        GetWindowTextW(g_root, value, static_cast<int>(std::size(value)));
        WritePrivateProfileStringW(L"launcher", L"game_root", value, g_settingsPath.c_str());
    }
}

std::wstring exePath()
{
    wchar_t path[32768] = {};
    DWORD size = GetModuleFileNameW(nullptr, path, static_cast<DWORD>(std::size(path)));
    return size == 0 || size >= std::size(path) ? std::wstring() : std::wstring(path, size);
}

std::wstring quote(const std::wstring& value)
{
    std::wstring out = L"\"";
    for (wchar_t ch : value) {
        if (ch == L'"') out += L"\\\"";
        else out += ch;
    }
    out += L'"';
    return out;
}

void postLog(const std::string& line)
{
    if (g_window == nullptr) return;
    auto* text = new std::wstring(utf8ToWide(line));
    if (!PostMessageW(g_window, WM_LOG_LINE, 0, reinterpret_cast<LPARAM>(text))) delete text;
}

DWORD runChild(const std::vector<std::wstring>& arguments)
{
    SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE readPipe = nullptr;
    HANDLE writePipe = nullptr;
    if (!CreatePipe(&readPipe, &writePipe, &security, 0)) {
        postLog("ERROR: could not create the launcher's output pipe");
        return 1;
    }
    SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);

    std::wstring command = quote(exePath());
    for (const std::wstring& argument : arguments) command += L" " + quote(argument);
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    startup.wShowWindow = SW_HIDE;
    startup.hStdOutput = writePipe;
    startup.hStdError = writePipe;
    startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION process = {};
    BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
        nullptr, nullptr, &startup, &process);
    CloseHandle(writePipe);
    if (!started) {
        CloseHandle(readPipe);
        postLog("ERROR: could not start the installer worker");
        return 1;
    }

    std::string pending;
    char buffer[2048];
    DWORD read = 0;
    while (ReadFile(readPipe, buffer, sizeof(buffer), &read, nullptr) && read > 0) {
        pending.append(buffer, read);
        size_t newline = 0;
        while ((newline = pending.find('\n')) != std::string::npos) {
            std::string line = pending.substr(0, newline);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            postLog(line);
            pending.erase(0, newline + 1);
        }
    }
    if (!pending.empty()) postLog(pending);
    CloseHandle(readPipe);
    WaitForSingleObject(process.hProcess, INFINITE);
    DWORD exitCode = 1;
    GetExitCodeProcess(process.hProcess, &exitCode);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return exitCode;
}

void setStatus(const std::wstring& text)
{
    if (g_status != nullptr) SetWindowTextW(g_status, text.c_str());
}

bool confirm(const std::wstring& title, const std::wstring& text)
{
    return MessageBoxW(g_window, text.c_str(), title.c_str(), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

fs::path chosenRoot()
{
    wchar_t root[32768] = {};
    GetWindowTextW(g_root, root, static_cast<int>(std::size(root)));
    return fs::path(root);
}

bool validGameRoot(const fs::path& root)
{
    std::error_code error;
    return !root.empty() && fs::is_regular_file(root / L"master.dat", error)
        && fs::is_regular_file(root / L"critter.dat", error) && !error;
}

bool textRecoveryPending()
{
    return translationRecoveryPending(chosenRoot());
}

// The translation counts as installed when its file is there and the game language is Russian.
bool russianOnDisk()
{
    fs::path root = chosenRoot();
    if (root.empty()) return false;
    std::error_code error;
    if (!fs::exists(root / L"mods" / L"rpu_russian.dat", error)) return false;
    std::ifstream cfg(root / L"fallout2.cfg", std::ios::binary);
    std::string text((std::istreambuf_iterator<char>(cfg)), std::istreambuf_iterator<char>());
    return launcher_uninstall::languageOf(text) == "russian";
}

// The box shows the player's wish; until they have chosen, an installed game shows what is on disk.
void syncRussianFromDisk()
{
    if (g_russianWish >= 0) g_russianInstall = g_russianWish != 0;
    else if (g_installed) g_russianInstall = russianOnDisk();
    if (g_russian != nullptr) InvalidateRect(g_russian, nullptr, TRUE);
}

bool rpOnDisk()
{
    fs::path root = chosenRoot();
    std::error_code error;
    return !root.empty() && fs::exists(root / L"mods" / L"rpu.dat", error);
}

std::wstring installedTextChoice()
{
    std::ifstream in(chosenRoot() / L"mods" / L"f2r-text-choice.txt");
    std::string choice;
    std::getline(in, choice);
    if (!choice.empty() && choice.back() == '\r') choice.pop_back();
    if (!choice.empty()) return utf8ToWide(choice);
    return russianOnDisk() ? L"official" : L"original";
}

std::wstring installedVoiceChoice()
{
    if (knownActiveManualVoice(chosenRoot())) return L"manual-bgforge";
    std::ifstream in(chosenRoot() / L"mods" / L"f2r-voice-choice.txt");
    std::string choice;
    std::getline(in, choice);
    if (!choice.empty() && choice.back() == '\r') choice.pop_back();
    return choice.empty() ? L"original" : utf8ToWide(choice);
}

void updateVoiceWarning()
{
    bool adapted = (g_rpInstall || rpOnDisk()) && launcher_translations::find(wideToUtf8(g_textChoice));
    bool voice = launcher_translations::voiceTextMayDiffer(wideToUtf8(g_textChoice), wideToUtf8(g_voiceChoice));
    std::wstring warning = adapted ? tr(L"RP: new and changed lines use RPU. ", L"RP: новые и изменённые реплики от RPU. ") : L"";
    if (voice) warning += tr(L"Voice lines may differ from the text.", L"Озвучка может отличаться от текста.");
    SetWindowTextW(GetDlgItem(g_window, ID_VOICE_WARNING), warning.c_str());
}

void refreshTextChoices()
{
    using namespace launcher_translations;
    if (!g_russian || !g_voice) return;
    std::wstring wanted = g_installed ? installedTextChoice() : (g_textWish.empty() ? installedTextChoice() : g_textWish);
    bool rp = g_rpInstall || rpOnDisk();
    bool voiceRp = rp && (!rpOnDisk() || supportedVoiceRp(chosenRoot()));
    std::string id = wideToUtf8(wanted);
    const char* url = textUrl(id, rp);
    if (!available(id, rp, url, urlFonts) || (rp && !voiceRp && find(id))) {
        wanted = L"original";
        g_textWish = wanted;
        setStatus(tr(L"The saved text is unavailable with the current RP or download settings; original text selected.",
            L"Сохранённый перевод недоступен с выбранным RP или ссылками; выбран оригинальный текст."));
    }
    g_textChoice = wanted;
    g_russianInstall = wanted == L"official";
    SendMessageW(g_russian, CB_RESETCONTENT, 0, 0);
    auto add = [&](const wchar_t* name, const wchar_t* value) {
        LRESULT index = SendMessageW(g_russian, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        SendMessageW(g_russian, CB_SETITEMDATA, index, reinterpret_cast<LPARAM>(value));
        if (wanted == value) SendMessageW(g_russian, CB_SETCURSEL, index, 0);
    };
    add(tr(L"Original (English)", L"Оригинал (английский)").c_str(), L"original");
    add(tr(L"Official RPU", L"Официальный RPU").c_str(), L"official");
    if ((!rp || voiceRp) && available("1c", rp, textUrl("1c", rp), urlFonts)) add(L"1C", L"1c");
    if ((!rp || voiceRp) && available("fargus", rp, textUrl("fargus", rp), urlFonts)) add(L"Fargus / Фаргус", L"fargus");
    if ((!rp || voiceRp) && available("levy", rp, textUrl("levy", rp), urlFonts)) add(L"Levy / Левая Корпорация", L"levy");
    SendMessageW(g_voice, CB_RESETCONTENT, 0, 0);
    std::wstring voiceWanted = g_installed && !g_voicePendingRp ? installedVoiceChoice() : (g_voiceWish.empty() ? installedVoiceChoice() : g_voiceWish);
    if (rp != rpOnDisk()) voiceWanted = utf8ToWide(voiceForMode(wideToUtf8(voiceWanted), rp));
    if (voiceWanted != L"manual-bgforge" && (!voiceAvailable(wideToUtf8(voiceWanted), rp) || (rp && voiceWanted != L"original" && !voiceRp))) voiceWanted = L"original";
    g_voiceChoice = voiceWanted;
    auto addVoice = [&](const wchar_t* name, const wchar_t* value) {
        LRESULT index = SendMessageW(g_voice, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(name));
        SendMessageW(g_voice, CB_SETITEMDATA, index, reinterpret_cast<LPARAM>(value));
        if (voiceWanted == value) SendMessageW(g_voice, CB_SETCURSEL, index, 0);
    };
    addVoice(tr(L"Original", L"Оригинал").c_str(), L"original");
    if (voiceWanted == L"manual-bgforge") addVoice(tr(L"BGforge (manually installed)", L"BGforge (установлено вручную)").c_str(), L"manual-bgforge");
    if (voiceAvailable("vanilla-1c", rp)) addVoice(L"1C", L"vanilla-1c");
    if (voiceRp && voiceAvailable("rp-1c", rp)) addVoice(L"RP 1C", L"rp-1c");
    if (voiceRp && voiceAvailable("rp-levy", rp)) addVoice(L"RP LeftCorp / Левая Корпорация", L"rp-levy");
    if (voiceAvailable("vanilla-fargus", rp)) addVoice(L"Fargus / Фаргус", L"vanilla-fargus");
    if (voiceAvailable("vanilla-levy", rp)) addVoice(L"LeftCorp / Левая Корпорация", L"vanilla-levy");
    updateVoiceWarning();
}

bool rpRecoveryPending()
{
    fs::path root = chosenRoot();
    if (root.empty()) return false;
    std::error_code error;
    if (fs::exists(root / L".f2r-voice-rp-transition", error) || error) return true;
    fs::path receipt = root / L"backup/rpu/f2r-manifest.txt";
    if (!fs::exists(receipt, error)) return bool(error);
    std::ifstream in(receipt, std::ios::binary);
    std::string state;
    return !std::getline(in, state) || state != "F2R-RP-1 installed" || !rpOnDisk();
}

// 307: an interrupted build update waits for its restore; Play must not
// start the half-installed state the same way it refuses a pending RP
// recovery.
bool updatePending()
{
    fs::path root = chosenRoot();
    return !root.empty() && launcher_update::hasPendingUpdate(root);
}

std::wstring updatePendingStatus()
{
    return tr(L"Build recovery is pending. See the log, remove the obstruction, then click Install / Update.",
        L"Восстановление сборки не завершено. Устраните причину из журнала и нажмите «Установить / Обновить».");
}

std::wstring rpRecoveryStatus()
{
    return tr(L"Click the Restoration Project checkbox to finish recovery before playing.",
        L"Нажмите флажок Restoration Project, чтобы завершить восстановление перед игрой.");
}

// Keep the installed state visible until the restore operation finishes.
void syncRpFromDisk()
{
    bool onDisk = rpOnDisk();
    g_rpInstall = onDisk || rpRecoveryPending() || g_rpWish == 1;
    if (g_rp != nullptr) {
        EnableWindow(g_rp, !g_busy);
        InvalidateRect(g_rp, nullptr, TRUE);
    }
    refreshTextChoices();
}

std::wstring doneStatus(Operation operation)
{
    switch (operation) {
    case Operation::Uninstall:
        return tr(L"The mod files are removed. If the launcher is still running, its cleanup finishes after it closes.",
            L"Файлы мода удалены. Если лаунчер ещё открыт, его удаление завершится после закрытия.");
    case Operation::RemoveRp:
        return rpOnDisk()
            ? tr(L"A manual Restoration Project install was left untouched.", L"Ручная установка Restoration Project оставлена без изменений.")
            : tr(L"Restoration Project removed. Original files restored, saves kept.", L"Restoration Project удалён. Исходные файлы восстановлены, сохранения целы.");
    case Operation::RemoveRussian:
        return tr(L"The Russian translation is removed. The game text is English again.",
            L"Русификатор удалён. Текст игры снова английский.");
    case Operation::ChangeText:
    case Operation::ChangeVoice:
        return tr(L"Translation selection applied.", L"Выбор перевода применён.");
    case Operation::RecoverBuild:
        return tr(L"Previous build restored.", L"Прежняя сборка восстановлена.");
    case Operation::RecoverText:
        return tr(L"Text recovery complete. Press Play.", L"Восстановление текста завершено. Нажмите «Играть».");
    default:
        if (g_translationFailed) {
            return tr(L"The game is installed, but the translation selection could not be applied. See the log and try again.",
                L"Игра установлена, но не удалось применить выбранный перевод. Подробности в журнале; попробуйте снова.");
        }
        return tr(L"Installation complete. Press Play to start.", L"Установка завершена. Нажмите «Играть».");
    }
}

std::wstring failedStatus(Operation operation)
{
    switch (operation) {
    case Operation::RecoverBuild:
        return updatePendingStatus();
    case Operation::Uninstall:
        return tr(L"The mod could not be fully removed. Close the game and try again; the details are in the log below.",
            L"Мод удалён не полностью. Закройте игру и попробуйте снова; подробности в журнале ниже.");
    case Operation::RemoveRp:
        return tr(L"Restoration Project could not be removed. The backup is kept; see the log below.",
            L"Не удалось удалить Restoration Project. Резервная копия сохранена; подробности в журнале ниже.");
    case Operation::RemoveRussian:
        return tr(L"The Russian translation could not be removed. Close the game and try again.",
            L"Не удалось удалить русификатор. Закройте игру и попробуйте снова.");
    default:
        return tr(L"Something went wrong. The details are in the log below.", L"Что-то пошло не так. Подробности в журнале ниже.");
    }
}

// The release check failed on every route: say GitHub is the one not answering.
std::wstring noReleaseStatus()
{
    std::wstring why = g_releaseError.empty() ? L"" : L" (" + g_releaseError + L")";
    return g_installed
        ? tr(L"GitHub does not answer", L"GitHub не отвечает") + why + tr(L". You can play the installed build.", L". Можно запустить установленную сборку.")
        : tr(L"GitHub does not answer", L"GitHub не отвечает") + why + tr(L". Try again later or use another network.", L". Попробуйте позже или другую сеть.");
}

// The wished translation that is not on disk yet is said out loud, not hidden behind "up to date".
std::wstring upToDateStatus()
{
    std::wstring text = tr(L"Your game is up to date.", L"У вас установлена последняя сборка.");
    if (g_russianInstall && !russianOnDisk()) {
        text += tr(L" The Russian translation will be installed on the next Install / Update.",
            L" Русификатор поставим при следующей установке или обновлении.");
    }
    if (g_rpInstall && !rpOnDisk()) {
        text += tr(L" The Restoration Project will be installed on the next Install / Update.",
            L" Restoration Project поставим при следующей установке или обновлении.");
    }
    return text;
}

void refreshStatusFromRelease()
{
    if (g_busy || g_rootBusy) return;
    if (rpRecoveryPending()) { setStatus(rpRecoveryStatus()); return; }
    if (g_operationCompleted) {
        setStatus(doneStatus(g_lastOperation));
        return;
    }
    wchar_t root[32768] = {};
    GetWindowTextW(g_root, root, static_cast<int>(std::size(root)));
    if (root[0] == L'\0') {
        setStatus(tr(L"Choose the Fallout 2 folder to continue.", L"Выберите папку Fallout 2, чтобы продолжить."));
        return;
    }
    if (!g_haveRelease) {
        setStatus(noReleaseStatus());
        return;
    }
    if (!g_installed) {
        setStatus(tr(L"Press Install / Update. The first install takes about 20 minutes.", L"Нажмите «Установить / обновить». Первая установка идёт около 20 минут."));
        return;
    }
    std::ifstream installed(fs::path(root) / L"version.txt");
    std::string installedVersion;
    if (installed) installedVersion.assign((std::istreambuf_iterator<char>(installed)), std::istreambuf_iterator<char>());
    setStatus(installedVersion == wideToUtf8(g_releaseVersion)
        ? upToDateStatus()
        : tr(L"A newer build is available.", L"Доступна новая сборка."));
}

void setBusy(bool busy)
{
    g_busy = busy;
    EnableWindow(g_install, !busy && GetWindowTextLengthW(g_root) != 0);
    EnableWindow(g_root, !busy);
    EnableWindow(g_browse, !busy);
    EnableWindow(g_russian, !busy);
    EnableWindow(g_voice, !busy);
    EnableWindow(g_rp, !busy);
    EnableWindow(g_autoUpdate, !busy);
    EnableWindow(g_remove, !busy && g_installed);
    EnableWindow(g_play, !busy && g_installed && !rpRecoveryPending() && !updatePending());
    if (busy) {
        g_tracker = launcher_progress::Tracker();
        g_progressValue = 2;
        InvalidateRect(g_progress, nullptr, TRUE);
    } else if (g_progressValue < 100) {
        g_progressValue = 0;
        InvalidateRect(g_progress, nullptr, TRUE);
    }
}

void appendLog(const std::wstring& line)
{
    int length = GetWindowTextLengthW(g_log);
    SendMessageW(g_log, EM_SETSEL, length, length);
    std::wstring text = line + L"\r\n";
    SendMessageW(g_log, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
    updateLogScroll();
}

// A worker line moves the bar by the real work it reports (task 232).
void onWorkerLine(const std::wstring& line)
{
    using launcher_progress::MapResult;
    g_tracker.feed(wideToUtf8(line));
    if (!g_tracker.hideLine) appendLog(line);
    if (g_tracker.finishedResult != MapResult::None) {
        const std::wstring map = utf8ToWide(g_tracker.finishedMap);
        const bool failed = g_tracker.finishedResult == MapResult::Failed;
        const bool built = g_tracker.finishedResult == MapResult::Built;
        appendLog(map + L": " + (failed ? tr(L"3D failed", L"3D не получилось")
            : built ? tr(L"3D ready", L"3D готово") : tr(L"up to date", L"без изменений")));
    }
    if (g_tracker.mapsTotal > 0 && g_tracker.mapsDone < g_tracker.mapsTotal) {
        setStatus(tr(L"Building 3D: ", L"Строим 3D: ") + std::to_wstring(g_tracker.mapsDone)
            + tr(L" of ", L" из ") + std::to_wstring(g_tracker.mapsTotal) + tr(L" maps", L" карт"));
    }
    g_progressValue = std::max(g_progressValue, g_tracker.value);
    InvalidateRect(g_progress, nullptr, TRUE);
}

void updateLabels()
{
    SetWindowTextW(g_window, tr(L"Fallout 2: Reimagined", L"Fallout 2: Reimagined").c_str());
    SetWindowTextW(GetDlgItem(g_window, ID_GAME_ROOT - 100), tr(L"Game folder", L"Папка игры").c_str());
    SetWindowTextW(g_pathHint, tr(L"Choose the folder that contains master.dat and critter.dat.",
        L"Выберите папку, где находятся master.dat и critter.dat.").c_str());
    SetWindowTextW(g_browse, tr(L"Browse...", L"Обзор...").c_str());
    SetWindowTextW(GetDlgItem(g_window, ID_TEXT_LABEL), tr(L"Text", L"Текст").c_str());
    SetWindowTextW(GetDlgItem(g_window, ID_VOICE_LABEL), tr(L"Voice", L"Озвучка").c_str());
    refreshTextChoices();
    SetWindowTextW(g_rp, tr(L"Restoration Project (official RPU release, a 900 MB download)",
        L"Restoration Project (официальный релиз RPU, загрузка 900 МБ)").c_str());
    SetWindowTextW(g_autoUpdate, tr(L"Install updates automatically on launch", L"Устанавливать обновления при запуске").c_str());
    SetWindowTextW(g_install, tr(L"Install / Update", L"Установить / обновить").c_str());
    SetWindowTextW(g_remove, tr(L"Remove mod", L"Удалить мод").c_str());
    SetWindowTextW(g_play, tr(L"Play", L"Играть").c_str());
    std::wstring release = g_releaseVersion.empty()
        ? tr(L"Checking for the latest version...", L"Проверяем последнюю версию...")
        : (tr(L"Latest build: ", L"Последняя сборка: ") + g_releaseVersion);
    std::wstring notes = g_releaseNotes.empty()
        ? tr(L"Release notes will appear here.", L"Здесь появятся заметки к релизу.")
        : g_releaseNotes;
    SetWindowTextW(g_release, release.c_str());
    SetWindowTextW(g_notes, notes.c_str());
    InvalidateRect(g_window, nullptr, TRUE);
}

void loadSettings()
{
    g_settingsPath = g_args.settingsFile.empty() ? appDataSettingsPath() : g_args.settingsFile;
    wchar_t language[16] = {};
    GetPrivateProfileStringW(L"launcher", L"language", L"", language,
        static_cast<DWORD>(std::size(language)), g_settingsPath.c_str());
    if (language[0] == L'e' || language[0] == L'r') {
        g_uiLanguage = language;
    } else {
        g_uiLanguage = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN ? L"ru" : L"en";
    }
    g_autoUpdates = GetPrivateProfileIntW(L"launcher", L"auto_updates", 0, g_settingsPath.c_str()) != 0;
    g_russianWish = GetPrivateProfileIntW(L"launcher", L"russian_wish", -1, g_settingsPath.c_str());
    wchar_t textChoice[64] = {};
    GetPrivateProfileStringW(L"launcher", L"text_choice", L"", textChoice, static_cast<DWORD>(std::size(textChoice)), g_settingsPath.c_str());
    g_textWish = textChoice;
    wchar_t voiceChoice[128] = {};
    GetPrivateProfileStringW(L"launcher", L"voice_choice", L"", voiceChoice, static_cast<DWORD>(std::size(voiceChoice)), g_settingsPath.c_str());
    g_voiceWish = voiceChoice;
    if (g_textWish.empty() && g_russianWish >= 0) g_textWish = g_russianWish ? L"official" : L"original";
    if (g_russianWish > 1) g_russianWish = 1;
    g_rpWish = GetPrivateProfileIntW(L"launcher", L"rp_wish", -1, g_settingsPath.c_str());
    if (g_rpWish > 1) g_rpWish = 1;
    if (g_args.gameRoot.empty()) {
        wchar_t path[32768] = {};
        GetPrivateProfileStringW(L"launcher", L"game_root", L"", path,
            static_cast<DWORD>(std::size(path)), g_settingsPath.c_str());
        if (path[0] != L'\0') g_args.gameRoot = path;
    }
    if (g_args.gameRoot.empty()) {
        // The command-line install mode keeps registry discovery; the GUI
        // never opens an automatic folder picker before the user chooses it.
        g_args.gameRoot.clear();
    }
}

std::vector<std::wstring> workerArguments(Operation operation)
{
    std::vector<std::wstring> args = {L"--game-root", g_args.gameRoot, L"--no-start", L"--ui-language", g_uiLanguage};
    if (!g_args.updateUrl.empty()) {
        args.push_back(L"--update-url");
        args.push_back(g_args.updateUrl);
    }
    if (operation == Operation::Uninstall) {
        args = {L"--game-root", g_args.gameRoot, L"--uninstall", L"--ui-language", g_uiLanguage};
    } else if (operation == Operation::RemoveRp) {
        args = {L"--game-root", g_args.gameRoot, L"--remove-restoration-project", L"--ui-language", g_uiLanguage};
    } else if (operation == Operation::RemoveRussian) {
        args = {L"--game-root", g_args.gameRoot, L"--remove-russian", L"--ui-language", g_uiLanguage};
    } else if (operation == Operation::ChangeText) {
        args = {L"--game-root", g_args.gameRoot, L"--ui-language", g_uiLanguage};
        if (installedTextChoice() != g_textChoice) { args.push_back(L"--text-translation"); args.push_back(g_textChoice); }
    } else if (operation == Operation::ChangeVoice) {
        args = {L"--game-root", g_args.gameRoot, L"--voice-translation", g_voiceChoice, L"--ui-language", g_uiLanguage};
    } else if (operation == Operation::RecoverBuild) {
        args = {L"--game-root", g_args.gameRoot, L"--recover-update", L"--ui-language", g_uiLanguage};
    } else if (operation == Operation::RecoverText) {
        args = {L"--game-root", g_args.gameRoot, L"--recover-text", L"--ui-language", g_uiLanguage};
    } else {
        if (installedTextChoice() != g_textChoice || (g_rpInstall && !rpOnDisk() && launcher_translations::find(wideToUtf8(g_textChoice)))) {
            args.push_back(L"--text-translation");
            args.push_back(g_textChoice);
            args.push_back(L"--text-with-install");
        }
        if (installedVoiceChoice() != g_voiceChoice) {
            args.push_back(L"--voice-translation");
            args.push_back(g_voiceChoice);
            args.push_back(L"--text-with-install");
        }
        if (g_rpInstall && !rpOnDisk()) args.push_back(L"--restoration-project");
    }
    return args;
}

void startOperation(Operation operation)
{
    if (g_busy) return;
    wchar_t path[32768] = {};
    GetWindowTextW(g_root, path, static_cast<int>(std::size(path)));
    g_args.gameRoot = path;
    if (!validGameRoot(g_args.gameRoot)) {
        setStatus(tr(L"Choose the folder containing master.dat and critter.dat.",
            L"Выберите папку с файлами master.dat и critter.dat."));
        return;
    }
    saveSettings();
    g_uninstalling = operation == Operation::Uninstall;
    g_operationCompleted = false;
    g_rootBusy = false;
    g_translationFailed = false;
    setBusy(true);
    setStatus(operation == Operation::Uninstall ? tr(L"Removing the mod...", L"Удаляем мод...")
                       : operation == Operation::RemoveRp ? tr(L"Removing Restoration Project...", L"Удаляем Restoration Project...")
                       : operation == Operation::RecoverBuild ? tr(L"Restoring the previous build...", L"Восстанавливаем прежнюю сборку...")
                       : operation == Operation::RemoveRussian ? tr(L"Removing the Russian translation...", L"Удаляем русификатор...")
                       : g_installed ? tr(L"Installing or updating the game...", L"Устанавливаем или обновляем игру...")
                       : tr(L"Installing: building 3D for every map, about 20 minutes.",
                             L"Устанавливаем: строим 3D для всех карт, около 20 минут."));
    std::vector<std::wstring> args = workerArguments(operation);
    std::thread([args = std::move(args), operation]() {
        DWORD result = runChild(args);
        PostMessageW(g_window, WM_OPERATION_DONE, result, static_cast<LPARAM>(operation));
    }).detach();
}

void checkReleaseAsync()
{
    std::vector<std::wstring> args = {L"--check-release"};
    wchar_t root[32768] = {};
    GetWindowTextW(g_root, root, static_cast<int>(std::size(root)));
    if (root[0] != L'\0') {
        args.push_back(L"--game-root");
        args.push_back(root);
    }
    if (!g_args.updateUrl.empty()) {
        args.push_back(L"--update-url");
        args.push_back(g_args.updateUrl);
    }
    if (!g_args.releaseInfoUrl.empty()) {
        args.push_back(L"--release-info-url");
        args.push_back(g_args.releaseInfoUrl);
    }
    std::thread([args = std::move(args), request = ++g_releaseRequest]() {
        SECURITY_ATTRIBUTES security = {sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE readPipe = nullptr;
        HANDLE writePipe = nullptr;
        ReleaseInfo* info = new ReleaseInfo();
        info->request = request;
        if (!CreatePipe(&readPipe, &writePipe, &security, 0)) {
            if (!PostMessageW(g_window, WM_RELEASE_INFO, 0, reinterpret_cast<LPARAM>(info))) delete info;
            return;
        }
        SetHandleInformation(readPipe, HANDLE_FLAG_INHERIT, 0);
        std::wstring command = quote(exePath());
        for (const std::wstring& arg : args) command += L" " + quote(arg);
        STARTUPINFOW startup = {};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_HIDE;
        startup.hStdOutput = writePipe;
        startup.hStdError = writePipe;
        startup.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
        PROCESS_INFORMATION process = {};
        BOOL started = CreateProcessW(nullptr, command.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
            nullptr, nullptr, &startup, &process);
        CloseHandle(writePipe);
        if (started) {
            std::string output;
            char buffer[2048];
            DWORD read = 0;
            while (ReadFile(readPipe, buffer, sizeof(buffer), &read, nullptr) && read > 0) output.append(buffer, read);
            WaitForSingleObject(process.hProcess, INFINITE);
            DWORD code = 1;
            GetExitCodeProcess(process.hProcess, &code);
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            auto value = [&output](const std::string& prefix) {
                size_t pos = output.find(prefix);
                if (pos == std::string::npos) return std::string();
                pos += prefix.size();
                size_t end = output.find_first_of("\r\n", pos);
                return output.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
            };
            info->version = utf8ToWide(value("RELEASE_VERSION:"));
            info->notes = utf8ToWide(value("RELEASE_NOTES:"));
            info->launcherHash = utf8ToWide(value("RELEASE_LAUNCHER_SHA256:"));
            info->installedLauncherHash = utf8ToWide(value("RELEASE_INSTALLED_LAUNCHER_SHA256:"));
            info->online = code == 0 && !info->version.empty();
            info->error = utf8ToWide(value("RELEASE_ERROR:"));
        }
        CloseHandle(readPipe);
        if (!PostMessageW(g_window, WM_RELEASE_INFO, 0, reinterpret_cast<LPARAM>(info))) delete info;
    }).detach();
}

void launchGame()
{
    if (g_busy) return;
    if (!validGameRoot(chosenRoot())) {
        setStatus(tr(L"Choose the folder containing master.dat and critter.dat.", L"Выберите папку с файлами master.dat и critter.dat."));
        return;
    }
    if (rpRecoveryPending()) {
        setStatus(rpRecoveryStatus());
        return;
    }
    if (updatePending()) {
        startOperation(Operation::RecoverBuild);
        return;
    }
    if (textRecoveryPending()) {
        startOperation(Operation::RecoverText);
        return;
    }
    wchar_t root[32768] = {};
    GetWindowTextW(g_root, root, static_cast<int>(std::size(root)));
    if (root[0] == L'\0') return;
    fs::path game = fs::path(root) / L"fallout2-ce.exe";
    if (!fs::exists(game)) {
        setStatus(tr(L"Install the game before pressing Play.", L"Сначала установите игру, затем нажмите «Играть»."));
        return;
    }
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process = {};
    std::wstring command = quote(game.wstring());
    if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, root, &startup, &process)) {
        setStatus(tr(L"Could not start the game.", L"Не удалось запустить игру."));
        return;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    setStatus(tr(L"The game is running.", L"Игра запущена."));
}

void chooseGameFolder()
{
    IFileDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
        IID_PPV_ARGS(&dialog))) || dialog == nullptr) return;
    DWORD options = 0;
    dialog->GetOptions(&options);
    dialog->SetOptions(options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    dialog->SetTitle(tr(L"Choose the folder containing master.dat", L"Выберите папку с файлом master.dat").c_str());
    IShellItem* result = nullptr;
    if (SUCCEEDED(dialog->Show(g_window)) && SUCCEEDED(dialog->GetResult(&result)) && result != nullptr) {
        PWSTR path = nullptr;
        if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &path)) && path != nullptr) {
            fs::path selected(path);
            CoTaskMemFree(path);
            if (fs::exists(selected / L"master.dat") && fs::exists(selected / L"critter.dat")) {
                SetWindowTextW(g_root, selected.wstring().c_str());
                saveSettings();
                EnableWindow(g_install, TRUE);
                std::wstring versionPath = (selected / L"version.txt").wstring();
                std::wstring exe = (selected / L"fallout2-ce.exe").wstring();
                g_installed = fs::exists(exe);
                EnableWindow(g_play, g_installed && !rpRecoveryPending() && !updatePending());
                EnableWindow(g_remove, g_installed);
                syncRussianFromDisk();
                syncRpFromDisk();
                setStatus(tr(L"Fallout 2 folder selected.", L"Папка Fallout 2 выбрана."));
            } else {
                setStatus(tr(L"This folder does not contain master.dat and critter.dat.",
                    L"В этой папке нет master.dat и critter.dat."));
            }
        }
        result->Release();
    }
    dialog->Release();
}

void createControl(HWND window, const wchar_t* klass, const wchar_t* title, DWORD style,
    int x, int y, int width, int height, int id)
{
    HWND control = CreateWindowExW(0, klass, title, WS_CHILD | WS_VISIBLE | style,
        x, y, width, height, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),
        GetModuleHandleW(nullptr), nullptr);
    if (control != nullptr && g_font != nullptr) SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
}

LRESULT CALLBACK choiceBoxProc(HWND control, UINT message, WPARAM wParam, LPARAM lParam,
    UINT_PTR, DWORD_PTR)
{
    if (message == WM_PAINT || message == WM_PRINTCLIENT) {
        PAINTSTRUCT paint = {};
        HDC dc = message == WM_PAINT ? BeginPaint(control, &paint) : reinterpret_cast<HDC>(wParam);
        RECT box = {};
        GetClientRect(control, &box);
        FillRect(dc, &box, g_editBackground);
        const bool active = IsWindowEnabled(control) != FALSE;
        const bool focused = GetFocus() == control && active;
        const COLORREF trim = focused ? RGB(236, 190, 91) : RGB(140, 112, 69);
        HBRUSH border = CreateSolidBrush(trim);
        FrameRect(dc, &box, border);
        POINT arrow[] = {{box.right - 17, box.bottom / 2 - 2},
            {box.right - 9, box.bottom / 2 - 2}, {box.right - 13, box.bottom / 2 + 2}};
        HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
        HGDIOBJ oldBrush = SelectObject(dc, border);
        Polygon(dc, arrow, static_cast<int>(std::size(arrow)));
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(border);
        wchar_t text[192] = {};
        GetWindowTextW(control, text, static_cast<int>(std::size(text)));
        box.left += 7;
        box.right -= 23;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, active ? RGB(234, 231, 218) : RGB(146, 146, 143));
        HGDIOBJ font = SelectObject(dc, g_font);
        DrawTextW(dc, text, -1, &box, DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
        SelectObject(dc, font);
        if (message == WM_PAINT) EndPaint(control, &paint);
        return 0;
    }
    const LRESULT result = DefSubclassProc(control, message, wParam, lParam);
    if (message == WM_SETFOCUS || message == WM_KILLFOCUS || message == WM_ENABLE
        || message == CB_SETCURSEL || message == CB_SHOWDROPDOWN) InvalidateRect(control, nullptr, FALSE);
    return result;
}

void createControls(HWND window)
{
    g_font = CreateFontW(18, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    g_headingFont = CreateFontW(18, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    createControl(window, L"STATIC", L"Game folder", SS_LEFT, 24, 186, 580, 22, ID_GAME_ROOT - 100);
    SendMessageW(GetDlgItem(window, ID_GAME_ROOT - 100), WM_SETFONT, reinterpret_cast<WPARAM>(g_headingFont), TRUE);
    createControl(window, L"STATIC", L"Choose the folder that contains master.dat and critter.dat.",
        SS_LEFT, 24, 210, 580, 20, ID_PATH_HINT);
    g_pathHint = GetDlgItem(window, ID_PATH_HINT);
    createControl(window, L"EDIT", L"", ES_AUTOHSCROLL, 25, 245, 603, 25, ID_GAME_ROOT);
    g_root = GetDlgItem(window, ID_GAME_ROOT);
    SendMessageW(g_root, EM_SETMARGINS, EC_LEFTMARGIN, MAKELPARAM(10, 0));
    createControl(window, L"BUTTON", L"Browse...", BS_OWNERDRAW, 642, 234, 130, 38, ID_BROWSE);
    g_browse = GetDlgItem(window, ID_BROWSE);
    createControl(window, L"STATIC", L"Text", SS_LEFT, 24, 286, 55, 24, ID_TEXT_LABEL);
    createControl(window, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_VSCROLL | WS_TABSTOP, 80, 282, 278, 180, ID_RUSSIAN);
    g_russian = GetDlgItem(window, ID_RUSSIAN);
    createControl(window, L"STATIC", L"Voice", SS_LEFT, 385, 286, 75, 24, ID_VOICE_LABEL);
    createControl(window, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_OWNERDRAWFIXED | CBS_HASSTRINGS | WS_TABSTOP, 465, 282, 249, 150, ID_VOICE);
    g_voice = GetDlgItem(window, ID_VOICE);
    SetWindowSubclass(g_russian, choiceBoxProc, 0, 0);
    SetWindowSubclass(g_voice, choiceBoxProc, 0, 0);
    createControl(window, L"BUTTON", L"Restoration Project (official RPU release, a 900 MB download)",
        BS_OWNERDRAW | BS_NOTIFY, 24, 316, 690, 28, ID_RP);
    g_rp = GetDlgItem(window, ID_RP);
    createControl(window, L"BUTTON", L"Install updates automatically on launch",
        BS_OWNERDRAW | BS_NOTIFY, 24, 348, 690, 28, ID_AUTO_UPDATE);
    g_autoUpdate = GetDlgItem(window, ID_AUTO_UPDATE);
    createControl(window, L"STATIC", L"", SS_LEFT, 24, 378, 752, 20, ID_VOICE_WARNING);
    createControl(window, L"STATIC", L"", SS_LEFT, 24, 398, 752, 24, ID_RELEASE);
    g_release = GetDlgItem(window, ID_RELEASE);
    createControl(window, L"STATIC", L"", SS_LEFT | SS_NOPREFIX, 24, 424, 752, 52, ID_NOTES);
    g_notes = GetDlgItem(window, ID_NOTES);
    createControl(window, L"BUTTON", L"", BS_OWNERDRAW, 24, 485, 752, 20, ID_PROGRESS);
    g_progress = GetDlgItem(window, ID_PROGRESS);
    createControl(window, L"STATIC", L"", SS_LEFT, 24, 511, 752, 22, ID_STATUS);
    g_status = GetDlgItem(window, ID_STATUS);
    createControl(window, L"EDIT", L"", ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY,
        30, 544, 726, 78, ID_LOG);
    g_log = GetDlgItem(window, ID_LOG);
    g_logOriginalProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_log, GWLP_WNDPROC,
        reinterpret_cast<LONG_PTR>(logEditProc)));
    SetWindowLongPtrW(g_log, GWL_STYLE, GetWindowLongPtrW(g_log, GWL_STYLE) & ~WS_BORDER);
    g_logScroll = CreateWindowExW(0, L"F2CELogScroll", L"", WS_CHILD,
        758, 544, 16, 78, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LOG_SCROLL)),
        GetModuleHandleW(nullptr), nullptr);
    createControl(window, L"BUTTON", L"Install / Update", BS_OWNERDRAW, 24, 660, 200, 36, ID_INSTALL);
    g_install = GetDlgItem(window, ID_INSTALL);
    createControl(window, L"BUTTON", L"Roll back", BS_OWNERDRAW, 236, 660, 150, 36, ID_REMOVE);
    g_remove = GetDlgItem(window, ID_REMOVE);
    createControl(window, L"BUTTON", L"Play", BS_OWNERDRAW, 626, 660, 150, 36, ID_PLAY);
    g_play = GetDlgItem(window, ID_PLAY);
    EnableWindow(g_play, FALSE);
    EnableWindow(g_remove, FALSE);

    HWND languageLabel = CreateWindowExW(0, L"STATIC", L"Language", WS_CHILD | WS_VISIBLE | SS_LEFT,
        614, 18, 150, 24, window, nullptr, GetModuleHandleW(nullptr), nullptr);
    SendMessageW(languageLabel, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);
    g_language = CreateWindowExW(0, L"BUTTON", L"", WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
        614, 43, 150, 38, window, reinterpret_cast<HMENU>(static_cast<INT_PTR>(ID_LANGUAGE)),
        GetModuleHandleW(nullptr), nullptr);
    SendMessageW(g_language, WM_SETFONT, reinterpret_cast<WPARAM>(g_font), TRUE);

    g_logo = LoadBitmapW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(IDB_LAUNCHER_LOGO));
    if (!g_args.gameRoot.empty()) SetWindowTextW(g_root, g_args.gameRoot.c_str());
    updateLabels();
}

void paintLogo(HDC dc)
{
    if (g_logo == nullptr) return;
    HDC memory = CreateCompatibleDC(dc);
    HGDIOBJ old = SelectObject(memory, g_logo);
    BITMAP bitmap = {};
    GetObjectW(g_logo, sizeof(bitmap), &bitmap);
    SetStretchBltMode(dc, HALFTONE);
    StretchBlt(dc, 24, 18, 340, 165, memory, 0, 0, bitmap.bmWidth, bitmap.bmHeight, SRCCOPY);
    SelectObject(memory, old);
    DeleteDC(memory);
}

LRESULT CALLBACK launcherWindowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    switch (message) {
    case WM_NCCREATE:
        g_window = window;
        return DefWindowProcW(window, message, wParam, lParam);
    case WM_CREATE:
        createControls(window);
        SetTimer(window, 1, 100, nullptr);
        return 0;
    case WM_TIMER:
        updateLogScroll();
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint = {};
        HDC dc = BeginPaint(window, &paint);
        RECT client = {};
        GetClientRect(window, &client);
        FillRect(dc, &client, g_background);
        HPEN fieldPen = CreatePen(PS_SOLID, 1, RGB(140, 112, 69));
        HGDIOBJ oldFieldPen = SelectObject(dc, fieldPen);
        HGDIOBJ oldFieldBrush = SelectObject(dc, g_editBackground);
        RoundRect(dc, 24, 234, 630, 272, 12, 12);
        SelectObject(dc, oldFieldBrush);
        SelectObject(dc, oldFieldPen);
        DeleteObject(fieldPen);
        HPEN logPen = CreatePen(PS_SOLID, 1, RGB(100, 111, 111));
        HBRUSH logBrush = CreateSolidBrush(RGB(8, 13, 19));
        HGDIOBJ oldLogPen = SelectObject(dc, logPen);
        HGDIOBJ oldLogBrush = SelectObject(dc, logBrush);
        RoundRect(dc, 24, 538, 776, 628, 12, 12);
        SelectObject(dc, oldLogBrush);
        SelectObject(dc, oldLogPen);
        DeleteObject(logBrush);
        DeleteObject(logPen);
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(140, 112, 69));
        HGDIOBJ oldPen = SelectObject(dc, pen);
        HGDIOBJ oldBrush = SelectObject(dc, GetStockObject(HOLLOW_BRUSH));
        SelectObject(dc, oldBrush);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
        paintLogo(dc);
        EndPaint(window, &paint);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        if (reinterpret_cast<HWND>(lParam) == g_log) {
            SetTextColor(dc, RGB(234, 231, 218));
            SetBkColor(dc, RGB(8, 13, 19));
            SetBkMode(dc, OPAQUE);
            return reinterpret_cast<LRESULT>(g_editBackground);
        }
        SetTextColor(dc, RGB(228, 219, 191));
        SetBkMode(dc, TRANSPARENT);
        return reinterpret_cast<LRESULT>(g_background);
    }
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORLISTBOX: {
        HDC dc = reinterpret_cast<HDC>(wParam);
        SetTextColor(dc, RGB(234, 231, 218));
        SetBkColor(dc, RGB(8, 13, 19));
        return reinterpret_cast<LRESULT>(g_editBackground);
    }
    case WM_MEASUREITEM: {
        auto* item = reinterpret_cast<MEASUREITEMSTRUCT*>(lParam);
        if (item->CtlType != ODT_COMBOBOX) break;
        item->itemHeight = 20;
        return TRUE;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* item = reinterpret_cast<DRAWITEMSTRUCT*>(lParam);
        if (item->CtlType == ODT_COMBOBOX) {
            const bool selected = (item->itemState & ODS_SELECTED) != 0;
            HBRUSH background = selected ? CreateSolidBrush(RGB(46, 54, 53)) : g_editBackground;
            FillRect(item->hDC, &item->rcItem, background);
            if (selected) DeleteObject(background);
            if ((item->itemState & (ODS_FOCUS | ODS_NOFOCUSRECT)) == ODS_FOCUS) {
                HBRUSH focus = CreateSolidBrush(RGB(140, 112, 69));
                FrameRect(item->hDC, &item->rcItem, focus);
                DeleteObject(focus);
            }
            if (item->itemID != static_cast<UINT>(-1)) {
                const LRESULT size = SendMessageW(item->hwndItem, CB_GETLBTEXTLEN, item->itemID, 0);
                if (size == CB_ERR) return TRUE;
                std::wstring text(static_cast<size_t>(size) + 1, L'\0');
                SendMessageW(item->hwndItem, CB_GETLBTEXT, item->itemID, reinterpret_cast<LPARAM>(text.data()));
                RECT label = item->rcItem;
                label.left += 5;
                SetBkMode(item->hDC, TRANSPARENT);
                SetTextColor(item->hDC, selected ? RGB(236, 210, 139) : RGB(234, 231, 218));
                DrawTextW(item->hDC, text.c_str(), -1, &label, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            }
            return TRUE;
        }
        if (item->CtlID == ID_RP || item->CtlID == ID_AUTO_UPDATE) {
            const bool enabled = (item->itemState & ODS_DISABLED) == 0;
            const bool checked = item->CtlID == ID_RUSSIAN ? g_russianInstall
                : item->CtlID == ID_AUTO_UPDATE ? g_autoUpdates : g_rpInstall;
            RECT box = item->rcItem;
            box.left += 2;
            box.top += (box.bottom - box.top - 18) / 2;
            box.right = box.left + 18;
            box.bottom = box.top + 18;
            HBRUSH background = CreateSolidBrush(RGB(18, 25, 34));
            FillRect(item->hDC, &item->rcItem, background);
            DeleteObject(background);
            HBRUSH fill = CreateSolidBrush(checked ? RGB(236, 190, 91) : RGB(8, 13, 19));
            HPEN border = CreatePen(PS_SOLID, 1, RGB(140, 112, 69));
            HGDIOBJ oldBrush = SelectObject(item->hDC, fill);
            HGDIOBJ oldPen = SelectObject(item->hDC, border);
            RoundRect(item->hDC, box.left, box.top, box.right, box.bottom, 6, 6);
            SelectObject(item->hDC, oldBrush);
            SelectObject(item->hDC, oldPen);
            DeleteObject(fill);
            DeleteObject(border);
            if (checked) {
                HPEN checkPen = CreatePen(PS_SOLID, 2, RGB(18, 25, 34));
                oldPen = SelectObject(item->hDC, checkPen);
                MoveToEx(item->hDC, box.left + 4, box.top + 9, nullptr);
                LineTo(item->hDC, box.left + 8, box.top + 13);
                LineTo(item->hDC, box.left + 15, box.top + 5);
                SelectObject(item->hDC, oldPen);
                DeleteObject(checkPen);
            }
            wchar_t label[160] = {};
            GetWindowTextW(item->hwndItem, label, static_cast<int>(std::size(label)));
            RECT labelRect = item->rcItem;
            labelRect.left = box.right + 9;
            SetBkMode(item->hDC, TRANSPARENT);
            SetTextColor(item->hDC, enabled ? RGB(228, 219, 191) : RGB(95, 99, 101));
            DrawTextW(item->hDC, label, -1, &labelRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            return TRUE;
        }
        if (item->CtlID == ID_PROGRESS) {
            RECT r = item->rcItem;
            HBRUSH bg = CreateSolidBrush(RGB(32, 39, 47));
            HBRUSH fg = CreateSolidBrush(RGB(155, 180, 105));
            HGDIOBJ oldBrush = SelectObject(item->hDC, bg);
            HGDIOBJ oldPen = SelectObject(item->hDC, GetStockObject(NULL_PEN));
            RoundRect(item->hDC, r.left, r.top, r.right, r.bottom, 12, 12);
            if (g_progressValue > 0) {
                SelectObject(item->hDC, fg);
                const int width = (r.right - r.left) * g_progressValue / 100;
                RoundRect(item->hDC, r.left, r.top, r.left + width, r.bottom, 12, 12);
            }
            SelectObject(item->hDC, oldBrush);
            SelectObject(item->hDC, oldPen);
            DeleteObject(bg);
            DeleteObject(fg);
            return TRUE;
        }
        if (item->CtlID != ID_LANGUAGE && item->CtlID != ID_BROWSE && item->CtlID != ID_INSTALL && item->CtlID != ID_REMOVE && item->CtlID != ID_PLAY) break;
        bool enabled = (item->itemState & ODS_DISABLED) == 0;
        COLORREF color = item->CtlID == ID_LANGUAGE ? RGB(8, 13, 19)
            : (enabled ? RGB(48, 58, 62) : RGB(34, 38, 41));
        HBRUSH brush = CreateSolidBrush(color);
        HPEN borderPen = CreatePen(PS_SOLID, 1, item->CtlID == ID_LANGUAGE ? RGB(140, 112, 69) : RGB(100, 111, 111));
        RECT rect = item->rcItem;
        HGDIOBJ oldBrush = SelectObject(item->hDC, brush);
        HGDIOBJ oldPen = SelectObject(item->hDC, borderPen);
        RoundRect(item->hDC, rect.left, rect.top, rect.right, rect.bottom, 12, 12);
        SelectObject(item->hDC, oldBrush);
        SelectObject(item->hDC, oldPen);
        DeleteObject(brush);
        DeleteObject(borderPen);
        SetBkMode(item->hDC, TRANSPARENT);
        SetTextColor(item->hDC, enabled ? RGB(236, 210, 139) : RGB(125, 126, 121));
        wchar_t label[128] = {};
        if (item->CtlID == ID_LANGUAGE) {
            wcscpy_s(label, g_uiLanguage == L"ru" ? L"Русский" : L"English");
            RECT labelRect = item->rcItem;
            labelRect.left += 8;
            labelRect.right -= 20;
            DrawTextW(item->hDC, label, -1, &labelRect, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            POINT arrow[] = {{item->rcItem.right - 15, item->rcItem.top + 15},
                {item->rcItem.right - 7, item->rcItem.top + 15},
                {item->rcItem.right - 11, item->rcItem.top + 20}};
            HBRUSH arrowBrush = CreateSolidBrush(RGB(236, 210, 139));
            HGDIOBJ oldArrowBrush = SelectObject(item->hDC, arrowBrush);
            Polygon(item->hDC, arrow, static_cast<int>(std::size(arrow)));
            SelectObject(item->hDC, oldArrowBrush);
            DeleteObject(arrowBrush);
        } else {
            GetWindowTextW(item->hwndItem, label, static_cast<int>(std::size(label)));
            DrawTextW(item->hDC, label, -1, &item->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wParam) == ID_GAME_ROOT && HIWORD(wParam) == EN_CHANGE) {
            if (!g_root || !g_play) return 0;
            fs::path root = chosenRoot();
            const bool changed = g_args.gameRoot != root.wstring();
            if (changed) {
                ++g_releaseRequest;
                g_installedLauncherHash.clear();
                g_args.gameRoot = root.wstring();
                g_textWish.clear();
                g_voiceWish.clear();
                g_voicePendingRp = false;
                g_rpWish = -1;
                g_operationCompleted = false;
                g_rootBusy = false;
            }
            bool valid = validGameRoot(root);
            std::error_code error;
            g_installed = valid && fs::is_regular_file(root / L"fallout2-ce.exe", error);
            syncRussianFromDisk();
            syncRpFromDisk();
            EnableWindow(g_install, !g_busy && valid);
            EnableWindow(g_remove, !g_busy && g_installed);
            EnableWindow(g_play, !g_busy && g_installed && !rpRecoveryPending() && !updatePending());
        } else if (LOWORD(wParam) == ID_LANGUAGE && HIWORD(wParam) == BN_CLICKED) {
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING | (g_uiLanguage == L"en" ? MF_CHECKED : 0), 1, L"English");
            AppendMenuW(menu, MF_STRING | (g_uiLanguage == L"ru" ? MF_CHECKED : 0), 2, L"Русский");
            RECT rect = {};
            GetWindowRect(g_language, &rect);
            int choice = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, rect.left, rect.bottom, 0, window, nullptr);
            DestroyMenu(menu);
            if (choice == 1 || choice == 2) {
                g_uiLanguage = choice == 2 ? L"ru" : L"en";
                saveSettings();
                updateLabels();
                refreshStatusFromRelease();
                InvalidateRect(g_language, nullptr, TRUE);
            }
        } else if (LOWORD(wParam) == ID_BROWSE) {
            chooseGameFolder();
        } else if (LOWORD(wParam) == ID_AUTO_UPDATE && HIWORD(wParam) == BN_CLICKED) {
            g_autoUpdates = !g_autoUpdates;
            InvalidateRect(g_autoUpdate, nullptr, TRUE);
            saveSettings();
        } else if (LOWORD(wParam) == ID_RUSSIAN && HIWORD(wParam) == CBN_SELCHANGE) {
            if (g_busy) return 0;
            LRESULT index = SendMessageW(g_russian, CB_GETCURSEL, 0, 0);
            if (index == CB_ERR) return 0;
            auto value = reinterpret_cast<const wchar_t*>(SendMessageW(g_russian, CB_GETITEMDATA, index, 0));
            if (!value || value == reinterpret_cast<const wchar_t*>(CB_ERR)) return 0;
            g_textChoice = value;
            g_textWish = g_textChoice;
            g_russianInstall = g_textChoice == L"official";
            updateVoiceWarning();
            saveSettings();
            if (g_installed && installedTextChoice() != g_textChoice) startOperation(Operation::ChangeText);
        } else if (LOWORD(wParam) == ID_VOICE && HIWORD(wParam) == CBN_SELCHANGE) {
            if (g_busy) return 0;
            LRESULT index = SendMessageW(g_voice, CB_GETCURSEL, 0, 0);
            if (index == CB_ERR) return 0;
            auto value = reinterpret_cast<const wchar_t*>(SendMessageW(g_voice, CB_GETITEMDATA, index, 0));
            if (!value || value == reinterpret_cast<const wchar_t*>(CB_ERR)) return 0;
            g_voiceChoice = value;
            updateVoiceWarning();
            g_voiceWish = value;
            saveSettings();
            const auto* selected = launcher_translations::findVoice(wideToUtf8(g_voiceChoice));
            g_voicePendingRp = selected && selected->rp && !rpOnDisk() && g_rpInstall;
            if (g_installed && installedVoiceChoice() != g_voiceChoice && !g_voicePendingRp)
                startOperation(Operation::ChangeVoice);
        } else if (LOWORD(wParam) == ID_RP && HIWORD(wParam) == BN_CLICKED) {
            if (g_busy) return 0;
            fs::path transition = chosenRoot() / L".f2r-voice-rp-transition";
            fs::path manifest = chosenRoot() / L"backup/rpu/f2r-manifest.txt";
            if (fs::exists(transition)) {
                std::ifstream in(manifest);
                std::string state;
                std::getline(in, state);
                if (!fs::exists(manifest) || (state == "F2R-RP-1 installed" && rpOnDisk())) {
                    startOperation(Operation::RecoverText);
                    return 0;
                }
            }
            if (rpOnDisk() || rpRecoveryPending()) {
                startOperation(Operation::RemoveRp);
                return 0;
            }
            g_rpInstall = !g_rpInstall;
            g_rpWish = g_rpInstall ? 1 : 0;
            refreshTextChoices();
            saveSettings();
            InvalidateRect(g_rp, nullptr, TRUE);
            // As the translation: an installed game gets it at once, a fresh one with Install.
            if (g_rpInstall && g_installed) startOperation(Operation::Install);
        } else if (LOWORD(wParam) == ID_INSTALL && HIWORD(wParam) == BN_CLICKED) {
            startOperation(updatePending() ? Operation::RecoverBuild : Operation::Install);
        } else if (LOWORD(wParam) == ID_REMOVE && HIWORD(wParam) == BN_CLICKED) {
            if (!g_busy && confirm(tr(L"Remove the mod?", L"Удалить мод?"),
                    tr(L"This takes Fallout 2: Reimagined off your computer: the new game program, the 3D data, "
                       L"the Russian translation and this launcher. The game goes back to how it was before the mod.\n\n"
                       L"Your saves and the original Fallout 2 files stay.",
                        L"Fallout 2: Reimagined будет удалён с компьютера: новая программа игры, 3D-данные, "
                        L"русификатор и этот запуск. Игра станет такой, какой была до мода.\n\n"
                        L"Ваши сохранения и оригинальные файлы Fallout 2 останутся."))) {
                startOperation(Operation::Uninstall);
            }
        } else if (LOWORD(wParam) == ID_PLAY && HIWORD(wParam) == BN_CLICKED) {
            launchGame();
        }
        return 0;
    case WM_RELEASE_INFO: {
        std::unique_ptr<ReleaseInfo> info(reinterpret_cast<ReleaseInfo*>(lParam));
        if (info->request != g_releaseRequest) return 0;
        g_releaseVersion = info->version;
        g_releaseNotes = info->notes;
        g_releaseLauncherHash = info->launcherHash;
        g_installedLauncherHash = info->installedLauncherHash;
        g_haveRelease = info->online;
        g_releaseError = info->error;
        updateLabels();
        wchar_t root[32768] = {};
        GetWindowTextW(g_root, root, static_cast<int>(std::size(root)));
        if (root[0] != L'\0') {
            fs::path gameRoot(root);
            g_installed = fs::exists(gameRoot / L"fallout2-ce.exe");
            EnableWindow(g_play, g_installed && !rpRecoveryPending() && !updatePending());
            EnableWindow(g_remove, g_installed);
            EnableWindow(g_install, true);
            if (g_busy || g_operationCompleted || g_rootBusy) return 0;
            std::ifstream installed(gameRoot / L"version.txt");
            std::string installedVersion;
            if (installed) installedVersion.assign((std::istreambuf_iterator<char>(installed)), std::istreambuf_iterator<char>());
            if (rpRecoveryPending()) {
                setStatus(rpRecoveryStatus());
            } else if (!g_haveRelease) {
                setStatus(noReleaseStatus());
            } else if (g_autoUpdates && g_installed
                && (installedVersion != wideToUtf8(g_releaseVersion)
                    || (!g_releaseLauncherHash.empty() && g_releaseLauncherHash != g_installedLauncherHash)
                    || (g_russianInstall && !russianOnDisk()) || (g_rpInstall && !rpOnDisk()))) {
                startOperation(Operation::Install);
            } else if (!g_installed) {
                setStatus(tr(L"Press Install / Update. The first install takes about 20 minutes.", L"Нажмите «Установить / обновить». Первая установка идёт около 20 минут."));
            } else if (installedVersion != wideToUtf8(g_releaseVersion)
                || (!g_releaseLauncherHash.empty() && g_releaseLauncherHash != g_installedLauncherHash)) {
                setStatus(tr(L"A newer build is available.", L"Доступна новая сборка."));
            } else {
                setStatus(upToDateStatus());
            }
        } else {
            setStatus(tr(L"Choose the Fallout 2 folder to continue.", L"Выберите папку Fallout 2, чтобы продолжить."));
        }
        return 0;
    }
    case WM_LOG_LINE: {
        std::unique_ptr<std::wstring> line(reinterpret_cast<std::wstring*>(lParam));
        onWorkerLine(*line);
        return 0;
    }
    case WM_OPERATION_DONE: {
        DWORD result = static_cast<DWORD>(wParam);
        Operation operation = static_cast<Operation>(lParam);
        // Exit 2: the game is in, only the translation is missing (it stays wished and is tried again).
        g_translationFailed = result == 2 && operation == Operation::Install;
        if (result == 0 || g_translationFailed) {
            g_operationCompleted = true;
            g_lastOperation = operation;
            g_progressValue = 100;
            InvalidateRect(g_progress, nullptr, TRUE);
            g_installed = operation != Operation::Uninstall;
            if (result == 0 && operation == Operation::RemoveRussian) g_russianWish = 0;
            if (result == 0 && operation == Operation::RemoveRp && !rpOnDisk() && !rpRecoveryPending()) g_rpWish = 0;
        } else {
            // A half-done removal may have taken the game exe: look again.
            g_installed = fs::exists(fs::path(g_args.gameRoot) / L"fallout2-ce.exe");
        }
        setBusy(false);
        syncRussianFromDisk();
        g_voicePendingRp = false;
        syncRpFromDisk();
        if ((operation == Operation::ChangeText || operation == Operation::ChangeVoice) && result != 0) { g_textWish = installedTextChoice(); g_voiceWish = installedVoiceChoice(); }
        refreshTextChoices();
        g_rootBusy = result == kGameFolderBusy;
        if (g_rootBusy) {
            setStatus(gameFolderBusyStatus());
        } else {
            setStatus(result == 0 || g_translationFailed ? doneStatus(operation) : failedStatus(operation));
        }
        g_closeAfterUninstall = result == 0 && operation == Operation::Uninstall;
        g_uninstalling = false;
        if (!g_closeAfterUninstall) saveSettings();
        // After a removal the launcher may be gone: nothing is left to run the release check or an install.
        const bool launcherLeft = fs::exists(exePath());
        EnableWindow(g_install, launcherLeft && GetWindowTextLengthW(g_root) != 0);
        if (!g_closeAfterUninstall && operation != Operation::RecoverBuild
            && (result == 0 || g_translationFailed) && launcherLeft) checkReleaseAsync();
        if (g_closeAfterUninstall) PostMessageW(window, WM_CLOSE, 0, 0);
        return 0;
    }
    case WM_CLOSE:
        if (g_uninstalling) return 0;
        break;
    case WM_DESTROY:
        if (!g_uninstalling && !g_closeAfterUninstall) saveSettings();
        if (g_logo != nullptr) DeleteObject(g_logo);
        if (g_font != nullptr) DeleteObject(g_font);
        if (g_headingFont != nullptr) DeleteObject(g_headingFont);
        if (g_background != nullptr) DeleteObject(g_background);
        if (g_editBackground != nullptr) DeleteObject(g_editBackground);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

UiArgs parseUiArgs(int argc, char** argv)
{
    UiArgs args;
    for (int i = 1; i < argc; i++) {
        std::string key = argv[i];
        if (key == "--no-activate") {
            args.noActivate = true;
            continue;
        }
        if ((key == "--game-root" || key == "--update-url" || key == "--release-info-url" || key == "--settings-file") && i + 1 < argc) {
            std::wstring value = utf8ToWide(argv[++i]);
            if (key == "--game-root") args.gameRoot = value;
            else if (key == "--update-url") args.updateUrl = value;
            else if (key == "--release-info-url") args.releaseInfoUrl = value;
            else args.settingsFile = value;
        }
    }
    return args;
}

} // namespace

int runLauncherUi(int argc, char** argv)
{
    ShowWindow(GetConsoleWindow(), SW_HIDE);
    g_args = parseUiArgs(argc, argv);
    // Run from inside a game root: that folder wins over the stored one.
    if (g_args.gameRoot.empty()) g_args.gameRoot = utf8ToWide(ownGameRoot());
    loadSettings();
    if (g_args.gameRoot.empty()) {
        const std::string detected = findGameRootForUi();
        if (!detected.empty()) g_args.gameRoot = utf8ToWide(detected);
    }
    INITCOMMONCONTROLSEX controls = {sizeof(controls), ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&controls);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    g_background = CreateSolidBrush(RGB(18, 25, 34));
    g_editBackground = CreateSolidBrush(RGB(8, 13, 19));
    WNDCLASSW wc = {};
    wc.lpfnWndProc = launcherWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"Fallout2ReimaginedInstaller";
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    wc.hbrBackground = g_background;
    RegisterClassW(&wc);
    WNDCLASSW scrollClass = {};
    scrollClass.lpfnWndProc = logScrollProc;
    scrollClass.hInstance = GetModuleHandleW(nullptr);
    scrollClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32649));
    scrollClass.hbrBackground = g_editBackground;
    scrollClass.lpszClassName = L"F2CELogScroll";
    RegisterClassW(&scrollClass);
    RECT rect = {0, 0, 800, 720};
    AdjustWindowRect(&rect, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, FALSE);
    HWND window = CreateWindowExW(g_args.noActivate ? WS_EX_NOACTIVATE : 0, wc.lpszClassName, L"Fallout 2: Reimagined",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, rect.right - rect.left, rect.bottom - rect.top,
        nullptr, nullptr, wc.hInstance, nullptr);
    if (window == nullptr) {
        CoUninitialize();
        return 1;
    }
    g_window = window;
    ShowWindow(window, g_args.noActivate ? SW_SHOWNOACTIVATE : SW_SHOW);
    UpdateWindow(window);

    // Existing installs are discovered without opening the owner's game or
    // writing to it. The UI asks before it replaces the engine files.
    if (g_args.gameRoot.empty()) {
        wchar_t stored[32768] = {};
        GetPrivateProfileStringW(L"launcher", L"game_root", L"", stored,
            static_cast<DWORD>(std::size(stored)), g_settingsPath.c_str());
        if (stored[0] != L'\0' && fs::exists(fs::path(stored) / L"master.dat")
            && fs::exists(fs::path(stored) / L"critter.dat")) {
            g_args.gameRoot = stored;
        }
    }
    if (!g_args.gameRoot.empty()) {
        SetWindowTextW(g_root, g_args.gameRoot.c_str());
        g_installed = fs::exists(fs::path(g_args.gameRoot) / L"fallout2-ce.exe");
        EnableWindow(g_play, g_installed && !rpRecoveryPending() && !updatePending());
        EnableWindow(g_remove, g_installed);
        syncRussianFromDisk();
        syncRpFromDisk();
    }
    saveSettings();
    if (updatePending()) startOperation(Operation::RecoverBuild);
    else checkReleaseAsync();

    MSG message = {};
    while (GetMessageW(&message, nullptr, 0, 0) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CoUninitialize();
    return 0;
}

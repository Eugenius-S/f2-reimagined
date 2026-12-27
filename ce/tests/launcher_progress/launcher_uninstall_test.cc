#include "launcher_uninstall.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

using namespace launcher_uninstall;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAILED: %s\n", what);
        std::exit(1);
    }
}

int main()
{
    bool removed = false;
    std::string order = "rpu.dat\r\nRPU_Russian.dat\r\nother.dat\r\n";
    check(removeLine(order, "rpu_russian.dat", &removed) == "rpu.dat\r\nother.dat\r\n" && removed,
        "the translation line goes, the others and their endings stay");
    check(removeLine("rpu.dat\r\n", "rpu_russian.dat", &removed) == "rpu.dat\r\n" && !removed, "no line, no change");
    check(removeLine("rpu_russian.dat", "rpu_russian.dat").empty(), "last line without an ending");
    check(removeModLine("# ./rpu_russian.dat\n./RPU_Russian.dat\n.\\rpu_russian.dat\r\nplayer.dat\n", "rpu_russian.dat", &removed)
        == "# ./rpu_russian.dat\nplayer.dat\n" && removed, "managed aliases are removed while comments and other lines remain");
    check(!hasContent(removeLine("rpu_russian.dat\r\n\r\n", "rpu_russian.dat")), "only blanks left means an empty list");
    check(hasContent("a.dat\r\n"), "a real line is content");

    std::string cfg = "[system]\r\nlanguage=russian\r\nmusic=1\r\n[other]\r\nlanguage=keep\r\n";
    bool found = false;
    std::string english = withLanguage(cfg, "english", &found);
    check(found && english == "[system]\r\nlanguage=english\r\nmusic=1\r\n[other]\r\nlanguage=keep\r\n",
        "only [system] language changes");
    withLanguage("[other]\r\nlanguage=x\r\n", "english", &found);
    check(!found, "no [system] language, nothing found");
    cfg = " [SYSTEM] ; comment\r\nlanguage=russian\r\nmaster_patches=profiles\\My Game\\data\n [other]\r\nlanguage=keep";
    english = cfg;
    english.replace(english.find("russian"), 7, "english");
    check(withLanguage(cfg, "english", &found) == english && found,
        "paths and language keys in other sections stay byte-for-byte");
    check(languageOf(english) == "english", "language read from [system]");
    check(languageOf("[other]\nlanguage=russian\n").empty(), "other sections are not the game language");

    check(installedFiles().size() == 4 && installedFolders().size() == 2, "the removal lists");
    for (const std::string& name : installedFiles()) {
        check(name != "master.dat" && name != "critter.dat" && name != "patch000.dat" && name != "fallout2.exe"
                && name != "fallout2.cfg",
            "the player's and the original files are never on the list");
    }
    for (const std::string& name : installedFolders()) check(name != "data", "saves live in data and stay");

    namespace fs = std::filesystem;
    auto sampleRoot = fs::temp_directory_path() / L"Games";
    check(samePath(sampleRoot / L"Fallout 2", sampleRoot / L"fallout 2"),
        "game roots compare case-insensitively after path normalization");
    check(!samePath(sampleRoot / L"A", sampleRoot / L"B"), "different game roots stay distinct");
    fs::path backups = fs::temp_directory_path() / "f2r-stale-backups-test";
    fs::remove_all(backups);
    for (const char* name : {"v1", "v2", "v3"}) fs::create_directories(backups / name);
    std::vector<fs::path> stale = staleBackups(backups, "v3");
    check(stale.size() == 2 && stale[0].filename() != "v3" && stale[1].filename() != "v3", "every backup but the kept one is stale");
    check(staleBackups(backups, "").empty(), "no backup made, nothing removed");
    check(staleBackups(backups / "missing", "v3").empty(), "no backup folder, nothing removed");
    fs::remove_all(backups);

    fs::path appData = fs::temp_directory_path() /
        ("f2r-settings-cleanup-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    fs::path settings = settingsDirectory(appData);
    fs::create_directories(settings);
    std::ofstream(settings / "launcher.ini") << "auto_updates=1\n";
    std::ofstream(settings / "keep.ini") << "keep\n";
    std::error_code removalError;
    removed = false;
    bool settingsRemovedOk = removeLauncherSettings(appData, &removed, &removalError);
    check(settingsRemovedOk && removed && !fs::exists(settings / "launcher.ini"), "launcher settings are removed");
    check(fs::exists(settings / "keep.ini") && fs::is_directory(settings),
        "unrelated AppData files and their directory remain");
    fs::remove(settings / "keep.ini", removalError);
    removed = true;
    check(removeLauncherSettings(appData, &removed, &removalError) && !removed && !fs::exists(settings),
        "only the now-empty launcher settings directory is removed");
    fs::remove(appData, removalError);
    // writeFileAtomic (292): the target never stands half written, and a
    // failed write leaves the old file as it was.
    auto readWhole = [](const fs::path& path) {
        std::ifstream in(path, std::ios::binary);
        return std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    };
    fs::path atomic = fs::temp_directory_path() / "f2r-atomic-write-test";
    fs::remove_all(atomic);
    fs::create_directories(atomic);
    fs::path cfgPath = atomic / "fallout2.cfg";
    std::string error;
    check(writeFileAtomic(cfgPath, "language=russian\r\n", &error), "the first write lands");
    check(error.empty(), "no error on a good write");
    check(readWhole(cfgPath) == "language=russian\r\n", "the bytes are the ones written");
    check(writeFileAtomic(cfgPath, "language=english\r\n", &error), "the second write renames over the first");
    check(readWhole(cfgPath) == "language=english\r\n", "the old bytes are replaced whole");
    check(std::distance(fs::directory_iterator(atomic), fs::directory_iterator()) == 1,
        "no temporary file is left behind");
    auto userFile = atomic / "fallout2.cfg.tmp";
    std::ofstream(userFile) << "user data";
    check(writeFileAtomic(cfgPath, "language=english\r\n", &error), "an unrelated temp file does not block replacement");
    check(readWhole(userFile) == "user data", "an existing neighboring file is kept");
    auto blocked = atomic / "blocked";
    fs::create_directory(blocked);
    check(!writeFileAtomic(blocked, "x", &error) && fs::is_directory(blocked), "failed rename keeps the target");
    check(!writeFileAtomic(atomic / "missing-dir" / "fallout2.cfg", "x", &error), "a missing folder fails");
    check(!error.empty(), "the failure names its reason");
    check(readWhole(cfgPath) == "language=english\r\n", "a failed write leaves the old file standing");
    check(writeFileAtomic(cfgPath, "x", nullptr) && readWhole(cfgPath) == "x", "the error pointer may be left out");
    fs::remove_all(atomic);

    std::printf("launcher_uninstall_tests: ok\n");
    return 0;
}

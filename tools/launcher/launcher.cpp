#include <optional>
#include <SDL.h>
#include <backends/imgui_impl_sdl2.h>
#include <backends/imgui_impl_sdlrenderer2.h>
#include <imgui.h>

#include "assets.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

extern char **environ;

namespace fs = std::filesystem;

namespace {

constexpr int kWidth = 1280;
constexpr int kHeight = 820;

// Panel geometry, in logical pixels. The body height is never hard-coded: it is
// what remains after the header and the footer, so the footer can never be
// pushed out of the window.
constexpr float kPanelMargin = 22.0f;
constexpr float kPanelRounding = 18.0f;
constexpr float kHeaderHeight = 116.0f;
constexpr float kFooterHeight = 86.0f;
constexpr float kSidebarWidth = 268.0f;

// Dragon Quest IX palette: deep indigo night, parchment gold, celestial blue.
const ImVec4 kText(240.0f / 255.0f, 243.0f / 255.0f, 253.0f / 255.0f, 1.0f);
const ImVec4 kMuted(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 1.0f);
const ImVec4 kIvory(247.0f / 255.0f, 243.0f / 255.0f, 232.0f / 255.0f, 1.0f);
const ImVec4 kGold(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 1.0f);
const ImVec4 kGoldLight(255.0f / 255.0f, 232.0f / 255.0f, 168.0f / 255.0f, 1.0f);
const ImVec4 kSky(128.0f / 255.0f, 172.0f / 255.0f, 255.0f / 255.0f, 1.0f);
const ImVec4 kGood(122.0f / 255.0f, 226.0f / 255.0f, 158.0f / 255.0f, 1.0f);
const ImVec4 kWarn(248.0f / 255.0f, 190.0f / 255.0f, 92.0f / 255.0f, 1.0f);
const ImVec4 kBad(244.0f / 255.0f, 116.0f / 255.0f, 116.0f / 255.0f, 1.0f);

constexpr ImU32 kGoldU32 = IM_COL32(240, 199, 92, 255);

enum class Page : int { Rom = 0, Tools, Options, Build, Play };

constexpr int kPageCount = 5;

// A known modified ROM (config/profiles/*.ini), recognised by its SHA-256.
struct RomProfile {
    std::string name, sha256, region, workspace, status, credit;
    int ramMb = 4;
    int partyMax = 4;
};

// The untouched European cartridge; any other YDQP hash is a modified ROM.
constexpr const char *kCleanEuropeSha256 = "f305494b1059b2bea0b253777f660018b4cc5e74c43ac422732de6bbe7a63b1f";

struct Tool {
    std::string name;
    std::string purpose;
    bool ready = false;
    bool included = false;
    std::string detail;
};

std::string trim(std::string value) {
    while (!value.empty() && (value.back() == '\n' || value.back() == '\r' ||
                              value.back() == ' ' || value.back() == '\t'))
        value.pop_back();
    const auto first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos) return {};
    return value.substr(first);
}

std::string readPipe(const std::string &command) {
    FILE *pipe = popen(command.c_str(), "r");
    if (!pipe) return {};
    std::string result;
    std::array<char, 512> buffer{};
    while (fgets(buffer.data(), static_cast<int>(buffer.size()), pipe))
        result += buffer.data();
    pclose(pipe);
    return trim(result);
}

bool executableOnPath(const std::string &name) {
    const char *pathEnv = std::getenv("PATH");
    if (!pathEnv) return false;
    std::string path(pathEnv);
    size_t start = 0;
    while (start <= path.size()) {
        const size_t end = path.find(':', start);
        const std::string dir = path.substr(start, end == std::string::npos ? end : end - start);
        if (!dir.empty() && access((fs::path(dir) / name).c_str(), X_OK) == 0) return true;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return false;
}

fs::path executablePath() {
    std::array<char, 4096> buffer{};
    const ssize_t size = readlink("/proc/self/exe", buffer.data(), buffer.size() - 1);
    if (size <= 0) return fs::current_path() / "dqix-launcher";
    buffer[static_cast<size_t>(size)] = '\0';
    return fs::path(buffer.data());
}

fs::path findSourceRoot(const fs::path &exeDir, const fs::path &payload) {
    const std::array<fs::path, 3> candidates = {
        payload / "source",
        exeDir / "source",
        fs::current_path()
    };
    for (const auto &candidate : candidates) {
        if (fs::exists(candidate / "Makefile") && fs::exists(candidate / "recomp/build.py") &&
            fs::exists(candidate / "runtime/version.h"))
            return fs::weakly_canonical(candidate);
    }
    fs::path current = exeDir;
    for (int i = 0; i < 7 && !current.empty(); ++i) {
        if (fs::exists(current / "Makefile") && fs::exists(current / "recomp/build.py") &&
            fs::exists(current / "runtime/version.h"))
            return fs::weakly_canonical(current);
        if (current == current.root_path()) break;
        current = current.parent_path();
    }
    return {};
}

std::string chooseFile() {
    // Dialog tools are optional. Drag-and-drop and the editable path remain available.
    return readPipe("zenity --file-selection --title='Choose your Dragon Quest IX ROM' "
                    "--file-filter='Nintendo DS ROM (*.nds) | *.nds' 2>/dev/null "
                    "|| kdialog --getopenfilename \"$HOME\" '*.nds' 2>/dev/null");
}

std::string chooseDirectory() {
    return readPipe("zenity --file-selection --directory --title='Choose a build workspace' 2>/dev/null "
                    "|| kdialog --getexistingdirectory \"$HOME\" 2>/dev/null");
}

std::string distroId() {
    std::ifstream file("/etc/os-release");
    for (std::string line; std::getline(file, line);) {
        if (line.rfind("ID=", 0) == 0) return trim(line.substr(3)).empty() ? "" : trim(line.substr(3));
    }
    return {};
}

std::string installCommand() {
    const std::string distro = distroId();
    if (distro == "debian" || distro == "ubuntu" || distro == "linuxmint" ||
        distro == "pop" || distro == "elementary")
        return "apt-get update && apt-get install -y build-essential make libgl-dev python3 python3-yaml libsdl2-dev";
    if (distro == "fedora" || distro == "rhel" || distro == "rocky" || distro == "almalinux")
        return "dnf install -y gcc-c++ make mesa-libGL-devel python3 python3-pyyaml SDL2-devel";
    if (distro == "arch" || distro == "manjaro" || distro == "endeavouros")
        return "pacman -S --needed --noconfirm base-devel mesa python python-yaml sdl2";
    return {};
}

std::string defaultWorkspace() {
    const char *xdg = std::getenv("XDG_DATA_HOME");
    const char *home = std::getenv("HOME");
    fs::path root = xdg && *xdg ? fs::path(xdg) : fs::path(home ? home : ".") / ".local/share";
    return (root / "dqix-enhanced" / "workspace").string();
}

bool gameArtifactsReady(const fs::path &workspace) {
    const fs::path game = workspace / "game";
    const fs::path executable = game / "dqix";
    std::error_code ec;
    if (!fs::is_regular_file(executable, ec) || ec || access(executable.c_str(), X_OK) != 0)
        return false;
    if (!fs::is_regular_file(game / "dqixcore.so", ec) || ec) return false;
    if (!fs::is_regular_file(game / "play.sh", ec) || ec) return false;
    if (!fs::is_regular_file(game / "data/dqix.nds", ec) || ec) return false;
    if (!fs::is_regular_file(game / "data/code/arm9/arm9.bin", ec) || ec) return false;
    return fs::is_regular_file(game / "data/code/arm7/arm7.bin", ec) && !ec;
}

std::string fileSizeLabel(const std::string &path) {
    std::error_code ec;
    const auto size = fs::file_size(path, ec);
    if (ec) return {};
    char buffer[64];
    const double value = static_cast<double>(size);
    if (value >= 1024.0 * 1024.0)
        std::snprintf(buffer, sizeof buffer, "%.1f MiB", value / (1024.0 * 1024.0));
    else if (value >= 1024.0)
        std::snprintf(buffer, sizeof buffer, "%.0f KiB", value / 1024.0);
    else
        std::snprintf(buffer, sizeof buffer, "%.0f bytes", value);
    return buffer;
}

std::string fileNameOf(const std::string &path) {
    return fs::path(path).filename().string();
}

class Launcher {
public:
    Launcher()
        : m_exeDir(executablePath().parent_path()),
          m_payload(m_exeDir / "payload"),
          m_source(findSourceRoot(m_exeDir, m_payload)),
          m_workspace(defaultWorkspace()) {
        m_payloadAvailable = fs::exists(m_payload / "payload.json") &&
                             fs::exists(m_payload / "include/SDL2/SDL.h") &&
                             fs::exists(m_payload / "lib/libSDL2-2.0.so.0");
        openLogFile(m_workspace, false);
        addLog("Launcher started.");
        {
            std::lock_guard<std::mutex> lock(m_logMutex);
            m_log.clear();
        }
        // Check the build tools now, not only when the Tools page is opened:
        // the Continue button of every later step depends on this result.
        m_tools = checkTools();
        if (m_source.empty())
            addLog("ERROR: The game source was not found beside the launcher. Extract the source archive (DQIX-Enhanced-<version>-source.tar.gz) from the same release into this folder, then check Tools.");
    }

    ~Launcher() {
        m_buildCancelled = true;
        if (m_childPid > 0) kill(-m_childPid, SIGTERM);
        if (m_worker.joinable()) m_worker.join();
        if (m_hashWorker.joinable()) m_hashWorker.join();
        if (m_cleanWorker.joinable()) m_cleanWorker.join();
        if (m_installPid > 0) kill(m_installPid, SIGTERM);
        if (m_installWorker.joinable()) m_installWorker.join();
    }

    bool initialize(bool hidden = false) {
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER | SDL_INIT_GAMECONTROLLER) != 0) {
            setError(std::string("SDL could not start: ") + SDL_GetError());
            return false;
        }
        m_sdlInitialized = true;
        SDL_SetHint(SDL_HINT_IME_SHOW_UI, "1");
        const Uint32 flags = (hidden ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN) |
                             SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI;
        m_window = SDL_CreateWindow("DQIX Enhanced — Builder",
                                    SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                    kWidth, kHeight, flags);
        if (!m_window) {
            setError(std::string("Could not create the launcher window: ") + SDL_GetError());
            return false;
        }
        SDL_SetWindowMinimumSize(m_window, 960, 640);
        m_renderer = SDL_CreateRenderer(m_window, -1, hidden ? SDL_RENDERER_SOFTWARE :
                                        (SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC));
        if (!m_renderer)
            m_renderer = SDL_CreateRenderer(m_window, -1, SDL_RENDERER_SOFTWARE);
        if (!m_renderer) {
            setError(std::string("Could not create the launcher renderer: ") + SDL_GetError());
            return false;
        }
        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
        {
            // Recorded in log.txt, so a report of a broken window names the
            // renderer that was actually used.
            SDL_RendererInfo info{};
            if (SDL_GetRendererInfo(m_renderer, &info) == 0)
                addLog(std::string("Renderer: ") + (info.name ? info.name : "unknown") +
                       " (SDL " + SDL_GetRevision() + ")");
        }

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        m_imguiInitialized = true;
        ImGuiIO &io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.IniFilename = nullptr;
        m_scale = displayScale();
        applyStyle();
        loadFonts();
        loadBackdrop();
        if (!ImGui_ImplSDL2_InitForSDLRenderer(m_window, m_renderer)) {
            setError("Dear ImGui's SDL2 platform backend could not initialize.");
            return false;
        }
        m_platformBackendInitialized = true;
        if (!ImGui_ImplSDLRenderer2_Init(m_renderer)) {
            setError("Dear ImGui's SDL2 renderer backend could not initialize.");
            return false;
        }
        m_rendererBackendInitialized = true;
        SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
        return true;
    }

    void shutdown() {
        m_buildCancelled = true;
        if (m_childPid > 0) kill(-m_childPid, SIGTERM);
        if (m_installPid > 0) kill(m_installPid, SIGTERM);
        if (m_worker.joinable()) m_worker.join();
        if (m_installWorker.joinable()) m_installWorker.join();
        {
            std::lock_guard<std::mutex> lock(m_logMutex);
            if (m_logFile.is_open()) {
                m_logFile.flush();
                m_logFile.close();
            }
        }
        if (m_rendererBackendInitialized) ImGui_ImplSDLRenderer2_Shutdown();
        if (m_platformBackendInitialized) ImGui_ImplSDL2_Shutdown();
        if (m_imguiInitialized) ImGui::DestroyContext();
        if (m_backdrop) SDL_DestroyTexture(m_backdrop);
        m_backdrop = nullptr;
        if (m_renderer) SDL_DestroyRenderer(m_renderer);
        if (m_window) SDL_DestroyWindow(m_window);
        m_renderer = nullptr;
        m_window = nullptr;
        if (m_sdlInitialized) SDL_Quit();
        m_sdlInitialized = false;
    }

    void run() {
        bool running = true;
        while (running) {
            SDL_Event event;
            if (m_recheckToolsRequested.exchange(false)) m_tools = checkTools();
            if (m_page == Page::Tools && m_tools.empty() && !m_preview) m_tools = checkTools();
            while (SDL_PollEvent(&event)) {
                ImGui_ImplSDL2_ProcessEvent(&event);
                if (event.type == SDL_QUIT) running = false;
                if (event.type == SDL_DROPFILE && event.drop.file) {
                    if (!m_buildRunning) {
                        m_rom = fs::absolute(event.drop.file).string();
                        std::snprintf(m_romBuffer.data(), m_romBuffer.size(), "%s", m_rom.c_str());
                        m_page = Page::Tools;
                    }
                    SDL_free(event.drop.file);
                }
            }
            drawFrame();
        }
    }

    std::string lastError() { return errorCopy(); }

    bool makePreview(const fs::path &directory) {
        std::error_code ec;
        fs::create_directories(directory, ec);
        if (ec) {
            std::fprintf(stderr, "launcher: cannot create preview directory: %s\n", ec.message().c_str());
            return false;
        }
        m_preview = true;
        m_rom.clear();
        m_romBuffer[0] = '\0';
        m_workspace = (fs::current_path() / "preview-workspace").string();
        m_workspaceSynced.clear();
        m_workspaceBufferInit = false;
        fs::remove_all(m_workspace, ec);
        { std::lock_guard<std::mutex> lock(m_logMutex); m_log.clear(); }
        openLogFile(m_workspace, false);
        m_tools = {
            {"C compiler", "Compiles the native game and runtime", false, false, "not found"},
            {"GNU Make", "Runs the build rules", false, false, "not found"},
            {"OpenGL headers", "Compile the enhanced renderer", false, false, "not found"},
            {"Python 3 + PyYAML", "Translates ARM9 and ARM7 code", false, false, "not found"},
            {"SDL2", "Window, sound and input", true, true, "SDL2 · bundled"}
        };

        // A stand-in cartridge, so the Options, Build and Play captures show the
        // real enabled state instead of an empty first step.
        const fs::path standIn = directory / "preview-cartridge.nds";
        {
            std::ofstream file(standIn, std::ios::binary | std::ios::trunc);
            std::array<char, 4096> zero{};
            file.write(zero.data(), static_cast<std::streamsize>(zero.size()));
        }

        struct Snapshot { Page page; const char *name; bool failed; bool romReady; bool gameReady; };
        const std::array<Snapshot, 8> pages = {{
            {Page::Rom, "launcher-custom-rom.bmp", false, true, false},
            {Page::Rom, "launcher-disc-empty.bmp", false, false, false},
            {Page::Tools, "launcher-tools-missing.bmp", false, false, false},
            {Page::Tools, "launcher-tools-ready.bmp", true, false, false},
            {Page::Options, "launcher-options.bmp", false, true, false},
            {Page::Build, "launcher-building.bmp", false, true, false},
            {Page::Build, "launcher-build-failed.bmp", true, true, false},
            {Page::Play, "launcher-play.bmp", false, true, true}
        }};
        bool ok = true;
        for (const auto &snapshot : pages) {
            m_page = snapshot.page;
            m_previewFailed = snapshot.failed && snapshot.page == Page::Build;
            m_previewToolsReady = snapshot.page == Page::Tools ? snapshot.failed : snapshot.romReady;
            m_previewRomReady = snapshot.romReady;
            m_previewGameReady = snapshot.gameReady;
            m_rom = snapshot.romReady ? standIn.string() : std::string();
            m_profile.reset();
            if (std::string(snapshot.name) == "launcher-custom-rom.bmp")
                m_profile = RomProfile{"Water's Edition v0.11.17", "", "Europe rev 0", "waters-edition",
                                       "Experimental", "Mod by Water, non-commercial", 8, 6};
            if (m_previewToolsReady) {
                for (auto &tool : m_tools) {
                    tool.ready = true;
                    if (!tool.included) tool.detail = "found on this computer";
                }
            }
            if (snapshot.page == Page::Build) {
                m_buildFinished = m_previewFailed;
                m_buildSuccess = false;
                m_buildRunning = !m_previewFailed;
                m_buildCancelled = false;
                m_stage = m_previewFailed ? 5 : 4;
                m_log = m_previewFailed
                    ? std::vector<std::string>{"== Checking ROM", "== Extracting game code", "== Mapping ROM region",
                                               "== Recompiling ARM9", "== Recompiling ARM7", "== Compiling game",
                                               "error: compiler returned exit code 1"}
                    : std::vector<std::string>{"== Checking ROM", "== Extracting game code", "== Mapping ROM region",
                                               "== Recompiling ARM9", "== Recompiling ARM7", "== Compiling the game"};
            }
            drawFrame(false);
            SDL_Surface *surface = SDL_CreateRGBSurfaceWithFormat(0, kWidth, kHeight, 32, SDL_PIXELFORMAT_ARGB8888);
            if (!surface) { ok = false; continue; }
            if (SDL_RenderReadPixels(m_renderer, nullptr, SDL_PIXELFORMAT_ARGB8888,
                                     surface->pixels, surface->pitch) != 0) {
                std::fprintf(stderr, "launcher: screenshot readback failed: %s\n", SDL_GetError());
                ok = false;
            } else {
                const fs::path path = directory / snapshot.name;
                if (SDL_SaveBMP(surface, path.c_str()) != 0) {
                    std::fprintf(stderr, "launcher: screenshot write failed: %s\n", SDL_GetError());
                    ok = false;
                }
            }
            SDL_FreeSurface(surface);
        }
        fs::remove(standIn, ec);
        m_profile.reset();
        {
            std::lock_guard<std::mutex> lock(m_logMutex);
            if (m_logFile.is_open()) { m_logFile.flush(); m_logFile.close(); }
            m_log.clear();
        }
        fs::remove_all(m_workspace, ec);
        m_preview = false;
        m_previewFailed = false;
        m_previewToolsReady = false;
        m_previewRomReady = false;
        m_previewGameReady = false;
        m_buildRunning = false;
        m_buildFinished = false;
        m_buildSuccess = false;
        m_buildCancelled = false;
        m_stage = 0;
        m_exitCode = 0;
        m_logFeedback.clear();
        m_tools.clear();
        m_workspace.clear();
        m_workspaceSynced.clear();
        m_workspaceBufferInit = false;
        m_workspaceBuffer[0] = '\0';
        m_rom.clear();
        m_romBuffer[0] = '\0';
        clearError();
        return ok;
    }

private:
    fs::path m_exeDir;
    fs::path m_payload;
    fs::path m_source;
    std::string m_workspace;
    std::string m_workspaceSynced;
    std::string m_rom;
    std::array<char, 4096> m_romBuffer{};
    std::array<char, 4096> m_workspaceBuffer{};
    bool m_workspaceBufferInit = false;
    float m_scale = 1.0f;
    SDL_Window *m_window = nullptr;
    SDL_Renderer *m_renderer = nullptr;
    SDL_Texture *m_backdrop = nullptr;
    ImFont *m_headingFont = nullptr;
    ImFont *m_bodyFont = nullptr;
    Page m_page = Page::Rom;
    bool m_payloadAvailable = false;
    bool m_preview = false;
    bool m_previewFailed = false;
    bool m_previewToolsReady = false;
    bool m_previewRomReady = false;
    bool m_previewGameReady = false;
    std::atomic<bool> m_buildRunning{false};
    std::atomic<bool> m_buildFinished{false};
    std::atomic<bool> m_buildSuccess{false};
    std::atomic<bool> m_buildCancelled{false};
    std::atomic<bool> m_installRunning{false};
    int m_exitCode = 0;
    int m_jobs = std::max(1, static_cast<int>(std::thread::hardware_concurrency()));
    std::atomic<int> m_stage{0};
    std::string m_error;
    std::vector<Tool> m_tools;
    std::vector<std::string> m_log;
    std::mutex m_logMutex;
    std::mutex m_errorMutex;
    std::ofstream m_logFile;
    std::string m_logFeedback;
    std::thread m_worker;
    std::thread m_hashWorker;
    std::thread m_cleanWorker;
    std::atomic<bool> m_cleanDone{false};
    bool m_cleanHashing = false;
    bool m_cleanOk = false;
    std::string m_cleanRom, m_cleanHashed, m_cleanResult;
    std::array<char, 4096> m_cleanBuffer{};
    std::atomic<bool> m_hashDone{false};
    bool m_hashing = false;
    std::string m_hashResult;
    std::string m_hashedPath;
    std::optional<RomProfile> m_profile;
    bool m_unknownMod = false;
    bool m_backupConfirmed = false;
    std::thread m_installWorker;
    std::atomic<pid_t> m_childPid{0};
    std::atomic<pid_t> m_installPid{0};
    std::atomic<bool> m_recheckToolsRequested{false};
    std::atomic<bool> m_sdlInitialized{false};
    std::atomic<bool> m_imguiInitialized{false};
    std::atomic<bool> m_platformBackendInitialized{false};
    std::atomic<bool> m_rendererBackendInitialized{false};

    void setError(const std::string &value) {
        std::lock_guard<std::mutex> lock(m_errorMutex);
        m_error = value;
    }

    void clearError() { setError({}); }

    bool openLogFile(const std::string &workspace, bool truncate) {
        if (workspace.empty()) {
            setError("The workspace path is empty; build logs cannot be saved.");
            return false;
        }
        std::error_code ec;
        fs::create_directories(fs::path(workspace), ec);
        if (ec) {
            setError("Cannot create the workspace for log.txt: " + ec.message());
            return false;
        }
        const fs::path logPath = fs::path(workspace) / "log.txt";
        std::lock_guard<std::mutex> lock(m_logMutex);
        if (m_logFile.is_open()) {
            m_logFile.flush();
            m_logFile.close();
        }
        const auto mode = std::ios::out | (truncate ? std::ios::trunc : std::ios::app);
        m_logFile.open(logPath, mode);
        if (!m_logFile) {
            setError("Cannot write the build log: " + logPath.string());
            return false;
        }
        m_logFile << "\n=== DQIX Enhanced launcher session ===\n";
        m_logFile.flush();
        return true;
    }

    std::string errorCopy() {
        std::lock_guard<std::mutex> lock(m_errorMutex);
        return m_error;
    }

    // ---------------------------------------------------------------- look ---

    float displayScale() const {
        if (!m_window) return 1.0f;
        int winW = 0, winH = 0, outW = 0, outH = 0;
        SDL_GetWindowSize(m_window, &winW, &winH);
        if (m_renderer) SDL_GetRendererOutputSize(m_renderer, &outW, &outH);
        if (winW <= 0 || winH <= 0 || outW <= 0 || outH <= 0) return 1.0f;
        const float sx = static_cast<float>(outW) / static_cast<float>(winW);
        const float sy = static_cast<float>(outH) / static_cast<float>(winH);
        return std::clamp(std::max(sx, sy), 1.0f, 3.0f);
    }

    void loadFonts() {
        ImGuiIO &io = ImGui::GetIO();
        ImFontConfig headingConfig;
        headingConfig.FontDataOwnedByAtlas = false;
        headingConfig.OversampleH = 2;
        headingConfig.OversampleV = 2;
        m_headingFont = io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(assets::kHeadingFont),
            static_cast<int>(assets::kHeadingFontSize), 24.0f * m_scale, &headingConfig);
        ImFontConfig bodyConfig;
        bodyConfig.FontDataOwnedByAtlas = false;
        bodyConfig.OversampleH = 2;
        bodyConfig.OversampleV = 2;
        m_bodyFont = io.Fonts->AddFontFromMemoryTTF(
            const_cast<unsigned char *>(assets::kBodyFont),
            static_cast<int>(assets::kBodyFontSize), 17.0f * m_scale, &bodyConfig);
        if (m_bodyFont) io.FontDefault = m_bodyFont;
    }

    void loadBackdrop() {
        // Smooth scaling is asked for before the texture exists: SDL reads this
        // hint when it creates the texture. Do not set the scale mode on the
        // texture afterwards (see the comment below).
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");

        // The artwork is stored as RGB, but the texture is ARGB8888: every
        // renderer accepts that format directly. A texture in a format the
        // renderer does not take (RGB24 on OpenGL) is wrapped in a hidden
        // conversion texture, and the SDL2 in the release payload crashed
        // inside libSDL2 when the scale mode was set on that wrapper.
        const size_t count = static_cast<size_t>(assets::kBackgroundWidth) *
                             static_cast<size_t>(assets::kBackgroundHeight);
        std::vector<Uint32> pixels(count);
        for (size_t i = 0; i < count; ++i) {
            const unsigned char *rgb = assets::kBackgroundRgb + i * 3;
            pixels[i] = 0xFF000000u | (static_cast<Uint32>(rgb[0]) << 16) |
                        (static_cast<Uint32>(rgb[1]) << 8) | static_cast<Uint32>(rgb[2]);
        }

        m_backdrop = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                       assets::kBackgroundWidth, assets::kBackgroundHeight);
        if (!m_backdrop) {
            std::fprintf(stderr, "launcher: backdrop texture unavailable: %s\n", SDL_GetError());
            return;
        }
        if (SDL_UpdateTexture(m_backdrop, nullptr, pixels.data(),
                              assets::kBackgroundWidth * static_cast<int>(sizeof(Uint32))) != 0) {
            std::fprintf(stderr, "launcher: backdrop pixels rejected: %s\n", SDL_GetError());
            SDL_DestroyTexture(m_backdrop);
            m_backdrop = nullptr;
            return;
        }
        SDL_SetTextureBlendMode(m_backdrop, SDL_BLENDMODE_NONE);
    }

    void applyStyle() {
        ImGuiStyle &style = ImGui::GetStyle();
        style.WindowRounding = kPanelRounding;
        style.ChildRounding = 12.0f;
        style.FrameRounding = 10.0f;
        style.PopupRounding = 10.0f;
        style.ScrollbarRounding = 10.0f;
        style.GrabRounding = 8.0f;
        style.WindowPadding = ImVec2(0.0f, 0.0f);
        style.FramePadding = ImVec2(14.0f, 9.0f);
        style.ItemSpacing = ImVec2(10.0f, 9.0f);
        style.ItemInnerSpacing = ImVec2(8.0f, 7.0f);
        style.IndentSpacing = 22.0f;
        style.ScrollbarSize = 11.0f;
        style.WindowBorderSize = 0.0f;
        style.ChildBorderSize = 1.0f;
        style.FrameBorderSize = 0.0f;
        style.FontSizeBase = 17.0f * m_scale;
        style.Colors[ImGuiCol_Text] = kText;
        style.Colors[ImGuiCol_TextDisabled] = kMuted;
        style.Colors[ImGuiCol_WindowBg] = ImVec4(12.0f / 255.0f, 16.0f / 255.0f, 42.0f / 255.0f, 0.90f);
        style.Colors[ImGuiCol_ChildBg] = ImVec4(1.0f, 1.0f, 1.0f, 0.035f);
        style.Colors[ImGuiCol_PopupBg] = ImVec4(14.0f / 255.0f, 19.0f / 255.0f, 48.0f / 255.0f, 0.98f);
        style.Colors[ImGuiCol_Border] = ImVec4(0.90f, 0.84f, 0.66f, 0.16f);
        style.Colors[ImGuiCol_FrameBg] = ImVec4(1.0f, 1.0f, 1.0f, 0.055f);
        style.Colors[ImGuiCol_FrameBgHovered] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.14f);
        style.Colors[ImGuiCol_FrameBgActive] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.20f);
        style.Colors[ImGuiCol_Button] = ImVec4(1.0f, 1.0f, 1.0f, 0.06f);
        style.Colors[ImGuiCol_ButtonHovered] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.20f);
        style.Colors[ImGuiCol_ButtonActive] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.28f);
        style.Colors[ImGuiCol_Header] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.12f);
        style.Colors[ImGuiCol_HeaderHovered] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.20f);
        style.Colors[ImGuiCol_HeaderActive] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.26f);
        style.Colors[ImGuiCol_Separator] = ImVec4(0.90f, 0.84f, 0.66f, 0.14f);
        style.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0.0f, 0.0f, 0.0f, 0.10f);
        style.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.90f, 0.84f, 0.66f, 0.22f);
        style.Colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.90f, 0.84f, 0.66f, 0.34f);
        style.Colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.90f, 0.84f, 0.66f, 0.46f);
        style.Colors[ImGuiCol_CheckMark] = kGold;
        style.Colors[ImGuiCol_SliderGrab] = kGold;
        style.Colors[ImGuiCol_SliderGrabActive] = kGoldLight;
        style.Colors[ImGuiCol_NavHighlight] = kGold;
        style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.28f);
        if (m_scale > 1.001f) style.ScaleAllSizes(m_scale);
    }

    void addLog(const std::string &line) {
        std::string value = line;
        while (!value.empty() && (value.back() == '\n' || value.back() == '\r'))
            value.pop_back();
        if (value.empty()) return;
        std::lock_guard<std::mutex> lock(m_logMutex);
        m_log.push_back(value);
        if (m_logFile.is_open()) {
            m_logFile << value << '\n';
            m_logFile.flush();
        }
        const std::string stageLine = trim(value);
        if (stageLine.find("Checking ROM") != std::string::npos) m_stage = 0;
        else if (stageLine.find("Extracting") != std::string::npos) m_stage = 1;
        else if (stageLine.find("Mapping ROM region") != std::string::npos) m_stage = 2;
        else if (stageLine.find("Recompiling ARM9") != std::string::npos) m_stage = 3;
        else if (stageLine.find("Recompiling ARM7") != std::string::npos) m_stage = 4;
        else if (stageLine.find("Compiling") != std::string::npos) m_stage = 5;
        else if (stageLine.find("Assembling") != std::string::npos) m_stage = 6;
    }

    void copyBuildLog() {
        const auto lines = logCopy();
        if (lines.empty()) {
            m_logFeedback = "No build output to copy yet.";
            return;
        }
        std::string content;
        for (const auto &line : lines) {
            content += line;
            content.push_back('\n');
        }
        if (SDL_SetClipboardText(content.c_str()) == 0)
            m_logFeedback = "Build log copied to the clipboard.";
        else
            m_logFeedback = std::string("Could not copy the log: ") + SDL_GetError();
    }

    std::vector<std::string> logCopy() {
        std::lock_guard<std::mutex> lock(m_logMutex);
        return m_log;
    }

    std::string buildFailureSummary() {
        const auto lines = logCopy();
        for (const auto &line : lines) {
            if (line.find("error:") != std::string::npos ||
                line.rfind("ERROR:", 0) == 0)
                return line;
        }
        return {};
    }

    void startBuild() {
        if (m_buildRunning) return;
        if (m_source.empty()) {
            setError("The game source is missing. Extract the source archive (DQIX-Enhanced-<version>-source.tar.gz) from the same release into this folder, or place a repository checkout beside the launcher.");
            addLog("ERROR: game source is missing.");
            return;
        }
        std::error_code romError;
        if (m_rom.empty() || !fs::is_regular_file(m_rom, romError) || romError) {
            setError("Select an existing Dragon Quest IX .nds ROM before building.");
            addLog("ERROR: no readable ROM file is selected.");
            return;
        }
        if (!cartridgeBlocker().empty()) {
            setError(cartridgeBlocker());
            m_page = Page::Rom;
            return;
        }
        const std::string compiler = cCompiler();
        if (compiler.empty() || !toolsReady()) {
            setError("Required build tools are missing. Open Tools and check the requirements.");
            addLog("ERROR: required build tools are missing.");
            m_page = Page::Tools;
            return;
        }
        if (m_worker.joinable()) m_worker.join();
        m_buildRunning = true;
        m_buildFinished = false;
        m_buildSuccess = false;
        m_buildCancelled = false;
        m_stage = 0;
        clearError();
        m_logFeedback.clear();
        m_page = Page::Build;
        std::error_code ec;
        fs::create_directories(activeWorkspace(), ec);
        if (ec) {
            m_buildRunning = false;
            m_buildFinished = true;
            setError("Cannot create the workspace: " + ec.message());
            addLog("ERROR: " + errorCopy());
            return;
        }
        const std::string source = m_source.string();
        const std::string rom = fs::absolute(m_rom).string();
        const std::string workspace = fs::absolute(activeWorkspace()).string();
        const int ramMb = m_profile ? m_profile->ramMb : 4;
        const bool customRom = m_profile.has_value();
        const std::string cleanRom = customRom ? fs::absolute(m_cleanRom).string() : std::string();
        if (!openLogFile(workspace, false)) {
            m_buildRunning = false;
            m_buildFinished = true;
            return;
        }
        {
            std::lock_guard<std::mutex> lock(m_logMutex);
            m_log.clear();
        }
        addLog("===== Build started =====");
        const std::string python = "python3";
        const std::string payload = m_payloadAvailable ? m_payload.string() : "";
        const std::string jobs = std::to_string(m_jobs);
        m_worker = std::thread([this, source, rom, workspace, python, payload, jobs, compiler, ramMb, customRom, cleanRom]() {
            int pipefd[2];
            if (pipe(pipefd) != 0) {
                const std::string message = std::string("Could not open the build log pipe: ") + std::strerror(errno);
                addLog("ERROR: " + message);
                setError(message);
                m_buildRunning = false;
                m_buildFinished = true;
                return;
            }
            std::vector<std::string> args = {
                "make", "-C", source, "-f", "Makefile", "build",
                "ROM=" + rom, "WORKSPACE=" + workspace, "PYTHON=" + python,
                "JOBS=" + jobs, "CC=" + compiler
            };
            if (!payload.empty()) args.push_back("PAYLOAD=" + payload);
            if (customRom) {
                args.push_back("RAM_MB=" + std::to_string(ramMb));
                args.push_back("CUSTOM_ROM=1");
                args.push_back("CLEAN_ROM=" + cleanRom);
            }
            std::vector<char *> argv;
            for (auto &arg : args) argv.push_back(arg.data());
            argv.push_back(nullptr);

            posix_spawn_file_actions_t actions;
            posix_spawnattr_t attributes;
            posix_spawn_file_actions_init(&actions);
            posix_spawn_file_actions_addclose(&actions, pipefd[0]);
            posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDOUT_FILENO);
            posix_spawn_file_actions_adddup2(&actions, pipefd[1], STDERR_FILENO);
            posix_spawn_file_actions_addclose(&actions, pipefd[1]);
            posix_spawnattr_init(&attributes);
            posix_spawnattr_setpgroup(&attributes, 0);
            posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
            pid_t pid = 0;
            const int spawnError = posix_spawnp(&pid, argv[0], &actions, &attributes, argv.data(), environ);
            posix_spawn_file_actions_destroy(&actions);
            posix_spawnattr_destroy(&attributes);
            close(pipefd[1]);
            if (spawnError != 0) {
                close(pipefd[0]);
                const std::string message = std::string("Could not start the build: ") + std::strerror(spawnError);
                addLog("ERROR: " + message);
                setError(message);
                m_buildRunning = false;
                m_buildFinished = true;
                return;
            }
            m_childPid = pid;
            if (m_buildCancelled.load()) kill(-pid, SIGTERM);
            FILE *stream = fdopen(pipefd[0], "r");
            if (stream) {
                char *line = nullptr;
                size_t capacity = 0;
                ssize_t count = 0;
                while ((count = getline(&line, &capacity, stream)) != -1)
                    addLog(std::string(line, static_cast<size_t>(count)));
                free(line);
                fclose(stream);
            } else {
                close(pipefd[0]);
            }
            int status = 0;
            pid_t waited = -1;
            do {
                waited = waitpid(pid, &status, 0);
            } while (waited < 0 && errno == EINTR);
            m_childPid = 0;
            if (waited < 0) {
                m_exitCode = 127;
                setError(std::string("Could not collect the build process status: ") + std::strerror(errno));
                addLog("ERROR: " + errorCopy());
            } else {
                m_exitCode = WIFEXITED(status) ? WEXITSTATUS(status) :
                    128 + (WIFSIGNALED(status) ? WTERMSIG(status) : 0);
            }
            const bool cancelled = m_buildCancelled.load();
            const bool artifactsReady = gameArtifactsReady(workspace);
            m_buildSuccess = !cancelled && m_exitCode == 0 && artifactsReady;
            m_buildFinished = true;
            m_buildRunning = false;
            if (cancelled) {
                setError("The build was cancelled. The partial output can be safely rebuilt.");
                addLog("Build cancelled by the user.");
            } else if (m_exitCode == 0 && !artifactsReady) {
                setError("Make finished without producing all required game files. See log.txt.");
                addLog("ERROR: build exited successfully but the game output is incomplete.");
            } else if (!m_buildSuccess) {
                setError("The build failed. Open log.txt for the complete compiler output.");
                addLog("ERROR: build failed with exit code " + std::to_string(m_exitCode) + ".");
            } else {
                addLog("===== Build completed successfully =====");
            }
        });
    }

    void cancelBuild() {
        if (!m_buildRunning) return;
        m_buildCancelled = true;
        const pid_t pid = m_childPid.load();
        if (pid > 0) kill(-pid, SIGTERM);
        addLog("Cancelling the build...");
    }

    void launchGame() {
        const fs::path workspace = fs::absolute(activeWorkspace()).lexically_normal();
        if (!gameArtifactsReady(workspace)) {
            setError("The game is not fully built in this workspace. Complete the Build step first.");
            return;
        }
        const std::string script = (workspace / "game/play.sh").string();
        char *args[] = {const_cast<char *>("sh"), const_cast<char *>(script.c_str()), nullptr};
        pid_t pid = 0;
        const int spawnError = posix_spawn(&pid, "/bin/sh", nullptr, nullptr, args, environ);
        if (spawnError != 0) {
            setError(std::string("Could not launch the game: ") + std::strerror(spawnError));
            addLog("ERROR: " + errorCopy());
            return;
        }
        addLog("Game process started.");
        std::thread([pid]() {
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        }).detach();
    }

    void openGameFolder() {
        if (!executableOnPath("xdg-open")) {
            setError("xdg-open is not available on this desktop. Open the game folder from your file manager.");
            return;
        }
        const std::string directory = (activeWorkspace() / "game").string();
        char *args[] = {const_cast<char *>("xdg-open"), const_cast<char *>(directory.c_str()), nullptr};
        pid_t pid = 0;
        const int spawnError = posix_spawnp(&pid, "xdg-open", nullptr, nullptr, args, environ);
        if (spawnError != 0) {
            setError(std::string("Could not open the game folder: ") + std::strerror(spawnError));
            return;
        }
        std::thread([pid]() {
            int status = 0;
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {}
        }).detach();
    }

    std::string cCompiler() const {
        if (executableOnPath("cc")) return "cc";
        if (executableOnPath("gcc")) return "gcc";
        if (executableOnPath("clang")) return "clang";
        return {};
    }

    std::vector<Tool> checkTools() const {
        std::vector<Tool> result;
        const std::string compiler = cCompiler();
        result.push_back({"C compiler", "Compiles the generated game and runtime", !compiler.empty(), false,
                          compiler.empty() ? "not found" : readPipe(compiler + " --version 2>/dev/null | head -1")});
        const bool make = executableOnPath("make");
        result.push_back({"GNU Make", "Runs the project's Makefile", make, false,
                          make ? readPipe("make --version 2>/dev/null | head -1") : "not found"});
        const bool glHeaders = fs::exists("/usr/include/GL/gl.h");
        result.push_back({"OpenGL development headers", "Compile the enhanced renderer", glHeaders, false,
                          glHeaders ? "found" : "missing GL/gl.h"});
        const bool pythonYaml = executableOnPath("python3") &&
            readPipe("python3 -c 'import yaml' 2>/dev/null; echo $?") == "0";
        result.push_back({"Python 3 + PyYAML", "ARM9 / ARM7 code generator", pythonYaml, false,
                          pythonYaml ? readPipe("python3 --version 2>/dev/null") + " · PyYAML available"
                                     : "Python 3 or PyYAML not found"});
        result.push_back({"SDL2", "Launcher and game window / audio / input",
                          fs::exists(m_payload / "lib/libSDL2-2.0.so.0"), true, "bundled in payload"});
        if (!m_payloadAvailable) {
            result[4].ready = executableOnPath("sdl2-config");
            result[4].included = false;
            result[4].detail = result[4].ready ? readPipe("sdl2-config --version 2>/dev/null") : "SDL2 development files not found";
        }
        return result;
    }

    bool toolsReady() {
        if (m_preview) return m_previewToolsReady;
        return !m_tools.empty() &&
            std::all_of(m_tools.begin(), m_tools.end(), [](const Tool &tool) { return tool.ready; });
    }

    bool romReady() const {
        if (m_preview && m_previewRomReady) return true;
        std::error_code romError;
        return !m_rom.empty() && fs::is_regular_file(m_rom, romError) && !romError;
    }

    bool gameReady() const {
        if (m_preview && m_previewGameReady) return true;
        return gameArtifactsReady(activeWorkspace());
    }

    void installForMe() {
        if (m_installRunning) return;
        const std::string command = installCommand();
        if (command.empty()) {
            setError("This Linux distribution is not recognized. Install a C compiler, GNU Make and OpenGL headers with its package manager, then press Check again.");
            return;
        }
        const pid_t pid = fork();
        if (pid == 0) {
            execlp("pkexec", "pkexec", "sh", "-c", command.c_str(), static_cast<char *>(nullptr));
            _exit(127);
        }
        if (pid < 0) {
            setError(std::string("Could not start the package installer: ") + std::strerror(errno));
        } else {
            if (m_installWorker.joinable()) m_installWorker.join();
            m_installPid = pid;
            m_installRunning = true;
            m_installWorker = std::thread([this, pid]() {
                int status = 0;
                waitpid(pid, &status, 0);
                m_installPid = 0;
                m_installRunning = false;
                if (WIFEXITED(status) && WEXITSTATUS(status) == 0) {
                    clearError();
                    m_recheckToolsRequested = true;
                } else {
                    setError("The system package installer did not complete. Check the package manager output and try again.");
                }
            });
        }
    }

    // The reason why the current step cannot be left, or an empty string.
    std::string advanceBlocker() {
        switch (m_page) {
        case Page::Rom:
            return romReady() ? cartridgeBlocker() : "Choose a readable .nds ROM to continue.";
        case Page::Tools:
            return toolsReady() ? std::string() : "Install the missing build tools, then check again.";
        case Page::Options:
            if (!romReady()) return "Choose a readable .nds ROM first.";
            if (m_source.empty()) return "The game source is missing beside the launcher.";
            if (!toolsReady()) return "Install the missing build tools first.";
            return cartridgeBlocker();
        case Page::Build:
            if (m_buildRunning) return "The build is running.";
            return gameReady() ? std::string() : "Finish the build to continue.";
        case Page::Play:
            return gameReady() ? std::string() : "Finish the build first.";
        }
        return {};
    }

    void advance() {
        if (m_buildRunning) return;
        if (!advanceBlocker().empty()) return;
        if (m_page == Page::Play) {
            launchGame();
            return;
        }
        m_page = static_cast<Page>(std::min(kPageCount - 1, static_cast<int>(m_page) + 1));
    }

    void goBack() {
        if (m_buildRunning || m_page == Page::Rom) return;
        m_page = static_cast<Page>(std::max(0, static_cast<int>(m_page) - 1));
    }

    bool stepUnlocked(Page target) {
        if (m_buildRunning) return target == Page::Build;
        switch (target) {
        case Page::Rom:
        case Page::Tools:
            return true;
        case Page::Options:
            return romReady() && cartridgeBlocker().empty();
        case Page::Build:
            return romReady() && cartridgeBlocker().empty() && !m_source.empty() && toolsReady();
        case Page::Play:
            return gameReady();
        }
        return false;
    }

    // ------------------------------------------------------------- widgets ---

    void pushHeading(float size) { ImGui::PushFont(m_headingFont, size * m_scale); }
    void pushSmall() { ImGui::PushFont(m_bodyFont, 15.0f * m_scale); }

    void caption(const char *text) {
        pushSmall();
        ImGui::TextColored(kGold, "%s", text);
        ImGui::PopFont();
    }

    void centredText(const char *text, const ImVec4 &color, float fontSize, float width) {
        ImGui::PushFont(m_bodyFont, fontSize * m_scale);
        const float textWidth = ImGui::CalcTextSize(text).x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + std::max(0.0f, (width - textWidth) * 0.5f));
        ImGui::TextColored(color, "%s", text);
        ImGui::PopFont();
    }

    // A gold primary action with a soft gloss. It is drawn even when disabled,
    // so the next step is always visible: only its colour changes.
    bool goldButton(const char *label, const ImVec2 &size, bool enabled, float fontSize = 18.0f, bool defaultFocus = false) {
        ImGui::PushID(label);
        const ImVec2 position = ImGui::GetCursorScreenPos();
        ImGui::BeginDisabled(!enabled);
        const bool pressed = ImGui::InvisibleButton("##gold", size);
        const bool focused = enabled && ImGui::IsItemFocused();
        const bool hoveredItem = enabled && ImGui::IsItemHovered();
        if (defaultFocus && enabled) ImGui::SetItemDefaultFocus();
        ImGui::EndDisabled();
        const bool hovered = hoveredItem || focused;
        const bool held = hovered && (ImGui::IsMouseDown(ImGuiMouseButton_Left) || ImGui::IsItemActive());
        const bool clicked = pressed && enabled;
        const float scaledFontSize = fontSize * m_scale;

        ImDrawList *draw = ImGui::GetWindowDrawList();
        const ImVec2 max(position.x + size.x, position.y + size.y);
        const float rounding = size.y * 0.5f;
        const ImU32 face = enabled ? (held ? IM_COL32(200, 148, 40, 255)
                                           : (hovered ? IM_COL32(247, 214, 118, 255) : IM_COL32(232, 185, 69, 255)))
                                   : IM_COL32(58, 62, 86, 230);
        draw->AddRectFilled(position, max, face, rounding);
        // Gloss on the upper half, inset so the rounded edge stays clean.
        draw->AddRectFilled(ImVec2(position.x + 3.0f, position.y + 2.0f),
                            ImVec2(max.x - 3.0f, position.y + size.y * 0.46f),
                            enabled ? IM_COL32(255, 246, 210, 46) : IM_COL32(255, 255, 255, 14),
                            rounding * 0.8f);
        draw->AddRect(ImVec2(position.x + 1, position.y + 1), ImVec2(max.x - 1, max.y - 1),
                      enabled ? IM_COL32(255, 244, 200, 170) : IM_COL32(132, 138, 160, 110),
                      rounding - 1.0f, 0, 1.2f);
        if (focused)
            draw->AddRect(ImVec2(position.x - 2.5f, position.y - 2.5f), ImVec2(max.x + 2.5f, max.y + 2.5f),
                          IM_COL32(255, 232, 168, 235), rounding + 2.5f, 0, 2.2f);

        // The label is drawn, not laid out, so the cursor keeps its place and
        // the next widget on the same line starts after the button.
        ImFont *font = m_bodyFont ? m_bodyFont : ImGui::GetFont();
        const ImVec2 textSize = font->CalcTextSizeA(scaledFontSize, FLT_MAX, 0.0f, label);
        draw->AddText(font, scaledFontSize,
                      ImVec2(position.x + (size.x - textSize.x) * 0.5f,
                             position.y + (size.y - textSize.y) * 0.5f),
                      enabled ? IM_COL32(26, 20, 6, 255) : IM_COL32(214, 218, 232, 255), label);
        ImGui::PopID();
        return clicked;
    }

    bool outlineButton(const char *label, const ImVec2 &size, bool enabled = true) {
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, size.y * 0.5f);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(1.0f, 1.0f, 1.0f, 0.02f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.16f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.24f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.90f, 0.84f, 0.66f, 0.32f));
        ImGui::PushStyleColor(ImGuiCol_Text, enabled ? kText : kMuted);
        ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 1.0f);
        ImGui::BeginDisabled(!enabled);
        const bool clicked = ImGui::Button(label, size);
        ImGui::EndDisabled();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(5);
        return clicked;
    }

    void beginCard(const char *id, float height) {
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 12.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 14.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1.0f, 1.0f, 1.0f, 0.035f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.90f, 0.84f, 0.66f, 0.13f));
        ImGui::BeginChild(id, ImVec2(0, height), true, ImGuiWindowFlags_NoScrollbar);
    }

    void endCard() {
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);
    }

    void drawPageHeader(const char *title, const char *subtitle) {
        const std::string step = "STEP " + std::to_string(static_cast<int>(m_page) + 1) + " OF " +
                                 std::to_string(kPageCount);
        caption(step.c_str());
        ImGui::Spacing();
        pushHeading(30.0f);
        ImGui::TextColored(kIvory, "%s", title);
        ImGui::PopFont();
        ImGui::Spacing();
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextColored(kMuted, "%s", subtitle);
        ImGui::PopTextWrapPos();
        ImGui::Spacing();
        ImGui::Dummy(ImVec2(0, 2));
    }

    void drawErrorBanner() {
        const std::string message = errorCopy();
        if (message.empty() || m_page == Page::Build) return;
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.42f, 0.10f, 0.12f, 0.55f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.95f, 0.42f, 0.42f, 0.35f));
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
        ImGui::BeginChild("error-banner", ImVec2(0, 0), true, ImGuiWindowFlags_NoScrollbar);
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextColored(kBad, "%s", message.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        ImGui::Spacing();
    }

    // --------------------------------------------------------------- pages ---

    // ------------------------------------------------------- custom ROMs ---

    static std::vector<RomProfile> loadProfiles(const fs::path &source) {
        std::vector<RomProfile> found;
        std::error_code ec;
        for (fs::directory_iterator it(source / "config" / "profiles", ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != ".ini") continue;
            std::ifstream file(it->path());
            RomProfile profile;
            std::string line;
            while (std::getline(file, line)) {
                const size_t equals = line.find('=');
                if (line.empty() || line[0] == '#' || equals == std::string::npos) continue;
                const std::string key = trim(line.substr(0, equals));
                const std::string value = trim(line.substr(equals + 1));
                if (key == "name") profile.name = value;
                else if (key == "sha256") profile.sha256 = value;
                else if (key == "region") profile.region = value;
                else if (key == "workspace") profile.workspace = value;
                else if (key == "status") profile.status = value;
                else if (key == "credit") profile.credit = value;
                else if (key == "ram_mb") profile.ramMb = value == "8" ? 8 : 4;
                else if (key == "party_max") profile.partyMax = std::atoi(value.c_str());
            }
            // The workspace is a plain folder name, never a path.
            const bool plain = !profile.workspace.empty() && profile.workspace.find('/') == std::string::npos &&
                               profile.workspace.find("..") == std::string::npos;
            if (!profile.name.empty() && profile.sha256.size() == 64 && plain) found.push_back(profile);
        }
        return found;
    }

    static std::string hashRom(const std::string &path) {
        std::string quoted = "'";
        for (const char c : path) {
            if (c == '\'') quoted += "'\\''";
            else quoted += c;
        }
        quoted += "'";
        const std::string out = readPipe(("sha256sum < " + quoted + " 2>/dev/null").c_str());
        return out.size() >= 64 ? out.substr(0, 64) : std::string();
    }

    // The original ROM a custom one is compared with: verified the same way.
    void checkCleanRom() {
        if (m_cleanDone) {
            m_cleanWorker.join();
            m_cleanDone = false;
            m_cleanHashing = false;
            m_cleanOk = m_cleanHashed == m_cleanRom && m_cleanResult == kCleanEuropeSha256;
        }
        if (m_cleanHashing || m_cleanHashed == m_cleanRom) return;
        m_cleanOk = false;
        m_cleanHashed = m_cleanRom;
        std::error_code ec;
        if (!fs::is_regular_file(m_cleanRom, ec)) return;
        m_cleanHashing = true;
        const std::string path = m_cleanRom;
        m_cleanWorker = std::thread([this, path]() {
            m_cleanResult = hashRom(path);
            m_cleanDone = true;
        });
    }

    // Called every frame: hashes a newly chosen ROM in the background.
    void checkCartridge() {
        if (m_preview) return;
        checkCleanRom();
        if (m_hashDone) {
            m_hashWorker.join();
            m_hashDone = false;
            m_hashing = false;
            if (m_hashedPath == m_rom) applyHash(m_hashResult);
            else m_hashedPath.clear();
        }
        if (m_hashing || m_hashedPath == m_rom) return;
        m_profile.reset();
        m_unknownMod = false;
        m_backupConfirmed = false;
        m_hashedPath = m_rom;
        if (!romReady()) {
            m_hashedPath.clear();
            return;
        }
        m_hashing = true;
        const std::string path = m_rom;
        m_hashWorker = std::thread([this, path]() {
            m_hashResult = hashRom(path);
            m_hashDone = true;
        });
    }

    void applyHash(const std::string &hash) {
        for (const auto &profile : loadProfiles(m_source))
            if (profile.sha256 == hash) m_profile = profile;
        if (m_profile) return;
        std::ifstream file(m_rom, std::ios::binary);
        char code[4] = {};
        file.seekg(12);
        if (file.read(code, 4) && std::string(code, 4) == "YDQP" && hash != kCleanEuropeSha256)
            m_unknownMod = true;
    }

    // Empty when the cartridge may be built: hashed, and a custom ROM's save backup confirmed.
    std::string cartridgeBlocker() const {
        if (m_preview) return {};
        if (!m_rom.empty() && m_hashedPath != m_rom) return "Checking the cartridge...";
        if (m_hashing) return "Checking the cartridge...";
        if (m_profile && !m_cleanOk) return "Choose your original European ROM on the Cartridge step.";
        if (m_profile && !m_backupConfirmed) return "Confirm your save backup on the Cartridge step.";
        return {};
    }

    // A custom ROM gets its own folder, so its build and saves never mix with the standard game's.
    fs::path activeWorkspace() const {
        const fs::path base(m_workspace);
        return m_profile ? base / "custom" / m_profile->workspace : base;
    }

    void contractRow(const char *setting, const char *standard, const std::string &custom, const ImVec4 &color) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextColored(kText, "%s", setting);
        ImGui::TableNextColumn();
        ImGui::TextColored(kMuted, "%s", standard);
        ImGui::TableNextColumn();
        ImGui::TextColored(color, "%s", custom.c_str());
    }

    void drawRomContract() {
        if (m_hashing) {
            ImGui::TextColored(kMuted, "Checking the cartridge...");
            return;
        }
        if (m_unknownMod) {
            ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
            ImGui::TextColored(kWarn, "No profile for this ROM. It differs from the original European cartridge; nothing is adjusted for it.");
            ImGui::PopTextWrapPos();
            return;
        }
        if (!m_profile) return;
        const RomProfile &p = *m_profile;
        ImGui::Dummy(ImVec2(0, 8));
        ImGui::TextColored(kGold, "CUSTOM ROM: %s", p.name.c_str());
        ImGui::SameLine();
        ImGui::TextColored(kWarn, "  %s", p.status.c_str());
        if (ImGui::BeginTable("rom-contract", 3, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("Setting", ImGuiTableColumnFlags_WidthStretch, 1.4f);
            ImGui::TableSetupColumn("Standard", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableSetupColumn("This ROM", ImGuiTableColumnFlags_WidthStretch, 1.0f);
            ImGui::TableHeadersRow();
            contractRow("Base game", "USA / Europe", p.region, kText);
            contractRow("Memory", "4 MiB", std::to_string(p.ramMb) + " MiB", kGoldLight);
            contractRow("Party size", "4", "Up to " + std::to_string(p.partyMax), kGoldLight);
            contractRow("Workspace", "Default", "custom/" + p.workspace, kGoldLight);
            contractRow("Cheats, journal, transmog", "Available", "Off", kWarn);
            contractRow("Widescreen, battle HUD, online", "Available", "Off", kWarn);
            ImGui::EndTable();
        }
        ImGui::Dummy(ImVec2(0, 4));
        ImGui::TextColored(kGold, "Original European ROM (needed to see what the mod changed)");
        ImGui::BeginDisabled(m_buildRunning);
        ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 110.0f);
        if (ImGui::InputText("##clean-rom", m_cleanBuffer.data(), m_cleanBuffer.size()))
            m_cleanRom = trim(m_cleanBuffer.data());
        ImGui::SameLine();
        if (ImGui::Button("Browse##clean", ImVec2(100, 0))) {
            const std::string selected = trim(chooseFile());
            if (!selected.empty()) {
                m_cleanRom = selected;
                std::snprintf(m_cleanBuffer.data(), m_cleanBuffer.size(), "%s", selected.c_str());
            }
        }
        ImGui::EndDisabled();
        if (m_cleanOk) ImGui::TextColored(kGold, "Original ROM verified.");
        else if (!m_cleanRom.empty() && !m_cleanHashing) ImGui::TextColored(kWarn, "Not the untouched European ROM.");
        ImGui::BeginDisabled(m_buildRunning);
        ImGui::Checkbox("I have a backup of my save", &m_backupConfirmed);
        ImGui::EndDisabled();
        pushSmall();
        ImGui::TextColored(kMuted, "%s. Not yet tested on this engine.", p.credit.c_str());
        ImGui::PopFont();
    }

    void drawRomPage() {
        drawPageHeader("Choose your cartridge",
                       "Point the launcher at the .nds dump of your own Dragon Quest IX card. The file stays on this computer and is never uploaded or packed into a release.");

        const float cardWidth = ImGui::GetContentRegionAvail().x;
        // Tight enough for the three lines it holds, so the zone reads as a
        // target and not as an empty panel.
        // With a custom ROM's contract below, only the file line stays.
        beginCard("rom-drop-zone", m_profile ? 48.0f : 130.0f);
        if (!m_profile) {
        ImGui::Dummy(ImVec2(0, 4));
        centredText("DROP YOUR .NDS FILE HERE", kGold, 22.0f, cardWidth - 36.0f);
        ImGui::Dummy(ImVec2(0, 3));
        centredText("Drag the cartridge dump onto this window, or browse for it.",
                    kMuted, 15.0f, cardWidth - 36.0f);
        ImGui::Dummy(ImVec2(0, 8));
        }
        if (romReady()) {
            const std::string size = fileSizeLabel(m_rom);
            const std::string line = fileNameOf(m_rom) + (size.empty() ? "" : "  ·  " + size);
            centredText(line.c_str(), kGood, 17.0f, cardWidth - 36.0f);
        } else {
            centredText("No cartridge selected yet", kMuted, 16.0f, cardWidth - 36.0f);
        }
        endCard();
        drawRomContract();

        ImGui::Dummy(ImVec2(0, 12));
        ImGui::BeginDisabled(m_buildRunning);
        if (outlineButton("Browse for ROM", ImVec2(176, 42))) {
            const std::string selected = chooseFile();
            if (!selected.empty()) {
                m_rom = selected;
                std::snprintf(m_romBuffer.data(), m_romBuffer.size(), "%s", m_rom.c_str());
            }
        }
        if (!m_rom.empty()) {
            ImGui::SameLine();
            if (outlineButton("Clear", ImVec2(96, 42))) {
                m_rom.clear();
                m_romBuffer[0] = '\0';
                clearError();
            }
        }
        ImGui::EndDisabled();
        ImGui::Dummy(ImVec2(0, 10));

        const std::string captionText = romReady() ? "ROM file" : "ROM path — paste or type it here";
        caption(captionText.c_str());
        ImGui::SetNextItemWidth(-1);
        ImGui::BeginDisabled(m_buildRunning);
        if (ImGui::InputText("##rom-path", m_romBuffer.data(), m_romBuffer.size()))
            m_rom = trim(m_romBuffer.data());
        ImGui::EndDisabled();
        if (!m_rom.empty() && !romReady())
            ImGui::TextColored(kBad, "This path does not point to a readable file.");
        ImGui::Dummy(ImVec2(0, 6));
        pushSmall();
        ImGui::TextColored(kMuted, "Supported cartridges: USA (YDQE) and Europe (YDQP). The Japanese revision may work but is not a supported target.");
        ImGui::PopFont();
    }

    void drawToolsPage() {
        drawPageHeader("Build tools",
                       "Your distribution supplies the C compiler, GNU Make, the OpenGL headers and PyYAML. The release carries SDL2. The launcher checked these when it started.");

        if (m_source.empty()) {
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.42f, 0.30f, 0.08f, 0.35f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.97f, 0.74f, 0.36f, 0.35f));
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 10.0f));
            ImGui::BeginChild("source-missing", ImVec2(0, 0), true, ImGuiWindowFlags_NoScrollbar);
            ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
            ImGui::TextColored(kWarn, "Game source: missing");
            ImGui::TextColored(kMuted, "This archive carries the launcher and SDL2 only. Download the source archive "
                                       "(DQIX-Enhanced-<version>-source.tar.gz) from the same release and extract it beside "
                                       "this launcher. The game source will then be found here.");
            ImGui::PopTextWrapPos();
            ImGui::EndChild();
            ImGui::PopStyleVar(2);
            ImGui::PopStyleColor(2);
            ImGui::Dummy(ImVec2(0, 10));
        }

        const float cardWidth = ImGui::GetContentRegionAvail().x;
        // The rows share the height of the column, so the actions below them end
        // near the footer instead of leaving a band of empty space.
        const int rowCount = static_cast<int>(m_tools.size());
        const float rowGap = ImGui::GetStyle().ItemSpacing.y;
        const float actionHeight = 42.0f;
        float rowHeight = 56.0f;
        if (rowCount > 0) {
            const float room = ImGui::GetContentRegionAvail().y - actionHeight - 24.0f -
                               rowGap * static_cast<float>(rowCount);
            rowHeight = std::min(70.0f, std::max(54.0f, room / static_cast<float>(rowCount)));
        }
        for (const auto &tool : m_tools) {
            ImGui::PushID(tool.name.c_str());
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16.0f, 11.0f));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(1.0f, 1.0f, 1.0f, 0.03f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.90f, 0.84f, 0.66f, 0.10f));
            ImGui::BeginChild("row", ImVec2(0, rowHeight), true, ImGuiWindowFlags_NoScrollbar);
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const ImVec2 origin = ImGui::GetWindowPos();
            const ImU32 marker = tool.ready ? IM_COL32(122, 226, 158, 255) : IM_COL32(248, 190, 92, 255);
            const ImVec2 centre(origin.x + 24.0f, origin.y + rowHeight * 0.5f);
            if (tool.ready) {
                draw->AddCircleFilled(centre, 10.0f, IM_COL32(122, 226, 158, 40), 20);
                draw->AddLine(ImVec2(centre.x - 4, centre.y), ImVec2(centre.x, centre.y + 4), marker, 2.0f);
                draw->AddLine(ImVec2(centre.x, centre.y + 4), ImVec2(centre.x + 6, centre.y - 5), marker, 2.0f);
            } else {
                draw->AddCircleFilled(centre, 10.0f, IM_COL32(248, 190, 92, 34), 20);
                draw->AddLine(ImVec2(centre.x, centre.y - 5), ImVec2(centre.x, centre.y + 1), marker, 2.0f);
                draw->AddCircleFilled(ImVec2(centre.x, centre.y + 5), 1.4f, marker, 8);
            }
            ImGui::SetCursorPos(ImVec2(44.0f, std::max(6.0f, (rowHeight - 40.0f) * 0.5f)));
            ImGui::BeginGroup();
            ImGui::TextColored(tool.ready ? kText : kMuted, "%s", tool.name.c_str());
            pushSmall();
            ImGui::TextColored(kMuted, "%s", tool.purpose.c_str());
            ImGui::PopFont();
            ImGui::EndGroup();
            const float detailWidth = std::min(340.0f, cardWidth * 0.40f);
            ImGui::SetCursorPos(ImVec2(std::max(300.0f, cardWidth - detailWidth - 24.0f),
                                       std::max(8.0f, rowHeight * 0.5f - 10.0f)));
            ImGui::PushTextWrapPos(cardWidth - 24.0f);
            pushSmall();
            ImGui::TextColored(tool.ready ? kMuted : kWarn, "%s", tool.detail.c_str());
            ImGui::PopFont();
            ImGui::PopTextWrapPos();
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(2);
            ImGui::PopID();
        }

        // Push the action row down to the lower edge of the column.
        const float slack = ImGui::GetContentRegionAvail().y - actionHeight - 6.0f;
        ImGui::Dummy(ImVec2(0, std::max(10.0f, slack)));
        if (!toolsReady()) {
            if (outlineButton("Install for me", ImVec2(160, 42))) installForMe();
            ImGui::SameLine();
            if (outlineButton("Check again", ImVec2(140, 42))) m_tools = checkTools();
            ImGui::SameLine();
            pushSmall();
            ImGui::TextColored(kMuted, "  Some tools are missing, so the build cannot start yet.");
            ImGui::PopFont();
        } else {
            // Same 42 px band as the buttons above, so the line sits level with them.
            ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 12.0f);
            pushSmall();
            ImGui::TextColored(kGood, "Every build tool is available on this computer.");
            ImGui::PopFont();
        }
    }

    void drawOptionsPage() {
        drawPageHeader("Where should the game live?",
                       "The ROM copy, the generated C code, the compiled game and your saves stay in this workspace. Move or back it up like any other folder.");

        if (!m_workspaceBufferInit || m_workspace != m_workspaceSynced) {
            std::snprintf(m_workspaceBuffer.data(), m_workspaceBuffer.size(), "%s", m_workspace.c_str());
            m_workspaceSynced = m_workspace;
            m_workspaceBufferInit = true;
        }

        beginCard("workspace-card", 126.0f);
        caption("WORKSPACE FOLDER");
        ImGui::SetNextItemWidth(-1);
        ImGui::BeginDisabled(m_buildRunning);
        if (ImGui::InputText("##workspace", m_workspaceBuffer.data(), m_workspaceBuffer.size())) {
            m_workspace = m_workspaceBuffer.data();
            m_workspaceSynced = m_workspace;
        }
        if (ImGui::IsItemDeactivatedAfterEdit()) openLogFile(m_workspace, false);
        ImGui::EndDisabled();
        ImGui::Dummy(ImVec2(0, 4));
        ImGui::BeginDisabled(m_buildRunning);
        if (outlineButton("Choose folder", ImVec2(158, 38))) {
            const std::string selected = chooseDirectory();
            if (!selected.empty()) {
                m_workspace = selected;
                std::snprintf(m_workspaceBuffer.data(), m_workspaceBuffer.size(), "%s", selected.c_str());
                m_workspaceSynced = m_workspace;
                m_workspaceBufferInit = true;
                openLogFile(m_workspace, false);
            }
        }
        ImGui::EndDisabled();
        ImGui::SameLine();
        pushSmall();
        ImGui::TextColored(kMuted, "  Default: your XDG data folder");
        ImGui::PopFont();
        endCard();

        ImGui::Dummy(ImVec2(0, 12));
        beginCard("jobs-card", 134.0f);
        caption("PARALLEL COMPILE JOBS");
        const int maximum = std::max(2, static_cast<int>(std::thread::hardware_concurrency()));
        ImGui::SetNextItemWidth(-1);
        ImGui::BeginDisabled(m_buildRunning);
        ImGui::SliderInt("##jobs", &m_jobs, 1, maximum);
        ImGui::EndDisabled();
        ImGui::Dummy(ImVec2(0, 2));
        pushSmall();
        ImGui::TextColored(kMuted, "%d jobs · this computer offers %d. ARM9 and ARM7 code generation runs one step at a time; this sets the native C compile jobs.",
                           m_jobs, maximum);
        ImGui::PopFont();
        endCard();
    }

    void drawBuildPage() {
        const bool buildFailed = m_previewFailed || (m_buildFinished && !m_buildSuccess && !m_buildCancelled);
        const char *title = m_buildRunning ? "Building DQIX Enhanced" :
            (buildFailed ? "The build stopped" : (m_buildCancelled ? "Build cancelled" :
             (m_buildFinished && m_buildSuccess ? "Build complete" : "Build your game")));
        drawPageHeader(title,
                       "The launcher checks the ROM, extracts both DS CPUs, generates native C code and compiles the game. The first build is the long one; later builds reuse unchanged output.");

        static const std::array<const char *, 7> names = {
            "Check the ROM", "Extract game code", "Map the region", "Recompile ARM9",
            "Recompile ARM7", "Compile the game", "Assemble the game folder"
        };
        beginCard("build-progress", 212.0f);
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            const bool done = (m_buildFinished && m_buildSuccess) || i < m_stage;
            const bool current = m_buildRunning && i == m_stage;
            const bool cancelled = m_buildCancelled && m_buildFinished && i == m_stage;
            const bool failed = !done && !current && !cancelled &&
                (m_previewFailed || (m_buildFinished && !m_buildSuccess)) && i == m_stage;
            const ImVec4 statusColor = done ? kGood : ((current || cancelled) ? kGold : (failed ? kBad : kMuted));
            const char *status = done ? "Done" : (current ? "Working" : (cancelled ? "Cancelled" : (failed ? "Failed" : "Waiting")));

            ImDrawList *draw = ImGui::GetWindowDrawList();
            const ImVec2 row = ImGui::GetCursorScreenPos();
            const ImVec2 centre(row.x + 9.0f, row.y + 8.0f);
            if (done) {
                draw->AddCircleFilled(centre, 7.0f, IM_COL32(122, 226, 158, 220), 16);
            } else if (current) {
                draw->AddCircleFilled(centre, 7.0f, IM_COL32(240, 199, 92, 230), 16);
            } else {
                draw->AddCircle(centre, 6.0f, failed ? IM_COL32(244, 116, 116, 200)
                                                     : IM_COL32(150, 162, 197, 140), 16, 1.4f);
            }
            ImGui::Dummy(ImVec2(24, 16));
            ImGui::SameLine();
            ImGui::TextColored(done ? kText : (current ? kGoldLight : kMuted), "%s", names[static_cast<size_t>(i)]);
            ImGui::SameLine();
            const float textWidth = ImGui::CalcTextSize(status).x;
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - textWidth - 18.0f);
            ImGui::TextColored(statusColor, "%s", status);
        }
        ImGui::Dummy(ImVec2(0, 4));
        const float progress = (m_buildFinished && m_buildSuccess) ? 1.0f
            : ((m_buildFinished && !m_buildSuccess) ? std::min(0.97f, (static_cast<float>(m_stage) + 0.4f) / 7.0f)
                                                    : std::min(0.97f, (static_cast<float>(m_stage) + 0.45f) / 7.0f));
        ImGui::PushStyleColor(ImGuiCol_PlotHistogram, m_buildFinished && !m_buildSuccess ? kBad : kGold);
        ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(1.0f, 1.0f, 1.0f, 0.06f));
        ImGui::ProgressBar(progress, ImVec2(-1, 8), "");
        ImGui::PopStyleColor(2);
        endCard();

        ImGui::Dummy(ImVec2(0, 10));
        if (m_buildRunning) {
            if (outlineButton("Cancel build", ImVec2(142, 40))) cancelBuild();
            ImGui::SameLine();
            pushSmall();
            ImGui::TextColored(kMuted, "  You can cancel without closing the launcher.");
            ImGui::PopFont();
        } else if (m_buildFinished && m_buildSuccess) {
            if (outlineButton("Build again", ImVec2(132, 40))) startBuild();
            ImGui::SameLine();
            if (outlineButton("Open game folder", ImVec2(176, 40))) openGameFolder();
        } else if (m_buildFinished || m_previewFailed) {
            const std::string buildError = errorCopy();
            const std::string failureDetail = buildFailureSummary();
            ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
            ImGui::TextColored(m_buildCancelled ? kWarn : kBad, "%s",
                               m_buildCancelled ? "Build cancelled. Some workspace files may be incomplete; run the build again before Play."
                                                : (failureDetail.empty()
                                                    ? (buildError.empty() ? "The build failed. Check log.txt below." : buildError.c_str())
                                                    : failureDetail.c_str()));
            ImGui::PopTextWrapPos();
            ImGui::Dummy(ImVec2(0, 4));
            if (outlineButton("Build again", ImVec2(132, 40))) startBuild();
            ImGui::SameLine();
            if (outlineButton("Copy build log", ImVec2(158, 40))) copyBuildLog();
        } else {
            if (goldButton("Start building", ImVec2(196, 44), true, 18.0f, true)) startBuild();
            ImGui::SameLine();
            pushSmall();
            ImGui::TextColored(kMuted, "  Nothing is uploaded: the ROM, the build and the game stay here.");
            ImGui::PopFont();
        }

        ImGui::Dummy(ImVec2(0, 8));
        caption("BUILD LOG");
        ImGui::SameLine();
        if (!m_logFeedback.empty()) {
            pushSmall();
            ImGui::TextColored(m_logFeedback.find("Could not") != std::string::npos ? kWarn : kGood,
                               "   %s", m_logFeedback.c_str());
            ImGui::PopFont();
        }
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 10.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.0f, 0.0f, 0.0f, 0.24f));
        // Measured from the window, so the log never slips under the footer.
        const float logHeight = std::max(90.0f, ImGui::GetWindowHeight() - ImGui::GetCursorPosY() - 30.0f);
        ImGui::BeginChild("build-log", ImVec2(0, logHeight), true, ImGuiWindowFlags_HorizontalScrollbar);
        const auto lines = logCopy();
        pushSmall();
        for (const auto &line : lines) {
            const ImVec4 color = line.rfind("ERROR:", 0) == 0 || line.find("error:") != std::string::npos ? kBad
                : (line.rfind("==", 0) == 0 ? kGold : kMuted);
            ImGui::TextColored(color, "%s", line.c_str());
        }
        if (lines.empty()) ImGui::TextColored(kMuted, "Build output appears here. The full log is saved as log.txt in the workspace.");
        ImGui::PopFont();
        if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY()) ImGui::SetScrollHereY(1.0f);
        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
    }

    void drawPlayPage() {
        const bool ready = gameReady();
        drawPageHeader(ready ? "Ready to play" : "Not built yet",
                       ready
                           ? "Your compiled game and save files live in the workspace you chose. The launcher does not upload or share them."
                           : "Finish the Build step to create the game. The executable, the core library and the ROM data must all be present.");

        const float cardWidth = ImGui::GetContentRegionAvail().x;
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 14.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(24.0f, 20.0f));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.07f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.90f, 0.84f, 0.66f, 0.22f));
        ImGui::BeginChild("play-card", ImVec2(0, 216), true, ImGuiWindowFlags_NoScrollbar);
        ImGui::Dummy(ImVec2(0, 2));
        pushHeading(26.0f);
        ImGui::TextColored(ready ? kIvory : kMuted, "%s",
                           ready ? "Dragon Quest IX Enhanced" : "No game in this workspace yet");
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, 2));
        pushSmall();
        ImGui::TextColored(ready ? kGood : kMuted, "%s",
                           ready ? "The native build is complete." : "Complete the Build step first.");
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, 10));
        ImGui::PushTextWrapPos(cardWidth - 48.0f);
        pushSmall();
        ImGui::TextColored(kMuted, "%s", (activeWorkspace() / "game").string().c_str());
        ImGui::PopFont();
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 12));
        if (ready) {
            if (goldButton("Play Dragon Quest IX", ImVec2(258, 48), true, 19.0f, true)) launchGame();
            ImGui::SameLine();
            if (outlineButton("Open folder", ImVec2(146, 48))) openGameFolder();
        } else if (outlineButton("Go to Build", ImVec2(156, 46))) {
            m_page = Page::Build;
        }
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
        ImGui::PopStyleVar(2);

        ImGui::Dummy(ImVec2(0, 12));
        pushSmall();
        ImGui::PushTextWrapPos(ImGui::GetContentRegionAvail().x);
        ImGui::TextColored(kMuted, "To report a problem, attach log.txt from the workspace and say what happened.");
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
    }

    // -------------------------------------------------------------- chrome ---

    void drawSidebar() {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(18.0f, 18.0f));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 6.0f));
        ImGui::BeginChild("sidebar", ImVec2(kSidebarWidth, 0), ImGuiChildFlags_AlwaysUseWindowPadding,
                          ImGuiWindowFlags_NoScrollbar);

        pushSmall();
        ImGui::TextColored(kMuted, "SETUP");
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, 6));

        static const std::array<const char *, kPageCount> names = {
            "Cartridge", "Tools", "Workspace", "Build", "Play"
        };
        static const std::array<const char *, kPageCount> subtitles = {
            "Choose the ROM", "Check requirements", "Choose the folder", "Compile the game", "Start the game"
        };
        const float rowWidth = kSidebarWidth - 36.0f;
        const float rowHeight = 58.0f;
        for (int i = 0; i < kPageCount; ++i) {
            const Page target = static_cast<Page>(i);
            const bool selected = static_cast<int>(m_page) == i;
            const bool unlocked = stepUnlocked(target);
            const bool done = (i == 0 && romReady()) || (i == 1 && toolsReady()) ||
                              (i == 3 && gameReady()) || (i == 4 && gameReady());

            ImGui::PushID(i);
            ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.0f);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, selected ? ImVec4(240.0f / 255.0f, 199.0f / 255.0f, 92.0f / 255.0f, 0.12f)
                                                            : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, selected ? ImVec4(0.90f, 0.84f, 0.66f, 0.26f)
                                                            : ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
            ImGui::BeginChild("step", ImVec2(rowWidth, rowHeight), selected,
                              ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
            const ImVec2 origin = ImGui::GetWindowPos();
            ImDrawList *draw = ImGui::GetWindowDrawList();
            const ImVec2 centre(origin.x + 26, origin.y + rowHeight * 0.5f);
            if (done && !selected) {
                draw->AddCircleFilled(centre, 12.0f, IM_COL32(122, 226, 158, 46), 24);
                draw->AddCircle(centre, 12.0f, IM_COL32(122, 226, 158, 170), 24, 1.3f);
                draw->AddLine(ImVec2(centre.x - 5, centre.y), ImVec2(centre.x - 1, centre.y + 4),
                              IM_COL32(122, 226, 158, 255), 2.0f);
                draw->AddLine(ImVec2(centre.x - 1, centre.y + 4), ImVec2(centre.x + 5, centre.y - 5),
                              IM_COL32(122, 226, 158, 255), 2.0f);
            } else {
                const ImU32 ring = selected ? kGoldU32 : (unlocked ? IM_COL32(150, 162, 197, 150)
                                                                  : IM_COL32(150, 162, 197, 70));
                draw->AddCircleFilled(centre, 12.0f, selected ? IM_COL32(240, 199, 92, 230)
                                                              : IM_COL32(255, 255, 255, 12), 24);
                draw->AddCircle(centre, 12.0f, ring, 24, 1.3f);
                char number[4];
                std::snprintf(number, sizeof number, "%d", i + 1);
                ImGui::PushFont(m_bodyFont, 14.0f * m_scale);
                const ImVec2 size = ImGui::CalcTextSize(number);
                ImGui::SetCursorScreenPos(ImVec2(centre.x - size.x * 0.5f, centre.y - size.y * 0.5f));
                ImGui::TextColored(selected ? ImVec4(26.0f / 255.0f, 20.0f / 255.0f, 6.0f / 255.0f, 1.0f)
                                            : (unlocked ? kMuted : ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 0.45f)),
                                   "%s", number);
                ImGui::PopFont();
            }
            ImGui::SetCursorPos(ImVec2(48, 10));
            ImGui::TextColored(selected ? kGold : (unlocked ? kText : ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 0.55f)),
                               "%s", names[static_cast<size_t>(i)]);
            ImGui::SetCursorPos(ImVec2(48, 31));
            pushSmall();
            ImGui::TextColored(unlocked ? ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 1.0f)
                                        : ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 0.38f),
                               "%s", subtitles[static_cast<size_t>(i)]);
            ImGui::PopFont();
            if (!unlocked && !m_buildRunning) {
                // Small padlock on the right of the row.
                const ImU32 lock = IM_COL32(150, 162, 197, 90);
                const float lockX = origin.x + rowWidth - 22.0f;
                draw->AddRectFilled(ImVec2(lockX - 5, centre.y - 1), ImVec2(lockX + 5, centre.y + 7), lock, 2.0f);
                draw->AddCircle(ImVec2(lockX, centre.y - 2), 4.0f, lock, 12, 1.6f);
            }
            ImGui::SetCursorPos(ImVec2(0, 0));
            ImGui::BeginDisabled(!unlocked);
            const bool activated = ImGui::InvisibleButton("hit", ImVec2(rowWidth, rowHeight));
            const bool focused = unlocked && ImGui::IsItemFocused();
            const bool hovered = unlocked && ImGui::IsItemHovered();
            ImGui::EndDisabled();
            if (activated && unlocked) m_page = target;
            if (focused || (hovered && !selected))
                draw->AddRect(ImVec2(origin.x + 2.0f, origin.y + 2.0f), ImVec2(origin.x + rowWidth - 2.0f, origin.y + rowHeight - 2.0f),
                              IM_COL32(240, 199, 92, focused ? 220 : 120), 8.0f, 0, focused ? 2.0f : 1.2f);
            if (!unlocked && hovered)
                ImGui::SetTooltip("Finish the earlier steps to unlock this one.");
            ImGui::EndChild();
            ImGui::PopStyleColor(2);
            ImGui::PopStyleVar(2);
            ImGui::PopID();
        }

        // Push the footer line to the bottom of the sidebar, whatever its height.
        const float remaining = ImGui::GetContentRegionAvail().y - 34.0f;
        if (remaining > 0.0f) ImGui::Dummy(ImVec2(0, remaining));
        ImGui::PushStyleColor(ImGuiCol_Separator, ImVec4(0.90f, 0.84f, 0.66f, 0.12f));
        ImGui::Separator();
        ImGui::PopStyleColor();
        pushSmall();
        ImGui::TextColored(ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 0.75f),
                           "DQIX ENHANCED · LINUX BUILDER");
        ImGui::PopFont();
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
    }

    void drawHeader() {
        ImGui::SetCursorPos(ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 0.0f));
        ImGui::BeginChild("header", ImVec2(0, kHeaderHeight), false, ImGuiWindowFlags_NoScrollbar);

        ImDrawList *draw = ImGui::GetWindowDrawList();
        const ImVec2 origin = ImGui::GetWindowPos();
        // Emblem: a gold ring with the numeral, like the crest of a DQ menu.
        const ImVec2 crest(origin.x + 64.0f, origin.y + 58.0f);
        draw->AddCircleFilled(crest, 27.0f, IM_COL32(240, 199, 92, 20), 40);
        draw->AddCircle(crest, 27.0f, IM_COL32(240, 199, 92, 210), 40, 1.6f);
        draw->AddCircle(crest, 21.0f, IM_COL32(240, 199, 92, 90), 40, 1.0f);
        ImGui::PushFont(m_headingFont, 24.0f * m_scale);
        const ImVec2 crestSize = ImGui::CalcTextSize("IX");
        ImGui::SetCursorScreenPos(ImVec2(crest.x - crestSize.x * 0.5f, crest.y - crestSize.y * 0.5f + 1.0f));
        ImGui::TextColored(kGoldLight, "IX");
        ImGui::PopFont();

        ImGui::SetCursorPos(ImVec2(108, 30));
        pushHeading(30.0f);
        ImGui::TextColored(kIvory, "Dragon Quest IX");
        ImGui::PopFont();
        ImGui::SetCursorPos(ImVec2(109, 66));
        pushSmall();
        ImGui::TextColored(kGold, "ENHANCED  ·  NATIVE LINUX BUILD");
        ImGui::PopFont();

        // Status pills, right aligned.
        const char *payloadText = m_payloadAvailable ? "RELEASE PAYLOAD" : "SOURCE BUILD";
        const std::string sourceText = m_source.empty() ? "SOURCE MISSING" : "SOURCE FOUND";
        ImGui::PushFont(m_bodyFont, 14.0f * m_scale);
        const ImVec2 sourceSize = ImGui::CalcTextSize(sourceText.c_str());
        const ImVec2 payloadSize = ImGui::CalcTextSize(payloadText);
        const float rightEdge = ImGui::GetWindowWidth() - 30.0f;
        const float pillPadding = 14.0f;
        const float payloadWidth = payloadSize.x + pillPadding * 2.0f;
        const float sourceWidth = sourceSize.x + pillPadding * 2.0f;
        const float gap = 10.0f;
        const float left = rightEdge - payloadWidth - gap - sourceWidth;

        auto pill = [&](const char *text, const ImVec2 &textSize, ImVec2 position, float width, ImU32 tint, ImU32 fill) {
            draw->AddRectFilled(position, ImVec2(position.x + width, position.y + 27.0f), fill, 13.5f);
            draw->AddRect(position, ImVec2(position.x + width, position.y + 27.0f), tint, 13.5f, 0, 1.0f);
            ImGui::SetCursorScreenPos(ImVec2(position.x + (width - textSize.x) * 0.5f, position.y + 4.0f));
            ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(tint), "%s", text);
        };
        const float pillY = origin.y + 44.0f;
        pill(sourceText.c_str(), sourceSize, ImVec2(origin.x + left, pillY), sourceWidth,
             m_source.empty() ? IM_COL32(248, 190, 92, 255) : IM_COL32(122, 226, 158, 255),
             m_source.empty() ? IM_COL32(248, 190, 92, 22) : IM_COL32(122, 226, 158, 20));
        pill(payloadText, payloadSize, ImVec2(origin.x + left + sourceWidth + gap, pillY), payloadWidth,
             IM_COL32(150, 162, 197, 255), IM_COL32(255, 255, 255, 16));
        ImGui::PopFont();

        ImGui::EndChild();
        ImGui::PopStyleVar();

        // Gold hairline under the header, inset so the panel corners stay clean.
        const ImVec2 panel = ImGui::GetWindowPos();
        const float width = ImGui::GetWindowSize().x;
        draw->AddRectFilledMultiColor(ImVec2(panel.x + 1.0f, panel.y + kHeaderHeight),
                                      ImVec2(panel.x + width - 1.0f, panel.y + kHeaderHeight + 1.0f),
                                      IM_COL32(240, 199, 92, 0), IM_COL32(240, 199, 92, 0),
                                      IM_COL32(240, 199, 92, 120), IM_COL32(240, 199, 92, 120));
    }

    void drawContent() {
        checkCartridge();
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(34.0f, 24.0f));
        ImGui::BeginChild("main", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding, 0);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(10.0f, 7.0f));
        switch (m_page) {
        case Page::Rom: drawRomPage(); break;
        case Page::Tools: drawToolsPage(); break;
        case Page::Options: drawOptionsPage(); break;
        case Page::Build: drawBuildPage(); break;
        case Page::Play: drawPlayPage(); break;
        }
        ImGui::Dummy(ImVec2(0, 6));
        drawErrorBanner();
        ImGui::PopStyleVar();
        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    // The footer is measured from the window, so nothing can push it out. The
    // Continue button is always drawn; when the step is not ready it is dim and
    // the reason sits beside it.
    void drawFooter() {
        ImGui::SetCursorPos(ImVec2(0, ImGui::GetWindowHeight() - kFooterHeight));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(32.0f, 0.0f));
        ImGui::BeginChild("footer", ImVec2(0, kFooterHeight), false, ImGuiWindowFlags_NoScrollbar);

        ImDrawList *draw = ImGui::GetWindowDrawList();
        const ImVec2 origin = ImGui::GetWindowPos();
        const float width = ImGui::GetWindowWidth();
        draw->AddRectFilledMultiColor(ImVec2(origin.x + 1.0f, origin.y),
                                      ImVec2(origin.x + width - 1.0f, origin.y + 1.0f),
                                      IM_COL32(240, 199, 92, 0), IM_COL32(240, 199, 92, 0),
                                      IM_COL32(240, 199, 92, 80), IM_COL32(240, 199, 92, 80));

        const float buttonHeight = 46.0f;
        const float buttonWidth = m_page == Page::Build ? 196.0f : 190.0f;
        const float buttonY = (kFooterHeight - buttonHeight) * 0.5f;
        const std::string blocker = advanceBlocker();
        const bool enabled = !m_buildRunning && blocker.empty();
        const bool playMode = m_page == Page::Play;

        ImGui::SetCursorPos(ImVec2(32.0f, buttonY + 2.0f));
        if (m_page != Page::Rom) {
            if (outlineButton("< Back", ImVec2(112, buttonHeight - 4.0f))) goBack();
        } else {
            pushSmall();
            ImGui::SetCursorPos(ImVec2(32.0f, buttonY + 14.0f));
            ImGui::TextColored(kMuted, "Your ROM is never uploaded.");
            ImGui::PopFont();
        }

        const char *label = m_page == Page::Build ? "Continue to Play"
            : (m_page == Page::Play ? "Play" : (m_page == Page::Tools ? "Continue" : "Continue"));
        const ImVec2 buttonPosition(origin.x + width - 32.0f - buttonWidth, origin.y + buttonY);
        ImGui::SetCursorScreenPos(buttonPosition);
        if (goldButton(label, ImVec2(buttonWidth, buttonHeight), enabled, 18.0f, true))
            advance();

        if (!blocker.empty()) {
            pushSmall();
            const float textWidth = ImGui::CalcTextSize(blocker.c_str()).x;
            ImGui::SetCursorScreenPos(ImVec2(buttonPosition.x - 16.0f - textWidth, origin.y + buttonY + 15.0f));
            ImGui::TextColored(kMuted, "%s", blocker.c_str());
            ImGui::PopFont();
        } else if (!playMode) {
            pushSmall();
            const char *hint = "Press Enter";
            const float textWidth = ImGui::CalcTextSize(hint).x;
            ImGui::SetCursorScreenPos(ImVec2(buttonPosition.x - 16.0f - textWidth, origin.y + buttonY + 15.0f));
            ImGui::TextColored(ImVec4(150.0f / 255.0f, 162.0f / 255.0f, 197.0f / 255.0f, 0.7f), "%s", hint);
            ImGui::PopFont();
        }

        ImGui::EndChild();
        ImGui::PopStyleVar();
    }

    void drawBackdrop(const ImVec2 &display) {
        if (m_backdrop) {
            const float imageWidth = static_cast<float>(assets::kBackgroundWidth);
            const float imageHeight = static_cast<float>(assets::kBackgroundHeight);
            if (imageWidth > 0.0f && imageHeight > 0.0f) {
                const float scale = std::max(display.x / imageWidth, display.y / imageHeight);
                SDL_Rect destination{};
                destination.w = static_cast<int>(std::ceil(imageWidth * scale));
                destination.h = static_cast<int>(std::ceil(imageHeight * scale));
                destination.x = (static_cast<int>(display.x) - destination.w) / 2;
                destination.y = (static_cast<int>(display.y) - destination.h) / 2;
                SDL_RenderCopy(m_renderer, m_backdrop, nullptr, &destination);
            }
        }
        // Blue-black veil, so the gold text keeps its contrast over the artwork.
        SDL_SetRenderDrawBlendMode(m_renderer, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(m_renderer, 7, 10, 28, 104);
        SDL_Rect full{0, 0, static_cast<int>(display.x), static_cast<int>(display.y)};
        SDL_RenderFillRect(m_renderer, &full);
    }

    void drawFrame(bool present = true) {
        ImGui_ImplSDLRenderer2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();

        ImGuiIO &io = ImGui::GetIO();
        ImGuiViewport *viewport = ImGui::GetMainViewport();
        const ImVec2 display = io.DisplaySize;
        const ImVec2 fbScale = viewport ? viewport->FramebufferScale : ImVec2(1.0f, 1.0f);

        // Keyboard shortcuts. Text fields keep their own keys. Enter and Space
        // act on the focused button (ImGui navigation), so there is no global Enter shortcut.
        if (!io.WantTextInput) {
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) goBack();
        }

        const ImVec2 origin(kPanelMargin, kPanelMargin);
        const ImVec2 size(std::max(760.0f, display.x - kPanelMargin * 2.0f),
                          std::max(560.0f, display.y - kPanelMargin * 2.0f));
        ImDrawList *background = ImGui::GetBackgroundDrawList();
        background->AddRectFilled(ImVec2(origin.x + 3, origin.y + 6), ImVec2(origin.x + size.x + 3, origin.y + size.y + 8),
                                  IM_COL32(0, 0, 0, 120), kPanelRounding + 2.0f);

        ImGui::SetNextWindowPos(origin, ImGuiCond_Always);
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, kPanelRounding);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_WindowBg, ImVec4(11.0f / 255.0f, 15.0f / 255.0f, 40.0f / 255.0f, 0.86f));
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0.90f, 0.84f, 0.66f, 0.22f));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 1.0f);
        ImGui::Begin("##dqix-launcher", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        const ImVec2 panelMin = ImGui::GetWindowPos();
        const ImVec2 panelMax(panelMin.x + ImGui::GetWindowSize().x, panelMin.y + ImGui::GetWindowSize().y);
        ImDrawList *draw = ImGui::GetWindowDrawList();
        // Warm glow behind the header, kept inside the rounded panel.
        draw->AddRectFilledMultiColor(ImVec2(panelMin.x + 2, panelMin.y + 2),
                                      ImVec2(panelMax.x - 2, panelMin.y + kHeaderHeight + 40.0f),
                                      IM_COL32(48, 62, 132, 120), IM_COL32(30, 40, 96, 90),
                                      IM_COL32(11, 15, 40, 0), IM_COL32(11, 15, 40, 0));
        draw->AddRect(ImVec2(panelMin.x + 3, panelMin.y + 3), ImVec2(panelMax.x - 3, panelMax.y - 3),
                      IM_COL32(255, 255, 255, 22), kPanelRounding - 3.0f, 0, 1.0f);

        drawHeader();

        // The body takes exactly what is left: the footer can never be clipped.
        const float bodyHeight = ImGui::GetWindowHeight() - kHeaderHeight - kFooterHeight - 2.0f;
        ImGui::SetCursorPos(ImVec2(0, kHeaderHeight + 1.0f));
        ImGui::BeginChild("body", ImVec2(0, bodyHeight), false, ImGuiWindowFlags_NoScrollbar);
        // Faint veil behind the sidebar to separate the steps from the page.
        const ImVec2 bodyOrigin = ImGui::GetWindowPos();
        ImGui::GetWindowDrawList()->AddRectFilled(ImVec2(bodyOrigin.x, bodyOrigin.y),
                                                  ImVec2(bodyOrigin.x + kSidebarWidth, bodyOrigin.y + bodyHeight),
                                                  IM_COL32(6, 9, 26, 70));
        drawSidebar();
        ImGui::SameLine(0.0f, 0.0f);
        drawContent();
        ImGui::EndChild();

        drawFooter();

        ImGui::End();
        ImGui::PopStyleVar(3);
        ImGui::PopStyleColor(2);

        ImGui::Render();
        SDL_SetRenderDrawColor(m_renderer, 5, 7, 20, 255);
        SDL_RenderClear(m_renderer);
        drawBackdrop(ImVec2(display.x * fbScale.x, display.y * fbScale.y));
        ImGui_ImplSDLRenderer2_RenderDrawData(ImGui::GetDrawData(), m_renderer);
        if (present) SDL_RenderPresent(m_renderer);
    }
};

} // namespace

int main(int argc, char **argv) {
    bool preview = false;
    fs::path previewDir;
    for (int i = 1; i < argc; ++i) {
        const std::string arg(argv[i]);
        if (arg == "--version") {
            std::puts("DQIX Enhanced Linux Launcher 1.0.0");
            return 0;
        }
        if (arg == "--preview" && i + 1 < argc) {
            preview = true;
            previewDir = argv[++i];
        }
        if (arg == "--smoke") {
            preview = true;
            previewDir = "build/launcher-screenshots";
        }
        if (arg == "--help" || arg == "-h") {
            std::puts("DQIX Enhanced Linux Launcher\n\n"
                      "  dqix-launcher              Open the graphical builder\n"
                      "  dqix-launcher --version    Print the launcher version\n"
                      "  dqix-launcher --preview DIR Render the UI pages to BMP screenshots\n"
                      "  dqix-launcher --smoke      Render screenshots for CI smoke tests\n");
            return 0;
        }
    }

    Launcher app;
    if (!app.initialize(preview)) {
        const std::string why = app.lastError();
        std::fprintf(stderr, "launcher: initialization failed: %s\n", why.c_str());
        app.shutdown();
        return 1;
    }
    int result = 0;
    if (preview) {
        if (!app.makePreview(previewDir)) result = 1;
    } else {
        app.run();
    }
    app.shutdown();
    return result;
}

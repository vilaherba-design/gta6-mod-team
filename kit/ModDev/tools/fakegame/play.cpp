// play.exe MOD.asi TEST.txt DATA_FOLDER [-v]: runs one test against the made-up game in the ViceHook.dll beside it
// (fakegame.cpp). Each line of TEST.txt is a step; README.md lists them. It exits 0 when every step held and nothing was a
// fault, 1 when not, 2 when the test itself is wrong and 3 when the mod crashed or froze.
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace {
using Text = const char* (*)();
int (*g_lines)();
const char* (*g_line)(int);
const char* (*g_shown)(int, int);
long (*g_beat)();
Text g_lastNative;
std::string g_step = "loading the mod";

// The last lines of the transcript, or the whole of it (0). In the short one, a line is told three times at most.
void transcript(int last) {
    std::vector<std::string> out;
    std::map<std::string, int> seen;
    int left = 0;
    for (int i = 0; i < g_lines(); i++) {
        const std::string s = g_shown(i, !last);
        if (s.empty()) continue;
        if (last && ++seen[s.substr(8)] > 3) { left++; continue; }
        out.push_back(s);
    }
    for (size_t i = last && out.size() > static_cast<size_t>(last) ? out.size() - last : 0; i < out.size(); i++) printf("%s\n", out[i].c_str());
    if (left) printf("        (%d repeated lines left out; build.py -v prints all)\n", left);
}
void died(const std::string& why) {
    transcript(25);
    printf("FAULT: %s (step: %s; last native: %s)\n", why.c_str(), g_step.c_str(), g_lastNative());
    fflush(stdout);
    ExitProcess(3);
}
LONG WINAPI crashed(EXCEPTION_POINTERS* e) {
    char text[96];
    snprintf(text, sizeof text, "the mod crashed (0x%08lX)", e->ExceptionRecord->ExceptionCode);
    died(text);
    return EXCEPTION_EXECUTE_HANDLER;
}
DWORD WINAPI watchdog(void*) {
    for (long last = -1;;) {
        Sleep(5000);
        const long now = g_beat();
        if (now == last) died("the game froze: some loop never calls WAIT");
        last = now;
    }
}
}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) { fprintf(stderr, "usage: play MOD.asi TEST.txt DATA_FOLDER [-v]\n"); return 2; }
    const bool all = argc > 4 && !strcmp(argv[4], "-v");
    char me[MAX_PATH];
    GetModuleFileNameA(nullptr, me, MAX_PATH);
    const std::string dll = std::string(me, strrchr(me, '\\')) + "\\ViceHook.dll";
    HMODULE vh = LoadLibraryA(dll.c_str());
    if (!vh) { fprintf(stderr, "play: %s didn't load\n", dll.c_str()); return 2; }
    auto get = [&](const char* n) { return reinterpret_cast<void*>(GetProcAddress(vh, n)); };
    auto start = reinterpret_cast<int (*)(const char*, const char*)>(get("fg_start"));
    auto command = reinterpret_cast<int (*)(const char*)>(get("fg_command"));
    auto error = reinterpret_cast<Text>(get("fg_error"));
    auto faults = reinterpret_cast<int (*)()>(get("fg_faults"));
    g_beat = reinterpret_cast<long (*)()>(get("fg_beat"));
    g_lastNative = reinterpret_cast<Text>(get("fg_last_native"));
    g_lines = reinterpret_cast<int (*)()>(get("sim_lines"));
    g_line = reinterpret_cast<const char* (*)(int)>(get("sim_line"));
    g_shown = reinterpret_cast<const char* (*)(int, int)>(get("fg_line"));
    if (!start) { fprintf(stderr, "play: that ViceHook.dll is not the made-up game\n"); return 2; }

    FILE* f = fopen(argv[2], "rb");
    if (!f) { fprintf(stderr, "play: can't open %s\n", argv[2]); return 2; }
    SetUnhandledExceptionFilter(crashed);
    CreateThread(nullptr, 0, watchdog, nullptr, 0, nullptr);

    int bad = start(argv[1], argv[3]);
    char line[1024];
    while (!bad && fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        g_step = line;
        bad = command(line);
        if (bad == 2 || bad == 3) printf("BAD STEP: %s\n", line);
        else if (bad) printf("FAILED: %s: %s\n", line, error());
    }
    fclose(f);
    if (all || bad) transcript(all ? 0 : 30);
    for (int i = 0; i < g_lines(); i++)
        if (!strncmp(g_line(i), "FAULT", 5) || !strncmp(g_line(i), "WARN", 4)) printf("%s\n", g_line(i));
    fflush(stdout);
    // The process ends here on purpose: the mod's fibers are still alive.
    TerminateProcess(GetCurrentProcess(), bad == 2 ? 2 : bad || faults() ? 1 : 0);
}

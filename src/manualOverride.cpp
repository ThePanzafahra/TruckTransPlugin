#include "manualOverride.h"
#include "ConsoleHook.h"
#include "setTransType.h"
#include <Windows.h>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <map>

void log_line(const char* fmt, ...);
extern std::string g_settingsPath;

static int g_hotkeyVK = 0;
static bool g_hotkeyCtrl = false;
static bool g_hotkeyShift = false;
static bool g_hotkeyAlt = false;
static bool g_prevKeyState = false;

static std::map<std::string, int> keyMap = {
    // Function keys
    { "F1", VK_F1 },{ "F2", VK_F2 },{ "F3", VK_F3 },{ "F4", VK_F4 },
    { "F5", VK_F5 },{ "F6", VK_F6 },{ "F7", VK_F7 },{ "F8", VK_F8 },
    { "F9", VK_F9 },{ "F10", VK_F10 },{ "F11", VK_F11 },{ "F12", VK_F12 },

    // Navigation / special
    { "HOME", VK_HOME },{ "END", VK_END },
    { "INSERT", VK_INSERT },{ "DELETE", VK_DELETE },
    { "PAGEUP", VK_PRIOR },{ "PAGEDOWN", VK_NEXT },
    { "SPACE", VK_SPACE },{ "SPACEBAR", VK_SPACE },
    { "BACKSPACE", VK_BACK },{ "TAB", VK_TAB },
    { "ENTER", VK_RETURN },{ "RETURN", VK_RETURN },
    { "ESCAPE", VK_ESCAPE },

    // Keypad
    { "KP_COMMA", VK_DECIMAL },
    { "KP_PLUS", VK_ADD },{ "KP_MINUS", VK_SUBTRACT },
    { "KP_MULTIPLY", VK_MULTIPLY },{ "KP_DIVIDE", VK_DIVIDE },
    { "KP_RETURN", VK_RETURN },{ "KP_ENTER", VK_RETURN },
    { "KP_0", VK_NUMPAD0 },{ "KP_1", VK_NUMPAD1 },{ "KP_2", VK_NUMPAD2 },
    { "KP_3", VK_NUMPAD3 },{ "KP_4", VK_NUMPAD4 },{ "KP_5", VK_NUMPAD5 },
    { "KP_6", VK_NUMPAD6 },{ "KP_7", VK_NUMPAD7 },{ "KP_8", VK_NUMPAD8 },
    { "KP_9", VK_NUMPAD9 },
};

int ParseHotkey(const std::string& str)
{
    std::string s = str;
    std::transform(s.begin(), s.end(), s.begin(), ::toupper);

    g_hotkeyCtrl = g_hotkeyShift = g_hotkeyAlt = false;

    if (s.find("LCTRL+") == 0 || s.find("RCTRL+") == 0) { g_hotkeyCtrl = true; s = s.substr(6); }
    if (s.find("LSHIFT+") == 0 || s.find("RSHIFT+") == 0) { g_hotkeyShift = true; s = s.substr(7); }
    if (s.find("LALT+") == 0 || s.find("RALT+") == 0) { g_hotkeyAlt = true; s = s.substr(5); }

    if (keyMap.count(s))
        return keyMap[s];

    if (s.length() == 1)
        return VkKeyScanA(s[0]) & 0xFF;

    return 0;
}

int GetCurrentGTrans()
{
    HMODULE base = GetModuleHandleA("eurotrucks2.exe");
    if (!base)
        return -1;

    int* g_trans = reinterpret_cast<int*>(reinterpret_cast<uintptr_t>(base) + 0x2DA8DF8);
    return *g_trans;
}

void LoadManualOverrideHotkey()
{
    if (g_settingsPath.empty())
        return;

    std::ifstream file(g_settingsPath);
    std::string line;
    while (std::getline(file, line))
    {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = line.substr(0, eq);
        std::string val = line.substr(eq + 1);
        key.erase(std::remove_if(key.begin(), key.end(), ::isspace), key.end());
        val.erase(std::remove_if(val.begin(), val.end(), ::isspace), val.end());
        if (!val.empty() && val.back() == ';') val.pop_back();

        if (key == "manualOverride")
        {
            g_hotkeyVK = ParseHotkey(val);
            log_line("[TruckTransPlugin] Manual Override hotkey set to %s (VK=%d)", val.c_str(), g_hotkeyVK);
            break;
        }
    }
}

void ToggleManualOverride()
{
    int current = GetCurrentGTrans();
    if (current != 2 && current != 3)
    {
        log_line("[TruckTransPlugin] ManualOverride: could not read current g_trans (got %d)", current);
        return;
    }

    int newMode = (current == 3) ? 2 : 3;

    std::string cmd = "g_trans " + std::to_string(newMode);
    ConsoleHook::Get().Execute(cmd);

    const char* modeName = (newMode == 3) ? "Automatic" : "Manual";
    log_line("[TruckTransPlugin] ManualOverride hotkey pressed. Changed transmission to %s", modeName);
}

void CheckManualOverrideHotkey()
{
    if (!g_hotkeyVK) return;

    bool ctrl = !g_hotkeyCtrl || (GetAsyncKeyState(VK_CONTROL) & 0x8000);
    bool shift = !g_hotkeyShift || (GetAsyncKeyState(VK_SHIFT) & 0x8000);
    bool alt = !g_hotkeyAlt || (GetAsyncKeyState(VK_MENU) & 0x8000);
    bool key = GetAsyncKeyState(g_hotkeyVK) & 0x8000;

    bool pressed = ctrl && shift && alt && key;

    if (pressed && !g_prevKeyState)
        ToggleManualOverride();

    g_prevKeyState = pressed;
}

void InitManualOverride()
{
    LoadManualOverrideHotkey();
}
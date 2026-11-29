#include "setTransType.h"
#include "ConsoleHook.h"
#include <string>

void log_line(const char* fmt, ...);

void EnsureCorrectTransmission(const std::string& desiredType)
{
    if (desiredType != "auto" && desiredType != "manual")
        return;

    int desired = (desiredType == "auto") ? 3 : 2;
    std::string cmd = "g_trans " + std::to_string(desired);

    log_line("[TruckTransPlugin] Setting %s (detected %s)", cmd.c_str(), desiredType.c_str());
    ConsoleHook::Get().Execute(cmd);
}
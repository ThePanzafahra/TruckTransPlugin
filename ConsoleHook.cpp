#include "ConsoleHook.h"
#include <Windows.h>
#include <Psapi.h>
#include <vector>
#include <algorithm>
#include <cstring>

void log_line(const char* fmt, ...);

ConsoleHook& ConsoleHook::Get()
{
    static ConsoleHook instance;
    return instance;
}

bool ConsoleHook::Install()
{
    if (m_ExecuteGameCommand)
        return true;

    const char* targetString = "[cmd] Unknown queue id: %u";

    auto stringAddrs = FindAllExactStrings(targetString);
    if (stringAddrs.empty())
    {
        log_line("[TruckTransPlugin] ConsoleHook: string not found");
        return false;
    }

    auto xrefs = FindXrefsToAddresses(stringAddrs);
    if (xrefs.empty())
    {
        log_line("[TruckTransPlugin] ConsoleHook: no xrefs found");
        return false;
    }

    uintptr_t bestXref = 0;
    for (uintptr_t xref : xrefs)
    {
        if (HasContextSignature(xref, 0x200))
        {
            bestXref = xref;
            break;
        }
    }

    if (!bestXref)
    {
        log_line("[TruckTransPlugin] ConsoleHook: no xref matched context signature");
        return false;
    }

    uintptr_t funcStart = BacktrackToFunctionStart(bestXref);
    if (!funcStart)
        funcStart = bestXref - 0x100;

    m_ExecuteGameCommand = reinterpret_cast<ExecuteCommandFn>(funcStart);
    log_line("[TruckTransPlugin] ConsoleHook: installed successfully");
    return true;
}

bool ConsoleHook::Execute(const std::string& command)
{
    if (!m_ExecuteGameCommand)
        return false;

    const char* p = command.c_str();
    return m_ExecuteGameCommand(&p, -1);
}

std::vector<uintptr_t> ConsoleHook::FindAllExactStrings(const char* str)
{
    std::vector<uintptr_t> results;
    HMODULE hMod = GetModuleHandleA("eurotrucks2.exe");
    if (!hMod) return results;

    MODULEINFO mi{};
    if (!GetModuleInformation(GetCurrentProcess(), hMod, &mi, sizeof(mi)))
        return results;

    const uint8_t* start = reinterpret_cast<const uint8_t*>(hMod);
    size_t len = strlen(str);
    size_t size = mi.SizeOfImage;

    for (size_t i = 0; i < size - len - 1; ++i)
    {
        if (memcmp(start + i, str, len) == 0 && start[i + len] == 0)
            results.push_back(reinterpret_cast<uintptr_t>(start + i));
    }
    return results;
}

std::vector<uintptr_t> ConsoleHook::FindXrefsToAddresses(const std::vector<uintptr_t>& targets)
{
    std::vector<uintptr_t> xrefs;
    HMODULE hMod = GetModuleHandleA("eurotrucks2.exe");
    MODULEINFO mi{};
    GetModuleInformation(GetCurrentProcess(), hMod, &mi, sizeof(mi));

    const uint8_t* start = reinterpret_cast<const uint8_t*>(hMod);
    const uint8_t* end = start + mi.SizeOfImage - 7;

    for (const uint8_t* p = start; p < end; ++p)
    {
        if ((p[0] == 0x48 || p[0] == 0x4C) && p[1] == 0x8D &&
            (p[2] & 0xC7) == 0x05)
        {
            int32_t disp = *reinterpret_cast<const int32_t*>(p + 3);
            uintptr_t target = reinterpret_cast<uintptr_t>(p + 7) + disp;

            for (uintptr_t t : targets)
            {
                if (target == t)
                {
                    xrefs.push_back(reinterpret_cast<uintptr_t>(p));
                    break;
                }
            }
        }
    }
    return xrefs;
}

bool ConsoleHook::HasContextSignature(uintptr_t xref, size_t range)
{
    uintptr_t start = xref > range ? xref - range : 0;
    uintptr_t end = xref + range;

    for (uintptr_t addr = start; addr < end - 6; ++addr)
    {
        const uint8_t* p = reinterpret_cast<const uint8_t*>(addr);
        if (p[0] == 0xE8 && p[5] == 0x32 && p[6] == 0xC0)
            return true;
    }
    return false;
}

uintptr_t ConsoleHook::BacktrackToFunctionStart(uintptr_t address)
{
    for (int i = 0; i < 0x400; ++i)
    {
        uint8_t* p = reinterpret_cast<uint8_t*>(address - i);
        if (p[0] == 0x40 && p[1] == 0x53 &&
            ((p[2] == 0x48 && p[3] == 0x81 && p[4] == 0xEC) ||
                (p[2] == 0x48 && p[3] == 0x83 && p[4] == 0xEC)))
        {
            return reinterpret_cast<uintptr_t>(p);
        }
    }
    return 0;
}
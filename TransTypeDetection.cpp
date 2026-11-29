#define _CRT_SECURE_NO_WARNINGS
#include <Windows.h>
#include <scssdk_telemetry.h>
#include <scssdk_telemetry_event.h>
#include <stdio.h>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <algorithm>
#include "ConsoleHook.h"
#include "setTransType.h"
#include "manualOverride.h"

const char* PLUGIN_VERSION = "0.9.5";

struct TransEntry
{
    std::string name;
    int fwd = 0;
    int rev = 0;
    int ret = 0;
    float first = 0.f;
    float last = 0.f;
    float final_drive = 0.f;
    std::string type;
    std::vector<std::string> trucks;
};

std::vector<TransEntry> g_transmissions;
std::string g_list_path;
std::string g_settingsPath;
FILE* g_log = nullptr;
scs_log_t g_game_log = nullptr;
scs_telemetry_init_params_v100_t* g_params = nullptr;

void log_line(const char* fmt, ...);

std::string trim(const std::string& s)
{
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

void load_trans_list()
{
    g_transmissions.clear();

    if (g_settingsPath.empty())
    {
        log_line("[TruckTransPlugin] Settings path not set");
        return;
    }

    g_list_path = g_settingsPath;

    std::ifstream file(g_list_path);
    if (!file.is_open())
    {
        log_line("[TruckTransPlugin] TruckTransPluginSettings.ini not found");
        return;
    }

    TransEntry current;
    bool in_block = false;
    std::string line;

    while (std::getline(file, line))
    {
        line = trim(line);
        if (line.empty() || line[0] == '#') continue;

        if (!in_block)
        {
            if (line.size() >= 2 && line.front() == '"' && line.back() == '"')
            {
                current = TransEntry();
                current.name = line.substr(1, line.size() - 2);
                in_block = true;
            }
        }
        else
        {
            if (line == "{") continue;
            if (line == "}")
            {
                g_transmissions.push_back(current);
                in_block = false;
                continue;
            }

            size_t colon = line.find(':');
            if (colon == std::string::npos) continue;

            std::string key = trim(line.substr(0, colon));
            std::string value = trim(line.substr(colon + 1));

            if (key == "fwd") current.fwd = std::stoi(value);
            else if (key == "rev") current.rev = std::stoi(value);
            else if (key == "ret") current.ret = std::stoi(value);
            else if (key == "first") current.first = std::stof(value);
            else if (key == "last") current.last = std::stof(value);
            else if (key == "final") current.final_drive = std::stof(value);
            else if (key == "type") current.type = value;
            else if (key == "trucks")
            {
                std::stringstream ss(value);
                std::string truck;
                while (std::getline(ss, truck, ';'))
                {
                    truck = trim(truck);
                    if (truck.size() >= 2 && truck.front() == '"' && truck.back() == '"')
                        truck = truck.substr(1, truck.size() - 2);
                    if (!truck.empty())
                        current.trucks.push_back(truck);
                }
            }
        }
    }

    log_line("[TruckTransPlugin] Reloaded %zu transmissions", g_transmissions.size());
}

bool vehicle_is_known(const std::string& truck_id)
{
    for (const auto& t : g_transmissions)
    {
        if (std::find(t.trucks.begin(), t.trucks.end(), truck_id) != t.trucks.end())
            return true;
    }
    return false;
}

const TransEntry* find_match_in_list(const std::vector<const TransEntry*>& candidates, int ret, float first, float last, float final_drive)
{
    const float tol = 0.02f;
    const TransEntry* exactRet = nullptr;
    const TransEntry* anyRetarder = nullptr;
    const TransEntry* noRetarder = nullptr;

    for (const auto* t : candidates)
    {
        if (std::abs(t->first - first) > tol || std::abs(t->last - last) > tol) continue;
        if (std::abs(t->final_drive - final_drive) > tol) continue;

        if (t->ret == ret)
            exactRet = t;
        else if (t->ret > 0 && ret > 0)
            anyRetarder = t;
        else if (t->ret == 0 && ret == 0)
            noRetarder = t;
    }

    if (exactRet) return exactRet;
    if (anyRetarder) return anyRetarder;
    if (noRetarder) return noRetarder;
    return nullptr;
}

const TransEntry* find_match(int fwd, int rev, int ret, float first, float last, float final_drive, const std::string& truck_id)
{
    bool known = vehicle_is_known(truck_id);

    std::vector<const TransEntry*> candidates;

    if (known)
    {
        for (const auto& t : g_transmissions)
        {
            if (std::find(t.trucks.begin(), t.trucks.end(), truck_id) != t.trucks.end())
                candidates.push_back(&t);
        }

        const TransEntry* match = find_match_in_list(candidates, ret, first, last, final_drive);
        if (match)
            return match;
    }

    candidates.clear();
    for (const auto& t : g_transmissions)
        candidates.push_back(&t);

    return find_match_in_list(candidates, ret, first, last, final_drive);
}

void append_truck_to_transmission(const std::string& truck_id, const TransEntry& match)
{
    std::ifstream in(g_list_path);
    if (!in.is_open()) return;

    std::stringstream buffer;
    std::string line;
    bool in_target = false;
    bool trucks_updated = false;

    while (std::getline(in, line))
    {
        std::string trimmed = trim(line);

        if (!in_target && trimmed.size() >= 2 && trimmed.front() == '"' && trimmed.back() == '"' &&
            trimmed.substr(1, trimmed.size() - 2) == match.name)
        {
            in_target = true;
        }

        if (in_target && trimmed.rfind("trucks:", 0) == 0)
        {
            if (trimmed.find(truck_id) == std::string::npos)
            {
                size_t quote = line.rfind('"');
                if (quote != std::string::npos)
                    line.insert(quote + 1, "; \"" + truck_id + "\"");
                else
                    line += "; \"" + truck_id + "\"";
                trucks_updated = true;
            }
        }

        if (in_target && trimmed == "}")
            in_target = false;

        buffer << line << "\n";
    }
    in.close();

    if (trucks_updated)
    {
        std::ofstream out(g_list_path);
        out << buffer.str();
        log_line("[TruckTransPlugin] Added truck ID %s to transmission %s", truck_id.c_str(), match.name.c_str());
    }
}

void add_unknown_transmission(const std::string& truck_id, int fwd, int rev, int ret, float first, float last, float final_drive)
{
    std::ofstream out(g_list_path, std::ios::app);
    if (!out.is_open()) return;

    out << "\n\"unknown\"\n{\n";
    out << "fwd: " << fwd << "\n";
    out << "rev: " << rev << "\n";
    out << "ret: " << ret << "\n";
    out << "first: " << first << "\n";
    out << "last: " << last << "\n";
    out << "final: " << final_drive << "\n";
    out << "type: unknown\n";
    out << "trucks: \"" << truck_id << "\"\n";
    out << "}\n";
    out.close();

    log_line("[TruckTransPlugin] Added unknown transmission for %s", truck_id.c_str());
}

void log_line(const char* fmt, ...)
{
    char buf[1024];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (g_log)
    {
        fprintf(g_log, "%s\n", buf);
        fflush(g_log);
    }

    if (g_game_log)
        g_game_log(SCS_LOG_TYPE_message, buf);
}

SCSAPI_VOID telemetry_frame_start(const scs_event_t event, const void* const event_info, const scs_context_t context)
{
    CheckManualOverrideHotkey();
}

SCSAPI_VOID telemetry_configuration(const scs_event_t event, const void* const event_info, const scs_context_t context)
{
    const scs_telemetry_configuration_t* info = static_cast<const scs_telemetry_configuration_t*>(event_info);
    if (!info || std::string(info->id) != "truck") return;

    load_trans_list();

    std::string truck_id, truck_name;
    int fwd = 0, rev = 0, retarder_steps = 0;
    float final_drive = 0.f;
    std::vector<float> forward_ratios;

    for (const scs_named_value_t* attr = info->attributes; attr->name; ++attr)
    {
        std::string name(attr->name);

        if (name == "id")
            truck_id = attr->value.value_string.value;
        else if (name == "name")
            truck_name = attr->value.value_string.value;
        else if (name == "gears.forward")
            fwd = attr->value.value_s32.value;
        else if (name == "gears.reverse")
            rev = attr->value.value_s32.value;
        else if (name == "retarder.steps")
            retarder_steps = attr->value.value_s32.value;
        else if (name == "differential.ratio")
            final_drive = attr->value.value_float.value;
        else if (name.rfind("forward.ratio", 0) == 0)
        {
            if (attr->value.type == SCS_VALUE_TYPE_float)
                forward_ratios.push_back(attr->value.value_float.value);
        }
    }

    float first = 0.f, last = 0.f;
    if (!forward_ratios.empty())
    {
        first = forward_ratios.front();
        last = forward_ratios.back();
    }

    int ret = retarder_steps;

    if (truck_id.empty())
    {
        log_line("[TruckTransPlugin] Truck detected: (empty)");
        return;
    }

    log_line("[TruckTransPlugin] Truck loaded: %s", truck_id.c_str());
    log_line("[TruckTransPlugin] Gear data: F=%d R=%d Diff=%.3f Retarder=%d First=%.3f Last=%.3f",
        fwd, rev, final_drive, ret, first, last);

    const TransEntry* match = find_match(fwd, rev, ret, first, last, final_drive, truck_id);

    if (match)
    {
        log_line("[TruckTransPlugin] Matched transmission: %s (%s)", match->name.c_str(), match->type.c_str());

        bool already_listed = std::find(match->trucks.begin(), match->trucks.end(), truck_id) != match->trucks.end();
        if (!already_listed)
            append_truck_to_transmission(truck_id, *match);

        if (match->type == "manual" || match->type == "auto")
            EnsureCorrectTransmission(match->type);
    }
    else
    {
        log_line("[TruckTransPlugin] Unknown transmission, check TruckTransPluginSettings.ini for new entries");
        add_unknown_transmission(truck_id, fwd, rev, ret, first, last, final_drive);
    }
}

SCSAPI_RESULT scs_telemetry_init(const scs_u32_t version, const scs_telemetry_init_params_t* const params)
{
    if (version != SCS_TELEMETRY_VERSION_1_00 && version != SCS_TELEMETRY_VERSION_1_01)
        return SCS_RESULT_unsupported;

    g_params = static_cast<scs_telemetry_init_params_v100_t*>(const_cast<scs_telemetry_init_params_t*>(params));
    g_game_log = g_params->common.log;

    char path[MAX_PATH];
    GetModuleFileNameA(GetModuleHandle(NULL), path, MAX_PATH);
    std::string dir(path);
    size_t pos = dir.find_last_of("\\/");
    if (pos != std::string::npos) dir = dir.substr(0, pos + 1);

    std::string logpath = dir + "plugins\\debug-log.txt";
    g_log = fopen(logpath.c_str(), "w");

    g_settingsPath = dir + "plugins\\TruckTransPluginSettings.ini";

    log_line("[TruckTransPlugin] TruckTransmissionSwitch %s loaded", PLUGIN_VERSION);

    if (ConsoleHook::Get().Install())
        log_line("[TruckTransPlugin] ConsoleHook installed successfully");
    else
        log_line("[TruckTransPlugin] ConsoleHook failed to install");

    InitManualOverride();

    g_params->register_for_event(SCS_TELEMETRY_EVENT_configuration, telemetry_configuration, nullptr);
    g_params->register_for_event(SCS_TELEMETRY_EVENT_frame_start, telemetry_frame_start, nullptr);
    load_trans_list();

    return SCS_RESULT_ok;
}

SCSAPI_VOID scs_telemetry_shutdown(void)
{
    log_line("[TruckTransPlugin] TruckTransmissionSwitch unloaded");
    if (g_log)
    {
        fclose(g_log);
        g_log = nullptr;
    }
}
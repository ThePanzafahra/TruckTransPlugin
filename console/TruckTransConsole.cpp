#include <iostream>
#include <fstream>
#include <string>
#include <thread>
#include <chrono>
#include <windows.h>
#include <tlhelp32.h>

std::string get_exe_directory()
{
    char path[MAX_PATH];
    GetModuleFileNameA(NULL, path, MAX_PATH);
    std::string full(path);
    size_t pos = full.find_last_of("\\/");
    return (pos == std::string::npos) ? "" : full.substr(0, pos + 1);
}

bool is_process_running(const std::wstring& processName)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W entry;
    entry.dwSize = sizeof(entry);

    if (Process32FirstW(snapshot, &entry))
    {
        do
        {
            if (processName == entry.szExeFile)
            {
                CloseHandle(snapshot);
                return true;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return false;
}

std::string format_time(std::chrono::seconds elapsed)
{
    int total = static_cast<int>(elapsed.count());
    int minutes = total / 60;
    int seconds = total % 60;
    char buf[16];
    snprintf(buf, sizeof(buf), "[%02d:%02d]", minutes, seconds);
    return buf;
}

int main()
{
    std::string dir = get_exe_directory();
    std::string log_path = dir + "debug-log.txt";

    std::cout << "Waiting for eurotrucks2.exe...\n";

    while (!is_process_running(L"eurotrucks2.exe"))
    {
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    auto start_time = std::chrono::steady_clock::now();
    std::cout << "eurotrucks2.exe detected. Timer started.\n\n";

    std::streampos last_pos = 0;

    while (true)
    {
        if (!is_process_running(L"eurotrucks2.exe"))
        {
            std::cout << "\neurotrucks2.exe closed. Exiting.\n";
            break;
        }

        std::ifstream file(log_path, std::ios::binary);
        if (file)
        {
            file.seekg(0, std::ios::end);
            std::streampos size = file.tellg();

            if (size > last_pos)
            {
                file.clear();
                file.seekg(last_pos);
                std::string line;
                while (std::getline(file, line))
                {
                    // Remove possible trailing \r
                    if (!line.empty() && line.back() == '\r')
                        line.pop_back();

                    auto now = std::chrono::steady_clock::now();
                    auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - start_time);
                    std::cout << format_time(elapsed) << " " << line << std::endl;
                }
                last_pos = file.tellg();
                if (last_pos == -1) last_pos = size; // safety
            }
            file.close();
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(300));
    }

    std::cout << "Press Enter to exit...";
    std::cin.get();
    return 0;
}
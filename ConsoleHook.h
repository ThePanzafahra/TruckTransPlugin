#pragma once
#include <string>
#include <vector>
#include <cstdint>

class ConsoleHook
{
public:
    static ConsoleHook& Get();
    bool Install();
    bool Execute(const std::string& command);

private:
    using ExecuteCommandFn = bool (*)(const char**, int);
    ExecuteCommandFn m_ExecuteGameCommand = nullptr;

    std::vector<uintptr_t> FindAllExactStrings(const char* str);
    std::vector<uintptr_t> FindXrefsToAddresses(const std::vector<uintptr_t>& targets);
    bool HasContextSignature(uintptr_t xref, size_t range);
    uintptr_t BacktrackToFunctionStart(uintptr_t address);
};
#ifndef CODEGEN_H
#define CODEGEN_H

#include "semantic.h"
#include <string>
#include <vector>

class TargetCodeGenerator {
private:
    std::vector<SymbolEntry> symTable;

    std::string mapCituTypeToNative(const std::string& cituType) const;
    bool isTemporary(const std::string& token) const;
    bool isNumber(const std::string& token) const;

public:
    TargetCodeGenerator(const std::vector<SymbolEntry>& symbols);

    // 1. Generates human-readable x86-64 Assembly (Intel syntax) -> output_target.s
    std::vector<std::string> generateX86Assembly(const std::vector<std::string>& optTAC) const;

    // 2. Generates linkable low-level C-IR target code -> output_target.cpp
    std::vector<std::string> generateLinkableTargetCode(const std::vector<std::string>& optTAC) const;
};

void writeLinesToFile(const std::vector<std::string>& lines, const std::string& filename);
void assembleAndLinkExecutable(const std::string& targetCppFile, const std::string& outputExeName);

#endif 
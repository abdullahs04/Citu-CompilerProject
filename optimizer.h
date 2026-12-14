#ifndef OPTIMIZER_H
#define OPTIMIZER_H

#include <string>
#include <vector>

class TACOptimizer {
private:
    bool isIntegerLiteral(const std::string& s) const;
    std::string foldConstants(const std::string& line) const;
    std::string applyStrengthReduction(const std::string& line) const;
    std::vector<std::string> propagateTemporaries(const std::vector<std::string>& lines) const;
    std::vector<std::string> eliminateDeadTemps(const std::vector<std::string>& lines) const;

public:
    std::vector<std::string> optimize(const std::vector<std::string>& rawTAC) const;
};

std::vector<std::string> runTACOptimizer(const std::vector<std::string>& rawTAC);

#endif
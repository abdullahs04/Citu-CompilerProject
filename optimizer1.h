#ifndef OPTIMIZER1_H
#define OPTIMIZER1_H

#include <string>
#include <vector>

class Optimizer1 {
private:
    bool isIntegerLiteral(const std::string& s) const;
    std::string foldConstants(const std::string& line) const;
    std::string simplifyAlgebraAndStrength(const std::string& line) const;
    std::vector<std::string> propagateTemporaries(const std::vector<std::string>& lines) const;

public:
    std::vector<std::string> optimize(const std::vector<std::string>& rawTAC) const;
};

std::vector<std::string> runOptimizer1(const std::vector<std::string>& rawTAC);

#endif 
#ifndef OPTIMIZER2_H
#define OPTIMIZER2_H

#include <string>
#include <vector>

class Optimizer2 {
private:
    bool containsIdentifier(const std::string& text, const std::string& id) const;
    std::vector<std::string> simplifyConstantBranches(const std::vector<std::string>& lines) const;
    std::vector<std::string> removeUnreachableCode(const std::vector<std::string>& lines) const;
    std::vector<std::string> removeDeadAssignments(const std::vector<std::string>& lines) const;
    std::vector<std::string> removeUnusedLabels(const std::vector<std::string>& lines) const;

public:
    std::vector<std::string> optimize(const std::vector<std::string>& tacLines) const;
};

std::vector<std::string> runOptimizer2(const std::vector<std::string>& tacLines);

#endif // OPTIMIZER2_H
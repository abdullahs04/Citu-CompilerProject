#include "optimizer2.h"
#include <sstream>
#include <cctype>
#include <unordered_set>

using namespace std;

bool Optimizer2::containsIdentifier(const string& text, const string& id) const {
    size_t pos = 0;
    while ((pos = text.find(id, pos)) != string::npos) {
        bool leftOk = (pos == 0 || (!isalnum(text[pos - 1]) && text[pos - 1] != '_'));
        bool rightOk = (pos + id.size() >= text.size() || (!isalnum(text[pos + id.size()]) && text[pos + id.size()] != '_'));
        if (leftOk && rightOk) return true;
        pos += id.size();
    }
    return false;
}

// 1. Constant Branch Folding:
//    "ifFalse 0 goto L1" -> "goto L1" (always jumps)
//    "ifFalse 1 goto L1" -> removed (never jumps)
vector<string> Optimizer2::simplifyConstantBranches(const vector<string>& lines) const {
    vector<string> result;
    for (const auto& line : lines) {
        istringstream iss(line);
        string kw, cond, gotoKw, label;
        if (iss >> kw >> cond >> gotoKw >> label) {
            if (kw == "ifFalse" && gotoKw == "goto") {
                if (cond == "0") {
                    result.push_back("goto " + label);
                    continue;
                }
                if (cond == "1") {
                    continue; // Branch is never taken; drop instruction
                }
            }
        }
        result.push_back(line);
    }
    return result;
}

// 2. Unreachable Code Elimination:
//    Drops any statements after an unconditional "goto Lx" until the next label "Ly:"
vector<string> Optimizer2::removeUnreachableCode(const vector<string>& lines) const {
    vector<string> result;
    bool unreachable = false;

    for (const auto& line : lines) {
        if (line.empty()) continue;

        // A label can be jumped to from elsewhere, so reachability resumes
        if (line.back() == ':') {
            unreachable = false;
            result.push_back(line);
            continue;
        }

        if (unreachable) {
            continue; // Dead unreachable instruction after goto
        }

        result.push_back(line);

        if (line.rfind("goto ", 0) == 0) {
            unreachable = true;
        }
    }
    return result;
}

// 3. Dead Assignment & Unused Variable/Temp Elimination:
//    Removes "x = expr" or "t0 = expr" if 'x'/'t0' is never read on the RHS of any instruction
vector<string> Optimizer2::removeDeadAssignments(const vector<string>& lines) const {
    vector<string> current = lines;
    bool changed = true;

    while (changed) {
        changed = false;
        vector<string> nextPass;

        for (size_t i = 0; i < current.size(); ++i) {
            const string& line = current[i];

            // Keep labels, declarations, prints, jumps, and array element writes (a[t1] = ...)
            if (line.back() == ':' || line.rfind("DECLARE ", 0) == 0 ||
                line.rfind("PRINT ", 0) == 0 || line.rfind("goto ", 0) == 0 ||
                line.rfind("ifFalse ", 0) == 0) {
                nextPass.push_back(line);
                continue;
            }

            size_t eqPos = line.find(" = ");
            if (eqPos != string::npos) {
                string lhs = line.substr(0, eqPos);
                // Do not delete array memory stores like "a[t1] = 0"
                if (lhs.find('[') != string::npos) {
                    nextPass.push_back(line);
                    continue;
                }

                // Check if 'lhs' is read anywhere in the program
                bool isUsed = false;
                for (size_t j = 0; j < current.size(); ++j) {
                    const string& other = current[j];
                    if (i == j) {
                        // Self-read check on RHS (e.g., i = i + 1) does not count as an external read
                        continue;
                    }

                    size_t otherEq = other.find(" = ");
                    if (otherEq != string::npos) {
                        string otherLhs = other.substr(0, otherEq);
                        string otherRhs = other.substr(otherEq + 3);
                        // Used if read on RHS, or used inside an array index on LHS (e.g., a[i] = 0)
                        if (containsIdentifier(otherRhs, lhs) ||
                            (otherLhs.find('[') != string::npos && containsIdentifier(otherLhs, lhs))) {
                            isUsed = true;
                            break;
                        }
                    } else {
                        // Used in PRINT, ifFalse, etc.
                        if (containsIdentifier(other, lhs)) {
                            isUsed = true;
                            break;
                        }
                    }
                }

                if (!isUsed) {
                    changed = true; // Drop dead assignment
                    continue;
                }
            }

            nextPass.push_back(line);
        }

        current = nextPass;
    }

    return current;
}

// 4. Unused Label Cleanup: removes labels that no goto/ifFalse targets
vector<string> Optimizer2::removeUnusedLabels(const vector<string>& lines) const {
    unordered_set<string> referencedLabels;
    for (const auto& line : lines) {
        size_t gotoPos = line.find("goto ");
        if (gotoPos != string::npos) {
            string target = line.substr(gotoPos + 5);
            referencedLabels.insert(target);
        }
    }

    vector<string> result;
    for (const auto& line : lines) {
        if (!line.empty() && line.back() == ':') {
            string labelName = line.substr(0, line.size() - 1);
            if (referencedLabels.find(labelName) == referencedLabels.end()) {
                continue; // Drop unreferenced label
            }
        }
        result.push_back(line);
    }
    return result;
}

vector<string> Optimizer2::optimize(const vector<string>& tacLines) const {
    vector<string> step1 = simplifyConstantBranches(tacLines);
    vector<string> step2 = removeUnreachableCode(step1);
    vector<string> step3 = removeDeadAssignments(step2);
    vector<string> step4 = removeUnusedLabels(step3);
    return step4;
}

vector<string> runOptimizer2(const vector<string>& tacLines) {
    Optimizer2 opt2;
    return opt2.optimize(tacLines);
}
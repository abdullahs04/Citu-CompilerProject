#include "optimizer.h"
#include <sstream>
#include <cctype>
#include <unordered_set>

using namespace std;

bool TACOptimizer::isIntegerLiteral(const string& s) const {
    if (s.empty()) return false;
    size_t start = (s[0] == '-') ? 1 : 0;
    if (start == s.size()) return false;
    for (size_t i = start; i < s.size(); ++i) {
        if (!isdigit(s[i])) return false;
    }
    return true;
}

// 1. Constant Folding: e.g., "t0 = 2 + 3" -> "t0 = 5"
string TACOptimizer::foldConstants(const string& line) const {
    istringstream iss(line);
    string lhs, eq, op1, op, op2;
    if (!(iss >> lhs >> eq >> op1 >> op >> op2)) return line;
    string extra;
    if (iss >> extra) return line; // Not a simple 3-address binary instruction

    if (eq == "=" && isIntegerLiteral(op1) && isIntegerLiteral(op2)) {
        long long a = stoll(op1);
        long long b = stoll(op2);
        long long res = 0;
        if (op == "+") res = a + b;
        else if (op == "-") res = a - b;
        else if (op == "*") res = a * b;
        else if (op == "/" && b != 0) res = a / b;
        else if (op == "==") res = (a == b) ? 1 : 0;
        else if (op == "!=") res = (a != b) ? 1 : 0;
        else if (op == "<") res = (a < b) ? 1 : 0;
        else if (op == ">") res = (a > b) ? 1 : 0;
        else if (op == "<=") res = (a <= b) ? 1 : 0;
        else if (op == ">=") res = (a >= b) ? 1 : 0;
        else return line;

        return lhs + " = " + to_string(res);
    }
    return line;
}

// 2. Strength Reduction: e.g., "t1 = i * 2" -> "t1 = i << 1", "t1 = i * 4" -> "t1 = i << 2"
string TACOptimizer::applyStrengthReduction(const string& line) const {
    istringstream iss(line);
    string lhs, eq, op1, op, op2;
    if (!(iss >> lhs >> eq >> op1 >> op >> op2)) return line;
    string extra;
    if (iss >> extra) return line;

    if (eq == "=" && op == "*") {
        if (op2 == "2") return lhs + " = " + op1 + " << 1";
        if (op2 == "4") return lhs + " = " + op1 + " << 2";
        if (op2 == "8") return lhs + " = " + op1 + " << 3";
        if (op2 == "1") return lhs + " = " + op1;
        if (op2 == "0") return lhs + " = 0";
    }
    if (eq == "=" && op == "+") {
        if (op2 == "0") return lhs + " = " + op1;
    }
    return line;
}

// 3. Copy & Single-Use Temporary Propagation:
// Collapses pairs like:
//   t1 = i + 1
//   i = t1
// into:
//   i = i + 1
vector<string> TACOptimizer::propagateTemporaries(const vector<string>& lines) const {
    vector<string> result;
    for (size_t idx = 0; idx < lines.size(); ++idx) {
        if (idx + 1 < lines.size()) {
            // Check if current line defines a temporary "tX = <expr>"
            istringstream currStream(lines[idx]);
            string tempVar, eq1;
            currStream >> tempVar >> eq1;

            if (!tempVar.empty() && tempVar[0] == 't' && isdigit(tempVar[1]) && eq1 == "=") {
                string rhsExpr;
                getline(currStream, rhsExpr);
                if (!rhsExpr.empty() && rhsExpr[0] == ' ') rhsExpr.erase(0, 1);

                // Check if next line is "target = tX"
                istringstream nextStream(lines[idx + 1]);
                string targetVar, eq2, rhsNext, extra;
                if ((nextStream >> targetVar >> eq2 >> rhsNext) && !(nextStream >> extra)) {
                    if (eq2 == "=" && rhsNext == tempVar) {
                        // Ensure tempVar is not used anywhere else in the program
                        int useCount = 0;
                        for (const auto& l : lines) {
                            size_t pos = 0;
                            while ((pos = l.find(tempVar, pos)) != string::npos) {
                                bool leftOk = (pos == 0 || !isalnum(l[pos - 1]));
                                bool rightOk = (pos + tempVar.size() >= l.size() || !isalnum(l[pos + tempVar.size()]));
                                if (leftOk && rightOk) useCount++;
                                pos += tempVar.size();
                            }
                        }
                        if (useCount == 2) { // 1 definition + 1 immediate copy
                            result.push_back(targetVar + " = " + rhsExpr);
                            idx++; // Skip next instruction
                            continue;
                        }
                    }
                }
            }
        }
        result.push_back(lines[idx]);
    }
    return result;
}

// 4. Dead Temporary Elimination: removes unused "tX = ..." instructions
vector<string> TACOptimizer::eliminateDeadTemps(const vector<string>& lines) const {
    vector<string> cleaned;
    for (size_t i = 0; i < lines.size(); ++i) {
        istringstream iss(lines[i]);
        string lhs, eq;
        iss >> lhs >> eq;
        if (!lhs.empty() && lhs[0] == 't' && lhs.size() > 1 && isdigit(lhs[1]) && eq == "=") {
            bool usedElsewhere = false;
            for (size_t j = 0; j < lines.size(); ++j) {
                if (i == j) continue;
                size_t pos = 0;
                while ((pos = lines[j].find(lhs, pos)) != string::npos) {
                    bool leftOk = (pos == 0 || !isalnum(lines[j][pos - 1]));
                    bool rightOk = (pos + lhs.size() >= lines[j].size() || !isalnum(lines[j][pos + lhs.size()]));
                    if (leftOk && rightOk) {
                        usedElsewhere = true;
                        break;
                    }
                    pos += lhs.size();
                }
                if (usedElsewhere) break;
            }
            if (!usedElsewhere) continue; // Drop dead temporary assignment
        }
        cleaned.push_back(lines[i]);
    }
    return cleaned;
}

vector<string> TACOptimizer::optimize(const vector<string>& rawTAC) const {
    vector<string> pass1;
    pass1.reserve(rawTAC.size());

    for (const auto& line : rawTAC) {
        string folded = foldConstants(line);
        string reduced = applyStrengthReduction(folded);
        pass1.push_back(reduced);
    }

    vector<string> pass2 = propagateTemporaries(pass1);
    vector<string> pass3 = eliminateDeadTemps(pass2);
    return pass3;
}

vector<string> runTACOptimizer(const vector<string>& rawTAC) {
    TACOptimizer opt;
    return opt.optimize(rawTAC);
}
#include "optimizer1.h"
#include <sstream>
#include <cctype>

using namespace std;

bool Optimizer1::isIntegerLiteral(const string& s) const {
    if (s.empty()) return false;
    size_t start = (s[0] == '-') ? 1 : 0;
    if (start == s.size()) return false;
    for (size_t i = start; i < s.size(); ++i) {
        if (!isdigit(s[i])) return false;
    }
    return true;
}

// 1. Constant Folding: evaluates constant arithmetic & comparisons at compile time
string Optimizer1::foldConstants(const string& line) const {
    istringstream iss(line);
    string lhs, eq, op1, op, op2, extra;
    if (!(iss >> lhs >> eq >> op1 >> op >> op2) || (iss >> extra)) return line;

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

// 2. Algebraic Identities & Strength Reduction
string Optimizer1::simplifyAlgebraAndStrength(const string& line) const {
    istringstream iss(line);
    string lhs, eq, op1, op, op2, extra;
    if (!(iss >> lhs >> eq >> op1 >> op >> op2) || (iss >> extra)) return line;

    if (eq != "=") return line;

    if (op == "+") {
        if (op2 == "0") return lhs + " = " + op1;
        if (op1 == "0") return lhs + " = " + op2;
    } else if (op == "-") {
        if (op2 == "0") return lhs + " = " + op1;
        if (op1 == op2) return lhs + " = 0";
    } else if (op == "*") {
        if (op2 == "0" || op1 == "0") return lhs + " = 0";
        if (op2 == "1") return lhs + " = " + op1;
        if (op1 == "1") return lhs + " = " + op2;
        if (op2 == "2") return lhs + " = " + op1 + " << 1";
        if (op2 == "4") return lhs + " = " + op1 + " << 2";
        if (op2 == "8") return lhs + " = " + op1 + " << 3";
    } else if (op == "/") {
        if (op2 == "1") return lhs + " = " + op1;
        if (op1 == "0" && op2 != "0") return lhs + " = 0";
    }
    return line;
}

// 3. Single-Use Temporary Propagation: collapses "t1 = a + b; x = t1" -> "x = a + b"
vector<string> Optimizer1::propagateTemporaries(const vector<string>& lines) const {
    vector<string> result;
    for (size_t idx = 0; idx < lines.size(); ++idx) {
        if (idx + 1 < lines.size()) {
            istringstream currStream(lines[idx]);
            string tempVar, eq1;
            currStream >> tempVar >> eq1;

            if (tempVar.size() > 1 && tempVar[0] == 't' && isdigit(tempVar[1]) && eq1 == "=") {
                string rhsExpr;
                getline(currStream, rhsExpr);
                if (!rhsExpr.empty() && rhsExpr[0] == ' ') rhsExpr.erase(0, 1);

                istringstream nextStream(lines[idx + 1]);
                string targetVar, eq2, rhsNext, extra;
                if ((nextStream >> targetVar >> eq2 >> rhsNext) && !(nextStream >> extra)) {
                    if (eq2 == "=" && rhsNext == tempVar) {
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
                        if (useCount == 2) {
                            result.push_back(targetVar + " = " + rhsExpr);
                            idx++;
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

vector<string> Optimizer1::optimize(const vector<string>& rawTAC) const {
    vector<string> pass1;
    pass1.reserve(rawTAC.size());
    for (const auto& line : rawTAC) {
        string folded = foldConstants(line);
        string simplified = simplifyAlgebraAndStrength(folded);
        pass1.push_back(simplified);
    }
    return propagateTemporaries(pass1);
}

vector<string> runOptimizer1(const vector<string>& rawTAC) {
    Optimizer1 opt1;
    return opt1.optimize(rawTAC);
}
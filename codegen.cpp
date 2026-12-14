#include "codegen.h"
#include <fstream>
#include <sstream>
#include <unordered_set>
#include <cctype>
#include <cstdlib>
#include <stdexcept>

using namespace std;

TargetCodeGenerator::TargetCodeGenerator(const vector<SymbolEntry>& symbols)
    : symTable(symbols) {}

string TargetCodeGenerator::mapCituTypeToNative(const string& cituType) const {
    if (cituType == "int16") return "short";
    if (cituType == "uint16") return "unsigned short";
    if (cituType == "int32") return "int";
    if (cituType == "uint32") return "unsigned int";
    if (cituType == "float") return "float";
    if (cituType == "char") return "char";
    return "int";
}

bool TargetCodeGenerator::isTemporary(const string& token) const {
    if (token.size() < 2 || token[0] != 't') return false;
    for (size_t i = 1; i < token.size(); ++i) {
        if (!isdigit(token[i])) return false;
    }
    return true;
}

bool TargetCodeGenerator::isNumber(const string& token) const {
    if (token.empty()) return false;
    size_t start = (token[0] == '-') ? 1 : 0;
    if (start == token.size()) return false;
    bool hasDot = false;
    for (size_t i = start; i < token.size(); ++i) {
        if (token[i] == '.' && !hasDot) { hasDot = true; continue; }
        if (!isdigit(token[i])) return false;
    }
    return true;
}

// =========================================================================
// 1. x86-64 Assembly Generator (Intel Syntax) from Optimized TAC
// =========================================================================
vector<string> TargetCodeGenerator::generateX86Assembly(const vector<string>& optTAC) const {
    vector<string> asmLines;
    asmLines.push_back(".intel_syntax noprefix");
    asmLines.push_back(".extern printf");
    asmLines.push_back("");
    asmLines.push_back(".section .rdata,\"dr\"");
    asmLines.push_back("fmt_int:");
    asmLines.push_back("    .ascii \"%d\\12\\0\"");
    asmLines.push_back("");
    asmLines.push_back(".section .bss");

    // Allocate global/static symbols & arrays in .bss
    for (const auto& sym : symTable) {
        int elemBytes = 4;
        if (sym.dataType == "char") elemBytes = 1;
        else if (sym.dataType == "int16" || sym.dataType == "uint16") elemBytes = 2;
        int totalBytes = sym.isArray ? (sym.arraySize * elemBytes) : elemBytes;
        asmLines.push_back("    .lcomm " + sym.name + ", " + to_string(totalBytes));
    }

    // Collect temporary variables (t0, t1...) and allocate 4 bytes each in .bss
    unordered_set<string> temps;
    for (const auto& line : optTAC) {
        istringstream iss(line);
        string tok;
        while (iss >> tok) {
            if (isTemporary(tok) && temps.find(tok) == temps.end()) {
                temps.insert(tok);
                asmLines.push_back("    .lcomm " + tok + ", 4");
            }
        }
    }

    asmLines.push_back("");
    asmLines.push_back(".section .text");
    asmLines.push_back(".globl main");
    asmLines.push_back("main:");
    asmLines.push_back("    push rbp");
    asmLines.push_back("    mov rbp, rsp");
    asmLines.push_back("    sub rsp, 32");

    for (const auto& line : optTAC) {
        if (line.empty()) continue;

        // Labels (L0:, L1:)
        if (line.back() == ':') {
            asmLines.push_back(line);
            continue;
        }

        // Skip DECLARE (already emitted in .bss)
        if (line.rfind("DECLARE ", 0) == 0) {
            continue;
        }

        // Unconditional jump: goto L0
        if (line.rfind("goto ", 0) == 0) {
            string label = line.substr(5);
            asmLines.push_back("    jmp " + label);
            continue;
        }

        // Conditional jump: ifFalse t0 goto L1
        if (line.rfind("ifFalse ", 0) == 0) {
            istringstream iss(line);
            string kw, cond, gotoKw, label;
            iss >> kw >> cond >> gotoKw >> label;
            asmLines.push_back("    mov eax, DWORD PTR " + cond + "[rip]");
            asmLines.push_back("    cmp eax, 0");
            asmLines.push_back("    je " + label);
            continue;
        }

        // Print instruction: PRINT x
        if (line.rfind("PRINT ", 0) == 0) {
            string val = line.substr(6);
            if (isNumber(val)) {
                asmLines.push_back("    mov edx, " + val);
            } else {
                asmLines.push_back("    mov edx, DWORD PTR " + val + "[rip]");
            }
            asmLines.push_back("    lea rcx, fmt_int[rip]");
            asmLines.push_back("    call printf");
            continue;
        }

        // Assignment & Binary Operations
        size_t eqPos = line.find(" = ");
        if (eqPos != string::npos) {
            string lhs = line.substr(0, eqPos);
            string rhs = line.substr(eqPos + 3);

            // Array Store: a[t1] = rhs
            size_t lbrack = lhs.find('[');
            if (lbrack != string::npos) {
                string arrName = lhs.substr(0, lbrack);
                string idxReg = lhs.substr(lbrack + 1, lhs.size() - lbrack - 2);
                asmLines.push_back("    movsxd rcx, DWORD PTR " + idxReg + "[rip]");
                asmLines.push_back("    lea rdx, " + arrName + "[rip]");
                if (isNumber(rhs)) {
                    asmLines.push_back("    mov DWORD PTR [rdx + rcx], " + rhs);
                } else {
                    asmLines.push_back("    mov eax, DWORD PTR " + rhs + "[rip]");
                    asmLines.push_back("    mov DWORD PTR [rdx + rcx], eax");
                }
                continue;
            }

            // Array Load: t2 = a[t1]
            size_t rhsBrack = rhs.find('[');
            if (rhsBrack != string::npos) {
                string arrName = rhs.substr(0, rhsBrack);
                string idxReg = rhs.substr(rhsBrack + 1, rhs.size() - rhsBrack - 2);
                asmLines.push_back("    movsxd rcx, DWORD PTR " + idxReg + "[rip]");
                asmLines.push_back("    lea rdx, " + arrName + "[rip]");
                asmLines.push_back("    mov eax, DWORD PTR [rdx + rcx]");
                asmLines.push_back("    mov DWORD PTR " + lhs + "[rip], eax");
                continue;
            }

            // Binary operation: lhs = op1 op op2
            istringstream rhsStream(rhs);
            string op1, op, op2;
            if (rhsStream >> op1 >> op >> op2) {
                if (isNumber(op1)) asmLines.push_back("    mov eax, " + op1);
                else asmLines.push_back("    mov eax, DWORD PTR " + op1 + "[rip]");

                string operand2 = isNumber(op2) ? op2 : ("DWORD PTR " + op2 + "[rip]");

                if (op == "+") asmLines.push_back("    add eax, " + operand2);
                else if (op == "-") asmLines.push_back("    sub eax, " + operand2);
                else if (op == "*") asmLines.push_back("    imul eax, " + operand2);
                else if (op == "<<") asmLines.push_back("    shl eax, " + op2);
                else if (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=") {
                    asmLines.push_back("    cmp eax, " + operand2);
                    if (op == "==") asmLines.push_back("    sete al");
                    else if (op == "!=") asmLines.push_back("    setne al");
                    else if (op == "<") asmLines.push_back("    setl al");
                    else if (op == ">") asmLines.push_back("    setg al");
                    else if (op == "<=") asmLines.push_back("    setle al");
                    else if (op == ">=") asmLines.push_back("    setge al");
                    asmLines.push_back("    movzx eax, al");
                }
                asmLines.push_back("    mov DWORD PTR " + lhs + "[rip], eax");
            } else {
                // Simple Copy: lhs = rhs
                if (isNumber(rhs)) {
                    asmLines.push_back("    mov DWORD PTR " + lhs + "[rip], " + rhs);
                } else {
                    asmLines.push_back("    mov eax, DWORD PTR " + rhs + "[rip]");
                    asmLines.push_back("    mov DWORD PTR " + lhs + "[rip], eax");
                }
            }
        }
    }

    asmLines.push_back("    xor eax, eax");
    asmLines.push_back("    add rsp, 32");
    asmLines.push_back("    pop rbp");
    asmLines.push_back("    ret");
    return asmLines;
}

// =========================================================================
// 2. Linkable Low-Level Target Code (Preserves Optimized TAC Labels & Shifts)
// =========================================================================
vector<string> TargetCodeGenerator::generateLinkableTargetCode(const vector<string>& optTAC) const {
    vector<string> code;
    code.push_back("#include <iostream>");
    code.push_back("#include <cstring>");
    code.push_back("using namespace std;");
    code.push_back("");
    code.push_back("int main() {");

    // Declare all variables from Symbol Table (zero-initialized)
    for (const auto& sym : symTable) {
        string nativeType = mapCituTypeToNative(sym.dataType);
        if (sym.isArray) {
            code.push_back("    " + nativeType + " " + sym.name + "[" + to_string(sym.arraySize) + "] = {0};");
        } else {
            code.push_back("    " + nativeType + " " + sym.name + " = 0;");
        }
    }

    // Declare TAC temporary registers (t0, t1, ...)
    unordered_set<string> declaredTemps;
    for (const auto& line : optTAC) {
        istringstream iss(line);
        string tok;
        while (iss >> tok) {
            if (isTemporary(tok) && declaredTemps.find(tok) == declaredTemps.end()) {
                declaredTemps.insert(tok);
                code.push_back("    long long " + tok + " = 0;");
            }
        }
    }
    code.push_back("");

    // Translate Optimized TAC instructions into executable target statements
    for (const auto& line : optTAC) {
        if (line.empty()) continue;

        if (line.back() == ':') {
            code.push_back(line + " ;"); // Label followed by empty statement so end-of-block labels compile cleanly
            continue;
        }

        if (line.rfind("DECLARE ", 0) == 0) continue;

        if (line.rfind("goto ", 0) == 0) {
            code.push_back("    " + line + ";");
            continue;
        }

        if (line.rfind("ifFalse ", 0) == 0) {
            istringstream iss(line);
            string kw, cond, gotoKw, label;
            iss >> kw >> cond >> gotoKw >> label;
            code.push_back("    if (!(" + cond + ")) goto " + label + ";");
            continue;
        }

        if (line.rfind("PRINT ", 0) == 0) {
            string val = line.substr(6);
            code.push_back("    cout << " + val + " << endl;");
            continue;
        }

        // Byte-offset array indexing translation: a[t1] -> *(short*)((char*)a + t1)
        size_t eqPos = line.find(" = ");
        if (eqPos != string::npos) {
            string lhs = line.substr(0, eqPos);
            string rhs = line.substr(eqPos + 3);

            // Check array write: a[t1] = val
            size_t lbrack = lhs.find('[');
            if (lbrack != string::npos) {
                string arrName = lhs.substr(0, lbrack);
                string byteOffset = lhs.substr(lbrack + 1, lhs.size() - lbrack - 2);
                string elemType = "int";
                for (const auto& s : symTable) {
                    if (s.name == arrName) elemType = mapCituTypeToNative(s.dataType);
                }
                code.push_back("    *(" + elemType + "*)((char*)" + arrName + " + " + byteOffset + ") = " + rhs + ";");
                continue;
            }

            // Check array read: t2 = a[t1]
            size_t rbrack = rhs.find('[');
            if (rbrack != string::npos) {
                string arrName = rhs.substr(0, rbrack);
                string byteOffset = rhs.substr(rbrack + 1, rhs.size() - rbrack - 2);
                string elemType = "int";
                for (const auto& s : symTable) {
                    if (s.name == arrName) elemType = mapCituTypeToNative(s.dataType);
                }
                code.push_back("    " + lhs + " = *(" + elemType + "*)((char*)" + arrName + " + " + byteOffset + ");");
                continue;
            }

            code.push_back("    " + line + ";");
        }
    }

    code.push_back("    return 0;");
    code.push_back("}");
    return code;
}

void writeLinesToFile(const vector<string>& lines, const string& filename) {
    ofstream out(filename);
    if (!out) throw runtime_error("Failed to open output file: " + filename);
    for (const auto& l : lines) {
        out << l << "\n";
    }
}

void assembleAndLinkExecutable(const string& targetCppFile, const string& outputExeName) {
    string cmd = "g++ -O2 " + targetCppFile + " -o " + outputExeName;
    int status = system(cmd.c_str());
    if (status != 0) {
        throw runtime_error("Linker Error: Failed to assemble and link executable '" + outputExeName + "'");
    }
}
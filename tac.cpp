#include "tac.h"
#include <fstream>
#include <stdexcept>

using namespace std;

TACGenerator::TACGenerator(const vector<SymbolEntry>& symTable) {
    for (const auto& entry : symTable) {
        int elemSize = 4;
        if (entry.dataType == "char") elemSize = 1;
        else if (entry.dataType == "int16" || entry.dataType == "uint16") elemSize = 2;
        else if (entry.dataType == "int32" || entry.dataType == "uint32" || entry.dataType == "float") elemSize = 4;
        elementSizes[entry.name] = elemSize;
    }
}

string TACGenerator::newTemp() {
    return "t" + to_string(tempCounter++);
}

string TACGenerator::newLabel() {
    return "L" + to_string(labelCounter++);
}

void TACGenerator::emit(const string& instr) {
    instructions.push_back(instr);
}

vector<string> TACGenerator::generate(const shared_ptr<ProgramNode>& program) {
    for (const auto& stmt : program->statements) {
        genStmt(stmt);
    }
    return instructions;
}

void TACGenerator::genBlock(const shared_ptr<BlockNode>& block) {
    for (const auto& stmt : block->statements) {
        genStmt(stmt);
    }
}

void TACGenerator::genStmt(const shared_ptr<StmtNode>& stmt) {
    if (auto varDecl = dynamic_pointer_cast<VarDeclNode>(stmt)) {
        if (!varDecl->arraySize.empty()) {
            emit("DECLARE " + varDecl->dataType + " " + varDecl->name + "[" + varDecl->arraySize + "]");
        } else {
            emit("DECLARE " + varDecl->dataType + " " + varDecl->name);
        }
        return;
    }

    if (auto assign = dynamic_pointer_cast<AssignNode>(stmt)) {
        string rhsVal = genExpr(assign->expr);
        if (assign->target->index) {
            string idxVal = genExpr(assign->target->index);
            int byteSize = elementSizes.count(assign->target->name) ? elementSizes[assign->target->name] : 4;
            string offsetTemp = newTemp();
            emit(offsetTemp + " = " + idxVal + " * " + to_string(byteSize));
            emit(assign->target->name + "[" + offsetTemp + "] = " + rhsVal);
        } else {
            emit(assign->target->name + " = " + rhsVal);
        }
        return;
    }

    if (auto printStmt = dynamic_pointer_cast<PrintNode>(stmt)) {
        string val = genExpr(printStmt->expr);
        emit("PRINT " + val);
        return;
    }

    if (dynamic_pointer_cast<BreakNode>(stmt)) {
        if (breakLabels.empty()) {
            throw runtime_error("TAC Error: 'nikal' encountered outside loop");
        }
        emit("goto " + breakLabels.back());
        return;
    }

    if (auto block = dynamic_pointer_cast<BlockNode>(stmt)) {
        genBlock(block);
        return;
    }

    if (auto whileStmt = dynamic_pointer_cast<WhileNode>(stmt)) {
        string startLabel = newLabel();
        string endLabel = newLabel();

        emit(startLabel + ":");
        string condTemp = genExpr(whileStmt->condition);
        emit("ifFalse " + condTemp + " goto " + endLabel);

        breakLabels.push_back(endLabel);
        genBlock(whileStmt->body);
        breakLabels.pop_back();

        emit("goto " + startLabel);
        emit(endLabel + ":");
        return;
    }

    if (auto ifStmt = dynamic_pointer_cast<IfNode>(stmt)) {
        string condTemp = genExpr(ifStmt->condition);

        if (ifStmt->elseBlock) {
            string elseLabel = newLabel();
            string endLabel = newLabel();

            emit("ifFalse " + condTemp + " goto " + elseLabel);
            genBlock(ifStmt->thenBlock);
            emit("goto " + endLabel);

            emit(elseLabel + ":");
            genBlock(ifStmt->elseBlock);
            emit(endLabel + ":");
        } else {
            string endLabel = newLabel();
            emit("ifFalse " + condTemp + " goto " + endLabel);
            genBlock(ifStmt->thenBlock);
            emit(endLabel + ":");
        }
        return;
    }
}

string TACGenerator::genExpr(const shared_ptr<ExprNode>& expr) {
    if (auto lit = dynamic_pointer_cast<LiteralNode>(expr)) {
        return lit->value;
    }

    if (auto loc = dynamic_pointer_cast<LocationNode>(expr)) {
        if (!loc->index) {
            return loc->name;
        }
        string idxVal = genExpr(loc->index);
        int byteSize = elementSizes.count(loc->name) ? elementSizes[loc->name] : 4;
        string offsetTemp = newTemp();
        emit(offsetTemp + " = " + idxVal + " * " + to_string(byteSize));

        string valTemp = newTemp();
        emit(valTemp + " = " + loc->name + "[" + offsetTemp + "]");
        return valTemp;
    }

    if (auto bin = dynamic_pointer_cast<BinaryExprNode>(expr)) {
        string leftVal = genExpr(bin->left);
        string rightVal = genExpr(bin->right);
        string op = (bin->op == "=") ? "==" : bin->op;

        string resTemp = newTemp();
        emit(resTemp + " = " + leftVal + " " + op + " " + rightVal);
        return resTemp;
    }

    throw runtime_error("TAC Error: Unsupported expression node");
}

vector<string> runTACGeneration(const shared_ptr<ProgramNode>& program,
                                const vector<SymbolEntry>& symTable) {
    TACGenerator generator(symTable);
    return generator.generate(program);
}

void writeTACToFile(const vector<string>& tacLines, const string& filename) {
    ofstream out(filename);
    if (!out) throw runtime_error("Failed to open output file: " + filename);

    for (const auto& line : tacLines) {
        if (!line.empty() && line.back() == ':') {
            out << line << "\n";
        } else {
            out << "    " << line << "\n";
        }
    }
}
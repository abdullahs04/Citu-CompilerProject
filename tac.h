#ifndef TAC_H
#define TAC_H

#include "ast.h"
#include "semantic.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>

class TACGenerator {
private:
    std::vector<std::string> instructions;
    std::vector<std::string> breakLabels; // Stack of exit labels for nested 'jabtak' loops
    std::unordered_map<std::string, int> elementSizes; // Byte size per variable/array element
    int tempCounter = 0;
    int labelCounter = 0;

    std::string newTemp();
    std::string newLabel();
    void emit(const std::string& instr);

    void genStmt(const std::shared_ptr<StmtNode>& stmt);
    void genBlock(const std::shared_ptr<BlockNode>& block);
    std::string genExpr(const std::shared_ptr<ExprNode>& expr);

public:
    TACGenerator(const std::vector<SymbolEntry>& symTable);
    std::vector<std::string> generate(const std::shared_ptr<ProgramNode>& program);
};

std::vector<std::string> runTACGeneration(const std::shared_ptr<ProgramNode>& program,
                                          const std::vector<SymbolEntry>& symTable);
void writeTACToFile(const std::vector<std::string>& tacLines, const std::string& filename);

#endif 
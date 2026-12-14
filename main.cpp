#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include "token.h"
#include "ast.h"
#include "semantic.h"
#include "tac.h"
#include "optimizer1.h"
#include "optimizer2.h"
#include "codegen.h"

using namespace std;

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cerr << "Usage:\n"
             << "  " << argv[0] << " <source.txt>            (Run All 6 Phases -> Generates program.exe)\n"
             << "  " << argv[0] << " --lex <source.txt>      (Phase 1: Lexical Analysis -> output.tokens)\n"
             << "  " << argv[0] << " --parse <output.tokens> (Phase 2: Syntax Analysis -> output.ast.json)\n"
             << "  " << argv[0] << " --sem <source.txt>      (Phase 3: Semantic Analysis -> output.symtab)\n"
             << "  " << argv[0] << " --tac <source.txt>      (Phase 4: Raw TAC Generation -> output.tac)\n"
             << "  " << argv[0] << " --opt1 <source.txt>     (Phase 5.1: Optimizer 1 -> output_opt1.tac)\n"
             << "  " << argv[0] << " --opt2 <source.txt>     (Phase 5.2: Optimizer 2 -> output_opt2.tac)\n"
             << "  " << argv[0] << " --exe <source.txt>      (Phase 6: Code Gen + Linker -> output_target.s & program.exe)\n";
        return 1;
    }

    string mode = "all";
    string inputFile;

    if (string(argv[1]) == "--lex" && argc >= 3) { mode = "lex"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--parse" && argc >= 3) { mode = "parse"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--sem" && argc >= 3) { mode = "sem"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--tac" && argc >= 3) { mode = "tac"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--opt1" && argc >= 3) { mode = "opt1"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--opt2" && argc >= 3) { mode = "opt2"; inputFile = argv[2]; }
    else if (string(argv[1]) == "--exe" && argc >= 3) { mode = "exe"; inputFile = argv[2]; }
    else { inputFile = argv[1]; }

    try {
        if (mode == "parse") {
            vector<Token> tokens = readTokensFromFile(inputFile);
            auto ast = runParser(tokens);
            writeASTToFile(ast, "output.ast.json");
            cout << "[PARSER OK] Parsed '" << inputFile << "' -> Generated 'output.ast.json'\n";
            return 0;
        }

        ifstream inFile(inputFile);
        if (!inFile) throw runtime_error("Cannot open source file: " + inputFile);
        stringstream buffer;
        buffer << inFile.rdbuf();

        // Phase 1: Lexer
        vector<Token> tokens = runLexer(buffer.str());
        if (mode == "lex" || mode == "all") {
            writeTokensToFile(tokens, "output.tokens");
            cout << "[LEXER OK] Generated 'output.tokens' (" << tokens.size() << " tokens)\n";
        }
        if (mode == "lex") return 0;

        // Phase 2: Parser
        auto ast = runParser(tokens);
        if (mode == "all") {
            writeASTToFile(ast, "output.ast.json");
            cout << "[PARSER OK] Generated 'output.ast.json'\n";
        }

        // Phase 3: Semantic Analysis
        vector<SymbolEntry> symTable = runSemanticAnalysis(ast);
        if (mode == "sem" || mode == "all") {
            writeSymbolTableToFile(symTable, "output.symtab");
            cout << "[SEMANTIC OK] Type & scope checks passed -> Generated 'output.symtab' ("
                 << symTable.size() << " symbols)\n";
        }
        if (mode == "sem") return 0;

        // Phase 4: Unoptimized TAC
        vector<string> tacCode = runTACGeneration(ast, symTable);
        if (mode == "tac" || mode == "all") {
            writeTACToFile(tacCode, "output.tac");
            cout << "[TAC OK] Unoptimized TAC generated -> Saved 'output.tac' ("
                 << tacCode.size() << " instructions)\n";
        }
        if (mode == "tac") return 0;

        // Phase 5.1: Optimizer 1 (Constant Folding & Algebraic Simplification)
        vector<string> opt1Code = runOptimizer1(tacCode);
        if (mode == "opt1" || mode == "all") {
            writeTACToFile(opt1Code, "output_opt1.tac");
            cout << "[OPT 1 OK] Algebraic/Constant optimization -> Saved 'output_opt1.tac' ("
                 << opt1Code.size() << " instructions)\n";
        }
        if (mode == "opt1") return 0;

        // Phase 5.2: Optimizer 2 (Dead Code Removal)
        vector<string> opt2Code = runOptimizer2(opt1Code);
        if (mode == "opt2" || mode == "all") {
            writeTACToFile(opt2Code, "output_opt2.tac");
            cout << "[OPT 2 OK] Dead code removal complete -> Saved 'output_opt2.tac' ("
                 << opt2Code.size() << " instructions)\n";
        }
        if (mode == "opt2") return 0;

        // Phase 6: Target Code Generation, Assembler & Linker -> Executable
        if (mode == "exe" || mode == "all") {
            TargetCodeGenerator codegen(symTable);

            vector<string> asmCode = codegen.generateX86Assembly(opt2Code);
            writeLinesToFile(asmCode, "output_target.s");

            vector<string> targetCode = codegen.generateLinkableTargetCode(opt2Code);
            writeLinesToFile(targetCode, "output_target.cpp");

            assembleAndLinkExecutable("output_target.cpp", "program.exe");
            cout << "[PHASE 6 OK] Target code generated ('output_target.s', 'output_target.cpp') & linked -> 'program.exe'\n";
        }

    } catch (const exception& ex) {
        cerr << "[ERROR] " << ex.what() << endl;
        return 1;
    }

    return 0;
}
#include "checker.h"

#include <stdexcept>
#include <vector>
#include <fstream>
#include <llvm/Support/Error.h>

using clang::tooling::ClangTool;
using clang::tooling::CommonOptionsParser;
using clang::tooling::newFrontendActionFactory;

static llvm::cl::OptionCategory cats("Checker Options");

static llvm::cl::opt<std::string> dict_path("dict", llvm::cl::desc("Path to dictionary file"),
                                            llvm::cl::value_desc("filepath"), llvm::cl::cat(cats));

std::vector<std::string> ReadDict(const llvm::cl::opt<std::string>& dict_path) {
    if (dict_path.empty()) {
        return {};
    }

    std::ifstream file(dict_path);
    if (!file.is_open()) {
        throw std::runtime_error("Failed to open dict file.\n");
    }

    std::vector<std::string> words;
    std::string word;

    while (file >> word) {
        words.push_back(word);
    }

    return words;
}

Checker::Checker(int argc, const char* argv[]) : parser_(Parse(argc, argv)) {
}

// argv is like:
// "./test_check_names", "-p", ".", "some.hpp", "some.cpp"
// "./test_check_names", "-p", ".", "-dict", "dict.txt", "some.hpp", "some.cpp"
CommonOptionsParser Checker::Parse(int argc, const char* argv[]) {

    llvm::Expected<CommonOptionsParser> exp_parser = CommonOptionsParser::create(argc, argv, cats);

    if (!exp_parser) {
        llvm::errs() << exp_parser.takeError();
        throw std::runtime_error("Couldn't parse unsupported options.");
    }

    return std::move(exp_parser.get());
}

AllStatistics Checker::Execute() {
    ClangTool tool(parser_.getCompilations(), parser_.getSourcePathList());

    std::vector<std::string> dict = ReadDict(dict_path);

    FrontendActionFactory factory(allstats_, dict);
    int32_t run = tool.run(&factory);  // produce a new FrontendAction for each source file

    if (run != 0) {
        llvm::errs() << "Tool failed on running.\n";
        return {};
    }

    return allstats_;
}

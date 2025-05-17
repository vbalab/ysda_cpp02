#include "checker.h"

#include <stdexcept>
#include <llvm/Support/Error.h>

using clang::tooling::ClangTool;
using clang::tooling::CommonOptionsParser;
using clang::tooling::newFrontendActionFactory;

static llvm::cl::OptionCategory cats("Checker Options");

static llvm::cl::opt<std::string> dict_path("dict", llvm::cl::desc("Path to dictionary file"),
                                            llvm::cl::value_desc("filename"), llvm::cl::cat(cats));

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

    FrontendActionFactory factory(allstats_);
    int32_t run = tool.run(&factory);  // produce a new FrontendAction for each source file

    if (run != 0) {
        llvm::errs() << "Tool failed on running.\n";
        return {};
    }

    return allstats_;
}

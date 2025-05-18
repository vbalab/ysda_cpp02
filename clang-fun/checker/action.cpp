#include "action.h"

#include <filesystem>

FrontendAction::FrontendAction(AllStatistics& allstats, const std::vector<std::string>& dict)
    : allstats_(allstats), dict_(dict) {
}

std::unique_ptr<clang::ASTConsumer> FrontendAction::CreateASTConsumer(
    clang::CompilerInstance& compiler, llvm::StringRef file) {
    std::string filename = std::filesystem::path(file.str()).filename().string();

    allstats_[filename] = Statistics();
    Statistics& stats = allstats_[filename];

    return std::make_unique<Consumer>(compiler.getASTContext(), stats, dict_);
}

FrontendActionFactory::FrontendActionFactory(AllStatistics& allstats,
                                             const std::vector<std::string>& dict)
    : allstats_(allstats), dict_(dict) {
}

std::unique_ptr<clang::FrontendAction> FrontendActionFactory::create() {
    return std::make_unique<FrontendAction>(allstats_, dict_);
}

#include <memory>
#include "clang/Tooling/Tooling.h"

#include "consumer.h"

using AllStatistics = std::unordered_map<std::string, Statistics>;

class FrontendAction : public clang::ASTFrontendAction {
public:
    explicit FrontendAction(AllStatistics& allstats, const std::vector<std::string>& dict);

    std::unique_ptr<clang::ASTConsumer> CreateASTConsumer(clang::CompilerInstance& compiler,
                                                          llvm::StringRef file) override;

private:
    AllStatistics& allstats_;
    const std::vector<std::string>& dict_;
};

class FrontendActionFactory : public clang::tooling::FrontendActionFactory {
public:
    explicit FrontendActionFactory(AllStatistics& allstats, const std::vector<std::string>& dict);

    std::unique_ptr<clang::FrontendAction> create() override;

private:
    AllStatistics& allstats_;
    const std::vector<std::string>& dict_;
};

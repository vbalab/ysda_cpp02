#include "consumer.h"

Consumer::Consumer(clang::ASTContext& context, Statistics& stats,
                   const std::vector<std::string>& dict)
    : visitor_(context, stats, dict) {
}

void Consumer::HandleTranslationUnit(clang::ASTContext& context) {
    visitor_.TraverseDecl(context.getTranslationUnitDecl());
}

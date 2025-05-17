#include "consumer.h"

Consumer::Consumer(clang::ASTContext& context, Statistics& stats)
    : visitor_(context, stats) {
}

void Consumer::HandleTranslationUnit(clang::ASTContext& context) {
    visitor_.TraverseDecl(context.getTranslationUnitDecl());
}

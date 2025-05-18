#include "visitor.h"

class Consumer : public clang::ASTConsumer {
public:
    explicit Consumer(clang::ASTContext& context, Statistics& stats,
                      const std::vector<std::string>& dict);

    void HandleTranslationUnit(clang::ASTContext& context) override;

private:
    Visitor visitor_;
};

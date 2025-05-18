#include <vector>
#include <optional>
#include <string>
#include <vector>
#include <clang/Frontend/CompilerInstance.h>
#include <clang/AST/RecursiveASTVisitor.h>

#include "../check_names.h"

struct DictWord {
    std::string wrong_word;
    std::string ok_word;
};

class DictMatcher {
public:
    DictMatcher(const std::vector<std::string>& dict);

    std::vector<DictWord> FindSimilarWordsCamelCase(const std::string& name) const;

    std::vector<DictWord> FindSimilarWordsLowerCase(const std::string& name) const;

    bool Empty();

private:
    std::vector<std::string> GetWordsFromCamelCase(const std::string& name) const;

    std::vector<std::string> GetWordsFromLowerCase(const std::string& name) const;

    size_t LevenshteinDistance(const std::string& left, const std::string& right) const;

    std::optional<std::string> FindNearestWord(std::string word) const;

    std::vector<DictWord> FindSimilarWords(const std::vector<std::string>& words) const;

private:
    const std::vector<std::string>& dict_;
};

class Visitor : public clang::RecursiveASTVisitor<Visitor> {
public:
    explicit Visitor(clang::ASTContext& context, Statistics& stats,
                     const std::vector<std::string>& dict);

    bool VisitTypeDecl(clang::TypeDecl* decl);

    bool VisitFunctionDecl(clang::FunctionDecl* decl);

    bool VisitVarDecl(clang::VarDecl* decl);

    bool VisitFieldDecl(clang::FieldDecl* decl);

private:
    std::string RemoveNameSpecialization(const std::string& name) const;

    bool IsInvalidCamelCase(const std::string& name) const;

    bool IsInvalidConstStyle(const std::string& name) const;

    bool IsInvalidVarStyle(const std::string& name) const;

    bool IsInvalidPrivateFieldStyle(const std::string& name) const;

    bool VariableLogicVisit(clang::DeclaratorDecl* decl);

    void AddBadName(const clang::SourceLocation& loc, const std::string& name, Entity entity);

    void AddMistakes(const clang::SourceLocation& loc, const std::string& name,
                     std::vector<DictWord> dictwords);

    void FindMistakesCamelCase(const clang::SourceLocation& loc, const std::string& name);

    void FindMistakesLowerCase(const clang::SourceLocation& loc, const std::string& name);

private:
    Statistics& stats_;
    clang::ASTContext& context_;
    const clang::SourceManager& sm_;
    DictMatcher matcher_;
};

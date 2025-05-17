#include "clang/Frontend/CompilerInstance.h"
#include "clang/AST/RecursiveASTVisitor.h"

#include "../check_names.h"

class Visitor : public clang::RecursiveASTVisitor<Visitor> {
public:
    explicit Visitor(clang::ASTContext& context, Statistics& stats);

    bool VisitTypeDecl(clang::TypeDecl* decl);

    bool VisitFunctionDecl(clang::FunctionDecl* decl);

    bool VisitVarDecl(clang::VarDecl* decl);

    bool VisitFieldDecl(clang::FieldDecl* decl);

private:
    std::string RemoveNameSpecialization(const std::string& name);

    bool IsInvalidCamelCase(const std::string& name);

    bool IsInvalidConstStyle(const std::string& name);

    bool IsInvalidVarStyle(const std::string& name);

    bool IsInvalidPrivateFieldStyle(const std::string& name);

    bool VariableLogicVisit(clang::DeclaratorDecl* decl);

    void AddBadName(const clang::SourceLocation& loc, const std::string& name, Entity entiry);

private:
    Statistics& stats_;
    clang::ASTContext& context_;
    const clang::SourceManager& sm_;
};

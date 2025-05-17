#include "visitor.h"
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <filesystem>

#include <string>
#include <cctype>

std::string Visitor::RemoveNameSpecialization(const std::string& name) {
    size_t pos = name.find('<');

    if (pos != std::string::npos) {
        return name.substr(0, pos);
    }

    return name;
}

bool Visitor::IsInvalidCamelCase(const std::string& name) {
    size_t size = name.size();

    if (!std::all_of(name.begin(), name.end(), isalpha)) {
        return true;
    }

    bool no_lower = true;

    size_t i = 0;
    while (i < size) {
        size_t start = i;
        while (i < size && std::isupper(name[i])) {
            ++i;
        }

        if (i - start == 0 || i - start == 2) {
            return true;
        }

        if (i - start == 3 && i != size) {
            return true;
        }

        while (i < size && std::islower(name[i])) {
            ++i;
            no_lower = false;
        }
    }

    return no_lower;
}

bool Visitor::IsInvalidConstStyle(const std::string& name) {
    if (name[0] != 'k') {
        return true;
    }

    return IsInvalidCamelCase(name.substr(1));
}

bool Visitor::IsInvalidVarStyle(const std::string& name) {
    if (name[0] == '_' || name[name.size() - 1] == '_') {
        return true;
    }

    size_t size = name.size();

    auto pred = [](char chr) -> bool { return chr == '_' || (isalpha(chr) && islower(chr)); };

    if (!std::all_of(name.begin(), name.end(), pred)) {
        return true;
    }

    for (size_t i = 1; i < size; ++i) {
        if (name[i - 1] == '_' && name[i] == '_') {
            return true;
        }
    }

    return false;
}

bool Visitor::IsInvalidPrivateFieldStyle(const std::string& name) {
    if (name[name.size() - 1] != '_') {
        return true;
    }

    return IsInvalidVarStyle(name.substr(0, name.size() - 1));
}

bool Visitor::VariableLogicVisit(clang::DeclaratorDecl* decl) {
    clang::SourceLocation loc = sm_.getExpansionLoc(decl->getBeginLoc());

    if (sm_.isInSystemHeader(loc)) {
        return true;
    }

    std::string name = RemoveNameSpecialization(decl->getNameAsString());

    if (decl->getType().isConstQualified()) {
        if (IsInvalidConstStyle(name)) {
            AddBadName(loc, name, Entity::kConst);
        }
    } else if (decl->getAccess() == clang::AS_private) {
        if (IsInvalidPrivateFieldStyle(name)) {
            AddBadName(loc, name, Entity::kField);
        }
    } else {
        if (IsInvalidVarStyle(name)) {
            AddBadName(loc, name, Entity::kVariable);
        }
    }

    return true;
}

void Visitor::AddBadName(const clang::SourceLocation& loc, const std::string& name, Entity entiry) {
    std::string path = sm_.getFilename(loc).str();
    std::string file = std::filesystem::path(path).filename().string();

    size_t line = context_.getFullLoc(loc).getSpellingLineNumber();

    stats_.bad_names.push_back(BadName(file, name, entiry, line));

    // ---
    // decl->dump();  // prints to std::err
    llvm::outs() << file << " " << name << " " << static_cast<int>(entiry) << " " << line << "\n";
}

Visitor::Visitor(clang::ASTContext& context, Statistics& stats)
    : stats_(stats), context_(context), sm_(context_.getSourceManager()) {
}

bool Visitor::VisitTypeDecl(clang::TypeDecl* decl) {
    if (llvm::isa<clang::TemplateTypeParmDecl>(decl)) {
        return true;
    }

    clang::SourceLocation loc = sm_.getExpansionLoc(decl->getBeginLoc());

    if (sm_.isInSystemHeader(loc)) {
        return true;
    }

    std::string name = decl->getNameAsString();

    if (!name.empty() && IsInvalidCamelCase(name)) {
        AddBadName(loc, name, Entity::kType);
    }

    return true;
}

bool Visitor::VisitFunctionDecl(clang::FunctionDecl* decl) {
    if (decl->isMain() || decl->isOverloadedOperator()) {
        return true;
    }

    clang::SourceLocation loc = sm_.getExpansionLoc(decl->getBeginLoc());

    if (sm_.isInSystemHeader(loc)) {
        return true;
    }

    std::string name = RemoveNameSpecialization(decl->getNameAsString());

    // KOSTYL
    if (name == "create") {
        return true;
    }

    if (IsInvalidCamelCase(name)) {
        AddBadName(loc, name, Entity::kFunction);
    }

    return true;
}

bool Visitor::VisitVarDecl(clang::VarDecl* decl) {
    return VariableLogicVisit(decl);
}

bool Visitor::VisitFieldDecl(clang::FieldDecl* decl) {
    return VariableLogicVisit(decl);
}

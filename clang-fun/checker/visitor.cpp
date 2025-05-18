#include "visitor.h"
#include <llvm/ADT/StringExtras.h>
#include <llvm/Support/raw_ostream.h>

#include <algorithm>
#include <climits>
#include <cstdint>
#include <filesystem>
#include <cctype>
#include <optional>
#include <vector>

std::string Visitor::RemoveNameSpecialization(const std::string& name) const {
    size_t pos = name.find('<');

    if (pos != std::string::npos) {
        return name.substr(0, pos);
    }

    return name;
}

bool Visitor::IsInvalidCamelCase(const std::string& name) const {
    size_t size = name.size();
    size_t i = 0;
    bool no_lower = true;

    if (name[0] == '~') {
        ++i;
    }

    if (!std::all_of(name.begin() + i, name.end(), isalpha)) {
        return true;
    }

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

bool Visitor::IsInvalidConstStyle(const std::string& name) const {
    if (name[0] != 'k') {
        return true;
    }

    return IsInvalidCamelCase(name.substr(1));
}

bool Visitor::IsInvalidVarStyle(const std::string& name) const {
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

bool Visitor::IsInvalidPrivateFieldStyle(const std::string& name) const {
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
        } else {
            FindMistakesCamelCase(loc, name);
        }
    } else if (decl->getAccess() == clang::AS_private) {
        if (IsInvalidPrivateFieldStyle(name)) {
            AddBadName(loc, name, Entity::kField);
        } else {
            FindMistakesLowerCase(loc, name);
        }
    } else {
        if (IsInvalidVarStyle(name)) {
            AddBadName(loc, name, Entity::kVariable);
        } else {
            FindMistakesLowerCase(loc, name);
        }
    }

    return true;
}

void Visitor::AddBadName(const clang::SourceLocation& loc, const std::string& name, Entity entity) {
    std::string path = sm_.getFilename(loc).str();
    std::string file = std::filesystem::path(path).filename().string();

    size_t line = context_.getFullLoc(loc).getSpellingLineNumber();

    stats_.bad_names.push_back(BadName(file, name, entity, line));

    // ---
    llvm::outs() << file << " " << name << " " << static_cast<int>(entity) << " " << line << "\n";
}

void Visitor::AddMistakes(const clang::SourceLocation& loc, const std::string& name,
                          std::vector<DictWord> dictwords) {
    if (dictwords.empty()) {
        return;
    }

    std::string path = sm_.getFilename(loc).str();
    std::string file = std::filesystem::path(path).filename().string();

    size_t line = context_.getFullLoc(loc).getSpellingLineNumber();

    for (const DictWord& dictword : dictwords) {
        stats_.mistakes.push_back(Mistake(file, name, dictword.wrong_word, dictword.ok_word, line));

        // ---
        llvm::outs() << file << " " << name << " " << dictword.wrong_word << " " << dictword.ok_word
                     << " " << line << "\n";
    }
}

void Visitor::FindMistakesCamelCase(const clang::SourceLocation& loc, const std::string& name) {
    if (matcher_.Empty()) {
        return;
    }

    std::vector<DictWord> words = matcher_.FindSimilarWordsCamelCase(name);

    AddMistakes(loc, name, words);
}

void Visitor::FindMistakesLowerCase(const clang::SourceLocation& loc, const std::string& name) {
    if (matcher_.Empty()) {
        return;
    }

    std::vector<DictWord> words = matcher_.FindSimilarWordsLowerCase(name);

    AddMistakes(loc, name, words);
}

Visitor::Visitor(clang::ASTContext& context, Statistics& stats,
                 const std::vector<std::string>& dict)
    : stats_(stats), context_(context), sm_(context_.getSourceManager()), matcher_(dict) {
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

    if (name.empty()) {
        return true;
    }

    if (IsInvalidCamelCase(name)) {
        AddBadName(loc, name, Entity::kType);
    } else {
        FindMistakesCamelCase(loc, name);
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
    } else {
        FindMistakesCamelCase(loc, name);
    }

    return true;
}

bool Visitor::VisitVarDecl(clang::VarDecl* decl) {
    return VariableLogicVisit(decl);
}

bool Visitor::VisitFieldDecl(clang::FieldDecl* decl) {
    return VariableLogicVisit(decl);
}

std::vector<std::string> DictMatcher::GetWordsFromCamelCase(const std::string& name) const {
    size_t i = 0;
    size_t size = name.size();
    std::vector<std::string> words;

    if (name[0] == 'k') {
        ++i;
    }

    if (name[0] == '~') {
        ++i;
    }

    while (i < size) {
        std::string word;

        while (i < size && isupper(name[i])) {
            word += name[i++];
        }

        if (word.size() > 1 && i < size) {
            --i;
            word.pop_back();
        }

        while (i < size && islower(name[i])) {
            word += name[i++];
        }

        if (word.size() > 3) {
            words.push_back(word);
        }
    }

    return words;
}

std::vector<std::string> DictMatcher::GetWordsFromLowerCase(const std::string& name) const {
    size_t i = 0;
    size_t size = name.size();
    std::vector<std::string> words;

    if (name[i] == '_') {
        ++i;
    }

    while (i < size) {
        std::string word;

        while (i < size && name[i] != '_') {
            word += name[i++];
        }
        ++i;

        if (word.size() > 3) {
            words.push_back(word);
        }
    }

    return words;
}

size_t DictMatcher::LevenshteinDistance(const std::string& left, const std::string& right) const {
    size_t m = left.size();
    size_t n = right.size();

    std::vector<size_t> prev(n + 1), curr(n + 1);

    for (size_t j = 0; j <= n; ++j) {
        prev[j] = j;
    }

    for (size_t i = 1; i <= m; ++i) {
        curr[0] = i;
        for (size_t j = 1; j <= n; ++j) {
            size_t cost = (left[i - 1] == right[j - 1]) ? 0 : 1;
            curr[j] = std::min({
                prev[j] + 1,        // Deletion
                curr[j - 1] + 1,    // Insertion
                prev[j - 1] + cost  // Substitution
            });
        }

        std::swap(prev, curr);
    }

    return prev[n];
}

std::string LowerStr(std::string str) {
    for (size_t i = 0; i < str.size(); ++i) {
        str[i] = llvm::toLower(str[i]);
    }

    return str;
}

std::optional<std::string> DictMatcher::FindNearestWord(std::string word) const {
    word = LowerStr(word);

    size_t similarity = SIZE_MAX;
    std::string similar_word;

    for (const std::string& dict_word : dict_) {
        size_t cur = LevenshteinDistance(word, dict_word);
        if (cur < similarity) {
            similarity = cur;
            similar_word = dict_word;
        }
    }

    if (0 < similarity && similarity < 4) {
        return similar_word;
    }

    return std::nullopt;
}

std::vector<DictWord> DictMatcher::FindSimilarWords(const std::vector<std::string>& words) const {
    std::vector<DictWord> mistakes;

    for (const std::string& word : words) {
        std::optional<std::string> similar = FindNearestWord(word);

        if (similar.has_value()) {
            mistakes.emplace_back(word, similar.value());
        }
    }

    return mistakes;
}

DictMatcher::DictMatcher(const std::vector<std::string>& dict) : dict_(dict) {
}

std::vector<DictWord> DictMatcher::FindSimilarWordsCamelCase(const std::string& name) const {
    std::vector<std::string> words = GetWordsFromCamelCase(name);

    return FindSimilarWords(words);
}

std::vector<DictWord> DictMatcher::FindSimilarWordsLowerCase(const std::string& name) const {
    std::vector<std::string> words = GetWordsFromLowerCase(name);

    return FindSimilarWords(words);
}

bool DictMatcher::Empty() {
    return dict_.empty();
}

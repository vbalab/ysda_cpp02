#include "../check_names.h"

#include "checker.h"

std::unordered_map<std::string, Statistics> CheckNames(int argc, const char* argv[]) {
    Checker checker(argc, argv);

    return checker.Execute();
}

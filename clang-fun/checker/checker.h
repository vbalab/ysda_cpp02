#include <clang/Tooling/CommonOptionsParser.h>

#include "action.h"

class Checker {
public:
    Checker(int argc, const char* argv[]);

    AllStatistics Execute();

private:
    clang::tooling::CommonOptionsParser Parse(int argc, const char* argv[]);

private:
    AllStatistics allstats_;
    clang::tooling::CommonOptionsParser parser_;
};

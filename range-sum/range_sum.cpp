#include <cmath>
#include "range_sum.h"

uint64_t RangeSum(uint64_t from, uint64_t to, uint64_t step) {
    if (to < from) {
        return 0;
    }

    uint64_t n = (to - from - 1) / step + 1;
    return n * (2 * from + (n - 1) * step) / 2;
}

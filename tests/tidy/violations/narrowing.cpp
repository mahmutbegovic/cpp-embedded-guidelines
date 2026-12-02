// TYP-05: bugprone-narrowing-conversions. clang-tidy flags integer narrowing
// only into signed types; -Wconversion (BLD-03) covers the unsigned case.
#include <cstdint>

namespace
{
[[maybe_unused]] std::int32_t truncate(std::int64_t value)
{
    std::int32_t result = 0;
    result = value;
    return result;
}
} // namespace

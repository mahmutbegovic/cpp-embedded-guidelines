// ERR-06: discarding a [[nodiscard]] result is an error in the first-party
// warning profile (-Werror=unused-result).
#include <array>
#include <cstddef>

#include <ceg/wire.hpp>

[[maybe_unused]] void decode(std::span<const std::byte> in)
{
    [[maybe_unused]] const auto header = ceg::decode_header(in);
#if CEG_CASE == 1
    ceg::decode_header(in);
#endif
}

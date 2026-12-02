// ERR-06: bugprone-unused-return-value (std::expected is a checked type)
#include <expected>

std::expected<int, int> parse();

void caller()
{
    parse();
}

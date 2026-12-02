#ifndef CEG_EXPECTS_HPP
#define CEG_EXPECTS_HPP

#include <source_location>

namespace ceg
{

// Defined by the application. On the target it puts the system into its safe
// state first, then records the location, then halts or resets. Host tests
// define it to abort, so a violated precondition is observable in a death
// test.
[[noreturn]] void fatal_error(std::source_location loc) noexcept;

// [expects]
// Checks a programmer precondition. A violation is a bug: stop. Don't use
// this for input from outside the program; validate that and return an error.
constexpr void
expects(bool condition,
        std::source_location loc = std::source_location::current()) noexcept
{
    if(!condition)
    {
        fatal_error(loc);
    }
}
// [expects]

} // namespace ceg

#endif // CEG_EXPECTS_HPP

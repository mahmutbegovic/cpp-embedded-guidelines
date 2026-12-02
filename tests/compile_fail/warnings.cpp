// BLD-01, BLD-03: the first-party warning profile, as errors, rejects each
// of these. Compiled with EMBEDDED_CPP_STRICT_WARNINGS and -Werror.
#include <cstdint>

enum class mode
{
    off,
    on,
    test
};

[[maybe_unused]] int describe(mode m)
{
    switch(m)
    {
    case mode::off:
        return 0;
    case mode::on:
        return 1;
    case mode::test:
        return 2;
    }
    return -1;
}

#if CEG_CASE == 1 // implicit narrowing
[[maybe_unused]] std::int16_t narrow(std::int32_t v)
{
    return v;
}
#elif CEG_CASE == 2 // implicit sign change
[[maybe_unused]] std::uint32_t to_unsigned(std::int32_t v)
{
    return v;
}
#elif CEG_CASE == 3 // a GNU extension accepted with -std=c++23
[[maybe_unused]] int vla(unsigned n)
{
    int values[n];
    values[0] = 1;
    return values[0];
}
#elif CEG_CASE == 4 // an enumerator not handled, hidden by default
[[maybe_unused]] int partial(mode m)
{
    switch(m)
    {
    case mode::off:
        return 0;
    default:
        return 1;
    }
}
#elif CEG_CASE == 5 // a local shadowing a parameter
[[maybe_unused]] int shadow(int value)
{
    {
        int value = 2;
        return value;
    }
}
#elif CEG_CASE == 6 // float silently promoted to double
[[maybe_unused]] double promote(float f)
{
    return f * 2.0;
}
#elif CEG_CASE == 7 // a missing return
[[maybe_unused]] int missing(bool b)
{
    if(b)
    {
        return 1;
    }
}
#endif

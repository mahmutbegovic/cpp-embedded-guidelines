#ifndef CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H
#define CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H

// Profile for the Embedded Template Library (ETL). ETL includes this file
// automatically when it is on the include path.

// MEM-05: bounds-check push and pop on fixed-capacity containers. Without
// this, push_back on a full etl::vector writes past the end of its storage.
// With it, the push is dropped.
#define ETL_CHECK_PUSH_POP

// Builds without NDEBUG (CMake's Debug configuration) also assert on
// container errors, the same way assert() does.
#if !defined(NDEBUG)
#define ETL_DEBUG
#endif

#endif // CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H

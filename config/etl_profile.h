#ifndef CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H
#define CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H

// Profile for the Embedded Template Library (ETL). ETL includes this file
// automatically when it is on the include path. Behavior below checked with
// ETL 20.49.0 (tests/host/etl_profile_test.cpp) and exceptions not enabled
// for ETL (ETL_THROW_EXCEPTIONS undefined).

// MEM-05: bounds-check push and pop on fixed-capacity containers. Without
// this, push_back on a full etl::vector writes past the end of its storage.
// With it, the operation is not performed.
#define ETL_CHECK_PUSH_POP

// Report every failed check to the handler registered with
// etl::error_handler::set_callback(), with or without NDEBUG. Register a
// handler (ERR-04): until one is registered, a failed check is not reported,
// and the operation is still not performed. Without ETL_LOG_ERRORS, ETL
// calls assert() in debug builds and does nothing in release builds.
#define ETL_LOG_ERRORS

#endif // CPP_EMBEDDED_GUIDELINES_ETL_PROFILE_H

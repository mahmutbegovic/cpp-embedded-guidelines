// For firmware that never returns from main() (MEM-03).
//
// A static object with a non-trivial destructor (an ETL container, for
// example) registers that destructor with __aeabi_atexit at startup. newlib's
// registration code can allocate, so with the heap guard linked in, such a
// program fails to link. Destructors registered this way only run when main()
// returns or exit() is called. If neither happens, registering them does
// nothing useful, and this no-op replaces the registration.
//
// Arm EABI toolchains only (__aeabi_atexit is the Arm EABI entry point; other
// ABIs use __cxa_atexit). Don't link this into a program that exits.

// [no_static_destructors]
// NOLINTNEXTLINE(bugprone-reserved-identifier, readability-identifier-naming)
extern "C" int __aeabi_atexit(void * /*object*/,
                              void (* /*destructor*/)(void *),
                              void * /*dso_handle*/)
{
    return 0; // success: nothing to register, nothing will ever run
}
// [no_static_destructors]

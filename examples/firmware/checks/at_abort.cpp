// ERR-05: the fixture's abort() replacement, linked with --wrap=abort. newlib's
// own abort() raises SIGABRT, and its signal code allocates.
extern "C" [[noreturn, gnu::used]] void __wrap_abort()
{
    while(true)
    {
    }
}

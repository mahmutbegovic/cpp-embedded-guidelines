// BLD-05: [[gnu::used]] keeps an unreferenced object from being dropped by
// the compiler, but not from --gc-sections. Only the KEEP() rule in
// firmware.ld retains .ceg_kept; .ceg_used_only is discarded.
[[gnu::used, gnu::section(".ceg_kept")]] constinit const unsigned g_kept =
    0x600DU;
[[gnu::used,
  gnu::section(".ceg_used_only")]] constinit const unsigned g_used_only =
    0xBADU;
int main()
{
    return 0;
}

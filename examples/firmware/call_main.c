/* A C++ program can't call main() ([basic.start.main]); the startup code
 * calls it through this C function. */
int main(void);

void ceg_call_main(void);

void ceg_call_main(void)
{
    (void)main();
}

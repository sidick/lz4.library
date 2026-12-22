/* Run on a 68000 next to the 68020 build: neither library may open. */
#include <stdio.h>
#include <proto/exec.h>

int main(void)
{
    static const char *const names[] = { "lz4.library", "compressors/xpkLZ04.library" };
    int i, opened = 0;
    for (i = 0; i < 2; i++) {
        struct Library *lib = OpenLibrary((CONST_STRPTR)names[i], 0);
        if (lib) { printf("FAIL: %s opened\n", names[i]); CloseLibrary(lib); opened++; }
    }
    printf("wrong CPU: %d of 2 libraries opened\n", opened);
    return opened ? 10 : 0;
}

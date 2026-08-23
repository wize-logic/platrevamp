/* obfstr.c — the two runtime halves of obfstr.h.
 *
 * Everything else in that header happens in the preprocessor and in constant
 * folding; these two are what is left over at run time, and they are dull on
 * purpose. Keeping them out of line also keeps the key out of .rodata: it
 * reaches the decoder as an argument, which on this ABI means an immediate in
 * the caller's code rather than a word sitting beside the ciphertext.
 */

#include <stddef.h>

#include "obfstr.h"

char *obfstr_decode(const unsigned char *enc, unsigned key,
                    char *buf, size_t cap)
{
    size_t i;

    if (buf == NULL || cap == 0)
        return buf;
    if (enc == NULL) {
        buf[0] = '\0';
        return buf;
    }

    for (i = 0; i + 1 < cap && i < (size_t)OBFSTR_MAX; i++) {
        char c = (char)(enc[i] ^ OBFSTR_KEYBYTE(key, i));

        buf[i] = c;
        if (c == '\0')
            return buf;
    }
    buf[i] = '\0';
    return buf;
}

void obfstr_wipe(char *buf, size_t cap)
{
    volatile char *p = (volatile char *)buf;

    if (buf == NULL)
        return;
    while (cap-- > 0)
        *p++ = '\0';
}

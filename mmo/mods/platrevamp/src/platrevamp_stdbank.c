/*
 * platrevamp_stdbank.c -- where a ported map's common scripts live.
 *
 * HeartGold parks the routines every town borrows -- the nurse, the mart
 * greeter, the movers -- in one shared script member and reaches them by
 * CallStd. The port carries that member folded, and its text bank whole,
 * and rebases every CallStd it emits into a range this game's own script
 * loader has never used (portscript.py's STD_PORT_BASE, 20000 and up --
 * the engine's own range table tops out around 10500). The patched
 * ScriptContext_LoadAndOffsetID asks here FIRST: a hit loads the package's
 * pair, a miss falls through to the engine's own table untouched.
 *
 * The row comes from `.cooked/generated/std_banks.txt` in whichever package
 * carries a region: `<base> <script member> <text member> <count>` per
 * line. A package cooked before the porter wrote this file has no row, and
 * every folded CallStd in it was refused anyway, so the two ship together.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STDBANK_MAX 8

struct stdbank_row {
    unsigned base;
    int script_member;
    unsigned text_member;
    unsigned count;
};

static struct stdbank_row s_rows[STDBANK_MAX];
static int s_count = -1;

static void stdbank_load(void)
{
    const char *dir = getenv("PC_MODS_DIR");
    const char *mods = getenv("PC_MODS");
    char list[256];
    char *name, *save = NULL;

    s_count = 0;
    if (dir == NULL || mods == NULL)
        return;
    snprintf(list, sizeof list, "%s", mods);
    for (name = strtok_r(list, ",", &save); name != NULL;
         name = strtok_r(NULL, ",", &save)) {
        char path[512];
        FILE *f;
        struct stdbank_row r;

        snprintf(path, sizeof path, "%s/%s/.cooked/generated/std_banks.txt",
                 dir, name);
        f = fopen(path, "r");
        if (f == NULL)
            continue;
        while (s_count < STDBANK_MAX
               && fscanf(f, "%u %d %u %u", &r.base, &r.script_member,
                         &r.text_member, &r.count) == 4)
            s_rows[s_count++] = r;
        fclose(f);
    }
    if (s_count > 0)
        printf("platrevamp: %d common script bank(s) from the packages\n",
               s_count);
}

/* The patched loader's first question. A hit fills the member pair and the
 * entry index within the member; a miss changes nothing. */
int platrevamp_std_bank(unsigned scriptID, int *scriptFile, unsigned *textBank,
                     unsigned *entry)
{
    int i;

    if (s_count < 0)
        stdbank_load();
    for (i = 0; i < s_count; i++) {
        if (scriptID >= s_rows[i].base
            && scriptID < s_rows[i].base + s_rows[i].count) {
            *scriptFile = s_rows[i].script_member;
            *textBank = s_rows[i].text_member;
            *entry = scriptID - s_rows[i].base;
            return 1;
        }
    }
    return 0;
}

/* platrevamp_mail.c — the engine mail app is a display of the server mailbox.
 *
 * The store lives in platrevamp_client_mail(). This file is the screen half:
 * open the game's own mail viewer (applications/mail.c) on a letter and
 * print the subject and body into the three sentence windows. Those
 * windows already take a String; the engine fills them from Easy Chat
 * word ids, which cannot hold a free-text letter. The hook is only that
 * fill. Compose stays off this screen — the writer produces Easy Chat,
 * and a send is three utf16 strings.
 *
 * PLATREVAMP_MAIL=1 opens the first inbox letter once the field is idle.
 * A boot with no session still opens, on a local letter, so the screen
 * can be measured without a mailbox.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "applications/mail.h"
#include "bg_window.h"
#include "constants/heap.h"
#include "constants/string.h"
#include "field/field_system.h"
#include "field_system.h"
#include "field_task.h"
#include "font.h"
#include "mail.h"
#include "overlay_manager.h"
#include "savedata.h"
#include "string_gf.h"
#include "text.h"

#include "../../../include/charcode.h"
#include "../../../include/client.h"

typedef char platrevamp_mail_charcode_width_check[
    sizeof(mmo_charcode) == sizeof(charcode_t) ? 1 : -1];

extern const ApplicationManagerTemplate gMailAppArgsTemplate;

#define MAIL_SENTENCE_PX (26 * 8)
#define MAIL_LINE_H      16
#define MAIL_LINES       2

static platrevamp_client *s_client;
static MailAppArgs *s_args;
static int s_armed;
static int s_opened;
static int s_show;
static int s_pending;
static s64 s_asked_id;
static char s_subject[MMO_MAIL_SUBJECT_MAX + 1];
static char s_body[MMO_MAIL_BODY_MAX + 1];

static int want_open(void)
{
    const char *env = getenv("PLATREVAMP_MAIL");

    if (env == NULL || env[0] == '\0' || env[0] == '0')
        return 0;
    return 1;
}

static void hold_text(const char *subject, const char *body)
{
    memset(s_subject, 0, sizeof s_subject);
    memset(s_body, 0, sizeof s_body);
    if (subject != NULL)
        strncpy(s_subject, subject, sizeof s_subject - 1);
    if (body != NULL)
        strncpy(s_body, body, sizeof s_body - 1);
    s_show = 1;
}

static void set_mail_name(Mail *mail, const char *name)
{
    mmo_charcode buf[TRAINER_NAME_LEN + 1];
    charcode_t *dst;

    if (mail == NULL)
        return;
    dst = Mail_GetTrainerName(mail);
    if (dst == NULL)
        return;
    mmo_utf8_to_charcode(name != NULL ? name : "", buf, TRAINER_NAME_LEN + 1);
    memcpy(dst, buf, sizeof buf);
}

static const mmo_mail *pick_letter(const platrevamp_mail *box)
{
    if (box == NULL || !box->valid)
        return NULL;
    if (box->have_detail && box->detail.mail_id != 0)
        return &box->detail;
    if (box->count > 0)
        return &box->entry[0];
    return NULL;
}

static const char *letter_name(const platrevamp_mail *box, const mmo_mail *letter)
{
    if (letter == NULL)
        return "";
    if (box != NULL && box->listed_sent) {
        if (letter->recipient[0] != '\0')
            return letter->recipient;
    } else if (letter->sender[0] != '\0') {
        return letter->sender;
    }
    if (letter->sender_id == 0)
        return "SYSTEM";
    return "";
}

static void paint_line(Window *window, enum HeapID heap,
                       const mmo_charcode *line, int y)
{
    String *str;

    if (window == NULL || line == NULL || line[0] == MMO_CHAR_EOS)
        return;
    str = String_Init(64, heap);
    String_CopyChars(str, (const charcode_t *)line);
    Text_AddPrinterWithParamsAndColor(window, FONT_MESSAGE, str, 0, (u32)y,
                                      TEXT_SPEED_INSTANT, TEXT_COLOR(1, 2, 0),
                                      NULL);
    String_Free(str);
}

/* Paints src into window, at most max_lines. Returns how many glyphs
 * were consumed. A leftover is the caller's to put on the next window. */
static int wrap_paint(Window *window, enum HeapID heap, const mmo_charcode *src,
                      int max_lines)
{
    mmo_charcode line[64];
    int i, take, lines, y, more;
    u32 width;

    if (window == NULL || src == NULL)
        return 0;
    i = 0;
    lines = 0;
    while (src[i] != MMO_CHAR_EOS && lines < max_lines) {
        take = 0;
        while (src[i + take] != MMO_CHAR_EOS && take < 62) {
            line[take] = src[i + take];
            line[take + 1] = MMO_CHAR_EOS;
            width = Font_CalcCharArrayWidth(FONT_MESSAGE,
                                            (const charcode_t *)line, 0);
            if (width > MAIL_SENTENCE_PX) {
                if (take == 0)
                    take = 1;
                break;
            }
            take++;
        }
        more = (src[i + take] != MMO_CHAR_EOS);
        if (more && lines + 1 == max_lines && take >= 3) {
            mmo_charcode dots[4];

            mmo_utf8_to_charcode("...", dots, 4);
            line[take - 3] = dots[0];
            line[take - 2] = dots[1];
            line[take - 1] = dots[2];
        }
        line[take] = MMO_CHAR_EOS;
        y = lines * MAIL_LINE_H;
        paint_line(window, heap, line, y);
        i += take;
        lines++;
        if (src[i] == MMO_CHAR_SPACE)
            i++;
    }
    Window_CopyToVRAM(window);
    return i;
}

int platrevamp_mail_paint(Window *windows, int heap)
{
    mmo_charcode subject[MMO_MAIL_SUBJECT_MAX + 1];
    mmo_charcode body[MMO_MAIL_BODY_MAX + 1];
    enum HeapID hid = (enum HeapID)heap;
    int clipped = 0;

    if (!s_show || windows == NULL)
        return 0;

    mmo_utf8_to_charcode(s_subject, subject, MMO_MAIL_SUBJECT_MAX + 1);
    mmo_utf8_to_charcode(s_body, body, MMO_MAIL_BODY_MAX + 1);
    if (subject[0] != MMO_CHAR_EOS) {
        int used = wrap_paint(&windows[0], hid, subject, MAIL_LINES);

        clipped |= (subject[used] != MMO_CHAR_EOS);
    }
    if (body[0] != MMO_CHAR_EOS) {
        int used = wrap_paint(&windows[1], hid, body, MAIL_LINES);

        if (body[used] != MMO_CHAR_EOS) {
            int used2 = wrap_paint(&windows[2], hid, body + used, MAIL_LINES);

            clipped |= (body[used + used2] != MMO_CHAR_EOS);
        }
    }
    if (clipped)
        printf("platrevamp: mail text clipped to the three sentence windows\n");
    return 1;
}

void platrevamp_mail_attach(platrevamp_client *c)
{
    s_client = c;
    s_args = NULL;
    s_opened = 0;
    s_show = 0;
    s_pending = 0;
    s_asked_id = 0;
    hold_text(NULL, NULL);
    s_show = 0;
    if (want_open() && !s_armed) {
        s_armed = 1;
        printf("platrevamp: mail viewer armed\n");
    }
}

void platrevamp_mail_mark_pending(void)
{
    s_pending = 1;
}

void platrevamp_mail_pump(FieldSystem *fs)
{
    if (s_args == NULL)
        return;
    if (fs != NULL && FieldSystem_HasChildProcess(fs))
        return;
    MailAppArgs_Free(s_args);
    s_args = NULL;
    s_show = 0;
    printf("platrevamp: mail viewer closed\n");
}

int platrevamp_mail_try_open(FieldSystem *fs)
{
    SaveData *save;
    const platrevamp_mail *box;
    const mmo_mail *letter;
    const char *name;
    const char *kind;
    int demo;

    if (fs == NULL)
        return 0;
    if (!want_open() && !s_pending)
        return 0;
    if (s_opened)
        return 0;
    if (fs->task != NULL || !FieldSystem_IsRunningFieldMap(fs)
        || FieldSystem_HasChildProcess(fs)) {
        s_pending = 1;
        return 0;
    }

    box = platrevamp_client_mail(s_client);
    letter = pick_letter(box);
    if (box != NULL && box->valid && letter == NULL) {
        printf("platrevamp: mail inbox empty, not opening the viewer\n");
        s_pending = 0;
        s_opened = 1;
        return 0;
    }
    demo = (letter == NULL);

    if (!demo && letter->body[0] == '\0' && s_client != NULL
        && letter->mail_id != 0 && s_asked_id != letter->mail_id) {
        if (platrevamp_client_mail_read(s_client, letter->mail_id) == 0) {
            s_asked_id = letter->mail_id;
            printf("platrevamp: asking for mail %lld\n",
                   (long long)letter->mail_id);
            s_pending = 1;
            return 0;
        }
    }

    save = FieldSystem_GetSaveData(fs);
    if (save == NULL)
        return 0;

    s_args = MailAppArgs_New_Check(save, 0, HEAP_ID_FIELD2);
    if (s_args == NULL || s_args->mail == NULL) {
        printf("platrevamp: mail viewer would not allocate\n");
        s_args = NULL;
        s_pending = 0;
        return 0;
    }

    if (demo) {
        name = "MAIL";
        hold_text("Hello",
                  "The letter is the server's. This is the screen the game already draws.");
        kind = "demo";
    } else {
        name = letter_name(box, letter);
        hold_text(letter->subject, letter->body);
        kind = box->listed_sent ? "sent" : "inbox";
    }
    set_mail_name(s_args->mail, name);

    FieldSystem_StartChildProcess(fs, &gMailAppArgsTemplate, s_args);
    s_opened = 1;
    s_pending = 0;
    if (demo) {
        printf("platrevamp: mail viewer opened (%s)\n", kind);
    } else {
        printf("platrevamp: mail viewer opened (%s id %lld)\n",
               kind, (long long)letter->mail_id);
    }
    return 1;
}

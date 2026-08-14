/* handoff.c — the login-stream game-server handoff codecs. See handoff.h. */
#include "handoff.h"

#include "login.h"  /* MMO_LOGIN_AUTHED */

void mmo_handoff_write_reqlist(mmo_wbuf *body)
{
    (void)body;  /* RequestGameServerList has an empty body */
}

void mmo_handoff_write_join(mmo_wbuf *body, u8 gs_id)
{
    mmo_put_u8(body, gs_id);
}

int mmo_handoff_read_serverlist(const u8 *body, size_t n, mmo_gameserver *out)
{
    out->found = 0;
    out->id = 0;
    out->name[0] = '\0';

    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    u8 count = mmo_get_u8(&r);
    if (count == 0) {
        /* Empty list still carries two trailing U8s (GameServerListPacketCodec). */
        mmo_get_u8(&r);
        mmo_get_u8(&r);
        return r.err ? -1 : 0;
    }

    /* A leading U8 (the first server's id) precedes the entries. */
    mmo_get_u8(&r);
    for (u8 i = 0; i < count; i++) {
        u8 id = mmo_get_u8(&r);
        char name[64];
        mmo_get_utf16_nt(&r, name, sizeof name);
        mmo_get_u16le(&r);          /* currentPlayers */
        mmo_get_u16le(&r);          /* maxPlayers */
        int joinable = mmo_get_bool(&r);
        if (r.err)
            return -1;
        if (joinable && !out->found) {
            out->found = 1;
            out->id = id;
            size_t j = 0;
            for (; name[j] && j < sizeof out->name - 1; j++)
                out->name[j] = name[j];
            out->name[j] = '\0';
        }
    }
    return 0;
}

int mmo_handoff_read_nodes(const u8 *body, size_t n, mmo_gs_nodes *out)
{
    mmo_rbuf r;
    mmo_rbuf_init(&r, body, n);

    out->login_state = mmo_get_u8(&r);
    out->user_id = 0;
    out->token_len = 0;
    out->port = 0;
    if (r.err)
        return -1;
    if (out->login_state != MMO_LOGIN_AUTHED)
        return 0;  /* nothing more on the wire for a non-AUTHED reply */

    out->user_id = mmo_get_s32le(&r);
    out->token_len = mmo_get_bytes_u8(&r, out->token, sizeof out->token);
    mmo_get_u8(&r);                     /* gameServerId */
    u8 addr[16];
    mmo_get_bytes_u8(&r, addr, sizeof addr);   /* localAddress */
    char host[64];
    mmo_get_utf16_nt(&r, host, sizeof host);   /* localHostname */
    out->port = (u16)mmo_get_s32le(&r);        /* port (S32LE) */

    if (r.err || out->token_len != MMO_SESSION_TOKEN_LEN)
        return -1;
    return 0;
}

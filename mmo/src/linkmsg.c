/* linkmsg.c -- see linkmsg.h. */
#include "linkmsg.h"

int mmo_link_message_ok(const u8 *data, int len, int from)
{
    const u8 *body;
    int size;

    if (data == NULL || len < MMO_LINK_MSG_HEADER
        || len > MMO_LINK_MSG_HEADER + MMO_LINK_MSG_BODY_MAX)
        return 0;
    size = data[2] | (data[3] << 8);
    if (size != len - MMO_LINK_MSG_HEADER || data[1] >= MMO_LINK_BATTLERS)
        return 0;
    body = data + MMO_LINK_MSG_HEADER;

    switch (data[0]) {
    case MMO_LINK_TO_SERVER:
        return size >= 1;
    case MMO_LINK_TO_CLIENT:
        return from == 0 && size >= 1 && body[0] < MMO_LINK_COMMANDS;
    case MMO_LINK_TO_QUEUE:
        /* CommandClearMsg: the command, then the net id that finished it */
        return size >= 2 && body[0] != 0 && body[1] == from;
    }
    return 0;
}

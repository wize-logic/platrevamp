/*
 * The WM wireless manager's ARM7 half, behind PXI tag 10 -- a radio that is
 * up and hears nothing.
 *
 * WHY IT EXISTS. The main menu scans for a nearby DS (Ranger, a Wii, a
 * Mystery Gift) on every visit: CommManager_InitializeSearchParty starts
 * the WVR radio (tag 15, pc_wvr.c) and then the WM library, whose every
 * command is a block sent over tag 10 for the ARM7 to answer. With nothing
 * answering, WirelessManager sat at BUSY forever, CommTask_EndConnection
 * could never reach CommTask_End, CommManager_Free never ran -- and it is
 * CommManager_Free that calls WirelessDriver_Shutdown. So the driver stayed
 * CONNECTED for the rest of the process, WirelessDriver_Initialized() said
 * TRUE, and every battle's BattleMain_SetNetworkIconStrength created the
 * network-strength icon at (240,0) over tiles nothing had loaded: the
 * corrupted "wifi icon" in every wild and trainer battle.
 * The Underground's "communication error" a hundred frames after the hole
 * was the same stall seen from another screen.
 *
 * WHAT IT MODELS. The SDK ships the real ARM7 handlers
 * (subprojects/NitroSDK-4.2.30001/libraries/wm_arm7/src/req_*.c), and each one below
 * is that handler minus the WL hardware: the same state checks, the same
 * reply struct, the same state transitions. A scan completes with
 * WM_STATECODE_PARENT_NOT_FOUND because there is no one in the air, which is
 * exactly what a console alone in a room reports. Commands this port has no
 * traffic for (parent/child connection, MP data) answer WM_ERRCODE_FAILED --
 * a legal reply the game's state machines already handle -- and say so once
 * on stderr, so the day the union room is wanted the missing handler is
 * named rather than silent.
 *
 * THE REPLY IS DEFERRED TO THE NEXT FRAME, AND THAT IS LOAD-BEARING. The
 * WVR and RTC models answer inside PXI_SendWordByFifo. WM cannot: the game's
 * WirelessManager_FinishStartScan issues the next WM_StartScan from inside
 * the callback, so a synchronous reply would recurse StartScan -> reply ->
 * StartScan without bound until the 120-frame search timer, which never
 * ticks inside the recursion, ended it. Hardware answers a scan after
 * maxChannelTime milliseconds, from the ARM7's own time; here the reply is
 * delivered at the following OS_Halt (pc_wm_frame), which is one frame
 * later, deterministic, and outside the sender's stack -- also the reason
 * WMi_SendCommand's own post-send bookkeeping (OS_SendMessage of the block)
 * exists before WmReceiveFifo dispatches, as it does on a console.
 *
 * THE PROTOCOL, from libraries/wm/src/wm_system.c:
 *   command  a 256-byte block: u16 apiid at +0, then u32 arguments at +4
 *            (WMi_SendCommand), or the request struct itself for the
 *            WMi_SendCommandDirect family (WM_StartScan sends WMStartScanReq).
 *            The ARM7 releases it by setting WM_API_REQUEST_ACCEPTED (bit 15)
 *            in its apiid; WmGetCommandBuffer4Arm7 refuses a block without it.
 *   reply    a callback struct written into fifo7to9 -- the buffer named by
 *            INITIALIZE's third argument -- whose address is sent back on tag
 *            10; WmReceiveFifo dispatches on its apiid.
 *   status   the WMStatus named by INITIALIZE's second argument; the ARM9
 *            reads state/allowedChannel from it directly (WMi_CheckStateEx).
 *
 * THE ALLOWED-CHANNEL WORD. This SDK (SDK_VERSION_WL 28300) builds
 * WM_GetAllowedChannel as a read of the halfword the console's boot leaves
 * after the NVRAM profile in shared work (wm_sync.c, WM_PRECALC_ALLOWEDCHANNEL).
 * A zero there is "no channels" and WirelessManager_StartScan raises
 * COMM_ERROR_RESET_SAVEPOINT before sending a single command, so it is
 * published here from the same expression the SDK reads with. The value is
 * what the ARM7 stub computes for a retail firmware's thirteen enabled
 * channels (0x3FFE, melonDS's default too): WMSP_GetAllowedChannel picks the
 * lowest, middle and highest -- channels 1, 7 and 13 -- and its convention
 * is bit (channel-1), the one WirelessManager_StartScan's loop uses.
 */
#include <nitro.h>
#include <nitro/wm.h>
#include <nitro/pxi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern void pc_pxi_set_responder(int tag, void (*fn)(u32 data));
extern void pc_pxi_reply(int tag, u32 data);

/* Enabled channels as the firmware carries them (bit n = channel n), and
 * the three the stub allows a parent to use, in the ARM9's (channel-1) bits. */
#define PC_WM_ENABLED_CHANNELS 0x3FFEu
#define PC_WM_ALLOWED_CHANNELS 0x1041u

static WMStatus *sStatus;   /* INITIALIZE's second argument */
static u32 *sFifo7to9;      /* INITIALIZE's third argument */
static int sTrace = -1;

/* Replies waiting for the next frame. One at a time is what the game ever
 * has in flight; the ring is deeper so a second command in the same frame
 * is queued rather than lost, and overflow is a model bug, not a drop. */
#define PC_WM_PENDING_MAX 4
static struct {
    u8 payload[WM_FIFO_BUF_SIZE];
    u32 len;
    int end;    /* WM_APIID_END: WM_Finish follows, forget the buffers */
} sPending[PC_WM_PENDING_MAX];
static int sPendingCount;

static u32 sWarnedApi[(WM_APIID_ASYNC_KIND_MAX + 31) / 32];

static void trace(const char *fmt, ...)
{
    va_list ap;
    if (sTrace < 0) {
        sTrace = getenv("PC_TRACE_WM") != NULL;
    }
    if (!sTrace) {
        return;
    }
    va_start(ap, fmt);
    fputs("pc_wm: ", stderr);
    vfprintf(stderr, fmt, ap);
    fputc('\n', stderr);
    va_end(ap);
}

static void queue_reply(const void *payload, u32 len, int end)
{
    if (sPendingCount == PC_WM_PENDING_MAX) {
        fprintf(stderr, "pc_wm: %d WM replies pending at once; the model "
                        "assumed the game waits for each\n", sPendingCount);
        abort();
    }
    memset(sPending[sPendingCount].payload, 0, WM_FIFO_BUF_SIZE);
    memcpy(sPending[sPendingCount].payload, payload, len);
    sPending[sPendingCount].len = len;
    sPending[sPendingCount].end = end;
    sPendingCount++;
}

static void reply_plain(u16 apiid, u16 errcode)
{
    WMCallback cb;
    memset(&cb, 0, sizeof cb);
    cb.apiid = apiid;
    cb.errcode = errcode;
    queue_reply(&cb, sizeof cb, apiid == WM_APIID_END && errcode == WM_ERRCODE_SUCCESS);
}

static void set_state(u16 state)
{
    if (sStatus != NULL) {
        sStatus->state = state;
    }
}

static u16 state(void)
{
    return sStatus != NULL ? sStatus->state : WM_STATE_READY;
}

/* A handler that moves one state to the next, or answers ILLEGAL_STATE the
 * way req_Enable.c and its siblings do when asked from the wrong one. */
static void step(u16 apiid, u16 from, u16 to)
{
    if (state() != from) {
        reply_plain(apiid, WM_ERRCODE_ILLEGAL_STATE);
        return;
    }
    set_state(to);
    reply_plain(apiid, WM_ERRCODE_SUCCESS);
}

static void power_on_channels(void)
{
    /* req_PowerOn.c: the WL chip's enabled mask and the allowed set derived
     * from it, both stored for the ARM9 and for START_SCAN's own check. */
    sStatus->enableChannel = PC_WM_ENABLED_CHANNELS;
    sStatus->allowedChannel = PC_WM_ALLOWED_CHANNELS;
}

static void start_scan(const WMStartScanReq *req)
{
    WMStartScanCallback cb;
    u16 now = state();

    memset(&cb, 0, sizeof cb);
    cb.apiid = WM_APIID_START_SCAN;
    cb.state = WM_STATECODE_PARENT_NOT_FOUND;

    if (now != WM_STATE_IDLE && now != WM_STATE_CLASS1 && now != WM_STATE_SCAN) {
        cb.errcode = WM_ERRCODE_ILLEGAL_STATE;
    } else if (req->channel == 0
               || !((1u << req->channel) & sStatus->enableChannel)) {
        cb.errcode = WM_ERRCODE_INVALID_PARAM;
    } else {
        /* req_StartScan.c: IDLE passes through CLASS1 into SCAN, the scan
         * runs, and nobody is there. */
        sStatus->pInfoBuf = req->scanBuf;
        sStatus->scan_channel = req->channel;
        sStatus->state = WM_STATE_SCAN;
        cb.errcode = WM_ERRCODE_SUCCESS;
        cb.channel = req->channel;
        cb.linkLevel = WM_LINK_LEVEL_0;
    }
    queue_reply(&cb, sizeof cb, 0);
}

static void wm_respond(u32 data)
{
    u16 *blk = (u16 *)(uintptr_t)data;
    u32 *args = (u32 *)(uintptr_t)data;
    u16 apiid;

    if (data == 0) {
        return;
    }
    apiid = (u16)(blk[0] & ~WM_API_REQUEST_ACCEPTED);
    trace("command %u in state %u", apiid, state());

    switch (apiid) {
    case WM_APIID_INITIALIZE:
        /* WMi_InitializeEx: (WM7, status, fifo7to9, miscFlags). The
         * all-in-one init leaves the radio powered and IDLE. */
        sStatus = (WMStatus *)(uintptr_t)args[2];
        sFifo7to9 = (u32 *)(uintptr_t)args[3];
        sStatus->state = WM_STATE_IDLE;
        power_on_channels();
        reply_plain(apiid, WM_ERRCODE_SUCCESS);
        break;
    case WM_APIID_RESET:
        /* req_Reset.c ends in IDLE from anywhere the ARM9 lets it be sent. */
        set_state(WM_STATE_IDLE);
        reply_plain(apiid, WM_ERRCODE_SUCCESS);
        break;
    case WM_APIID_END:
        step(apiid, WM_STATE_IDLE, WM_STATE_READY);
        break;
    case WM_APIID_ENABLE:
        step(apiid, WM_STATE_READY, WM_STATE_STOP);
        break;
    case WM_APIID_DISABLE:
        step(apiid, WM_STATE_STOP, WM_STATE_READY);
        break;
    case WM_APIID_POWER_ON:
        if (state() == WM_STATE_STOP) {
            power_on_channels();
        }
        step(apiid, WM_STATE_STOP, WM_STATE_IDLE);
        break;
    case WM_APIID_POWER_OFF:
        step(apiid, WM_STATE_IDLE, WM_STATE_STOP);
        break;
    case WM_APIID_START_SCAN:
        start_scan((const WMStartScanReq *)(uintptr_t)data);
        break;
    case WM_APIID_END_SCAN:
        step(apiid, WM_STATE_SCAN, WM_STATE_IDLE);
        break;
    case WM_APIID_SET_LIFETIME:
        /* req_SetLifeTime.c stores timeouts the MP path would use; there
         * is no MP path, so accepting is the whole of it. */
        reply_plain(apiid, WM_ERRCODE_SUCCESS);
        break;
    default:
        if (apiid < WM_APIID_ASYNC_KIND_MAX
            && !(sWarnedApi[apiid / 32] & (1u << (apiid % 32)))) {
            sWarnedApi[apiid / 32] |= 1u << (apiid % 32);
            fprintf(stderr, "pc_wm: WM command %u answered FAILED -- "
                            "no ARM7 handler modeled for it yet\n", apiid);
        }
        reply_plain(apiid, WM_ERRCODE_FAILED);
        break;
    }

    /* wmsp_request.c: the block goes back to the ARM9 marked accepted. */
    blk[0] = (u16)(apiid | WM_API_REQUEST_ACCEPTED);
}

/* The frame boundary: deliver what the previous frame's commands earned.
 * Only what was pending on entry -- a callback that sends a new command
 * queues a reply for the frame after, as the hardware's latency would. */
void pc_wm_frame(void)
{
    int n = sPendingCount;
    int i;

    for (i = 0; i < n; i++) {
        u32 *frame = sFifo7to9;
        if (frame == NULL) {
            break;
        }
        memcpy(frame, sPending[i].payload, WM_FIFO_BUF_SIZE);
        trace("reply apiid %u errcode %u", ((u16 *)frame)[0], ((u16 *)frame)[1]);
        pc_pxi_reply(PXI_FIFO_TAG_WM, (u32)(uintptr_t)frame);
        if (sPending[i].end) {
            /* WmReceiveFifo ran WM_Finish: the buffers are the game's again. */
            sStatus = NULL;
            sFifo7to9 = NULL;
        }
    }
    if (sPendingCount > n) {
        memmove(&sPending[0], &sPending[n], (sPendingCount - n) * sizeof sPending[0]);
    }
    sPendingCount -= n;
}

int pc_wm_init(void)
{
    /* The console-state half of the boot: the word WM_GetAllowedChannel
     * reads, at the address wm_sync.c computes it from. */
    u16 *allowed = (u16 *)((u32)(OS_GetSystemWork()->nvramUserInfo)
                           + ((sizeof(NVRAMConfig) + 3) & ~0x00000003u) + 6);
    *allowed = PC_WM_ALLOWED_CHANNELS;

    pc_pxi_set_responder(PXI_FIFO_TAG_WM, wm_respond);
    return 0;
}

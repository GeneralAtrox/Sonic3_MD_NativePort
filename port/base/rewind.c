/* The guest and the session recorder travel together. File loads, unsafe
 * intervals and changes of provider invalidate the old timeline. No guest
 * memory is inspected here. The save-state kits unwind their stacks through
 * their existing save_state_poll return path. */
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "rewind.h"
#include "rewind_limits.h"
#include "save_state.h"
#include "session.h"
#include "host.h"
#include "frame_diag.h"

const char *host_online_locked(void);
void host_notice(const char *utf8);
const ConsoleRewindOps *console_rewind_ops;

static size_t retained;
typedef struct Checkpoint {
    u32 vb;
    SessionCursor cursor;
    size_t bytes;
    void *token;
} Checkpoint;
static Checkpoint history[REWIND_SLOTS];
static unsigned count;
static const ConsoleRewindOps *provider;
static volatile LONG requested, scrub;
static u32 target, test_at, test_to, shot_at;
static const char *shot_path;

int rewind_available(int gameplay)
{
    if (host_fixed_clock() || session_replaying() || host_online_locked()) return 0;
    if (!gameplay) return 1;
    if (console_rewind_ops)
        return console_rewind_ops->step_back ||
               (console_rewind_ops->capture && console_rewind_ops->restore && console_rewind_ops->release);
    return !(port_console.flags & PORT_CONSOLE_STATE_REPLAY) && save_state_offered();
}

static void release(Checkpoint *p)
{
    if (provider) provider->release(p->token);
    else save_state_free((SaveStateIn *)p->token);
    retained -= p->bytes;
    p->token = NULL;
}

int rewind_evict_oldest(void)
{
    if (!count) return 0;
    release(history);
    memmove(history, history + 1, sizeof history[0] * --count);
    return 1;
}

void rewind_reset(void)
{
    while (count) release(&history[--count]);
    target = 0;
    provider = console_rewind_ops;
    frame_diag_reset();
}

void rewind_request(int visual)
{
    InterlockedExchange(visual ? &scrub : &requested, 1);
}

void rewind_key(void)
{
    rewind_request(!rewind_available(1));
}

void rewind_pads(const HostPad *pad, u32 n)
{
    static int down;
    int held = 0;
    for (u32 i = 0; i < n && !held; i++) held = input_bind_held(INPUT_BIND_REWIND, &pad[i]);
    if (held && !down) rewind_request(!rewind_available(1));
    down = held;
}

int rewind_option(const char *arg, const char *value)
{
    if (!strcmp(arg, "--rewind-test")) {
        if (sscanf_s(value, "%u->%u", &test_at, &test_to) < 1) return 0;
    } else if (!strcmp(arg, "--scrub-at")) shot_at = (u32)strtoul(value, NULL, 10);
    else if (!strcmp(arg, "--scrub-shot")) shot_path = value;
    else return 0;
    return 2;
}

u32 rewind_checkpoint(u32 vb)
{
    if (!rewind_available(1)) return 0;
    if (console_rewind_ops && console_rewind_ops->step_back) {
        return console_rewind_ops->seek ? console_rewind_ops->seek(vb, 0) : 0;
    }
    for (unsigned i = count; i; i--) if (history[i-1].vb <= vb) return history[i-1].vb;
    return 0;
}

void rewind_resume(u32 vb) { target = rewind_checkpoint(vb); }

static int safe(void)
{
    return rewind_available(1) && (!provider || !provider->safe || provider->safe());
}

int rewind_safe_point(int load)
{
    u32 vb = port_vblank_count();
    if (provider != console_rewind_ops || !safe() || (provider && provider->step_back)) {
        rewind_reset();
        return 0;
    }
    if (load) {
        u32 wanted = target;
        target = 0;
        for (unsigned i = count; i; i--) {
            Checkpoint *p = &history[i-1];
            if (p->vb != wanted) continue;
            if (!(provider ? provider->restore(p->token) : save_state_apply((const SaveStateIn *)p->token))) break;
            session_truncate(&p->cursor);
            while (count > i) release(&history[--count]);
            frame_diag_truncate(p->vb);
            port_log("rewind: restored %u -> %u, pad reads %u\n", vb, p->vb, p->cursor.reads);
            return 1;
        }
        host_notice("Could not restore this checkpoint");
        return 0;
    }
    size_t bytes = 0, limit = rewind_budget();
    void *token = provider ? provider->capture(vb) : save_state_snapshot(&bytes);
    if (!token) return 0;
    if (bytes > limit) {
        save_state_free((SaveStateIn *)token);
        return 0;
    }
    while (count == REWIND_SLOTS || retained + bytes > limit) rewind_evict_oldest();
    retained += bytes;
    Checkpoint *p = &history[count++];
    p->vb = vb, p->token = token, p->bytes = bytes;
    session_cursor(&p->cursor);
    return 0;
}

void rewind_tick(u32 vb)
{
    u32 step = port_console.tick_hz ? port_console.tick_hz : 60u;
    if (provider != console_rewind_ops || (count && vb < history[count-1].vb)) rewind_reset();
    if (!safe()) {
        if (count || target) rewind_reset();
        InterlockedExchange(&requested, 0);
        return;
    }
    while (count && vb - history[0].vb > REWIND_SECONDS * step) rewind_evict_oldest();
    if (provider && provider->step_back) {
        if (InterlockedExchange(&requested, 0) || target) {
            u32 wanted = target;
            target = 0;
            if (wanted ? !provider->seek(wanted, 1) : !provider->step_back(5)) host_notice("No rewind checkpoint available");
        }
        return;
    }
    if (InterlockedExchange(&requested, 0) || (test_at && vb >= test_at)) {
        u32 to = vb > 5 * step ? vb - 5 * step : 0;
        if (test_at && vb >= test_at) {
            if (test_to) to = test_to;
            test_at = 0;
        }
        rewind_resume(to);
        if (!target && count) target = history[0].vb;
        if (!target) host_notice("No rewind history yet");
    }
    if (!target && (!vb || vb % step || (count && history[count-1].vb == vb))) return;
    if (provider) {
        rewind_safe_point(target != 0);
    } else {
        LONG r = (target ? SAVE_STATE_LOAD : SAVE_STATE_SAVE) << 8 | REWIND_SLOT;
        /* Saturn can wait many blanks for a safe capture. A load can run
         * sooner, so let it replace our own capture, never a manual save. */
        if (InterlockedCompareExchange(&save_state_pending, r, 0) && target)
            InterlockedCompareExchange(&save_state_pending, r, SAVE_STATE_SAVE << 8 | REWIND_SLOT);
    }
}

void rewind_frame(void)
{
    int test = shot_at && port_vblank_count() >= shot_at;
    if (test) {
        shot_at = 0;
        port_log("scrub: ring=%zu bytes, base checkpoints=%u payload=%zu bytes, budget=%zu bytes\n",
                 frame_history_bytes(), count, retained, rewind_budget());
    }
    if ((InterlockedExchange(&scrub, 0) || test) && rewind_available(0)) rewind_modal(test ? shot_path : NULL);
    if (console_rewind_ops) rewind_tick(port_vblank_count());
    else if (!rewind_available(1)) InterlockedExchange(&requested, 0);
}

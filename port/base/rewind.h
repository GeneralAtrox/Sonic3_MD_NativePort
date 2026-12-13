/* Game-thread history. Window/input code only posts commands. */
#ifndef PORT_REWIND_H
#define PORT_REWIND_H
#include "base.h"
#ifdef __cplusplus
extern "C" {
#endif
enum { REWIND_SLOT = 254 };
int rewind_available(int gameplay);
void rewind_request(int scrub);
void rewind_key(void);
void rewind_pads(const HostPad *pad, u32 count);
void rewind_tick(u32 vb); /* save_state_tick, after file requests */
int rewind_safe_point(int load);
void rewind_reset(void);
int rewind_evict_oldest(void); /* shared-block provider under budget pressure */
int rewind_option(const char *arg, const char *value);
void rewind_frame(void); /* after a non-interpolated frame, at scene_dump_poll */
u32 rewind_checkpoint(u32 vb); /* actual restart position, 0 if unavailable */
void rewind_ui(void *window, void (*event)(const void *), const char *shot);
void rewind_modal(const char *shot);
void rewind_resume(u32 vb);
int scene_history_dump(int age);
#ifdef __cplusplus
}
#endif
#endif

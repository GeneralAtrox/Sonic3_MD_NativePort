#ifndef PORT_ADDON_H
#define PORT_ADDON_H
#include "base.h"
#include "console.h"
#ifdef __cplusplus
extern "C" {
#endif

#define PORT_ADDONS_MAX 32u
enum { PORT_ADDON_LIVE = 1, PORT_ADDON_SAVE_ISOLATED = 2, PORT_ADDON_MOD_VM = 4 };
typedef struct PortAddon {
    const char *name, *label, *description, *menu;
    int default_on;
    unsigned flags;
    int (*available)(void);
    int (*init)(void); /* refusal must leave no hooks or other side effects */
    void (*shutdown)(void);
    void (*reset)(void);
} PortAddon;
typedef struct PortAddons {
    const PortAddon *const *items;
    unsigned n;
} PortAddons;
extern const PortAddons port_game_addons;
int port_addon_register(const PortAddon *addon);
int port_addons_option(const char *arg, const char *value); /* consumed, or -1 for bad arguments */
int port_addons_list_requested(void);
void port_addons_init(int play_run);
void port_addons_shutdown(void);
void port_addons_reset(void);
int port_addons_pick(int tag, int index);
int port_addon_enabled(const char *name);
u32 port_addons_active_mask(void);
const PortAddon *port_addon_info(unsigned index);
const PortMenuItem *port_addons_menu(unsigned *count);

#ifdef __cplusplus
}
#endif
#endif

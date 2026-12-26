#include "display_ui.h"

#include <inttypes.h>

#include "esp_log.h"
#include "lvgl.h"
#include "ui/controller_ui.h"

typedef enum {
    SCREEN_BOOTING,
    SCREEN_ERROR,
    SCREEN_LOADING,
    SCREEN_SIGN_IN,
    SCREEN_SELECTION,
    SCREEN_DISPENSING,
    SCREEN_MAINTENANCE,
} display_screen_t;

static lv_obj_t *screen;
static display_screen_t current_screen;

static lv_obj_t *screen_create(display_screen_t kind)
{
    switch (kind) {
    case SCREEN_BOOTING: return booting_create();
    case SCREEN_ERROR: return system_fault_create();
    case SCREEN_LOADING: return loading_create();
    case SCREEN_SIGN_IN: return sign_in_create();
    case SCREEN_SELECTION: return capsule_select_create();
    case SCREEN_DISPENSING: return dispensing_create();
    case SCREEN_MAINTENANCE: return maintenance_create();
    }
    return NULL;
}

static lv_obj_t *widget(const char *name)
{
    lv_obj_t *obj = lv_obj_find_by_name(screen, name);
    configASSERT(obj != NULL);
    return obj;
}

static void set_message(const char *name, const char *text)
{
    lv_obj_t *label = widget(name);
    lv_label_set_text(label, text);
    lv_obj_set_hidden(label, !*text);
}

static display_screen_t screen_for(const machine_state_snapshot_t *machine)
{
    switch (machine->state) {
    case MACHINE_BOOTING: return SCREEN_BOOTING;
    case MACHINE_OUT_OF_SERVICE: return SCREEN_ERROR;
    case MACHINE_MAINTENANCE: return SCREEN_MAINTENANCE;
    case MACHINE_IDLE:
    case MACHINE_WORKING:
        switch (machine->phase) {
        case MACHINE_PHASE_LOGIN: return SCREEN_SIGN_IN;
        case MACHINE_PHASE_LOADING: return SCREEN_LOADING;
        case MACHINE_PHASE_SELECTION: return SCREEN_SELECTION;
        case MACHINE_PHASE_DISPENSING: return SCREEN_DISPENSING;
        }
    }
    ESP_LOGE("display", "Unknown machine state/phase: %d/%d", machine->state, machine->phase);
    return SCREEN_ERROR;
}

static void update_selection(const machine_state_snapshot_t *machine,
                             const user_auth_snapshot_t *auth, const machine_snapshot_t *identity)
{
    lv_label_set_text(widget("user_name"), auth->name);
    lv_label_set_text_fmt(widget("budget"), "Budget left: %" PRId64 " capsules", auth->remaining_capsules);
    set_message("message", machine->message);
    const bool valid = identity && machine->selected_index >= 0 &&
        (size_t)machine->selected_index < identity->module_count;
    if (valid) {
        const machine_module_t *module = &identity->modules[machine->selected_index];
        const char *reason = machine_module_unavailable_reason(module);
        lv_label_set_text_fmt(widget("selected"), "%s%s%s", module->flavor_name,
                              reason ? "\n" : "", reason ? reason : "");
    } else {
        lv_label_set_text(widget("selected"), "Selection is no longer available");
    }

    lv_obj_t *list = widget("alternatives");
    size_t row = 0;
    if (identity) {
        for (size_t i = 0; i < identity->module_count; ++i) {
            if (valid && i == (size_t)machine->selected_index) continue;
            lv_obj_t *label = lv_obj_get_child(list, (int32_t)row);
            if (!label) {
                label = lv_label_create(list);
                lv_obj_set_width(label, lv_pct(100));
                lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_WRAP);
            }
            lv_label_set_text(label, identity->modules[i].flavor_name);
            ++row;
        }
    }
    if (row == 0) {
        lv_obj_t *label = lv_obj_get_child(list, 0);
        if (!label) label = lv_label_create(list);
        lv_label_set_text(label, "None");
        row = 1;
    }
    while (lv_obj_get_child_count(list) > row) lv_obj_delete(lv_obj_get_child(list, -1));
}

void display_ui_init(void)
{
    controller_ui_init("");
    lv_obj_t *previous = lv_screen_active();
    current_screen = SCREEN_BOOTING;
    screen = screen_create(current_screen);
    configASSERT(screen != NULL);
    lv_screen_load(screen);
    lv_obj_delete(previous);
}

void display_ui_update(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth,
                       const machine_snapshot_t *identity)
{
    display_screen_t kind = screen_for(machine);
    if (kind != current_screen) {
        lv_obj_t *next = screen_create(kind);
        configASSERT(next != NULL);
        lv_obj_t *previous = screen;
        screen = next;
        current_screen = kind;
        lv_screen_load(screen);
        lv_obj_delete(previous);
    }
    switch (kind) {
    case SCREEN_BOOTING:
        break;
    case SCREEN_ERROR:
        set_message("reason", machine->reason[0] ? machine->reason : "Unknown system fault");
        break;
    case SCREEN_SELECTION:
        update_selection(machine, auth, identity);
        break;
    case SCREEN_LOADING:
    case SCREEN_SIGN_IN:
    case SCREEN_DISPENSING:
    case SCREEN_MAINTENANCE:
        set_message("message", machine->message);
        break;
    }
}

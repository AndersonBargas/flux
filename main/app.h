#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "book.h"
#include "common.h"
#include "store.h"
#include "u8g2.h"
#include "ui.h"

#define FLUX_PATH_DEFAULT "/.flux.tsv"

typedef enum {
    FLUX_SCREEN_HOME = 0,
    FLUX_SCREEN_TIMELINE,
    FLUX_SCREEN_BALANCE,
    FLUX_SCREEN_REMINDERS,
    FLUX_SCREEN_REGISTRATIONS,
    FLUX_SCREEN_SETTINGS,
    FLUX_SCREEN_ACCOUNTS,
    FLUX_SCREEN_ACCOUNT_FORM,
    FLUX_SCREEN_ENTRIES,
    FLUX_SCREEN_ENTRY_FORM,
    FLUX_SCREEN_RULES_OUT,
    FLUX_SCREEN_RULES_IN,
    FLUX_SCREEN_RULE_FORM,
    FLUX_SCREEN_NEW_TXN,
    FLUX_SCREEN_TXN_DETAIL,
    FLUX_SCREEN_SETTLE,
} flux_screen_t;

typedef enum {
    FLUX_MODAL_NONE = 0,
    FLUX_MODAL_TEXT,
    FLUX_MODAL_AMOUNT,
    FLUX_MODAL_DATE,
    FLUX_MODAL_PICKER,
    FLUX_MODAL_CONFIRM,
} flux_modal_t;

typedef enum {
    FLUX_FIELD_NONE = 0,
    FLUX_FIELD_ACCOUNT_NAME,
    FLUX_FIELD_ACCOUNT_BANK,
    FLUX_FIELD_ACCOUNT_OWNER,
    FLUX_FIELD_ACCOUNT_INITIAL,
    FLUX_FIELD_ENTRY_NAME,
    FLUX_FIELD_ENTRY_AMOUNT,
    FLUX_FIELD_TXN_NAME,
    FLUX_FIELD_TXN_AMOUNT,
    FLUX_FIELD_TXN_DATE,
    FLUX_FIELD_SETTLE_AMOUNT,
    FLUX_FIELD_TXN_ACCOUNT,
    FLUX_FIELD_SETTLE_ACCOUNT,
} flux_field_t;

typedef enum {
    FLUX_PICK_ACCOUNT_TXN = 0,
    FLUX_PICK_ACCOUNT_SETTLE,
    FLUX_PICK_ACCOUNT_RULE,
    FLUX_PICK_ENTRY_TXN,
    FLUX_PICK_ENTRY_RULE,
} flux_picker_t;

typedef enum {
    FLUX_CONFIRM_DELETE_ACCOUNT = 0,
    FLUX_CONFIRM_DELETE_ENTRY,
    FLUX_CONFIRM_DELETE_RULE,
    FLUX_CONFIRM_DELETE_TXN,
} flux_confirm_t;

typedef enum {
    FLUX_KEYBOARD_LETTERS = 0,
    FLUX_KEYBOARD_DIGITS,
    FLUX_KEYBOARD_ACCENTS,
} flux_keyboard_page_t;

typedef enum {
    FLUX_KEY_UP = 0,
    FLUX_KEY_DOWN,
    FLUX_KEY_LEFT,
    FLUX_KEY_RIGHT,
    FLUX_KEY_ESCAPE,
} flux_key_t;

typedef enum {
    FLUX_ACT_NONE = 0,
    FLUX_ACT_BACK,
    FLUX_ACT_MODAL_BLOCK,
    FLUX_ACT_HOME_NEW,
    FLUX_ACT_HOME_TIMELINE,
    FLUX_ACT_HOME_BALANCE,
    FLUX_ACT_HOME_REMINDERS,
    FLUX_ACT_HOME_REGISTRATIONS,
    FLUX_ACT_HOME_SETTINGS,
    FLUX_ACT_OPEN_ACCOUNTS,
    FLUX_ACT_OPEN_ENTRIES,
    FLUX_ACT_OPEN_RULES_OUT,
    FLUX_ACT_OPEN_RULES_IN,
    FLUX_ACT_ADD_ACCOUNT,
    FLUX_ACT_ADD_ENTRY,
    FLUX_ACT_ADD_RULE,
    FLUX_ACT_ROW_ACCOUNT,
    FLUX_ACT_ROW_ENTRY,
    FLUX_ACT_ROW_RULE,
    FLUX_ACT_ROW_TXN,
    FLUX_ACT_ROW_REMINDER,
    FLUX_ACT_FIELD,
    FLUX_ACT_SAVE_ACCOUNT,
    FLUX_ACT_SAVE_ENTRY,
    FLUX_ACT_SAVE_RULE,
    FLUX_ACT_SAVE_TXN,
    FLUX_ACT_SAVE_SETTLE,
    FLUX_ACT_SETTLE_MARK,
    FLUX_ACT_SETTLE_DELETE,
    FLUX_ACT_SEG_IN,
    FLUX_ACT_SEG_OUT,
    FLUX_ACT_SEG_KNOWN,
    FLUX_ACT_SEG_ONE_OFF,
    FLUX_ACT_CHK_SETTLED,
    FLUX_ACT_CHK_SHIFT,
    FLUX_ACT_DAY_DEC,
    FLUX_ACT_DAY_INC,
    FLUX_ACT_PICK_ACCOUNT_TXN,
    FLUX_ACT_PICK_ACCOUNT_SETTLE,
    FLUX_ACT_PICK_ACCOUNT_RULE,
    FLUX_ACT_PICK_ENTRY_TXN,
    FLUX_ACT_PICK_ENTRY_RULE,
    FLUX_ACT_PAGE_PREV,
    FLUX_ACT_PAGE_NEXT,
    FLUX_ACT_PICK_OPTION,
    FLUX_ACT_PICK_CANCEL,
    FLUX_ACT_PICK_PREV,
    FLUX_ACT_PICK_NEXT,
    FLUX_ACT_KB_CHAR,
    FLUX_ACT_KB_SHIFT,
    FLUX_ACT_KB_BACKSPACE,
    FLUX_ACT_KB_SPACE,
    FLUX_ACT_KB_LAYOUT,
    FLUX_ACT_KB_CANCEL,
    FLUX_ACT_KB_DONE,
    FLUX_ACT_KP_DIGIT,
    FLUX_ACT_KP_DECIMAL,
    FLUX_ACT_KP_BACKSPACE,
    FLUX_ACT_KP_CLEAR,
    FLUX_ACT_KP_SIGN,
    FLUX_ACT_KP_CANCEL,
    FLUX_ACT_KP_DONE,
    FLUX_ACT_DATE_PREV_MONTH,
    FLUX_ACT_DATE_NEXT_MONTH,
    FLUX_ACT_DATE_PREV_YEAR,
    FLUX_ACT_DATE_NEXT_YEAR,
    FLUX_ACT_DATE_DAY,
    FLUX_ACT_DATE_TODAY,
    FLUX_ACT_DATE_CANCEL,
    FLUX_ACT_LANG_EN,
    FLUX_ACT_LANG_PT,
    FLUX_ACT_CUR_DOLLAR,
    FLUX_ACT_CUR_REAL,
    FLUX_ACT_FLUX_KB_OFF,
    FLUX_ACT_FLUX_KB_ON,
    FLUX_ACT_DELETE,
    FLUX_ACT_CLEAR_AMOUNT,
    FLUX_ACT_CONFIRM_YES,
    FLUX_ACT_CONFIRM_NO,
} flux_action_t;

typedef struct {
    ui_rect_t rect;
    uint16_t id;
    uint8_t action;
} flux_hit_t;

typedef struct {
    bool editing;
    uint16_t id;
    char name[FLUX_NAME_MAX];
    char bank[FLUX_BANK_MAX];
    char owner[FLUX_OWNER_MAX];
    int64_t initial_cents;
    char initial_text[24];
} flux_account_form_t;

typedef struct {
    bool editing;
    uint16_t id;
    uint8_t flow;
    char name[FLUX_NAME_MAX];
    bool has_amount;
    int64_t amount_cents;
    char amount_text[24];
} flux_entry_form_t;

typedef struct {
    bool editing;
    uint16_t id;
    uint8_t flow;
    uint16_t entry_id;
    uint16_t account_id;
    uint32_t days;
    bool shift;
} flux_rule_form_t;

typedef struct {
    uint8_t flow;
    bool known;
    uint16_t entry_id;
    char name[FLUX_NAME_MAX];
    flux_date_t date;
    bool has_amount;
    int64_t amount_cents;
    char amount_text[24];
    uint16_t account_id;
    bool settled;
} flux_txn_form_t;

typedef struct {
    uint16_t rule_id;
    uint16_t account_id;
    int64_t amount_cents;
    char amount_text[24];
    char name[FLUX_NAME_MAX];
    uint8_t flow;
    flux_date_t due;
} flux_settle_form_t;

typedef struct {
    uint16_t id;
    char label[FLUX_NAME_MAX + 8];
    char sub[FLUX_NAME_MAX + 16];
} flux_pick_option_t;

typedef struct {
    flux_book_t book;
    flux_settings_t settings;
    flux_io_t io;
    char data_path[FLUX_PATH_MAX];
    bool data_error;
    bool storage_dirty;
    bool os_text_active;
    bool request_screen_keyboard;
    bool request_screen_keyboard_hide;

    flux_screen_t screen;
    flux_screen_t back_screen;
    flux_modal_t modal;
    flux_field_t field;
    flux_field_t error_field;
    flux_confirm_t confirm;
    flux_picker_t picker_kind;

    ui_t ui;
    int width;
    int height;
    int ui_scale;
    flux_date_t today;

    flux_reminder_t reminders[FLUX_REMINDERS_MAX];
    int reminder_count;

    flux_hit_t hits[FLUX_HITS_MAX];
    int hit_count;
    bool hit_error;

    bool pointer_down;
    bool pressed_valid;
    int16_t press_x;
    int16_t press_y;
    int16_t pointer_x;
    int16_t pointer_y;
    flux_action_t pressed_action;
    uint16_t pressed_id;

    uint8_t list_page;
    uint8_t balance_page;
    uint8_t timeline_page;
    uint8_t reminder_page;

    flux_account_form_t account_form;
    flux_entry_form_t entry_form;
    flux_rule_form_t rule_form;
    flux_txn_form_t txn_form;
    flux_settle_form_t settle_form;

    uint16_t detail_txn_id;

    char edit_label[48];
    char edit_text[80];
    uint8_t edit_length;
    uint8_t edit_max;
    bool edit_shift;
    bool edit_sign;
    flux_keyboard_page_t keyboard_page;
    flux_date_t date_view;
    flux_date_t date_value;

    flux_pick_option_t picker[FLUX_ENTRIES_MAX];
    int picker_count;
    uint8_t picker_page;
    uint16_t picker_selected;

    char toast[96];
    bool toast_error;
    bool toast_active;
    uint64_t toast_until_us;

    uint64_t now_us;
    bool dirty;
} flux_app_t;

void flux_app_init(flux_app_t *app, const flux_io_t *io, const char *path,
                   flux_date_t today, int width, int height, uint64_t now_us);
void flux_app_render(flux_app_t *app, u8g2_t *g);
/* Returns true when the frame needs to be presented again. */
bool flux_app_pointer(flux_app_t *app, int x, int y, bool down);
void flux_app_pointer_reset(flux_app_t *app);
bool flux_app_key(flux_app_t *app, flux_key_t key);
bool flux_app_tick(flux_app_t *app, uint64_t now_us);
bool flux_app_set_today(flux_app_t *app, flux_date_t today);
void flux_app_set_ui_scale(flux_app_t *app, int scale);
bool flux_app_flush(flux_app_t *app);
bool flux_app_text_key(flux_app_t *app, uint8_t key);
void flux_app_screen_keyboard_result(flux_app_t *app, bool available);
void flux_app_data_changed(flux_app_t *app);

void flux_app_go_home(flux_app_t *app);
void flux_app_go_timeline(flux_app_t *app);
void flux_app_go_balance(flux_app_t *app);
void flux_app_go_reminders(flux_app_t *app);
void flux_app_go_registrations(flux_app_t *app);
void flux_app_go_settings(flux_app_t *app);
void flux_app_go_accounts(flux_app_t *app);
void flux_app_go_entries(flux_app_t *app);
void flux_app_go_rules(flux_app_t *app, flux_flow_t flow);
void flux_app_open_account_form(flux_app_t *app, uint16_t id);
void flux_app_open_entry_form(flux_app_t *app, uint16_t id, flux_flow_t flow);
void flux_app_open_rule_form(flux_app_t *app, uint16_t id, flux_flow_t flow);
void flux_app_open_new_txn(flux_app_t *app);
void flux_app_open_txn_detail(flux_app_t *app, uint16_t id);
bool flux_app_open_settle(flux_app_t *app, uint16_t rule_id);
void flux_app_text_edit(flux_app_t *app, flux_field_t field);
void flux_app_amount_edit(flux_app_t *app, flux_field_t field);
void flux_app_date_edit(flux_app_t *app, flux_field_t field);
void flux_app_toast(flux_app_t *app, const char *text, bool error, uint64_t now_us);
int flux_app_rule_count_for_flow(const flux_app_t *app, flux_flow_t flow);
int flux_app_entry_count_for_flow(const flux_app_t *app, flux_flow_t flow);
void flux_app_screens_render(flux_app_t *app);
void flux_app_hit(flux_app_t *app, ui_rect_t rect, flux_action_t action, uint16_t id);

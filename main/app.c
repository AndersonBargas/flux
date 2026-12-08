#include "app.h"

#include <stddef.h>
#include <stdint.h>

#include "dates.h"
#include "i18n.h"
#include "money.h"

static char app_store_buffer[32768];

static void app_refresh_reminders(flux_app_t *app);
static void app_keyboard_insert(flux_app_t *app, uint32_t codepoint);
static void app_keyboard_backspace(flux_app_t *app);

static uint8_t app_page_count(int count, int per_page)
{
    if (count <= 0 || per_page <= 0) {
        return 1U;
    }
    const int pages = (count + per_page - 1) / per_page;
    return pages > 255 ? 255U : (uint8_t)pages;
}

static void app_set_screen(flux_app_t *app, flux_screen_t screen, flux_screen_t back)
{
    if(app->os_text_active){
        app->os_text_active=false;
        app->request_screen_keyboard=false;
        app->request_screen_keyboard_hide=true;
    }
    app->screen = screen;
    app->back_screen = back;
    app->modal = FLUX_MODAL_NONE;
    app->field = FLUX_FIELD_NONE;
    app->dirty = true;
}

static flux_screen_t app_back_for_target(flux_app_t *app, flux_screen_t target)
{
    switch (target) {
    case FLUX_SCREEN_ACCOUNTS:
    case FLUX_SCREEN_ENTRIES:
    case FLUX_SCREEN_RULES_OUT:
    case FLUX_SCREEN_RULES_IN:
        return FLUX_SCREEN_REGISTRATIONS;
    case FLUX_SCREEN_ACCOUNT_FORM:
        return FLUX_SCREEN_ACCOUNTS;
    case FLUX_SCREEN_TXN_DETAIL:
        return FLUX_SCREEN_TIMELINE;
    case FLUX_SCREEN_SETTLE:
        return FLUX_SCREEN_REMINDERS;
    case FLUX_SCREEN_RULE_FORM:
        return app->rule_form.flow == (uint8_t)FLUX_FLOW_IN ?
            FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT;
    case FLUX_SCREEN_ENTRY_FORM:
        if (app->back_screen == FLUX_SCREEN_RULES_IN ||
            app->back_screen == FLUX_SCREEN_RULES_OUT ||
            app->back_screen == FLUX_SCREEN_ENTRIES) {
            return app->back_screen;
        }
        return FLUX_SCREEN_ENTRIES;
    default:
        return FLUX_SCREEN_HOME;
    }
}

static flux_screen_t app_back_target(flux_app_t *app)
{
    switch (app->screen) {
    case FLUX_SCREEN_ACCOUNT_FORM:
        return FLUX_SCREEN_ACCOUNTS;
    case FLUX_SCREEN_ENTRY_FORM:
        return app_back_for_target(app, FLUX_SCREEN_ENTRY_FORM);
    case FLUX_SCREEN_RULE_FORM:
        return app->rule_form.flow == (uint8_t)FLUX_FLOW_IN ?
            FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT;
    case FLUX_SCREEN_TXN_DETAIL:
        return FLUX_SCREEN_TIMELINE;
    case FLUX_SCREEN_SETTLE:
        return FLUX_SCREEN_REMINDERS;
    case FLUX_SCREEN_ACCOUNTS:
    case FLUX_SCREEN_ENTRIES:
    case FLUX_SCREEN_RULES_OUT:
    case FLUX_SCREEN_RULES_IN:
        return FLUX_SCREEN_REGISTRATIONS;
    case FLUX_SCREEN_TIMELINE:
    case FLUX_SCREEN_BALANCE:
    case FLUX_SCREEN_REMINDERS:
    case FLUX_SCREEN_REGISTRATIONS:
    case FLUX_SCREEN_SETTINGS:
    case FLUX_SCREEN_NEW_TXN:
        return FLUX_SCREEN_HOME;
    default:
        return FLUX_SCREEN_HOME;
    }
}

void flux_app_go_home(flux_app_t *app)
{
    app_refresh_reminders(app);
    app_set_screen(app, FLUX_SCREEN_HOME, FLUX_SCREEN_HOME);
}

void flux_app_go_timeline(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_TIMELINE, FLUX_SCREEN_HOME);
    app->timeline_page = 0U;
}

void flux_app_go_balance(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_BALANCE, FLUX_SCREEN_HOME);
    app->balance_page = 0U;
}

void flux_app_go_reminders(flux_app_t *app)
{
    app_refresh_reminders(app);
    app_set_screen(app, FLUX_SCREEN_REMINDERS, FLUX_SCREEN_HOME);
    app->reminder_page = 0U;
}

void flux_app_go_registrations(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_REGISTRATIONS, FLUX_SCREEN_HOME);
}

void flux_app_go_settings(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_SETTINGS, FLUX_SCREEN_HOME);
}

void flux_app_go_accounts(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_ACCOUNTS, FLUX_SCREEN_REGISTRATIONS);
    app->list_page = 0U;
}

void flux_app_go_entries(flux_app_t *app)
{
    app_set_screen(app, FLUX_SCREEN_ENTRIES, FLUX_SCREEN_REGISTRATIONS);
    app->list_page = 0U;
}

void flux_app_go_rules(flux_app_t *app, flux_flow_t flow)
{
    app_set_screen(app, flow == FLUX_FLOW_IN ? FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT,
                   FLUX_SCREEN_REGISTRATIONS);
    app->list_page = 0U;
}

int flux_app_rule_count_for_flow(const flux_app_t *app, flux_flow_t flow)
{
    int count = 0;
    for (uint16_t i = 0U; i < app->book.rule_count; i++) {
        const flux_entry_t *entry = flux_book_entry_const(&app->book, app->book.rules[i].entry_id);
        if (entry != NULL && entry->flow == (uint8_t)flow) {
            count++;
        }
    }
    return count;
}

int flux_app_entry_count_for_flow(const flux_app_t *app, flux_flow_t flow)
{
    int count = 0;
    for (uint16_t i = 0U; i < app->book.entry_count; i++) {
        if (app->book.entries[i].flow == (uint8_t)flow) {
            count++;
        }
    }
    return count;
}

static void app_refresh_reminders(flux_app_t *app)
{
    app->reminder_count = flux_book_reminders(&app->book, app->today, app->reminders,
                                              FLUX_REMINDERS_MAX);
    const uint8_t pages = app_page_count(app->reminder_count, ui_page_capacity(app->height,UI_REMINDERS_TOP,UI_REMINDERS_STRIDE(app->width,app->height)));
    if (app->reminder_page >= pages) {
        app->reminder_page = pages > 0U ? (uint8_t)(pages - 1U) : 0U;
    }
}

void flux_app_data_changed(flux_app_t *app)
{
    app->storage_dirty = true;
    app_refresh_reminders(app);
    app->dirty = true;
}

static bool app_save(flux_app_t *app)
{
    if (app->io.write == NULL) {
        app->storage_dirty = true;
        return false;
    }
    if (flux_store_save(&app->book, &app->settings, &app->io, app->data_path,
                        app_store_buffer, sizeof(app_store_buffer))) {
        app->storage_dirty = false;
        return true;
    }
    app->storage_dirty = true;
    flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
    return false;
}

void flux_app_toast(flux_app_t *app, const char *text, bool error, uint64_t now_us)
{
    flux_str_copy(app->toast, sizeof(app->toast), text);
    app->toast_error = error;
    app->toast_active = text != NULL && text[0] != '\0';
    app->toast_until_us = now_us + 3200000ULL;
    app->now_us = now_us;
    app->dirty = true;
}

static void app_clear_error(flux_app_t *app)
{
    app->error_field = FLUX_FIELD_NONE;
}

static bool app_text_valid(const char *text)
{
    return text != NULL && text[0] != '\0';
}

static void app_trim(char *text)
{
    if (text == NULL) {
        return;
    }
    size_t start = 0U;
    while (text[start] == ' ' || text[start] == '\t') {
        start++;
    }
    size_t end = flux_str_len(text);
    while (end > start && (text[end - 1U] == ' ' || text[end - 1U] == '\t')) {
        end--;
    }
    if (start > 0U) {
        size_t i = 0U;
        while (start + i < end) {
            text[i] = text[start + i];
            i++;
        }
        text[i] = '\0';
    } else if (end < flux_str_len(text)) {
        text[end] = '\0';
    }
}

void flux_app_init(flux_app_t *app, const flux_io_t *io, const char *path,
                   flux_date_t today, int width, int height, uint64_t now_us)
{
    if (app == NULL) {
        return;
    }
    *app = (flux_app_t){0};
    app->io = *io;
    flux_str_copy(app->data_path, sizeof(app->data_path), path);
    app->today = today;
    app->width = width;
    app->height = height;
    app->ui_scale = 1;
    app->now_us = now_us;
    app->screen = FLUX_SCREEN_HOME;
    app->back_screen = FLUX_SCREEN_HOME;
    app->settings.lang = FLUX_LANG_EN;
    app->settings.currency = FLUX_CURRENCY_DOLLAR;
    bool data_error = false;
    const bool loaded = flux_store_load(&app->book, &app->settings, &app->io,
                                        app->data_path, app_store_buffer,
                                        sizeof(app_store_buffer), &data_error);
    (void)loaded;
    app->data_error = data_error;
    app_refresh_reminders(app);
    app->dirty = true;
    if (data_error) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_DATA_ERROR), true, now_us);
    }
}

void flux_app_set_ui_scale(flux_app_t *app, int scale)
{
    if (app == NULL) {
        return;
    }
    const int next = scale > 1 ? 2 : 1;
    if (app->ui_scale != next) {
        app->ui_scale = next;
        app->dirty = true;
    }
}

bool flux_app_set_today(flux_app_t *app, flux_date_t today)
{
    if (flux_date_same(app->today, today)) {
        return false;
    }
    app->today = today;
    if (app->screen == FLUX_SCREEN_SETTLE) {
        /* The confirmation keeps the scheduled date it opened with. */
    }
    app_refresh_reminders(app);
    app->dirty = true;
    return true;
}

bool flux_app_tick(flux_app_t *app, uint64_t now_us)
{
    app->now_us = now_us;
    if (app->toast_active && now_us >= app->toast_until_us) {
        app->toast_active = false;
        app->dirty = true;
        return true;
    }
    return false;
}

void flux_app_render(flux_app_t *app, u8g2_t *g)
{
    ui_init(&app->ui, g, app->width, app->height, app->settings.lang,
            app->settings.currency);
    ui_set_scale(&app->ui, app->ui_scale);
    ui_clear(&app->ui);
    app->hit_count = 0;
    app->hit_error=false;
    flux_app_screens_render(app);
    app->dirty = false;
}

bool flux_app_flush(flux_app_t *app)
{
    if (!app->storage_dirty) {
        return true;
    }
    if (app->io.write == NULL) {
        return false;
    }
    if (flux_store_save(&app->book, &app->settings, &app->io, app->data_path,
                        app_store_buffer, sizeof(app_store_buffer))) {
        app->storage_dirty = false;
        return true;
    }
    return false;
}

static void app_refresh_picker(flux_app_t *app)
{
    const uint8_t pages = app_page_count(app->picker_count, ui_page_capacity(app->height,UI_PICKER_TOP,UI_PICKER_STRIDE(app->width,app->height)));
    if (app->picker_page >= pages) {
        app->picker_page = pages > 0U ? (uint8_t)(pages - 1U) : 0U;
    }
}

static void app_add_pick_option(flux_app_t *app, uint16_t id, const char *label,
                                const char *sub)
{
    if (app->picker_count >= FLUX_ENTRIES_MAX) {
        return;
    }
    flux_pick_option_t *option = &app->picker[app->picker_count++];
    option->id = id;
    flux_str_copy(option->label, sizeof(option->label), label);
    flux_str_copy(option->sub, sizeof(option->sub), sub);
}

static void app_build_picker(flux_app_t *app, flux_picker_t kind)
{
    app->picker_count = 0;
    app->picker_page = 0U;
    app->picker_kind = kind;
    app->picker_selected = 0U;
    if (kind == FLUX_PICK_ACCOUNT_TXN) {
        app->picker_selected = app->txn_form.account_id;
        for (uint16_t i = 0U; i < app->book.account_count; i++) {
            const flux_account_t *account = &app->book.accounts[i];
            app_add_pick_option(app, account->id, account->name, account->bank);
        }
    } else if (kind == FLUX_PICK_ACCOUNT_SETTLE) {
        app->picker_selected = app->settle_form.account_id;
        for (uint16_t i = 0U; i < app->book.account_count; i++) {
            const flux_account_t *account = &app->book.accounts[i];
            app_add_pick_option(app, account->id, account->name, account->bank);
        }
    } else if (kind == FLUX_PICK_ACCOUNT_RULE) {
        app->picker_selected = app->rule_form.account_id;
        app_add_pick_option(app, 0U, flux_i18n(app->settings.lang, STR_RULE_ACCOUNT_NONE), "");
        for (uint16_t i = 0U; i < app->book.account_count; i++) {
            const flux_account_t *account = &app->book.accounts[i];
            app_add_pick_option(app, account->id, account->name, account->bank);
        }
    } else {
        const flux_flow_t flow = kind == FLUX_PICK_ENTRY_TXN ? (flux_flow_t)app->txn_form.flow :
            (flux_flow_t)app->rule_form.flow;
        app->picker_selected = kind == FLUX_PICK_ENTRY_TXN ? app->txn_form.entry_id :
            app->rule_form.entry_id;
        for (uint16_t i = 0U; i < app->book.entry_count; i++) {
            const flux_entry_t *entry = &app->book.entries[i];
            if (entry->flow != (uint8_t)flow) {
                continue;
            }
            char sub[40];
            if (entry->has_amount) {
                flux_money_format(entry->amount_cents, app->settings.lang,
                                  app->settings.currency, sub, sizeof(sub));
            } else {
                flux_str_copy(sub, sizeof(sub), flux_i18n(app->settings.lang, STR_NO_AMOUNT));
            }
            app_add_pick_option(app, entry->id, entry->name, sub);
        }
    }
    app->picker_page = 0U;
    app_refresh_picker(app);
    app->modal = FLUX_MODAL_PICKER;
    app->dirty = true;
}

void flux_app_open_account_form(flux_app_t *app, uint16_t id)
{
    app_clear_error(app);
    app->account_form = (flux_account_form_t){0};
    if (id != 0U) {
        const flux_account_t *account = flux_book_account_const(&app->book, id);
        if (account == NULL) {
            return;
        }
        app->account_form.editing = true;
        app->account_form.id = account->id;
        flux_str_copy(app->account_form.name, sizeof(app->account_form.name), account->name);
        flux_str_copy(app->account_form.bank, sizeof(app->account_form.bank), account->bank);
        flux_str_copy(app->account_form.owner, sizeof(app->account_form.owner), account->owner);
        app->account_form.initial_cents = account->initial_cents;
    }
    flux_money_edit_text(app->account_form.initial_cents,
                         flux_money_decimal_separator(app->settings.lang),
                         app->account_form.initial_text,
                         sizeof(app->account_form.initial_text));
    app_set_screen(app, FLUX_SCREEN_ACCOUNT_FORM, FLUX_SCREEN_ACCOUNTS);
}

void flux_app_open_entry_form(flux_app_t *app, uint16_t id, flux_flow_t flow)
{
    app_clear_error(app);
    app->entry_form = (flux_entry_form_t){0};
    app->entry_form.flow = (uint8_t)flow;
    if (id != 0U) {
        const flux_entry_t *entry = flux_book_entry_const(&app->book, id);
        if (entry == NULL) {
            return;
        }
        app->entry_form.editing = true;
        app->entry_form.id = entry->id;
        app->entry_form.flow = entry->flow;
        app->entry_form.has_amount = entry->has_amount != 0U;
        app->entry_form.amount_cents = entry->amount_cents;
        flux_str_copy(app->entry_form.name, sizeof(app->entry_form.name), entry->name);
        if (app->entry_form.has_amount) {
            flux_money_edit_text(app->entry_form.amount_cents,
                                 flux_money_decimal_separator(app->settings.lang),
                                 app->entry_form.amount_text,
                                 sizeof(app->entry_form.amount_text));
        }
    }
    flux_screen_t back = app->screen == FLUX_SCREEN_RULE_FORM ? app->back_screen :
        (app->screen == FLUX_SCREEN_RULES_IN ? FLUX_SCREEN_RULES_IN :
         app->screen == FLUX_SCREEN_RULES_OUT ? FLUX_SCREEN_RULES_OUT : FLUX_SCREEN_ENTRIES);
    app_set_screen(app, FLUX_SCREEN_ENTRY_FORM, back);
}

void flux_app_open_rule_form(flux_app_t *app, uint16_t id, flux_flow_t flow)
{
    app_clear_error(app);
    app->rule_form = (flux_rule_form_t){0};
    app->rule_form.flow = (uint8_t)flow;
    app->rule_form.days = 1UL;
    if (id != 0U) {
        const flux_rule_t *rule = flux_book_rule_const(&app->book, id);
        if (rule == NULL) {
            return;
        }
        const flux_entry_t *entry = flux_book_entry_const(&app->book, rule->entry_id);
        if (entry == NULL) {
            return;
        }
        app->rule_form.editing = true;
        app->rule_form.id = rule->id;
        app->rule_form.flow = entry->flow;
        app->rule_form.entry_id = rule->entry_id;
        app->rule_form.account_id = rule->account_id;
        app->rule_form.days = rule->days;
        app->rule_form.shift = rule->shift_business_day != 0U;
    }
    app_set_screen(app, FLUX_SCREEN_RULE_FORM,
                   flow == FLUX_FLOW_IN ? FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT);
}

void flux_app_open_new_txn(flux_app_t *app)
{
    app_clear_error(app);
    app->txn_form = (flux_txn_form_t){0};
    app->txn_form.flow = (uint8_t)FLUX_FLOW_OUT;
    app->txn_form.known = flux_app_entry_count_for_flow(app, FLUX_FLOW_OUT) > 0;
    app->txn_form.date = app->today;
    if (app->book.account_count == 1U) {
        app->txn_form.account_id = app->book.accounts[0].id;
    }
    app_set_screen(app, FLUX_SCREEN_NEW_TXN, FLUX_SCREEN_HOME);
}

void flux_app_open_txn_detail(flux_app_t *app, uint16_t id)
{
    if (flux_book_txn_const(&app->book, id) == NULL) {
        return;
    }
    app->detail_txn_id = id;
    app_set_screen(app, FLUX_SCREEN_TXN_DETAIL, FLUX_SCREEN_TIMELINE);
}

bool flux_app_open_settle(flux_app_t *app, uint16_t rule_id)
{
    app_refresh_reminders(app);
    const flux_reminder_t *found = NULL;
    for (int i = 0; i < app->reminder_count; i++) {
        if (app->reminders[i].rule_id == rule_id) {
            found = &app->reminders[i];
            break;
        }
    }
    if (found == NULL) {
        return false;
    }
    app_clear_error(app);
    app->settle_form = (flux_settle_form_t){0};
    app->settle_form.rule_id = found->rule_id;
    app->settle_form.account_id = found->account_id;
    app->settle_form.flow = found->flow;
    app->settle_form.due = found->due;
    flux_str_copy(app->settle_form.name, sizeof(app->settle_form.name), found->name);
    if (found->has_amount) {
        app->settle_form.amount_cents = found->amount_cents;
        flux_money_edit_text(found->amount_cents,
                             flux_money_decimal_separator(app->settings.lang),
                             app->settle_form.amount_text,
                             sizeof(app->settle_form.amount_text));
    }
    app_set_screen(app, FLUX_SCREEN_SETTLE, FLUX_SCREEN_REMINDERS);
    return true;
}

static void app_save_account(flux_app_t *app)
{
    app_trim(app->account_form.name);
    app_trim(app->account_form.bank);
    app_trim(app->account_form.owner);
    int64_t initial = 0;
    if (!app_text_valid(app->account_form.name)) {
        app->error_field = FLUX_FIELD_ACCOUNT_NAME;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ACCOUNT_NEEDS_NAME), true,
                       app->now_us);
        return;
    }
    if (!app_text_valid(app->account_form.bank)) {
        app->error_field = FLUX_FIELD_ACCOUNT_BANK;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ACCOUNT_NEEDS_BANK), true,
                       app->now_us);
        return;
    }
    if (!app_text_valid(app->account_form.owner)) {
        app->error_field = FLUX_FIELD_ACCOUNT_OWNER;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ACCOUNT_NEEDS_OWNER), true,
                       app->now_us);
        return;
    }
    if (!flux_money_parse(app->account_form.initial_text,
                          flux_money_decimal_separator(app->settings.lang), &initial)) {
        app->error_field = FLUX_FIELD_ACCOUNT_INITIAL;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true, app->now_us);
        return;
    }
    app->account_form.initial_cents = initial;
    bool ok;
    if (app->account_form.editing) {
        ok = flux_book_update_account(&app->book, app->account_form.id,
                                      app->account_form.name, app->account_form.bank,
                                      app->account_form.owner, initial);
    } else {
        ok = flux_book_add_account(&app->book, app->account_form.name,
                                   app->account_form.bank, app->account_form.owner,
                                   initial) != 0U;
    }
    if (!ok) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    app_set_screen(app, FLUX_SCREEN_ACCOUNTS, FLUX_SCREEN_REGISTRATIONS);
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVED), false, app->now_us);
    }
}

static void app_save_entry(flux_app_t *app)
{
    app_trim(app->entry_form.name);
    if (!app_text_valid(app->entry_form.name)) {
        app->error_field = FLUX_FIELD_ENTRY_NAME;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ENTRY_NEEDS_NAME), true,
                       app->now_us);
        return;
    }
    bool has_amount = app->entry_form.amount_text[0] != '\0';
    int64_t amount = 0;
    if (has_amount) {
        if (!flux_money_parse(app->entry_form.amount_text,
                              flux_money_decimal_separator(app->settings.lang), &amount) ||
            amount <= 0) {
            app->error_field = FLUX_FIELD_ENTRY_AMOUNT;
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_ENTRY_NEEDS_AMOUNT), true,
                           app->now_us);
            return;
        }
    }
    app->entry_form.has_amount = has_amount;
    app->entry_form.amount_cents = amount;
    bool ok;
    if (app->entry_form.editing) {
        ok = flux_book_update_entry(&app->book, app->entry_form.id,
                                    app->entry_form.name, has_amount, amount);
    } else {
        ok = flux_book_add_entry(&app->book, app->entry_form.name,
                                 (flux_flow_t)app->entry_form.flow, has_amount, amount) != 0U;
    }
    if (!ok) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    app_set_screen(app, FLUX_SCREEN_ENTRIES, FLUX_SCREEN_REGISTRATIONS);
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVED), false, app->now_us);
    }
}

static void app_save_rule(flux_app_t *app)
{
    const flux_entry_t *entry = flux_book_entry_const(&app->book, app->rule_form.entry_id);
    if (entry == NULL || entry->flow != app->rule_form.flow) {
        app->field = FLUX_FIELD_NONE;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_RULE_NEEDS_ENTRY), true,
                       app->now_us);
        return;
    }
    if (app->rule_form.days == 0U) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_RULE_NEEDS_DAYS), true,
                       app->now_us);
        return;
    }
    bool ok;
    if (app->rule_form.editing) {
        ok = flux_book_update_rule(&app->book, app->rule_form.id, app->rule_form.entry_id,
                                   app->rule_form.days, app->rule_form.shift,
                                   app->rule_form.account_id);
    } else {
        ok = flux_book_add_rule(&app->book, app->rule_form.entry_id, app->rule_form.days,
                                app->rule_form.shift, app->rule_form.account_id) != 0U;
    }
    if (!ok) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    app_set_screen(app, app->rule_form.flow == FLUX_FLOW_IN ? FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT, FLUX_SCREEN_REGISTRATIONS);
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVED), false, app->now_us);
    }
}

static void app_save_txn(flux_app_t *app)
{
    if (app->txn_form.account_id == 0U ||
        flux_book_account_const(&app->book, app->txn_form.account_id) == NULL) {
        app->error_field = FLUX_FIELD_TXN_ACCOUNT;
        flux_app_toast(app, app->book.account_count == 0U ?
                       flux_i18n(app->settings.lang, STR_NEED_ACCOUNT) :
                       flux_i18n(app->settings.lang, STR_ERR_ACCOUNT), true, app->now_us);
        return;
    }
    char name[FLUX_NAME_MAX];
    name[0] = '\0';
    int64_t amount = 0;
    if (app->txn_form.known) {
        const flux_entry_t *entry = flux_book_entry_const(&app->book, app->txn_form.entry_id);
        if (entry == NULL || entry->flow != app->txn_form.flow) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_ENTRY), true,
                           app->now_us);
            return;
        }
        flux_str_copy(name, sizeof(name), entry->name);
        if (app->txn_form.amount_text[0] != '\0') {
            if (!flux_money_parse(app->txn_form.amount_text,
                                  flux_money_decimal_separator(app->settings.lang), &amount) ||
                amount <= 0) {
                app->error_field = FLUX_FIELD_TXN_AMOUNT;
                flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true,
                               app->now_us);
                return;
            }
        } else if (entry->has_amount) {
            amount = entry->amount_cents;
        } else {
            app->error_field = FLUX_FIELD_TXN_AMOUNT;
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true,
                           app->now_us);
            return;
        }
    } else {
        app_trim(app->txn_form.name);
        if (!app_text_valid(app->txn_form.name)) {
            app->error_field = FLUX_FIELD_TXN_NAME;
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_NAME), true,
                           app->now_us);
            return;
        }
        flux_str_copy(name, sizeof(name), app->txn_form.name);
        if (!flux_money_parse(app->txn_form.amount_text,
                              flux_money_decimal_separator(app->settings.lang), &amount) ||
            amount <= 0) {
            app->error_field = FLUX_FIELD_TXN_AMOUNT;
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true,
                           app->now_us);
            return;
        }
    }
    if (!flux_date_valid(app->txn_form.date)) {
        app->error_field = FLUX_FIELD_TXN_DATE;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_DATE), true,
                       app->now_us);
        return;
    }
    const uint16_t id = flux_book_add_txn(&app->book, name, (flux_flow_t)app->txn_form.flow,
                                          amount, app->txn_form.date,
                                          app->txn_form.account_id, app->txn_form.settled,
                                          0U, flux_date_zero());
    if (id == 0U) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    flux_app_go_home(app);
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_TXN_ADDED), false,
                       app->now_us);
    }
}

static void app_save_settle(flux_app_t *app)
{
    int64_t amount = 0;
    if (app->settle_form.account_id == 0U ||
        flux_book_account_const(&app->book, app->settle_form.account_id) == NULL) {
        app->error_field = FLUX_FIELD_SETTLE_ACCOUNT;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_NEED_ACCOUNT_SETTLE), true,
                       app->now_us);
        return;
    }
    if (!flux_money_parse(app->settle_form.amount_text,
                          flux_money_decimal_separator(app->settings.lang), &amount) ||
        amount <= 0) {
        app->error_field = FLUX_FIELD_SETTLE_AMOUNT;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true,
                       app->now_us);
        return;
    }
    if (flux_book_add_txn(&app->book, app->settle_form.name,
                          (flux_flow_t)app->settle_form.flow, amount, app->today,
                          app->settle_form.account_id, true, app->settle_form.rule_id,
                          app->settle_form.due) == 0U) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    app_set_screen(app, FLUX_SCREEN_REMINDERS, FLUX_SCREEN_HOME);
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_REMINDER_DONE), false,
                       app->now_us);
    }
}

static void app_open_confirm(flux_app_t *app, flux_confirm_t kind)
{
    app->confirm = kind;
    app->modal = FLUX_MODAL_CONFIRM;
    app->dirty = true;
}

static void app_delete_current(flux_app_t *app)
{
    bool ok = false;
    switch (app->confirm) {
    case FLUX_CONFIRM_DELETE_ACCOUNT:
        ok = flux_book_delete_account(&app->book, app->account_form.id);
        break;
    case FLUX_CONFIRM_DELETE_ENTRY:
        ok = flux_book_delete_entry(&app->book, app->entry_form.id);
        break;
    case FLUX_CONFIRM_DELETE_RULE:
        ok = flux_book_delete_rule(&app->book, app->rule_form.id);
        break;
    case FLUX_CONFIRM_DELETE_TXN:
        ok = flux_book_delete_txn(&app->book, app->detail_txn_id);
        break;
    default:
        break;
    }
    app->modal = FLUX_MODAL_NONE;
    if (!ok) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_SAVE_ERROR), true, app->now_us);
        return;
    }
    app->storage_dirty = true;
    const bool saved = app_save(app);
    app_refresh_reminders(app);
    if (app->confirm == FLUX_CONFIRM_DELETE_ACCOUNT) {
        app_set_screen(app, FLUX_SCREEN_ACCOUNTS, FLUX_SCREEN_REGISTRATIONS);
    } else if (app->confirm == FLUX_CONFIRM_DELETE_ENTRY) {
        app_set_screen(app, FLUX_SCREEN_ENTRIES, FLUX_SCREEN_REGISTRATIONS);
    } else if (app->confirm == FLUX_CONFIRM_DELETE_RULE) {
        app_set_screen(app, app->rule_form.flow == FLUX_FLOW_IN ? FLUX_SCREEN_RULES_IN : FLUX_SCREEN_RULES_OUT, FLUX_SCREEN_REGISTRATIONS);
    } else {
        app_set_screen(app, FLUX_SCREEN_TIMELINE, FLUX_SCREEN_HOME);
    }
    if (saved) {
        app->toast_active = false;
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_DELETED), false, app->now_us);
    }
}

static bool app_text_edit_load(flux_app_t *app, flux_field_t field)
{
    const char *label = "";
    const char *value = "";
    size_t max = FLUX_NAME_MAX - 1U;
    switch (field) {
    case FLUX_FIELD_ACCOUNT_NAME:
        label = flux_i18n(app->settings.lang, STR_NICKNAME);
        value = app->account_form.name;
        max = sizeof(app->account_form.name) - 1U;
        break;
    case FLUX_FIELD_ACCOUNT_BANK:
        label = flux_i18n(app->settings.lang, STR_BANK);
        value = app->account_form.bank;
        max = sizeof(app->account_form.bank) - 1U;
        break;
    case FLUX_FIELD_ACCOUNT_OWNER:
        label = flux_i18n(app->settings.lang, STR_OWNER);
        value = app->account_form.owner;
        max = sizeof(app->account_form.owner) - 1U;
        break;
    case FLUX_FIELD_ENTRY_NAME:
        label = flux_i18n(app->settings.lang, STR_ENTRY_NAME);
        value = app->entry_form.name;
        max = sizeof(app->entry_form.name) - 1U;
        break;
    case FLUX_FIELD_TXN_NAME:
        label = flux_i18n(app->settings.lang, STR_ENTRY_NAME);
        value = app->txn_form.name;
        max = sizeof(app->txn_form.name) - 1U;
        break;
    default:
        return false;
    }
    flux_str_copy(app->edit_label, sizeof(app->edit_label), label);
    flux_str_copy(app->edit_text, sizeof(app->edit_text), value);
    app->edit_length = (uint8_t)flux_str_len(app->edit_text);
    app->edit_max = (uint8_t)(max > 0U && max < sizeof(app->edit_text) ?
        max : sizeof(app->edit_text) - 1U);
    app->edit_shift = true;
    app->keyboard_page = FLUX_KEYBOARD_LETTERS;
    app->field = field;
    return true;
}

void flux_app_text_edit(flux_app_t *app, flux_field_t field)
{
    if (!app_text_edit_load(app, field)) {
        return;
    }
    if (app->settings.flux_keyboard) {
        app->os_text_active = false;
        app->request_screen_keyboard_hide = true;
        app->modal = FLUX_MODAL_TEXT;
    } else {
        app->os_text_active = true;
        app->modal = FLUX_MODAL_NONE;
        app->request_screen_keyboard = true;
    }
    app->dirty = true;
}

void flux_app_amount_edit(flux_app_t *app, flux_field_t field)
{
    const char *label = flux_i18n(app->settings.lang, STR_AMOUNT);
    const char *value = "";
    bool sign = false;
    switch (field) {
    case FLUX_FIELD_ACCOUNT_INITIAL:
        label = flux_i18n(app->settings.lang, STR_OPENING_BALANCE);
        value = app->account_form.initial_text;
        sign = true;
        break;
    case FLUX_FIELD_ENTRY_AMOUNT:
        label = flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_OPT);
        value = app->entry_form.amount_text;
        break;
    case FLUX_FIELD_TXN_AMOUNT:
        label = flux_i18n(app->settings.lang, STR_AMOUNT);
        value = app->txn_form.amount_text;
        break;
    case FLUX_FIELD_SETTLE_AMOUNT:
        label = flux_i18n(app->settings.lang, STR_AMOUNT);
        value = app->settle_form.amount_text;
        break;
    default:
        return;
    }
    flux_str_copy(app->edit_label, sizeof(app->edit_label), label);
    flux_str_copy(app->edit_text, sizeof(app->edit_text), value);
    app->edit_length = (uint8_t)flux_str_len(app->edit_text);
    app->edit_max = sizeof(app->edit_text) - 1U;
    /* Canonical two-decimal representation; an empty optional value stays unset. */
    int64_t cents = 0;
    if (flux_money_parse(app->edit_text,
                         flux_money_decimal_separator(app->settings.lang), &cents)) {
        flux_money_edit_text(cents, flux_money_decimal_separator(app->settings.lang),
                             app->edit_text, sizeof(app->edit_text));
        app->edit_length = (uint8_t)flux_str_len(app->edit_text);
    }
    app->edit_sign = sign;
    app->os_text_active = false;
    app->request_screen_keyboard_hide = true;
    app->field = field;
    app->modal = FLUX_MODAL_AMOUNT;
    app->dirty = true;
}

void flux_app_date_edit(flux_app_t *app, flux_field_t field)
{
    if (field != FLUX_FIELD_TXN_DATE) {
        return;
    }
    app->edit_label[0] = '\0';
    app->os_text_active = false;
    app->request_screen_keyboard_hide = true;
    app->field = field;
    app->date_value = app->txn_form.date;
    app->date_view = app->txn_form.date;
    app->modal = FLUX_MODAL_DATE;
    app->dirty = true;
}

static void app_store_text(flux_app_t *app)
{
    switch (app->field) {
    case FLUX_FIELD_ACCOUNT_NAME:
        flux_str_copy(app->account_form.name, sizeof(app->account_form.name), app->edit_text);
        break;
    case FLUX_FIELD_ACCOUNT_BANK:
        flux_str_copy(app->account_form.bank, sizeof(app->account_form.bank), app->edit_text);
        break;
    case FLUX_FIELD_ACCOUNT_OWNER:
        flux_str_copy(app->account_form.owner, sizeof(app->account_form.owner), app->edit_text);
        break;
    case FLUX_FIELD_ENTRY_NAME:
        flux_str_copy(app->entry_form.name, sizeof(app->entry_form.name), app->edit_text);
        break;
    case FLUX_FIELD_TXN_NAME:
        flux_str_copy(app->txn_form.name, sizeof(app->txn_form.name), app->edit_text);
        break;
    default:
        break;
    }
}

static void app_apply_text(flux_app_t *app)
{
    app_store_text(app);
    app->modal = FLUX_MODAL_NONE;
    app->field = FLUX_FIELD_NONE;
    app->os_text_active = false;
    app->dirty = true;
}

bool flux_app_text_key(flux_app_t *app, uint8_t key)
{
    if (app == NULL || !app->os_text_active) {
        return false;
    }
    if (key == 8U || key == 127U) {
        app_keyboard_backspace(app);
        app_store_text(app);
        app->dirty = true;
        return true;
    }
    if (key == '\r' || key == '\n') {
        app_store_text(app);
        app->os_text_active = false;
        app->field = FLUX_FIELD_NONE;
        app->modal = FLUX_MODAL_NONE;
        app->request_screen_keyboard=false;
        app->request_screen_keyboard_hide = true;
        app->dirty = true;
        return true;
    }
    if (key >= 32U && key < 127U) {
        app_keyboard_insert(app, key);
        app_store_text(app);
        app->dirty = true;
        return true;
    }
    return false;
}

void flux_app_screen_keyboard_result(flux_app_t *app, bool available)
{
    if (app == NULL || !app->os_text_active || available) {
        return;
    }
    const flux_field_t field = app->field;
    app->os_text_active = false;
    if (app_text_edit_load(app, field)) {
        app->modal = FLUX_MODAL_TEXT;
    }
    flux_app_toast(app, flux_i18n(app->settings.lang, STR_KEYBOARD_FALLBACK), true,
                   app->now_us);
    app->dirty = true;
}

static void app_apply_amount(flux_app_t *app)
{
    int64_t cents = 0;
    if (app->field == FLUX_FIELD_ENTRY_AMOUNT && app->edit_text[0] == '\0') {
        app->entry_form.amount_cents = 0;
        app->entry_form.has_amount = false;
        app->entry_form.amount_text[0] = '\0';
        app->field = FLUX_FIELD_NONE;
        app->modal = FLUX_MODAL_NONE;
        app->dirty = true;
        return;
    }
    if (!(app->field == FLUX_FIELD_ACCOUNT_INITIAL && app->edit_text[0] == '\0') &&
        !flux_money_parse(app->edit_text, flux_money_decimal_separator(app->settings.lang),
                          &cents)) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true, app->now_us);
        return;
    }
    if (app->field != FLUX_FIELD_ACCOUNT_INITIAL && cents <= 0) {
        flux_app_toast(app, flux_i18n(app->settings.lang, STR_ERR_AMOUNT), true, app->now_us);
        return;
    }
    flux_money_edit_text(cents, flux_money_decimal_separator(app->settings.lang),
                         app->edit_text, sizeof(app->edit_text));
    app->edit_length = (uint8_t)flux_str_len(app->edit_text);
    switch (app->field) {
    case FLUX_FIELD_ACCOUNT_INITIAL:
        app->account_form.initial_cents = cents;
        flux_str_copy(app->account_form.initial_text, sizeof(app->account_form.initial_text),
                      app->edit_text);
        break;
    case FLUX_FIELD_ENTRY_AMOUNT:
        app->entry_form.amount_cents = cents;
        app->entry_form.has_amount = true;
        flux_str_copy(app->entry_form.amount_text, sizeof(app->entry_form.amount_text),
                      app->edit_text);
        break;
    case FLUX_FIELD_TXN_AMOUNT:
        app->txn_form.amount_cents = cents;
        app->txn_form.has_amount = true;
        flux_str_copy(app->txn_form.amount_text, sizeof(app->txn_form.amount_text),
                      app->edit_text);
        break;
    case FLUX_FIELD_SETTLE_AMOUNT:
        app->settle_form.amount_cents = cents;
        flux_str_copy(app->settle_form.amount_text, sizeof(app->settle_form.amount_text),
                      app->edit_text);
        break;
    default:
        break;
    }
    app->modal = FLUX_MODAL_NONE;
    app->field = FLUX_FIELD_NONE;
    app->dirty = true;
}

static void app_apply_date(flux_app_t *app, flux_date_t date)
{
    app->date_value = date;
    if (app->field == FLUX_FIELD_TXN_DATE) {
        app->txn_form.date = date;
    }
    app->modal = FLUX_MODAL_NONE;
    app->field = FLUX_FIELD_NONE;
    app->error_field = FLUX_FIELD_NONE;
    app->dirty = true;
}

static void app_apply_picker(flux_app_t *app, uint16_t id)
{
    switch (app->picker_kind) {
    case FLUX_PICK_ACCOUNT_TXN:
        app->txn_form.account_id = id;
        break;
    case FLUX_PICK_ACCOUNT_SETTLE:
        app->settle_form.account_id = id;
        break;
    case FLUX_PICK_ACCOUNT_RULE:
        app->rule_form.account_id = id;
        break;
    case FLUX_PICK_ENTRY_TXN: {
        const flux_entry_t *entry = flux_book_entry_const(&app->book, id);
        if (entry != NULL) {
            app->txn_form.entry_id = id;
            if (entry->has_amount) {
                app->txn_form.has_amount = true;
                app->txn_form.amount_cents = entry->amount_cents;
                flux_money_edit_text(entry->amount_cents,
                                     flux_money_decimal_separator(app->settings.lang),
                                     app->txn_form.amount_text,
                                     sizeof(app->txn_form.amount_text));
            }
        }
        break;
    }
    case FLUX_PICK_ENTRY_RULE:
        app->rule_form.entry_id = id;
        break;
    default:
        break;
    }
    app->modal = FLUX_MODAL_NONE;
    app->error_field = FLUX_FIELD_NONE;
    app->dirty = true;
}

static size_t app_utf8_encode(uint32_t codepoint, char *out)
{
    if (codepoint < 0x80U) {
        out[0] = (char)codepoint;
        return 1U;
    }
    if (codepoint < 0x800U) {
        out[0] = (char)(0xC0U | (codepoint >> 6U));
        out[1] = (char)(0x80U | (codepoint & 0x3FU));
        return 2U;
    }
    out[0] = (char)(0xE0U | (codepoint >> 12U));
    out[1] = (char)(0x80U | ((codepoint >> 6U) & 0x3FU));
    out[2] = (char)(0x80U | (codepoint & 0x3FU));
    return 3U;
}

static void app_keyboard_insert(flux_app_t *app, uint32_t codepoint)
{
    char bytes[4];
    const size_t count = app_utf8_encode(codepoint, bytes);
    if (app->edit_length + count >= app->edit_max) {
        return;
    }
    for (size_t i = 0U; i < count; i++) {
        app->edit_text[app->edit_length++] = bytes[i];
    }
    app->edit_text[app->edit_length] = '\0';
    if (codepoint >= 'A' && codepoint <= 'Z') {
        app->edit_shift = false;
    } else if (codepoint >= 'a' && codepoint <= 'z') {
        app->edit_shift = false;
    }
    app->dirty = true;
}

static void app_keyboard_backspace(flux_app_t *app)
{
    if (app->edit_length == 0U) {
        return;
    }
    size_t index = app->edit_length - 1U;
    while (index > 0U && ((unsigned char)app->edit_text[index] & 0xC0U) == 0x80U) {
        index--;
    }
    app->edit_length = (uint8_t)index;
    app->edit_text[app->edit_length] = '\0';
    app->dirty = true;
}

/* Keep the editing buffer canonical, with digits entering from the cents end.
 * A separate negative-zero representation preserves the sign before typing. */
static void app_keypad_set_cents(flux_app_t *app, int64_t cents, bool negative)
{
    const char decimal = flux_money_decimal_separator(app->settings.lang);
    if (cents == 0 && negative) {
        app->edit_text[0] = '-';
        flux_money_edit_text(0, decimal, app->edit_text + 1, sizeof(app->edit_text) - 1);
    } else {
        flux_money_edit_text(cents, decimal, app->edit_text, sizeof(app->edit_text));
    }
    app->edit_length = (uint8_t)flux_str_len(app->edit_text);
    app->dirty = true;
}

static void app_keypad_insert(flux_app_t *app, char ch)
{
    if (ch < '0' || ch > '9') return;
    int64_t cents = 0;
    const bool negative = app->edit_text[0] == '-';
    (void)flux_money_parse(app->edit_text,
                          flux_money_decimal_separator(app->settings.lang), &cents);
    const int64_t absolute = cents < 0 ? -cents : cents;
    const int digit = ch - '0';
    if (absolute > (FLUX_MONEY_CENTS_MAX - digit) / 10) return;
    const int64_t next = absolute * 10 + digit;
    app_keypad_set_cents(app, negative ? -next : next, negative);
}

static void app_keypad_backspace(flux_app_t *app)
{
    if (!app->edit_length) return;
    int64_t cents = 0;
    (void)flux_money_parse(app->edit_text,
                          flux_money_decimal_separator(app->settings.lang), &cents);
    app_keypad_set_cents(app, cents / 10, app->edit_text[0] == '-');
}

static void app_change_page(flux_app_t *app, int delta)
{
    int count = 0;
    int per_page = ui_page_capacity(app->height,UI_LIST_TOP,UI_ENTRY_STRIDE);
    uint8_t *page = &app->list_page;
    if (app->modal == FLUX_MODAL_PICKER) {
        count = app->picker_count;
        per_page = ui_page_capacity(app->height,UI_PICKER_TOP,UI_PICKER_STRIDE(app->width,app->height));
        page = &app->picker_page;
    } else if (app->screen == FLUX_SCREEN_TIMELINE) {
        count = app->book.txn_count;
        per_page = ui_page_capacity(app->height,UI_TIMELINE_TOP,UI_TIMELINE_STRIDE(app->width,app->height));
        page = &app->timeline_page;
    } else if (app->screen == FLUX_SCREEN_BALANCE) {
        count = app->book.account_count;
        per_page = ui_page_capacity(app->height,UI_BALANCE_TOP, UI_ACCOUNT_STRIDE(app->width,app->height));
        page = &app->balance_page;
    } else if (app->screen == FLUX_SCREEN_REMINDERS) {
        count = app->reminder_count;
        per_page = ui_page_capacity(app->height,UI_REMINDERS_TOP,UI_REMINDERS_STRIDE(app->width,app->height));
        page = &app->reminder_page;
    } else if (app->screen == FLUX_SCREEN_ACCOUNTS) {
        count = app->book.account_count;
        per_page=ui_page_capacity(app->height,UI_LIST_TOP,UI_ACCOUNT_STRIDE(app->width,app->height));
    } else if (app->screen == FLUX_SCREEN_ENTRIES) {
        count = app->book.entry_count;
    } else if (app->screen == FLUX_SCREEN_RULES_OUT) {
        count = flux_app_rule_count_for_flow(app, FLUX_FLOW_OUT);
        per_page = ui_page_capacity(app->height,UI_LIST_TOP, UI_RULES_STRIDE(app->width,app->height));
    } else if (app->screen == FLUX_SCREEN_RULES_IN) {
        count = flux_app_rule_count_for_flow(app, FLUX_FLOW_IN);
        per_page = ui_page_capacity(app->height,UI_LIST_TOP, UI_RULES_STRIDE(app->width,app->height));
    } else {
        return;
    }
    const int pages = (count + per_page - 1) / per_page;
    const int next = (int)*page + delta;
    if (next >= 0 && next < pages) {
        *page = (uint8_t)next;
        app->dirty = true;
    }
}

static void app_activate(flux_app_t *app, flux_action_t action, uint16_t id)
{
    if(action==FLUX_ACT_MODAL_BLOCK)return;
    if(app->os_text_active && action==FLUX_ACT_KB_DONE){
        (void)flux_app_text_key(app,'\r');
        app_clear_error(app);
        return;
    }
    if (app->os_text_active && action != FLUX_ACT_FIELD) {
        app->os_text_active = false;
        app->field = FLUX_FIELD_NONE;
        app->request_screen_keyboard_hide = true;
    }
    switch (action) {
    case FLUX_ACT_BACK:
        if (app->modal != FLUX_MODAL_NONE) {
            app->modal = FLUX_MODAL_NONE;
            app->field = FLUX_FIELD_NONE;
            app->dirty = true;
        } else if (app->screen != FLUX_SCREEN_HOME) {
            const flux_screen_t target = app_back_target(app);
            app_set_screen(app, target, app_back_for_target(app, target));
        }
        break;
    case FLUX_ACT_MODAL_BLOCK:
        break;
    case FLUX_ACT_HOME_NEW:
        flux_app_open_new_txn(app);
        break;
    case FLUX_ACT_HOME_TIMELINE:
        flux_app_go_timeline(app);
        break;
    case FLUX_ACT_HOME_BALANCE:
        flux_app_go_balance(app);
        break;
    case FLUX_ACT_HOME_REMINDERS:
        flux_app_go_reminders(app);
        break;
    case FLUX_ACT_HOME_REGISTRATIONS:
        flux_app_go_registrations(app);
        break;
    case FLUX_ACT_HOME_SETTINGS:
        flux_app_go_settings(app);
        break;
    case FLUX_ACT_OPEN_ACCOUNTS:
        flux_app_go_accounts(app);
        break;
    case FLUX_ACT_OPEN_ENTRIES:
        flux_app_go_entries(app);
        break;
    case FLUX_ACT_OPEN_RULES_OUT:
        flux_app_go_rules(app, FLUX_FLOW_OUT);
        break;
    case FLUX_ACT_OPEN_RULES_IN:
        flux_app_go_rules(app, FLUX_FLOW_IN);
        break;
    case FLUX_ACT_ADD_ACCOUNT:
        flux_app_open_account_form(app, 0U);
        break;
    case FLUX_ACT_ADD_ENTRY:
        flux_app_open_entry_form(app, 0U,
            (app->screen == FLUX_SCREEN_RULES_IN ||
             (app->screen == FLUX_SCREEN_RULE_FORM && app->rule_form.flow == FLUX_FLOW_IN)) ?
            FLUX_FLOW_IN : FLUX_FLOW_OUT);
        break;
    case FLUX_ACT_ADD_RULE:
        flux_app_open_rule_form(app, 0U,
            (app->screen == FLUX_SCREEN_RULES_IN) ? FLUX_FLOW_IN : FLUX_FLOW_OUT);
        break;
    case FLUX_ACT_ROW_ACCOUNT:
        flux_app_open_account_form(app, id);
        break;
    case FLUX_ACT_ROW_ENTRY:
        flux_app_open_entry_form(app, id, FLUX_FLOW_OUT);
        break;
    case FLUX_ACT_ROW_RULE:
        flux_app_open_rule_form(app, id,
            app->screen == FLUX_SCREEN_RULES_IN ? FLUX_FLOW_IN : FLUX_FLOW_OUT);
        break;
    case FLUX_ACT_ROW_TXN:
        flux_app_open_txn_detail(app, id);
        break;
    case FLUX_ACT_ROW_REMINDER:
        (void)flux_app_open_settle(app, id);
        break;
    case FLUX_ACT_FIELD:
        if (id == FLUX_FIELD_ACCOUNT_NAME || id == FLUX_FIELD_ACCOUNT_BANK ||
            id == FLUX_FIELD_ACCOUNT_OWNER || id == FLUX_FIELD_ENTRY_NAME ||
            id == FLUX_FIELD_TXN_NAME) {
            flux_app_text_edit(app, (flux_field_t)id);
        } else if (id == FLUX_FIELD_ACCOUNT_INITIAL || id == FLUX_FIELD_ENTRY_AMOUNT ||
                   id == FLUX_FIELD_TXN_AMOUNT || id == FLUX_FIELD_SETTLE_AMOUNT) {
            flux_app_amount_edit(app, (flux_field_t)id);
        } else if (id == FLUX_FIELD_TXN_DATE) {
            flux_app_date_edit(app, (flux_field_t)id);
        }
        break;
    case FLUX_ACT_SAVE_ACCOUNT:
        app_save_account(app);
        break;
    case FLUX_ACT_SAVE_ENTRY:
        app_save_entry(app);
        break;
    case FLUX_ACT_SAVE_RULE:
        app_save_rule(app);
        break;
    case FLUX_ACT_SAVE_TXN:
        app_save_txn(app);
        break;
    case FLUX_ACT_SAVE_SETTLE:
        app_save_settle(app);
        break;
    case FLUX_ACT_SETTLE_MARK: {
        flux_txn_t *txn = flux_book_txn(&app->book, app->detail_txn_id);
        if (txn != NULL && txn->settled == 0U) {
            if (txn->account_id == 0U && app->book.account_count > 0U) {
                txn->account_id = app->book.accounts[0].id;
            }
            txn->settled = 1U;
            app->storage_dirty = true;
            if (!app_save(app)) {
                break;
            }
            app_refresh_reminders(app);
            app->toast_active = false;
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_TXN_UPDATED), false,
                           app->now_us);
        }
        break;
    }
    case FLUX_ACT_SETTLE_DELETE:
        app_open_confirm(app, FLUX_CONFIRM_DELETE_TXN);
        break;
    case FLUX_ACT_DELETE:
        if (app->screen == FLUX_SCREEN_ACCOUNT_FORM) {
            if (flux_book_account_in_use(&app->book, app->account_form.id)) {
                flux_app_toast(app, flux_i18n(app->settings.lang, STR_ACCOUNT_IN_USE), true,
                               app->now_us);
            } else {
                app_open_confirm(app, FLUX_CONFIRM_DELETE_ACCOUNT);
            }
        } else if (app->screen == FLUX_SCREEN_ENTRY_FORM) {
            if (flux_book_entry_in_use(&app->book, app->entry_form.id)) {
                flux_app_toast(app, flux_i18n(app->settings.lang, STR_ENTRY_IN_USE), true,
                               app->now_us);
            } else {
                app_open_confirm(app, FLUX_CONFIRM_DELETE_ENTRY);
            }
        } else if (app->screen == FLUX_SCREEN_RULE_FORM) {
            app_open_confirm(app, FLUX_CONFIRM_DELETE_RULE);
        }
        break;
    case FLUX_ACT_CONFIRM_YES:
        app_delete_current(app);
        break;
    case FLUX_ACT_CONFIRM_NO:
        app->modal = FLUX_MODAL_NONE;
        app->dirty = true;
        break;
    case FLUX_ACT_SEG_IN:
        if (app->screen == FLUX_SCREEN_NEW_TXN) {
            app->txn_form.flow = (uint8_t)FLUX_FLOW_IN;
            app->txn_form.entry_id = 0U;
            app->txn_form.amount_text[0] = '\0';
            app->txn_form.has_amount = false;
        } else if (app->screen == FLUX_SCREEN_ENTRY_FORM && !app->entry_form.editing) {
            app->entry_form.flow = (uint8_t)FLUX_FLOW_IN;
        }
        app_clear_error(app);
        app->dirty = true;
        break;
    case FLUX_ACT_SEG_OUT:
        if (app->screen == FLUX_SCREEN_NEW_TXN) {
            app->txn_form.flow = (uint8_t)FLUX_FLOW_OUT;
            app->txn_form.entry_id = 0U;
            app->txn_form.amount_text[0] = '\0';
            app->txn_form.has_amount = false;
        } else if (app->screen == FLUX_SCREEN_ENTRY_FORM && !app->entry_form.editing) {
            app->entry_form.flow = (uint8_t)FLUX_FLOW_OUT;
        }
        app_clear_error(app);
        app->dirty = true;
        break;
    case FLUX_ACT_SEG_KNOWN:
        app->txn_form.known = true;
        app->txn_form.name[0] = '\0';
        app->txn_form.entry_id = 0U;
        app->txn_form.amount_text[0] = '\0';
        app->txn_form.has_amount = false;
        app_clear_error(app);
        app->dirty = true;
        break;
    case FLUX_ACT_SEG_ONE_OFF:
        app->txn_form.known = false;
        app->txn_form.entry_id = 0U;
        app->txn_form.amount_text[0] = '\0';
        app->txn_form.has_amount = false;
        app_clear_error(app);
        app->dirty = true;
        break;
    case FLUX_ACT_CHK_SETTLED:
        app->txn_form.settled = !app->txn_form.settled;
        app->dirty = true;
        break;
    case FLUX_ACT_CHK_SHIFT:
        app->rule_form.shift = !app->rule_form.shift;
        app->dirty = true;
        break;
    case FLUX_ACT_DAY_DEC:
    case FLUX_ACT_DAY_INC: {
        int day = 1;
        for (int i = 0; i < 31; i++) {
            if ((app->rule_form.days & (1UL << i)) != 0U) {
                day = i + 1;
                break;
            }
        }
        day += action == FLUX_ACT_DAY_INC ? 1 : -1;
        if (day < 1) day = 1;
        if (day > 31) day = 31;
        app->rule_form.days = 1UL << (day - 1);
        app->dirty = true;
        break;
    }
    case FLUX_ACT_PICK_ACCOUNT_TXN:
        app_build_picker(app, FLUX_PICK_ACCOUNT_TXN);
        break;
    case FLUX_ACT_PICK_ACCOUNT_SETTLE:
        app_build_picker(app, FLUX_PICK_ACCOUNT_SETTLE);
        break;
    case FLUX_ACT_PICK_ACCOUNT_RULE:
        app_build_picker(app, FLUX_PICK_ACCOUNT_RULE);
        break;
    case FLUX_ACT_PICK_ENTRY_TXN:
        app_build_picker(app, FLUX_PICK_ENTRY_TXN);
        break;
    case FLUX_ACT_PICK_ENTRY_RULE:
        app_build_picker(app, FLUX_PICK_ENTRY_RULE);
        break;
    case FLUX_ACT_PAGE_PREV:
        app_change_page(app, -1);
        break;
    case FLUX_ACT_PAGE_NEXT:
        app_change_page(app, 1);
        break;
    case FLUX_ACT_PICK_OPTION:
        app_apply_picker(app, id);
        break;
    case FLUX_ACT_PICK_CANCEL:
        app->modal = FLUX_MODAL_NONE;
        app->dirty = true;
        break;
    case FLUX_ACT_PICK_PREV:
        app_change_page(app, -1);
        break;
    case FLUX_ACT_PICK_NEXT:
        app_change_page(app, 1);
        break;
    case FLUX_ACT_KB_CHAR:
        app_keyboard_insert(app, id);
        break;
    case FLUX_ACT_KB_SHIFT:
        app->edit_shift = !app->edit_shift;
        app->dirty = true;
        break;
    case FLUX_ACT_KB_BACKSPACE:
        app_keyboard_backspace(app);
        break;
    case FLUX_ACT_KB_SPACE:
        app_keyboard_insert(app, ' ');
        break;
    case FLUX_ACT_KB_LAYOUT:
        app->keyboard_page = (flux_keyboard_page_t)id;
        app->dirty = true;
        break;
    case FLUX_ACT_KB_CANCEL:
        app->modal = FLUX_MODAL_NONE;
        app->field = FLUX_FIELD_NONE;
        app->dirty = true;
        break;
    case FLUX_ACT_KB_DONE:
        app_apply_text(app);
        app_clear_error(app);
        break;
    case FLUX_ACT_KP_DIGIT:
        app_keypad_insert(app, (char)id);
        break;
    case FLUX_ACT_KP_DECIMAL: {
        /* Reuse the former separator action for an atomic double-zero key. */
        int64_t cents = 0;
        (void)flux_money_parse(app->edit_text,
                              flux_money_decimal_separator(app->settings.lang), &cents);
        if (cents <= FLUX_MONEY_CENTS_MAX / 100 &&
            cents >= -FLUX_MONEY_CENTS_MAX / 100)
            app_keypad_set_cents(app, cents * 100, app->edit_text[0] == '-');
        break;
    }
    case FLUX_ACT_KP_BACKSPACE:
        app_keypad_backspace(app);
        break;
    case FLUX_ACT_KP_CLEAR:
        app->edit_text[0] = '\0';
        app->edit_length = 0U;
        app->dirty = true;
        break;
    case FLUX_ACT_KP_SIGN:
        if (app->edit_sign) {
            int64_t cents = 0;
            (void)flux_money_parse(app->edit_text,
                                  flux_money_decimal_separator(app->settings.lang), &cents);
            app_keypad_set_cents(app, -cents, app->edit_text[0] != '-');
        }
        break;
    case FLUX_ACT_KP_CANCEL:
        app->modal = FLUX_MODAL_NONE;
        app->field = FLUX_FIELD_NONE;
        app->dirty = true;
        break;
    case FLUX_ACT_KP_DONE:
        app_apply_amount(app);
        app_clear_error(app);
        break;
    case FLUX_ACT_DATE_PREV_MONTH:
        app->date_view.month--;
        if (app->date_view.month < 1U) {
            app->date_view.month = 12U;
            if (app->date_view.year > 1970U) {
                app->date_view.year--;
            }
        }
        if (app->date_view.day > (uint8_t)flux_days_in_month(app->date_view.year,
                                                             app->date_view.month)) {
            app->date_view.day = (uint8_t)flux_days_in_month(app->date_view.year,
                                                             app->date_view.month);
        }
        app->dirty = true;
        break;
    case FLUX_ACT_DATE_NEXT_MONTH:
        app->date_view.month++;
        if (app->date_view.month > 12U) {
            app->date_view.month = 1U;
            if (app->date_view.year < 2200U) {
                app->date_view.year++;
            }
        }
        if (app->date_view.day > (uint8_t)flux_days_in_month(app->date_view.year,
                                                             app->date_view.month)) {
            app->date_view.day = (uint8_t)flux_days_in_month(app->date_view.year,
                                                             app->date_view.month);
        }
        app->dirty = true;
        break;
    case FLUX_ACT_DATE_PREV_YEAR:
        if (app->date_view.year > 1970U) {
            app->date_view.year--;
            const int limit = flux_days_in_month(app->date_view.year, app->date_view.month);
            if (app->date_view.day > limit) {
                app->date_view.day = (uint8_t)limit;
            }
        }
        app->dirty = true;
        break;
    case FLUX_ACT_DATE_NEXT_YEAR:
        if (app->date_view.year < 2200U) {
            app->date_view.year++;
            const int limit = flux_days_in_month(app->date_view.year, app->date_view.month);
            if (app->date_view.day > limit) {
                app->date_view.day = (uint8_t)limit;
            }
        }
        app->dirty = true;
        break;
    case FLUX_ACT_DATE_DAY:
        app_apply_date(app, flux_date_make(app->date_view.year, app->date_view.month,
                                           (int)id));
        break;
    case FLUX_ACT_DATE_TODAY:
        app_apply_date(app, app->today);
        break;
    case FLUX_ACT_DATE_CANCEL:
        app->modal = FLUX_MODAL_NONE;
        app->field = FLUX_FIELD_NONE;
        app->dirty = true;
        break;
    case FLUX_ACT_LANG_EN:
        app->settings.lang = FLUX_LANG_EN;
        app->storage_dirty = true;
        if (app_save(app)) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_SETTINGS_SAVED), false,
                           app->now_us);
        }
        break;
    case FLUX_ACT_LANG_PT:
        app->settings.lang = FLUX_LANG_PT;
        app->storage_dirty = true;
        if (app_save(app)) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_SETTINGS_SAVED), false,
                           app->now_us);
        }
        break;
    case FLUX_ACT_CUR_DOLLAR:
        app->settings.currency = FLUX_CURRENCY_DOLLAR;
        app->storage_dirty = true;
        if (app_save(app)) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_SETTINGS_SAVED), false,
                           app->now_us);
        }
        break;
    case FLUX_ACT_CUR_REAL:
        app->settings.currency = FLUX_CURRENCY_REAL;
        app->storage_dirty = true;
        if (app_save(app)) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_SETTINGS_SAVED), false,
                           app->now_us);
        }
        break;
    case FLUX_ACT_FLUX_KB_OFF:
    case FLUX_ACT_FLUX_KB_ON:
        app->settings.flux_keyboard = action == FLUX_ACT_FLUX_KB_ON;
        app->os_text_active = false;
        app->request_screen_keyboard_hide = true;
        app->storage_dirty = true;
        if (app_save(app)) {
            flux_app_toast(app, flux_i18n(app->settings.lang, STR_SETTINGS_SAVED), false,
                           app->now_us);
        }
        break;
    case FLUX_ACT_CLEAR_AMOUNT:
        if (app->screen == FLUX_SCREEN_NEW_TXN) {
            app->txn_form.amount_text[0] = '\0';
            app->txn_form.has_amount = false;
            app->dirty = true;
        } else if (app->screen == FLUX_SCREEN_ENTRY_FORM) {
            app->entry_form.amount_text[0] = '\0';
            app->entry_form.has_amount = false;
            app->dirty = true;
        }
        break;
    default:
        break;
    }
}

static flux_hit_t *app_find_hit(flux_app_t *app, int x, int y)
{
    for (int i = app->hit_count - 1; i >= 0; i--) {
        if (ui_rect_contains(app->hits[i].rect, x, y)) {
            return &app->hits[i];
        }
    }
    return NULL;
}

void flux_app_hit(flux_app_t *app, ui_rect_t rect, flux_action_t action, uint16_t id)
{
    if (app->hit_count >= FLUX_HITS_MAX || rect.w<=0 || rect.h<=0 ||
        rect.x<0 || rect.y<0 || rect.x+rect.w>app->width || rect.y+rect.h>app->height) {
        app->hit_error=true;
        return;
    }
    flux_hit_t *hit = &app->hits[app->hit_count++];
    hit->rect = rect;
    hit->action = (uint8_t)action;
    hit->id = id;
}

void flux_app_pointer_reset(flux_app_t *app)
{
    app->pointer_down = false;
    app->pressed_valid = false;
    app->pressed_action = FLUX_ACT_NONE;
    app->pressed_id = 0U;
    app->dirty = true;
}

bool flux_app_key(flux_app_t *app, flux_key_t key)
{
    if (app->modal == FLUX_MODAL_PICKER && (key == FLUX_KEY_UP || key == FLUX_KEY_LEFT ||
                                             key == FLUX_KEY_DOWN || key == FLUX_KEY_RIGHT)) {
        if (key == FLUX_KEY_UP || key == FLUX_KEY_LEFT) {
            if (app->picker_page > 0U) {
                app->picker_page--;
                app->dirty = true;
            }
        } else {
            const int pages=app_page_count(app->picker_count,ui_page_capacity(app->height,UI_PICKER_TOP,UI_PICKER_STRIDE(app->width,app->height)));
            if ((int)app->picker_page + 1 < pages) {
                app->picker_page++;
                app->dirty = true;
            }
        }
        return app->dirty;
    }
    if (key == FLUX_KEY_ESCAPE) {
        if(app->os_text_active)return flux_app_text_key(app,'\r');
        if (app->modal != FLUX_MODAL_NONE) {
            app->modal = FLUX_MODAL_NONE;
            app->field = FLUX_FIELD_NONE;
            app->dirty = true;
            return true;
        }
        if (app->screen != FLUX_SCREEN_HOME) {
            const flux_screen_t target = app_back_target(app);
            app_set_screen(app, target, app_back_for_target(app, target));
            return true;
        }
        return false;
    }
    if (app->modal != FLUX_MODAL_NONE) {
        return false;
    }
    if (key == FLUX_KEY_UP || key == FLUX_KEY_LEFT) {
        app_change_page(app, -1);
        return app->dirty;
    }
    if (key == FLUX_KEY_DOWN || key == FLUX_KEY_RIGHT) {
        app_change_page(app, 1);
        return app->dirty;
    }
    return false;
}

bool flux_app_pointer(flux_app_t *app, int x, int y, bool down)
{
    bool changed = false;
    if (app->ui_scale > 1) {
        x *= app->ui_scale;
        y *= app->ui_scale;
    }
    if (x < 0) {
        x = 0;
    }
    if (y < 0) {
        y = 0;
    }
    if (x >= app->width) {
        x = app->width - 1;
    }
    if (y >= app->height) {
        y = app->height - 1;
    }
    app->pointer_x = (int16_t)x;
    app->pointer_y = (int16_t)y;
    if (down && !app->pointer_down) {
        app->pointer_down = true;
        app->press_x = (int16_t)x;
        app->press_y = (int16_t)y;
        flux_hit_t *hit = app_find_hit(app, x, y);
        app->pressed_valid = hit != NULL;
        if (hit != NULL) {
            app->pressed_action = (flux_action_t)hit->action;
            app->pressed_id = hit->id;
        }
    } else if (!down && app->pointer_down) {
        app->pointer_down = false;
        const int dx = x - app->press_x;
        const int dy = y - app->press_y;
        flux_hit_t *hit = app_find_hit(app, x, y);
        if (app->pressed_valid && hit != NULL && hit->action == app->pressed_action &&
            hit->id == app->pressed_id && dx * dx + dy * dy <= 24 * 24) {
            app_activate(app, (flux_action_t)hit->action, hit->id);
            changed = true;
        } else if (dy > 48 || dy < -48) {
            app_change_page(app, dy < 0 ? 1 : -1);
            changed = app->dirty;
        }
        app->pressed_valid = false;
    }
    return changed || app->dirty;
}

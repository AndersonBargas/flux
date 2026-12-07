#include "app.h"

#include <stddef.h>
#include <stdint.h>

#include "dates.h"
#include "i18n.h"
#include "money.h"
#include "screen_util.h"

void flux_screens_modals_render(flux_app_t *app);

static void home_card(flux_app_t *app, ui_rect_t rect, ui_icon_t icon,
                      const char *title, const char *sub, flux_action_t action,
                      bool primary, bool badge)
{
    ui_t *ui = &app->ui;
    if (primary) {
        ui_fill_round(ui, rect, 14);
        ui_inverted_frame_round(ui, ui_rect(rect.x + 18, rect.y + 26, 50, 50), 12, 2);
        ui_icon(ui, icon, ui_rect(rect.x + 29, rect.y + 37, 28, 28), true);
        const int baseline = ui_text_baseline(ui, ui_rect(rect.x, rect.y,
                                                          rect.w, 106),
                                              UI_FONT_20, UI_BOLD) - 8;
        ui_inverted_text(ui, rect.x + 86, baseline, title, UI_FONT_20, UI_BOLD);
        ui_inverted_text(ui, rect.x + 86, rect.y + 74, sub, UI_FONT_12, UI_REGULAR);
    } else {
        ui_frame_round(ui, rect, 14, 2);
        ui_icon_tile(ui, ui_rect(rect.x + 18, rect.y + 26, 50, 50), icon, badge);
        const int baseline = ui_text_baseline(ui, ui_rect(rect.x, rect.y,
                                                          rect.w, 106),
                                              UI_FONT_20, UI_BOLD) - 8;
        ui_text_fit(ui, rect.x + 86, baseline, rect.w - 102, title, UI_FONT_20, UI_BOLD);
        ui_text_fit(ui, rect.x + 86, rect.y + 74, rect.w - 102, sub, UI_FONT_12,
                    UI_REGULAR);
    }
    s_hit(app, rect, action, 0U);
}

static void draw_home_legacy(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    ui_text(ui, UI_MARGIN, 50, flux_i18n(app->settings.lang, STR_APP_NAME),
            UI_FONT_40, UI_BOLD);
    char date[40];
    flux_i18n_date_full(app->settings.lang, app->today, date, sizeof(date));
    ui_text_right(ui, ui_rect(app->width - 300, 20, 276, 28), date, UI_FONT_16, UI_BOLD);
    const char *weekday = flux_i18n_weekday_long(app->settings.lang,
        flux_date_weekday(app->today));
    ui_text_right(ui, ui_rect(app->width - 300, 46, 276, 22), weekday, UI_FONT_12,
                  UI_REGULAR);
    ui_text_fit(ui, UI_MARGIN, 76, 420,
                flux_i18n(app->settings.lang, STR_APP_TAGLINE), UI_FONT_16, UI_REGULAR);
    ui_divider(ui, UI_MARGIN, 88, app->width - UI_MARGIN * 2);

    const int card_w = (app->width - UI_MARGIN * 2 - 16) / 2;
    const int card_h = 106;
    const int left = UI_MARGIN;
    const int right = UI_MARGIN + card_w + 16;
    const int row1 = 100;
    const int row2 = row1 + card_h + 14;
    const int row3 = row2 + card_h + 14;

    char sub[80];
    char total[48];
    flux_money_format(flux_book_total_balance(&app->book), app->settings.lang,
                      app->settings.currency, total, sizeof(total));
    flux_str_copy(sub, sizeof(sub), total);
    home_card(app, ui_rect(left, row1, card_w, card_h), UI_ICON_PLUS,
              flux_i18n(app->settings.lang, STR_NEW_ENTRY),
              flux_i18n(app->settings.lang, STR_HOME_NEW_HINT), FLUX_ACT_HOME_NEW, true,
              false);
    home_card(app, ui_rect(right, row1, card_w, card_h), UI_ICON_CLOCK,
              flux_i18n(app->settings.lang, STR_TIMELINE),
              flux_i18n(app->settings.lang, STR_HOME_TIMELINE_HINT),
              FLUX_ACT_HOME_TIMELINE, false, false);
    home_card(app, ui_rect(left, row2, card_w, card_h), UI_ICON_WALLET,
              flux_i18n(app->settings.lang, STR_BALANCE),
              app->book.account_count > 0U ? sub :
              flux_i18n(app->settings.lang, STR_HOME_BALANCE_HINT),
              FLUX_ACT_HOME_BALANCE, false, false);
    if (app->reminder_count > 0) {
        char count[16];
        s_int_text(app->reminder_count, count, sizeof(count));
        s_join3(sub, sizeof(sub), count, " ",
                flux_i18n(app->settings.lang, STR_DUE_TODAY));
    } else {
        flux_str_copy(sub, sizeof(sub), flux_i18n(app->settings.lang, STR_NOTHING_TODAY));
    }
    home_card(app, ui_rect(right, row2, card_w, card_h), UI_ICON_BELL,
              flux_i18n(app->settings.lang, STR_REMINDERS), sub, FLUX_ACT_HOME_REMINDERS,
              false, app->reminder_count > 0);
    home_card(app, ui_rect(left, row3, card_w, card_h), UI_ICON_BOOK,
              flux_i18n(app->settings.lang, STR_REGISTRATIONS),
              flux_i18n(app->settings.lang, STR_HOME_REG_HINT),
              FLUX_ACT_HOME_REGISTRATIONS, false, false);
    home_card(app, ui_rect(right, row3, card_w, card_h), UI_ICON_SLIDERS,
              flux_i18n(app->settings.lang, STR_SETTINGS),
              flux_i18n(app->settings.lang, STR_HOME_SETTINGS_HINT),
              FLUX_ACT_HOME_SETTINGS, false, false);
}

bool flux_clay_home(flux_app_t *app);

static void draw_home(flux_app_t *app)
{
    if (!flux_clay_home(app)) {
        ++app->ui.clay_fallbacks;
        draw_home_legacy(app);
    } else ++app->ui.clay_layouts;
}

static void registration_card(flux_app_t *app, ui_rect_t rect, ui_icon_t icon,
                              const char *title, const char *hint,
                              flux_action_t action)
{
    ui_t *ui = &app->ui;
    ui_divider(ui, rect.x, rect.y + rect.h - 1, rect.w);
    ui_icon(ui, icon, ui_rect(rect.x + 12, rect.y + 22, 38, 38), false);
    ui_text_fit(ui, rect.x + 64, rect.y + 50, rect.w - 84, title, UI_FONT_20,
                UI_BOLD);
    ui_text_fit(ui, rect.x + 12, rect.y + 96, rect.w - 24, hint, UI_FONT_12,
                UI_REGULAR);
    s_hit(app, rect, action, 0U);
}

static void draw_registrations(flux_app_t *app)
{
    s_header(app, flux_i18n(app->settings.lang, STR_REGISTRATIONS), true);
    ui_rect_t cards[4];
    const bool portrait = app->height > app->width;
    s_layout(&app->ui, ui_rect(UI_MARGIN,80,app->width-2*UI_MARGIN,
                               app->height-104), portrait?4:2,portrait?1:2,
             NULL,16,cards);
    registration_card(app, cards[0], UI_ICON_WALLET,
                      flux_i18n(app->settings.lang, STR_ACCOUNTS),
                      flux_i18n(app->settings.lang, STR_REG_ACCOUNTS_HINT),
                      FLUX_ACT_OPEN_ACCOUNTS);
    registration_card(app, cards[1], UI_ICON_BOOK,
                      flux_i18n(app->settings.lang, STR_ENTRIES),
                      flux_i18n(app->settings.lang, STR_REG_ENTRIES_HINT),
                      FLUX_ACT_OPEN_ENTRIES);
    registration_card(app, cards[2], UI_ICON_OUT,
                      flux_i18n(app->settings.lang, STR_RECUR_OUT),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_OUT_HINT),
                      FLUX_ACT_OPEN_RULES_OUT);
    registration_card(app, cards[3], UI_ICON_IN,
                      flux_i18n(app->settings.lang, STR_RECUR_IN),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_IN_HINT),
                      FLUX_ACT_OPEN_RULES_IN);
}

static ui_rect_t settings_section(ui_t *ui, int y, const char *title,
                                  const char *hint, const char *left,
                                  const char *right, int selected)
{
    const int x = UI_MARGIN;
    const int w = ui->width - 2 * x;
    const int title_baseline = y + 28;
    const int hint_top = y + 32;
    ui_text_fit(ui, x, title_baseline, w, title, UI_FONT_20, UI_BOLD);
    ui_text_fit(ui, x, hint_top + 20,
                w, hint, UI_FONT_12, UI_REGULAR);
    const ui_rect_t segment = ui_rect(x, y + 68, w, 44);
    ui_segment(ui, segment, left, right, selected);
    ui_divider(ui, x, y + 118, w);
    return segment;
}

static void draw_settings(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTINGS), true);
    ui_rect_t sections[4];
    const int heights[]={118,118,118,24};
    s_layout(ui,ui_rect(UI_MARGIN,74,ui->width-2*UI_MARGIN,ui->height-84),
             4,1,heights,6,sections);
    const ui_rect_t language = settings_section(ui, sections[0].y,
        s_tr(app, STR_LANGUAGE), s_tr(app, STR_LANG_HINT),
        "EN-US", "PT-BR", app->settings.lang == FLUX_LANG_PT ? 1 : 0);
    s_hit(app, ui_rect(language.x, language.y, language.w / 2, language.h),
          FLUX_ACT_LANG_EN, 0U);
    s_hit(app, ui_rect(language.x + language.w / 2, language.y, language.w / 2,
                       language.h), FLUX_ACT_LANG_PT, 0U);

    const ui_rect_t currency = settings_section(ui, sections[1].y,
        s_tr(app, STR_CURRENCY), s_tr(app, STR_CURRENCY_HINT),
        "$", "R$", app->settings.currency == FLUX_CURRENCY_REAL ? 1 : 0);
    s_hit(app, ui_rect(currency.x, currency.y, currency.w / 2, currency.h),
          FLUX_ACT_CUR_DOLLAR, 0U);
    s_hit(app, ui_rect(currency.x + currency.w / 2, currency.y, currency.w / 2,
                       currency.h), FLUX_ACT_CUR_REAL, 0U);

    const ui_rect_t keyboard = settings_section(ui, sections[2].y,
        s_tr(app, STR_FLUX_KEYBOARD), s_tr(app, STR_FLUX_KEYBOARD_HINT),
        s_tr(app, STR_OFF), s_tr(app, STR_ON), app->settings.flux_keyboard ? 1 : 0);
    s_hit(app, ui_rect(keyboard.x, keyboard.y, keyboard.w / 2, keyboard.h),
          FLUX_ACT_FLUX_KB_OFF, 0U);
    s_hit(app, ui_rect(keyboard.x + keyboard.w / 2, keyboard.y, keyboard.w / 2,
                       keyboard.h), FLUX_ACT_FLUX_KB_ON, 0U);

    char version[64];
    s_join3(version, sizeof(version), s_tr(app, STR_VERSION), " ", FLUX_VERSION);
    ui_text_fit(ui, UI_MARGIN, sections[3].y + 16, ui->width - 2 * UI_MARGIN,
                version, UI_FONT_12, UI_REGULAR);
}

static void draw_list_empty(flux_app_t *app, ui_icon_t icon, const char *title,
                            const char *hint, const char *cta, flux_action_t action)
{
    s_empty_state(app, icon, title, hint, cta, action);
}

static void draw_accounts(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_ACCOUNTS), FLUX_ACT_ADD_ACCOUNT);
    if (app->book.account_count == 0U) {
        draw_list_empty(app, UI_ICON_WALLET,
                        flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY),
                        flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY_HINT),
                        flux_i18n(app->settings.lang, STR_ADD_ACCOUNT),
                        FLUX_ACT_ADD_ACCOUNT);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 78);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 78, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_font_t amount_font = UI_FONT_20;
        while (amount_font > UI_FONT_12 &&
               ui_text_width(ui, balance, amount_font, UI_BOLD) > row.w / 2)
            amount_font = (ui_font_t)(amount_font - 1);
        const int amount_width = ui_text_width(ui, balance, amount_font, UI_BOLD);
        const int amount_x = row.x + row.w - 16 - amount_width;
        const int name_width = amount_x - row.x - 32;
        ui_text_fit(ui, row.x + 16, row.y + 30, name_width, account->name,
                    UI_FONT_20, UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x + 16, row.y + 54, row.w - 32, detail,
                    UI_FONT_12, UI_REGULAR);
        ui_text_right(ui, ui_rect(amount_x, row.y + 4, amount_width, 42),
                      balance, amount_font, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_ACCOUNT, account->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, app->book.account_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_entries(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_ENTRIES), FLUX_ACT_ADD_ENTRY);
    if (app->book.entry_count == 0U) {
        draw_list_empty(app, UI_ICON_BOOK,
                        flux_i18n(app->settings.lang, STR_ENTRY_EMPTY),
                        flux_i18n(app->settings.lang, STR_ENTRY_EMPTY_HINT),
                        flux_i18n(app->settings.lang, STR_ADD_ENTRY),
                        FLUX_ACT_ADD_ENTRY);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 78);
    const int pages = (app->book.entry_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 78, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.entry_count) {
            break;
        }
        const flux_entry_t *entry = &app->book.entries[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        const char *flow = flux_i18n_flow(app->settings.lang, (flux_flow_t)entry->flow);
        const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
        ui_text_fit(ui,row.x+16,row.y+30,row.w-chip_w-48,entry->name,UI_FONT_20,UI_BOLD);
        char amount[48];
        if (entry->has_amount) {
            s_money_text(app, entry->amount_cents, false, amount, sizeof(amount));
        } else {
            flux_str_copy(amount, sizeof(amount),
                          flux_i18n(app->settings.lang, STR_NO_AMOUNT));
        }
        ui_text_fit(ui, row.x + 16, row.y + 58, row.w - 32, amount, UI_FONT_12,
                    UI_REGULAR);
        ui_chip(ui, row.x + row.w - chip_w - 16, row.y + 4, flow,
                entry->flow == (uint8_t)FLUX_FLOW_IN);
        s_hit(app, row, FLUX_ACT_ROW_ENTRY, entry->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, app->book.entry_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_rules(flux_app_t *app, flux_flow_t flow)
{
    ui_t *ui = &app->ui;
    const bool is_in = flow == FLUX_FLOW_IN;
    s_header_add(app, flux_i18n(app->settings.lang,
                                is_in ? STR_RECUR_IN : STR_RECUR_OUT),
                 FLUX_ACT_ADD_RULE);
    const flux_rule_t *rules[FLUX_RULES_MAX];
    const int count = flux_book_rules_for_flow(&app->book, flow, rules, FLUX_RULES_MAX);
    if (count == 0) {
        const bool has_entries = flux_app_entry_count_for_flow(app, flow) > 0;
        draw_list_empty(app, is_in ? UI_ICON_IN : UI_ICON_OUT,
                        flux_i18n(app->settings.lang,
                                  is_in ? STR_RULE_EMPTY_IN : STR_RULE_EMPTY_OUT),
                        flux_i18n(app->settings.lang, STR_RULE_EMPTY_HINT),
                        flux_i18n(app->settings.lang,
                                  has_entries ? (is_in ? STR_ADD_RULE_IN : STR_ADD_RULE_OUT) :
                                  STR_ADD_ENTRY),
                        has_entries ? FLUX_ACT_ADD_RULE : FLUX_ACT_ADD_ENTRY);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 80);
    const int pages = (count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 80, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= count) {
            break;
        }
        const flux_rule_t *rule = rules[index];
        const flux_entry_t *entry = flux_book_entry_const(&app->book, rule->entry_id);
        if (entry == NULL) {
            continue;
        }
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        if (rule->shift_business_day) {
            ui_icon(ui, UI_ICON_REPEAT, ui_rect(row.x + 12, row.y + 12, 16, 16), false);
        }
        ui_text_fit(ui, row.x + (rule->shift_business_day ? 34 : 16), row.y + 30,
                    row.w - 210, entry->name, UI_FONT_20, UI_BOLD);
        char amount[48];
        if (entry->has_amount) {
            s_money_text(app, entry->amount_cents, false, amount, sizeof(amount));
            ui_text_right(ui, ui_rect(row.x + row.w - 190, row.y + 14, 174, 26), amount,
                          UI_FONT_20, UI_BOLD);
        }
        char days[64];
        flux_i18n_days_summary(app->settings.lang, rule->days, days, sizeof(days));
        char line[160];
        if (flux_str_same(days, flux_i18n(app->settings.lang, STR_EVERY_DAY))) {
            flux_str_copy(line, sizeof(line), days);
        } else {
            s_join3(line, sizeof(line), flux_i18n(app->settings.lang, STR_DAY), " ", days);
            s_join3(line + flux_str_len(line), sizeof(line) - flux_str_len(line), " · ",
                    flux_i18n(app->settings.lang, STR_EACH_MONTH), "");
            if (rule->shift_business_day) {
                s_join3(line + flux_str_len(line), sizeof(line) - flux_str_len(line),
                        " · ", flux_i18n(app->settings.lang,
                        flow == FLUX_FLOW_IN ? STR_SHIFT_IN_SHORT :
                        STR_SHIFT_OUT_SHORT), "");
            }
        }
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                rule->account_id);
        char subtitle[224];
        s_join3(subtitle,sizeof(subtitle),line," · ",account ? account->name :
                s_tr(app,STR_AT_CONFIRMATION));
        ui_text_fit(ui,row.x+16,row.y+58,row.w-32,subtitle,UI_FONT_12,UI_REGULAR);
        s_hit(app, row, FLUX_ACT_ROW_RULE, rule->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void form_field(flux_app_t *app, ui_rect_t rect, const char *label,
                       const char *value, bool placeholder, flux_field_t field)
{
    ui_field(&app->ui, rect, label, value, placeholder, app->field == field,
             app->error_field == field);
    s_hit(app, rect, FLUX_ACT_FIELD, (uint16_t)field);
}

static void form_save(flux_app_t *app, const char *label, flux_action_t action)
{
    const ui_rect_t rect = ui_rect(UI_MARGIN, app->height - 96,
                                   app->width - UI_MARGIN * 2, 56);
    ui_button(&app->ui, rect, label, UI_BTN_PRIMARY);
    s_hit(app, rect, action, 0U);
}

static void clear_button(flux_app_t *app, ui_rect_t field)
{
    const ui_rect_t rect = ui_rect(field.x + field.w - 50, field.y + (field.h - 40) / 2,
                                   40, 40);
    ui_frame_round(&app->ui, rect, 4, 1);
    ui_line(&app->ui, rect.x + 13, rect.y + 13, rect.x + 27, rect.y + 27, 2);
    ui_line(&app->ui, rect.x + 27, rect.y + 13, rect.x + 13, rect.y + 27, 2);
    s_hit(app, rect, FLUX_ACT_CLEAR_AMOUNT, 0U);
}

static void draw_account_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->account_form.editing;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_ACCOUNT_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang, STR_ACCOUNT_NEW), true);
    }
    ui_rect_t fields[4];
    s_layout(ui, ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-200),
             4,1,NULL,12,fields);
    char initial[48];
    s_money_text(app, app->account_form.initial_cents, false, initial, sizeof(initial));
    form_field(app, fields[0],
               flux_i18n(app->settings.lang, STR_NICKNAME),
               app->account_form.name[0] != '\0' ? app->account_form.name :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.name[0] == '\0', FLUX_FIELD_ACCOUNT_NAME);
    form_field(app, fields[1],
               flux_i18n(app->settings.lang, STR_BANK),
               app->account_form.bank[0] != '\0' ? app->account_form.bank :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.bank[0] == '\0', FLUX_FIELD_ACCOUNT_BANK);
    form_field(app, fields[2],
               flux_i18n(app->settings.lang, STR_OWNER),
               app->account_form.owner[0] != '\0' ? app->account_form.owner :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.owner[0] == '\0', FLUX_FIELD_ACCOUNT_OWNER);
    form_field(app, fields[3],
               flux_i18n(app->settings.lang, STR_OPENING_BALANCE), initial, false,
               FLUX_FIELD_ACCOUNT_INITIAL);
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ACCOUNT);
    ui_text_centered(ui, ui_rect(0, ui->height-28, ui->width, 22),
                     flux_i18n(app->settings.lang, STR_ACCOUNT_REQUIRED_HINT),
                     UI_FONT_12, UI_REGULAR);
}

static void draw_entry_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->entry_form.editing;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_ENTRY_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang, STR_ENTRY_NEW), true);
    }
    ui_rect_t fields[4];
    const int heights[]={52,60,60,0};
    s_layout(ui,ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-188),
             4,1,heights,12,fields);
    if (editing) {
        const ui_rect_t type = fields[0];
        ui_field(ui, type, flux_i18n(app->settings.lang, STR_FLOW),
                 flux_i18n_flow(app->settings.lang, (flux_flow_t)app->entry_form.flow),
                 false, false, false);
    } else {
        const ui_rect_t type = fields[0];
        ui_segment(ui, type, flux_i18n(app->settings.lang, STR_INCOME),
                   flux_i18n(app->settings.lang, STR_EXPENSE),
                   app->entry_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
        s_hit(app, ui_rect(type.x, type.y, type.w / 2, type.h), FLUX_ACT_SEG_IN, 0U);
        s_hit(app, ui_rect(type.x + type.w / 2, type.y, type.w / 2, type.h),
              FLUX_ACT_SEG_OUT, 0U);
    }
    form_field(app, fields[1],
               flux_i18n(app->settings.lang, STR_ENTRY_NAME),
               app->entry_form.name[0] != '\0' ? app->entry_form.name :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->entry_form.name[0] == '\0', FLUX_FIELD_ENTRY_NAME);
    char amount[48];
    if (app->entry_form.has_amount) {
        s_money_text(app, app->entry_form.amount_cents, false, amount, sizeof(amount));
    } else {
        flux_str_copy(amount, sizeof(amount),
                      flux_i18n(app->settings.lang, STR_NO_AMOUNT));
    }
    const ui_rect_t amount_rect = fields[2];
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_OPT),
               amount, !app->entry_form.has_amount, FLUX_FIELD_ENTRY_AMOUNT);
    if (app->entry_form.has_amount) {
        clear_button(app, amount_rect);
    }
    if (editing) {
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 18, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_TYPE_LOCKED), UI_FONT_12,
                    UI_BOLD);
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 40, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    } else {
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 18, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    }
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ENTRY);
}

static int rule_day(const flux_rule_form_t *form)
{
    for (int i = 0; i < 31; i++) {
        if ((form->days & (1UL << i)) != 0U) {
            return i + 1;
        }
    }
    return 1;
}

static void draw_day_stepper(flux_app_t *app, int y)
{
    ui_t *ui = &app->ui;
    const ui_rect_t minus = ui_rect(UI_MARGIN, y, 64, 56);
    const ui_rect_t plus = ui_rect(ui->width - UI_MARGIN - 64, y, 64, 56);
    ui_button(ui, minus, "-", UI_BTN_SECONDARY);
    ui_button(ui, plus, "+", UI_BTN_SECONDARY);
    s_hit(app, minus, FLUX_ACT_DAY_DEC, 0U);
    s_hit(app, plus, FLUX_ACT_DAY_INC, 0U);

    const ui_rect_t value = ui_rect(minus.x + 72, y,
                                    plus.x - minus.x - 144, 56);
    ui_divider(ui, value.x, value.y + value.h - 1, value.w);
    char text[4];
    s_int_text(rule_day(&app->rule_form), text, sizeof(text));
    ui_text_centered(ui, value, text, UI_FONT_28, UI_BOLD);
}

static void draw_rule_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->rule_form.editing;
    const bool is_in = app->rule_form.flow == (uint8_t)FLUX_FLOW_IN;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_RULE_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang,
                                is_in ? STR_RULE_NEW_IN : STR_RULE_NEW_OUT), true);
    }
    ui_rect_t fields[6];
    const int heights[]={56,84,28,36,56,0};
    s_layout(ui,ui_rect(UI_MARGIN,76,ui->width-2*UI_MARGIN,ui->height-96),
             6,1,heights,8,fields);
    const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                      app->rule_form.entry_id);
    const ui_rect_t entry_rect = fields[0];
    ui_field(ui, entry_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
             entry != NULL ? entry->name : flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY),
             entry == NULL, false, app->error_field == FLUX_FIELD_ENTRY_NAME);
    s_hit(app, entry_rect, FLUX_ACT_PICK_ENTRY_RULE, 0U);
    ui_text(ui, UI_MARGIN, fields[1].y + 16, flux_i18n(app->settings.lang, STR_RULE_DAYS), UI_FONT_12,
            UI_REGULAR);
    draw_day_stepper(app, fields[1].y + 24);
    ui_text_fit(ui, UI_MARGIN, fields[2].y + 20, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_BUSINESS_DAY_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t check = fields[3];
    ui_checkbox(ui, check,
                flux_i18n(app->settings.lang,
                          is_in ? STR_RULE_SHIFT_IN : STR_RULE_SHIFT_OUT),
                app->rule_form.shift);
    s_hit(app, check, FLUX_ACT_CHK_SHIFT, 0U);
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->rule_form.account_id);
    const ui_rect_t account_rect = fields[4];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_RULE_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_RULE_ACCOUNT_NONE),
             account == NULL, false, false);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_RULE, 0U);
    const ui_rect_t save = ui_rect(fields[5].x, fields[5].y+fields[5].h-56, fields[5].w, 56);
    ui_button(ui, save, flux_i18n(app->settings.lang, STR_SAVE), UI_BTN_PRIMARY);
    s_hit(app, save, FLUX_ACT_SAVE_RULE, 0U);
}

bool flux_clay_txn_layout(flux_app_t *app, ui_rect_t *rects);

static void draw_new_txn(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_NEW_ENTRY), true);
    ui_rect_t slots[8];
    const bool editorial = flux_clay_txn_layout(app, slots);
    if(editorial) ++ui->clay_layouts; else ++ui->clay_fallbacks;
    const ui_rect_t flow = editorial ? slots[0] : ui_rect(UI_MARGIN, 74, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, flow, flux_i18n(app->settings.lang, STR_INCOME),
               flux_i18n(app->settings.lang, STR_EXPENSE),
               app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
    s_hit(app, ui_rect(flow.x, flow.y, flow.w / 2, flow.h), FLUX_ACT_SEG_IN, 0U);
    s_hit(app, ui_rect(flow.x + flow.w / 2, flow.y, flow.w / 2, flow.h),
          FLUX_ACT_SEG_OUT, 0U);
    const ui_rect_t source = editorial ? slots[1] : ui_rect(UI_MARGIN, 128, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, source, flux_i18n(app->settings.lang, STR_TXN_KNOWN),
               flux_i18n(app->settings.lang, STR_ONE_OFF), app->txn_form.known ? 0 : 1);
    s_hit(app, ui_rect(source.x, source.y, source.w / 2, source.h), FLUX_ACT_SEG_KNOWN,
          0U);
    s_hit(app, ui_rect(source.x + source.w / 2, source.y, source.w / 2, source.h),
          FLUX_ACT_SEG_ONE_OFF, 0U);

    const ui_rect_t name_rect = editorial ? slots[2] : ui_rect(UI_MARGIN, 184, ui->width - UI_MARGIN * 2, 56);
    if (app->txn_form.known) {
        const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                          app->txn_form.entry_id);
        ui_field(ui, name_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
                 entry != NULL ? entry->name :
                 flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY), entry == NULL, false,
                 app->error_field == FLUX_FIELD_TXN_NAME);
        s_hit(app, name_rect, FLUX_ACT_PICK_ENTRY_TXN, 0U);
    } else {
        form_field(app, name_rect, flux_i18n(app->settings.lang, STR_ENTRY_NAME),
                   app->txn_form.name[0] != '\0' ? app->txn_form.name :
                   flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
                   app->txn_form.name[0] == '\0', FLUX_FIELD_TXN_NAME);
    }
    char date[40];
    flux_i18n_date_full(app->settings.lang, app->txn_form.date, date, sizeof(date));
    form_field(app, editorial ? slots[3] : ui_rect(UI_MARGIN, 248, 356, 60),
               flux_i18n(app->settings.lang, STR_DATE), date, false, FLUX_FIELD_TXN_DATE);
    char amount[48];
    if (app->txn_form.amount_text[0] != '\0') {
        s_money_text(app, app->txn_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = editorial ? slots[4] : ui_rect(396, 248, ui->width - 396 - UI_MARGIN, 60);
    if (editorial) {
        const bool entered = amount[0] != 0;
        if (!entered) s_money_text(app, 0, false, amount, sizeof(amount));
        const int reserve = entered ? 54 : 0;
        ui_font_t font = UI_FONT_40;
        while (font > UI_FONT_12 &&
               ui_text_width(ui, amount, font, UI_BOLD) > amount_rect.w - reserve)
            font = (ui_font_t)(font - 1);
        ui_text(ui, amount_rect.x, amount_rect.y + 28,
                s_tr(app, STR_AMOUNT), UI_FONT_16, UI_REGULAR);
        ui_text(ui, amount_rect.x, amount_rect.y + 78, amount, font, UI_BOLD);
        if (amount_rect.h >= 136)
            ui_text_fit(ui, amount_rect.x, amount_rect.y + 110, amount_rect.w - reserve,
                        s_tr(app, STR_TAP_TO_TYPE), UI_FONT_12, UI_REGULAR);
        ui_line(ui, amount_rect.x, amount_rect.y + amount_rect.h - 2,
                amount_rect.x + amount_rect.w - 1, amount_rect.y + amount_rect.h - 2,
                app->error_field == FLUX_FIELD_TXN_AMOUNT ? 4 : 1);
        s_hit(app, ui_rect(amount_rect.x, amount_rect.y, amount_rect.w - reserve,
                           amount_rect.h), FLUX_ACT_FIELD, FLUX_FIELD_TXN_AMOUNT);
    } else {
        form_field(app, amount_rect, s_tr(app, STR_AMOUNT),
                   amount[0] != 0 ? amount : s_tr(app, STR_TAP_TO_TYPE),
                   amount[0] == 0, FLUX_FIELD_TXN_AMOUNT);
    }
    if (app->txn_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->txn_form.account_id);
    const ui_rect_t account_rect = editorial ? slots[5] : ui_rect(UI_MARGIN, 316, 496, 56);
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_CHOOSE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_TXN_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    const ui_rect_t settled_rect = editorial ? slots[6] : ui_rect(536, 316, ui->width - 536 - UI_MARGIN, 56);
    ui_checkbox(ui, settled_rect,
                flux_i18n(app->settings.lang,
                          app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_ALREADY_RECEIVED : STR_ALREADY_PAID),
                app->txn_form.settled);
    s_hit(app, settled_rect, FLUX_ACT_CHK_SETTLED, 0U);
    if (editorial) {
        ui_button(ui, slots[7], s_tr(app, STR_SAVE_TXN), UI_BTN_PRIMARY);
        s_hit(app, slots[7], FLUX_ACT_SAVE_TXN, 0U);
    } else form_save(app, s_tr(app, STR_SAVE_TXN), FLUX_ACT_SAVE_TXN);
    if (app->book.account_count == 0U) {
        ui_text_centered(ui, ui_rect(0, ui->height - 26, ui->width, 22),
                         flux_i18n(app->settings.lang, STR_NEED_ACCOUNT), UI_FONT_12,
                         UI_BOLD);
    }
}

/* Monetary columns adapt to real glyph widths while preserving room for names. */
static ui_font_t amount_font_for(ui_t *ui, const char *amount, int width,
                                 ui_font_t preferred)
{
    while (preferred > UI_FONT_12 &&
           ui_text_width(ui, amount, preferred, UI_BOLD) > width)
        preferred = (ui_font_t)(preferred - 1);
    return preferred;
}

static void draw_timeline(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_TIMELINE), FLUX_ACT_HOME_NEW);
    if (app->book.txn_count == 0U) {
        s_empty_state(app, UI_ICON_CLOCK,
                      flux_i18n(app->settings.lang, STR_TIMELINE_EMPTY),
                      flux_i18n(app->settings.lang, STR_TIMELINE_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_NEW_ENTRY), FLUX_ACT_HOME_NEW);
        return;
    }
    const bool portrait=ui->height>ui->width;
    const int stride=portrait?112:84;
    const int per_page = ui_page_capacity(ui->height, 82, stride);
    const int pages = (app->book.txn_count + per_page - 1) / per_page;
    if (app->timeline_page >= pages) {
        app->timeline_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, stride, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->timeline_page * per_page + i;
        if (index >= (int)app->book.txn_count) {
            break;
        }
        const flux_txn_t *txn = &app->book.txns[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        const int date_x = row.x + 10;
        const int date_w = ui->width < 600 ? 44 : 76;
        const int date_end = 18 + date_w;
        const int name_offset = date_end + 12;
        char day[8];
        s_int_text(txn->date.day, day, sizeof(day));
        ui_text_centered(ui, ui_rect(date_x, row.y + 12, date_w, 32), day, UI_FONT_28,
                         UI_BOLD);
        ui_text_centered(ui, ui_rect(date_x, row.y + 44, date_w, 20),
                         flux_i18n_month_short(app->settings.lang, txn->date.month),
                         UI_FONT_12, UI_BOLD);
        ui_line(ui, row.x + date_end, row.y + 14, row.x + date_end, row.y + row.h - 14, 1);
        char amount[48];
        s_money_text(app, txn->flow == (uint8_t)FLUX_FLOW_IN ? txn->amount_cents :
                     -txn->amount_cents, true, amount, sizeof(amount));
        const ui_font_t amount_font = amount_font_for(ui, amount, row.w / 2 - 20, UI_FONT_20);
        const char *status = txn->settled ? flux_i18n(app->settings.lang,
            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_RECEIVED : STR_PAID) :
            flux_i18n(app->settings.lang, STR_PENDING);
        int right_width = ui_text_width(ui, amount, amount_font, UI_BOLD);
        const int status_width = ui_text_width(ui, status, UI_FONT_12, UI_BOLD);
        if (status_width > right_width) right_width = status_width;
        const int right_x = row.x + row.w - 12 - right_width;
        const int name_width = portrait?row.w-name_offset-12:right_x-row.x-name_offset-12;
        ui_text_fit(ui, row.x + name_offset, row.y + 30, name_width, txn->name, UI_FONT_20,
                    UI_BOLD);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                txn->account_id);
        char detail[96];
        s_join3(detail, sizeof(detail), account != NULL ? account->name :
                flux_i18n(app->settings.lang, STR_NO_ACCOUNT), " · ",
                txn->rule_id != 0U ? flux_i18n(app->settings.lang, STR_RECURRING) :
                flux_i18n_flow(app->settings.lang, (flux_flow_t)txn->flow));
        ui_text_fit(ui,row.x+name_offset,row.y+(portrait?86:56),
                    portrait?row.w-name_offset-status_width-24:name_width,detail,UI_FONT_12,UI_REGULAR);
        ui_text(ui, row.x + row.w - 12 - ui_text_width(ui, amount, amount_font, UI_BOLD),
                row.y + (portrait?58:30), amount, amount_font, UI_BOLD);
        ui_text(ui, row.x + row.w - 12 - status_width, row.y + (portrait?86:56), status,
                UI_FONT_12, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_TXN, txn->id);
    }
    s_page_controls(app, app->timeline_page, (uint8_t)pages, app->book.txn_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_balance(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_BALANCE), FLUX_ACT_ADD_ACCOUNT);
    if (app->book.account_count == 0U) {
        s_empty_state(app, UI_ICON_WALLET,
                      flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY),
                      flux_i18n(app->settings.lang, STR_BALANCE_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_ADD_ACCOUNT),
                      FLUX_ACT_ADD_ACCOUNT);
        return;
    }
    const ui_rect_t total_card = ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 104);
    ui_divider(ui, total_card.x, total_card.y + total_card.h, total_card.w);
    ui_text(ui, total_card.x, total_card.y + 30,
                     flux_i18n(app->settings.lang, STR_TOTAL_BALANCE),
                     UI_FONT_16, UI_REGULAR);
    char total[48];
    s_money_text(app, flux_book_total_balance(&app->book), false, total, sizeof(total));
    ui_font_t total_font=UI_FONT_40;
    while(total_font>UI_FONT_12 && ui_text_width(ui,total,total_font,UI_BOLD)>total_card.w)
        total_font=(ui_font_t)(total_font-1);
    ui_text(ui,total_card.x,total_card.y+82,total,total_font,UI_BOLD);
    char count[48];
    s_int_text(app->book.account_count, count, sizeof(count));
    char count_line[48];
    s_join3(count_line, sizeof(count_line), count, " ",
            flux_i18n(app->settings.lang,
                      app->book.account_count == 1U ? STR_ACCOUNT_ONE : STR_ACCOUNT_COUNT));
    const int count_width = ui_text_width(ui, count_line, UI_FONT_12, UI_BOLD);
    ui_text(ui, total_card.x + total_card.w - count_width,
                     total_card.y + 30, count_line, UI_FONT_12, UI_BOLD);
    const int per_page = ui_page_capacity(ui->height, 198, 64);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->balance_page >= pages) {
        app->balance_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 198, 64, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->balance_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        ui_text_fit(ui, row.x, row.y + 24, row.w - 250, account->name, UI_FONT_16,
                    UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x, row.y + 50, row.w - 250, detail, UI_FONT_12,
                    UI_REGULAR);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 12, 224, 30), balance,
                      UI_FONT_20, UI_BOLD);
    }
    s_page_controls(app, app->balance_page, (uint8_t)pages, app->book.account_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
    if (pages <= 1) {
        ui_text_fit_centered(ui, ui_rect(UI_MARGIN, ui->height-38, ui->width-2*UI_MARGIN, 30),
                         flux_i18n(app->settings.lang, STR_BALANCE_HINT), UI_FONT_12,
                         UI_REGULAR);
    }
}

static void draw_reminders(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_REMINDERS), true);
    char summary[64];
    if (app->reminder_count > 0) {
        char count[12];
        s_int_text(app->reminder_count, count, sizeof(count));
        s_join3(summary, sizeof(summary), count, " ",
                flux_i18n(app->settings.lang, STR_DUE_TODAY));
    } else {
        flux_str_copy(summary, sizeof(summary),
                      flux_i18n(app->settings.lang, STR_NOTHING_TODAY));
    }
    if (app->reminder_count == 0) {
        s_empty_state(app, UI_ICON_BELL,
                      flux_i18n(app->settings.lang, STR_NOTHING_TODAY),
                      flux_i18n(app->settings.lang, STR_REMINDERS_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_REGISTRATIONS),
                      FLUX_ACT_HOME_REGISTRATIONS);
        return;
    }
    ui_text_fit(ui, UI_MARGIN, 86, ui->width - UI_MARGIN * 2, summary,
                UI_FONT_16, UI_BOLD);
    const int per_page = ui_page_capacity(ui->height, 96, 108);
    const int pages = (app->reminder_count + per_page - 1) / per_page;
    if (app->reminder_page >= pages) {
        app->reminder_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 96, 108, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->reminder_page * per_page + i;
        if (index >= app->reminder_count) {
            break;
        }
        const flux_reminder_t *reminder = &app->reminders[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        char amount[48] = {0};
        if (reminder->has_amount)
            s_money_text(app, reminder->flow == (uint8_t)FLUX_FLOW_IN ?
                         reminder->amount_cents : -reminder->amount_cents, true,
                         amount, sizeof(amount));
        const ui_font_t amount_font = amount_font_for(ui, amount, row.w / 2, UI_FONT_20);
        const int amount_width = reminder->has_amount ?
            ui_text_width(ui, amount, amount_font, UI_BOLD) : 0;
        ui_text_fit(ui, row.x, row.y + 32, row.w - amount_width - 16,
                    reminder->name, UI_FONT_20, UI_BOLD);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                reminder->account_id);
        char detail[96];
        s_join3(detail, sizeof(detail),
                account != NULL ? account->name :
                flux_i18n(app->settings.lang, STR_AT_CONFIRMATION), " · ",
                reminder->shift_business_day ?
                flux_i18n(app->settings.lang,
                          reminder->flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_RULE_SHIFT_IN : STR_RULE_SHIFT_OUT) :
                flux_i18n_flow(app->settings.lang, (flux_flow_t)reminder->flow));
        ui_text_fit(ui, row.x, row.y + 66, row.w - (ui->width<600?184:204), detail, UI_FONT_12,
                    UI_REGULAR);
        if (reminder->has_amount)
            ui_text(ui, row.x + row.w - amount_width, row.y + 32, amount,
                    amount_font, UI_BOLD);
        const ui_rect_t done = ui_rect(row.x + row.w - 184, row.y + row.h - 48, 184, 42);
        ui_button(ui, done, flux_i18n(app->settings.lang, STR_MARK_DONE), UI_BTN_PRIMARY);
        s_hit(app, done, FLUX_ACT_ROW_REMINDER, reminder->rule_id);
        s_hit(app, ui_rect(row.x, row.y, row.w - 194, row.h), FLUX_ACT_ROW_REMINDER,
              reminder->rule_id);
    }
    s_page_controls(app, app->reminder_page, (uint8_t)pages, app->reminder_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_txn_detail(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_TXN_DETAIL), true);
    const flux_txn_t *txn = flux_book_txn_const(&app->book, app->detail_txn_id);
    if (txn == NULL) {
        return;
    }
    char amount[48];
    s_money_text(app, txn->flow == (uint8_t)FLUX_FLOW_IN ? txn->amount_cents :
                 -txn->amount_cents, true, amount, sizeof(amount));
    ui_text(ui, UI_MARGIN, 122, amount, UI_FONT_40, UI_BOLD);
    const char *flow = flux_i18n_flow(app->settings.lang, (flux_flow_t)txn->flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
    ui_chip(ui, ui->width - UI_MARGIN - chip_w, 94, flow,
            txn->flow == (uint8_t)FLUX_FLOW_IN);
    ui_text_fit(ui, UI_MARGIN, 160, ui->width - UI_MARGIN * 2, txn->name, UI_FONT_24,
                UI_BOLD);
    ui_divider(ui, UI_MARGIN, 178, ui->width - UI_MARGIN * 2);
    char date[40];
    flux_i18n_date_full(app->settings.lang, txn->date, date, sizeof(date));
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            txn->account_id);
    struct Row {
        const char *label;
        const char *value;
    } rows[5];
    int row_count = 0;
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_DATE), date};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_ACCOUNT),
        account != NULL ? account->name : flux_i18n(app->settings.lang, STR_NO_ACCOUNT)};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_TXN_TYPE), flow};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_TXN_STATUS),
        txn->settled ? flux_i18n(app->settings.lang,
            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_RECEIVED : STR_PAID) :
        flux_i18n(app->settings.lang, STR_PENDING)};
    char due[40];
    if (!flux_date_is_zero(txn->occurrence)) {
        flux_i18n_date_full(app->settings.lang, txn->occurrence, due, sizeof(due));
        rows[row_count++] = (struct Row){flux_i18n(app->settings.lang,
                                                  STR_TXN_OCCURRENCE), due};
    }
    ui_rect_t detail[7];
    const int heights[]={34,34,34,34,34,0,46};
    s_layout(ui,ui_rect(UI_MARGIN,188,ui->width-2*UI_MARGIN,ui->height-198),
             7,1,heights,4,detail);
    for (int i = 0; i < row_count; i++) {
        const int y = detail[i].y;
        ui_text(ui, UI_MARGIN, y + 18, rows[i].label, UI_FONT_12, UI_REGULAR);
        ui_text_right(ui, ui_rect(200, y, ui->width - 224, 28), rows[i].value,
                      UI_FONT_16, UI_BOLD);
    }
    if (txn->settled == 0U) {
        const ui_rect_t mark = detail[5];
        ui_button(ui, mark,
                  flux_i18n(app->settings.lang,
                            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_MARK_RECEIVED :
                            STR_MARK_PAID), UI_BTN_PRIMARY);
        s_hit(app, mark, FLUX_ACT_SETTLE_MARK, 0U);
    }
    const ui_rect_t remove = detail[6];
    ui_button(ui, remove, flux_i18n(app->settings.lang, STR_DELETE_TXN),
              UI_BTN_SECONDARY);
    s_hit(app, remove, FLUX_ACT_SETTLE_DELETE, 0U);
}

static void draw_settle(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTLE_TITLE), true);
    ui_rect_t fields[5];
    const int heights[]={82,64,56,32,0};
    s_layout(ui,ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-100),
             5,1,heights,12,fields);
    const char *flow = flux_i18n_flow(app->settings.lang,
                                      (flux_flow_t)app->settle_form.flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
    ui_text_fit(ui, UI_MARGIN, fields[0].y+36, ui->width - UI_MARGIN * 2 - chip_w - 16,
                app->settle_form.name, UI_FONT_28, UI_BOLD);
    ui_chip(ui, ui->width - UI_MARGIN - chip_w, fields[0].y+8, flow,
            app->settle_form.flow == (uint8_t)FLUX_FLOW_IN);
    char due_date[40];
    flux_i18n_date_full(app->settings.lang, app->settle_form.due, due_date,
                        sizeof(due_date));
    char due[64];
    s_join3(due, sizeof(due), flux_i18n(app->settings.lang, STR_DUE), " ", due_date);
    ui_text(ui, UI_MARGIN, fields[0].y+66, due, UI_FONT_16, UI_REGULAR);
    char amount[48];
    if (app->settle_form.amount_text[0] != '\0') {
        s_money_text(app, app->settle_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = fields[1];
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_AMOUNT),
               amount[0] != '\0' ? amount :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               amount[0] == '\0', FLUX_FIELD_SETTLE_AMOUNT);
    if (app->settle_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->settle_form.account_id);
    const ui_rect_t account_rect = fields[2];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_SETTLE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_SETTLE_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_SETTLE, 0U);
    ui_text_fit(ui, UI_MARGIN, fields[3].y+20, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_SETTLE_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t confirm = ui_rect(fields[4].x,fields[4].y+fields[4].h-60,fields[4].w,60);
    ui_button(ui, confirm, flux_i18n(app->settings.lang, STR_CONFIRM), UI_BTN_PRIMARY);
    s_hit(app, confirm, FLUX_ACT_SAVE_SETTLE, 0U);
}

void flux_app_screens_render(flux_app_t *app)
{
    switch (app->screen) {
    case FLUX_SCREEN_HOME:
        draw_home(app);
        break;
    case FLUX_SCREEN_TIMELINE:
        draw_timeline(app);
        break;
    case FLUX_SCREEN_BALANCE:
        draw_balance(app);
        break;
    case FLUX_SCREEN_REMINDERS:
        draw_reminders(app);
        break;
    case FLUX_SCREEN_REGISTRATIONS:
        draw_registrations(app);
        break;
    case FLUX_SCREEN_SETTINGS:
        draw_settings(app);
        break;
    case FLUX_SCREEN_ACCOUNTS:
        draw_accounts(app);
        break;
    case FLUX_SCREEN_ACCOUNT_FORM:
        draw_account_form(app);
        break;
    case FLUX_SCREEN_ENTRIES:
        draw_entries(app);
        break;
    case FLUX_SCREEN_ENTRY_FORM:
        draw_entry_form(app);
        break;
    case FLUX_SCREEN_RULES_OUT:
        draw_rules(app, FLUX_FLOW_OUT);
        break;
    case FLUX_SCREEN_RULES_IN:
        draw_rules(app, FLUX_FLOW_IN);
        break;
    case FLUX_SCREEN_RULE_FORM:
        draw_rule_form(app);
        break;
    case FLUX_SCREEN_NEW_TXN:
        draw_new_txn(app);
        break;
    case FLUX_SCREEN_TXN_DETAIL:
        draw_txn_detail(app);
        break;
    case FLUX_SCREEN_SETTLE:
        draw_settle(app);
        break;
    default:
        draw_home(app);
        break;
    }
    flux_screens_modals_render(app);
    s_draw_toast(app);
}
static void home_card(flux_app_t *app, ui_rect_t rect, ui_icon_t icon,
                      const char *title, const char *sub, flux_action_t action,
                      bool primary, bool badge)
{
    ui_t *ui = &app->ui;
    if (primary) {
        ui_fill_round(ui, rect, 14);
        ui_inverted_frame_round(ui, ui_rect(rect.x + 18, rect.y + 26, 50, 50), 12, 2);
        ui_icon(ui, icon, ui_rect(rect.x + 29, rect.y + 37, 28, 28), true);
        const int baseline = ui_text_baseline(ui, ui_rect(rect.x, rect.y,
                                                          rect.w, 106),
                                              UI_FONT_20, UI_BOLD) - 8;
        ui_inverted_text(ui, rect.x + 86, baseline, title, UI_FONT_20, UI_BOLD);
        ui_inverted_text(ui, rect.x + 86, rect.y + 74, sub, UI_FONT_12, UI_REGULAR);
    } else {
        ui_frame_round(ui, rect, 14, 2);
        ui_icon_tile(ui, ui_rect(rect.x + 18, rect.y + 26, 50, 50), icon, badge);
        const int baseline = ui_text_baseline(ui, ui_rect(rect.x, rect.y,
                                                          rect.w, 106),
                                              UI_FONT_20, UI_BOLD) - 8;
        ui_text_fit(ui, rect.x + 86, baseline, rect.w - 102, title, UI_FONT_20, UI_BOLD);
        ui_text_fit(ui, rect.x + 86, rect.y + 74, rect.w - 102, sub, UI_FONT_12,
                    UI_REGULAR);
    }
    s_hit(app, rect, action, 0U);
}

static void draw_home_legacy(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    ui_text(ui, UI_MARGIN, 50, flux_i18n(app->settings.lang, STR_APP_NAME),
            UI_FONT_40, UI_BOLD);
    char date[40];
    flux_i18n_date_full(app->settings.lang, app->today, date, sizeof(date));
    ui_text_right(ui, ui_rect(app->width - 300, 20, 276, 28), date, UI_FONT_16, UI_BOLD);
    const char *weekday = flux_i18n_weekday_long(app->settings.lang,
        flux_date_weekday(app->today));
    ui_text_right(ui, ui_rect(app->width - 300, 46, 276, 22), weekday, UI_FONT_12,
                  UI_REGULAR);
    ui_text_fit(ui, UI_MARGIN, 76, 420,
                flux_i18n(app->settings.lang, STR_APP_TAGLINE), UI_FONT_16, UI_REGULAR);
    ui_divider(ui, UI_MARGIN, 88, app->width - UI_MARGIN * 2);

    const int card_w = (app->width - UI_MARGIN * 2 - 16) / 2;
    const int card_h = 106;
    const int left = UI_MARGIN;
    const int right = UI_MARGIN + card_w + 16;
    const int row1 = 100;
    const int row2 = row1 + card_h + 14;
    const int row3 = row2 + card_h + 14;

    char sub[80];
    char total[48];
    flux_money_format(flux_book_total_balance(&app->book), app->settings.lang,
                      app->settings.currency, total, sizeof(total));
    flux_str_copy(sub, sizeof(sub), total);
    home_card(app, ui_rect(left, row1, card_w, card_h), UI_ICON_PLUS,
              flux_i18n(app->settings.lang, STR_NEW_ENTRY),
              flux_i18n(app->settings.lang, STR_HOME_NEW_HINT), FLUX_ACT_HOME_NEW, true,
              false);
    home_card(app, ui_rect(right, row1, card_w, card_h), UI_ICON_CLOCK,
              flux_i18n(app->settings.lang, STR_TIMELINE),
              flux_i18n(app->settings.lang, STR_HOME_TIMELINE_HINT),
              FLUX_ACT_HOME_TIMELINE, false, false);
    home_card(app, ui_rect(left, row2, card_w, card_h), UI_ICON_WALLET,
              flux_i18n(app->settings.lang, STR_BALANCE),
              app->book.account_count > 0U ? sub :
              flux_i18n(app->settings.lang, STR_HOME_BALANCE_HINT),
              FLUX_ACT_HOME_BALANCE, false, false);
    if (app->reminder_count > 0) {
        char count[16];
        s_int_text(app->reminder_count, count, sizeof(count));
        s_join3(sub, sizeof(sub), count, " ",
                flux_i18n(app->settings.lang, STR_DUE_TODAY));
    } else {
        flux_str_copy(sub, sizeof(sub), flux_i18n(app->settings.lang, STR_NOTHING_TODAY));
    }
    home_card(app, ui_rect(right, row2, card_w, card_h), UI_ICON_BELL,
              flux_i18n(app->settings.lang, STR_REMINDERS), sub, FLUX_ACT_HOME_REMINDERS,
              false, app->reminder_count > 0);
    home_card(app, ui_rect(left, row3, card_w, card_h), UI_ICON_BOOK,
              flux_i18n(app->settings.lang, STR_REGISTRATIONS),
              flux_i18n(app->settings.lang, STR_HOME_REG_HINT),
              FLUX_ACT_HOME_REGISTRATIONS, false, false);
    home_card(app, ui_rect(right, row3, card_w, card_h), UI_ICON_SLIDERS,
              flux_i18n(app->settings.lang, STR_SETTINGS),
              flux_i18n(app->settings.lang, STR_HOME_SETTINGS_HINT),
              FLUX_ACT_HOME_SETTINGS, false, false);
}

bool flux_clay_home(flux_app_t *app);

static void draw_home(flux_app_t *app)
{
    if (!flux_clay_home(app)) {
        ++app->ui.clay_fallbacks;
        draw_home_legacy(app);
    } else ++app->ui.clay_layouts;
}

static void registration_card(flux_app_t *app, ui_rect_t rect, ui_icon_t icon,
                              const char *title, const char *hint,
                              flux_action_t action)
{
    ui_t *ui = &app->ui;
    ui_divider(ui, rect.x, rect.y + rect.h - 1, rect.w);
    ui_icon(ui, icon, ui_rect(rect.x + 12, rect.y + 22, 38, 38), false);
    ui_text_fit(ui, rect.x + 64, rect.y + 50, rect.w - 84, title, UI_FONT_20,
                UI_BOLD);
    ui_text_fit(ui, rect.x + 12, rect.y + 96, rect.w - 24, hint, UI_FONT_12,
                UI_REGULAR);
    s_hit(app, rect, action, 0U);
}

static void draw_registrations(flux_app_t *app)
{
    s_header(app, flux_i18n(app->settings.lang, STR_REGISTRATIONS), true);
    ui_rect_t cards[4];
    const bool portrait = app->height > app->width;
    s_layout(&app->ui, ui_rect(UI_MARGIN,80,app->width-2*UI_MARGIN,
                               app->height-104), portrait?4:2,portrait?1:2,
             NULL,16,cards);
    registration_card(app, cards[0], UI_ICON_WALLET,
                      flux_i18n(app->settings.lang, STR_ACCOUNTS),
                      flux_i18n(app->settings.lang, STR_REG_ACCOUNTS_HINT),
                      FLUX_ACT_OPEN_ACCOUNTS);
    registration_card(app, cards[1], UI_ICON_BOOK,
                      flux_i18n(app->settings.lang, STR_ENTRIES),
                      flux_i18n(app->settings.lang, STR_REG_ENTRIES_HINT),
                      FLUX_ACT_OPEN_ENTRIES);
    registration_card(app, cards[2], UI_ICON_OUT,
                      flux_i18n(app->settings.lang, STR_RECUR_OUT),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_OUT_HINT),
                      FLUX_ACT_OPEN_RULES_OUT);
    registration_card(app, cards[3], UI_ICON_IN,
                      flux_i18n(app->settings.lang, STR_RECUR_IN),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_IN_HINT),
                      FLUX_ACT_OPEN_RULES_IN);
}

static ui_rect_t settings_section(ui_t *ui, int y, const char *title,
                                  const char *hint, const char *left,
                                  const char *right, int selected)
{
    const int x = UI_MARGIN;
    const int w = ui->width - 2 * x;
    const int title_baseline = y + 4 + ui_font_ascent(ui, UI_FONT_20, UI_BOLD);
    const int hint_top = y + 4 + ui_font_height(ui, UI_FONT_20, UI_BOLD) + 4;
    ui_text_fit(ui, x, title_baseline, w, title, UI_FONT_20, UI_BOLD);
    ui_text_fit(ui, x, hint_top + ui_font_ascent(ui, UI_FONT_12, UI_REGULAR),
                w, hint, UI_FONT_12, UI_REGULAR);
    const ui_rect_t segment = ui_rect(x, y + 68, w, 44);
    ui_segment(ui, segment, left, right, selected);
    ui_divider(ui, x, y + 118, w);
    return segment;
}

static void draw_settings(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTINGS), true);
    ui_rect_t sections[4];
    const int heights[]={118,118,118,24};
    s_layout(ui,ui_rect(UI_MARGIN,74,ui->width-2*UI_MARGIN,ui->height-84),
             4,1,heights,6,sections);
    const ui_rect_t language = settings_section(ui, sections[0].y,
        s_tr(app, STR_LANGUAGE), s_tr(app, STR_LANG_HINT),
        "EN-US", "PT-BR", app->settings.lang == FLUX_LANG_PT ? 1 : 0);
    s_hit(app, ui_rect(language.x, language.y, language.w / 2, language.h),
          FLUX_ACT_LANG_EN, 0U);
    s_hit(app, ui_rect(language.x + language.w / 2, language.y, language.w / 2,
                       language.h), FLUX_ACT_LANG_PT, 0U);

    const ui_rect_t currency = settings_section(ui, sections[1].y,
        s_tr(app, STR_CURRENCY), s_tr(app, STR_CURRENCY_HINT),
        "$", "R$", app->settings.currency == FLUX_CURRENCY_REAL ? 1 : 0);
    s_hit(app, ui_rect(currency.x, currency.y, currency.w / 2, currency.h),
          FLUX_ACT_CUR_DOLLAR, 0U);
    s_hit(app, ui_rect(currency.x + currency.w / 2, currency.y, currency.w / 2,
                       currency.h), FLUX_ACT_CUR_REAL, 0U);

    const ui_rect_t keyboard = settings_section(ui, sections[2].y,
        s_tr(app, STR_FLUX_KEYBOARD), s_tr(app, STR_FLUX_KEYBOARD_HINT),
        s_tr(app, STR_OFF), s_tr(app, STR_ON), app->settings.flux_keyboard ? 1 : 0);
    s_hit(app, ui_rect(keyboard.x, keyboard.y, keyboard.w / 2, keyboard.h),
          FLUX_ACT_FLUX_KB_OFF, 0U);
    s_hit(app, ui_rect(keyboard.x + keyboard.w / 2, keyboard.y, keyboard.w / 2,
                       keyboard.h), FLUX_ACT_FLUX_KB_ON, 0U);

    char version[64];
    s_join3(version, sizeof(version), s_tr(app, STR_VERSION), " ", FLUX_VERSION);
    ui_text_fit(ui, UI_MARGIN, sections[3].y + 16, ui->width - 2 * UI_MARGIN,
                version, UI_FONT_12, UI_REGULAR);
}

static void draw_list_empty(flux_app_t *app, ui_icon_t icon, const char *title,
                            const char *hint, const char *cta, flux_action_t action)
{
    s_empty_state(app, icon, title, hint, cta, action);
}

static void draw_accounts(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_ACCOUNTS), FLUX_ACT_ADD_ACCOUNT);
    if (app->book.account_count == 0U) {
        draw_list_empty(app, UI_ICON_WALLET,
                        flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY),
                        flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY_HINT),
                        flux_i18n(app->settings.lang, STR_ADD_ACCOUNT),
                        FLUX_ACT_ADD_ACCOUNT);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 78);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 78, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_font_t amount_font = UI_FONT_20;
        while (amount_font > UI_FONT_12 &&
               ui_text_width(ui, balance, amount_font, UI_BOLD) > row.w / 2)
            amount_font = (ui_font_t)(amount_font - 1);
        const int amount_width = ui_text_width(ui, balance, amount_font, UI_BOLD);
        const int amount_x = row.x + row.w - 16 - amount_width;
        const int name_width = amount_x - row.x - 32;
        ui_text_fit(ui, row.x + 16, row.y + 30, name_width, account->name,
                    UI_FONT_20, UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x + 16, row.y + 54, row.w - 32, detail,
                    UI_FONT_12, UI_REGULAR);
        ui_text_right(ui, ui_rect(amount_x, row.y + 4, amount_width, 42),
                      balance, amount_font, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_ACCOUNT, account->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, app->book.account_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_entries(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_ENTRIES), FLUX_ACT_ADD_ENTRY);
    if (app->book.entry_count == 0U) {
        draw_list_empty(app, UI_ICON_BOOK,
                        flux_i18n(app->settings.lang, STR_ENTRY_EMPTY),
                        flux_i18n(app->settings.lang, STR_ENTRY_EMPTY_HINT),
                        flux_i18n(app->settings.lang, STR_ADD_ENTRY),
                        FLUX_ACT_ADD_ENTRY);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 78);
    const int pages = (app->book.entry_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 78, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.entry_count) {
            break;
        }
        const flux_entry_t *entry = &app->book.entries[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        const char *flow = flux_i18n_flow(app->settings.lang, (flux_flow_t)entry->flow);
        const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
        ui_text_fit(ui,row.x+16,row.y+30,row.w-chip_w-48,entry->name,UI_FONT_20,UI_BOLD);
        char amount[48];
        if (entry->has_amount) {
            s_money_text(app, entry->amount_cents, false, amount, sizeof(amount));
        } else {
            flux_str_copy(amount, sizeof(amount),
                          flux_i18n(app->settings.lang, STR_NO_AMOUNT));
        }
        ui_text_fit(ui, row.x + 16, row.y + 58, row.w - 32, amount, UI_FONT_12,
                    UI_REGULAR);
        ui_chip(ui, row.x + row.w - chip_w - 16, row.y + 4, flow,
                entry->flow == (uint8_t)FLUX_FLOW_IN);
        s_hit(app, row, FLUX_ACT_ROW_ENTRY, entry->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, app->book.entry_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_rules(flux_app_t *app, flux_flow_t flow)
{
    ui_t *ui = &app->ui;
    const bool is_in = flow == FLUX_FLOW_IN;
    s_header_add(app, flux_i18n(app->settings.lang,
                                is_in ? STR_RECUR_IN : STR_RECUR_OUT),
                 FLUX_ACT_ADD_RULE);
    const flux_rule_t *rules[FLUX_RULES_MAX];
    const int count = flux_book_rules_for_flow(&app->book, flow, rules, FLUX_RULES_MAX);
    if (count == 0) {
        const bool has_entries = flux_app_entry_count_for_flow(app, flow) > 0;
        draw_list_empty(app, is_in ? UI_ICON_IN : UI_ICON_OUT,
                        flux_i18n(app->settings.lang,
                                  is_in ? STR_RULE_EMPTY_IN : STR_RULE_EMPTY_OUT),
                        flux_i18n(app->settings.lang, STR_RULE_EMPTY_HINT),
                        flux_i18n(app->settings.lang,
                                  has_entries ? (is_in ? STR_ADD_RULE_IN : STR_ADD_RULE_OUT) :
                                  STR_ADD_ENTRY),
                        has_entries ? FLUX_ACT_ADD_RULE : FLUX_ACT_ADD_ENTRY);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 82, 80);
    const int pages = (count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, 80, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= count) {
            break;
        }
        const flux_rule_t *rule = rules[index];
        const flux_entry_t *entry = flux_book_entry_const(&app->book, rule->entry_id);
        if (entry == NULL) {
            continue;
        }
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        if (rule->shift_business_day) {
            ui_icon(ui, UI_ICON_REPEAT, ui_rect(row.x + 12, row.y + 12, 16, 16), false);
        }
        ui_text_fit(ui, row.x + (rule->shift_business_day ? 34 : 16), row.y + 30,
                    row.w - 210, entry->name, UI_FONT_20, UI_BOLD);
        char amount[48];
        if (entry->has_amount) {
            s_money_text(app, entry->amount_cents, false, amount, sizeof(amount));
            ui_text_right(ui, ui_rect(row.x + row.w - 190, row.y + 14, 174, 26), amount,
                          UI_FONT_20, UI_BOLD);
        }
        char days[64];
        flux_i18n_days_summary(app->settings.lang, rule->days, days, sizeof(days));
        char line[160];
        if (flux_str_same(days, flux_i18n(app->settings.lang, STR_EVERY_DAY))) {
            flux_str_copy(line, sizeof(line), days);
        } else {
            s_join3(line, sizeof(line), flux_i18n(app->settings.lang, STR_DAY), " ", days);
            s_join3(line + flux_str_len(line), sizeof(line) - flux_str_len(line), " · ",
                    flux_i18n(app->settings.lang, STR_EACH_MONTH), "");
            if (rule->shift_business_day) {
                s_join3(line + flux_str_len(line), sizeof(line) - flux_str_len(line),
                        " · ", flux_i18n(app->settings.lang,
                        flow == FLUX_FLOW_IN ? STR_SHIFT_IN_SHORT :
                        STR_SHIFT_OUT_SHORT), "");
            }
        }
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                rule->account_id);
        char subtitle[224];
        s_join3(subtitle,sizeof(subtitle),line," · ",account ? account->name :
                s_tr(app,STR_AT_CONFIRMATION));
        ui_text_fit(ui,row.x+16,row.y+58,row.w-32,subtitle,UI_FONT_12,UI_REGULAR);
        s_hit(app, row, FLUX_ACT_ROW_RULE, rule->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void form_field(flux_app_t *app, ui_rect_t rect, const char *label,
                       const char *value, bool placeholder, flux_field_t field)
{
    ui_field(&app->ui, rect, label, value, placeholder, app->field == field,
             app->error_field == field);
    s_hit(app, rect, FLUX_ACT_FIELD, (uint16_t)field);
}

static void form_save(flux_app_t *app, const char *label, flux_action_t action)
{
    const ui_rect_t rect = ui_rect(UI_MARGIN, app->height - 96,
                                   app->width - UI_MARGIN * 2, 56);
    ui_button(&app->ui, rect, label, UI_BTN_PRIMARY);
    s_hit(app, rect, action, 0U);
}

static void clear_button(flux_app_t *app, ui_rect_t field)
{
    const ui_rect_t rect = ui_rect(field.x + field.w - 50, field.y + (field.h - 40) / 2,
                                   40, 40);
    ui_frame_round(&app->ui, rect, 4, 1);
    ui_line(&app->ui, rect.x + 13, rect.y + 13, rect.x + 27, rect.y + 27, 2);
    ui_line(&app->ui, rect.x + 27, rect.y + 13, rect.x + 13, rect.y + 27, 2);
    s_hit(app, rect, FLUX_ACT_CLEAR_AMOUNT, 0U);
}

static void draw_account_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->account_form.editing;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_ACCOUNT_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang, STR_ACCOUNT_NEW), true);
    }
    ui_rect_t fields[4];
    s_layout(ui, ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-200),
             4,1,NULL,12,fields);
    char initial[48];
    s_money_text(app, app->account_form.initial_cents, false, initial, sizeof(initial));
    form_field(app, fields[0],
               flux_i18n(app->settings.lang, STR_NICKNAME),
               app->account_form.name[0] != '\0' ? app->account_form.name :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.name[0] == '\0', FLUX_FIELD_ACCOUNT_NAME);
    form_field(app, fields[1],
               flux_i18n(app->settings.lang, STR_BANK),
               app->account_form.bank[0] != '\0' ? app->account_form.bank :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.bank[0] == '\0', FLUX_FIELD_ACCOUNT_BANK);
    form_field(app, fields[2],
               flux_i18n(app->settings.lang, STR_OWNER),
               app->account_form.owner[0] != '\0' ? app->account_form.owner :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.owner[0] == '\0', FLUX_FIELD_ACCOUNT_OWNER);
    form_field(app, fields[3],
               flux_i18n(app->settings.lang, STR_OPENING_BALANCE), initial, false,
               FLUX_FIELD_ACCOUNT_INITIAL);
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ACCOUNT);
    ui_text_centered(ui, ui_rect(0, ui->height-28, ui->width, 22),
                     flux_i18n(app->settings.lang, STR_ACCOUNT_REQUIRED_HINT),
                     UI_FONT_12, UI_REGULAR);
}

static void draw_entry_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->entry_form.editing;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_ENTRY_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang, STR_ENTRY_NEW), true);
    }
    ui_rect_t fields[4];
    const int heights[]={52,60,60,0};
    s_layout(ui,ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-188),
             4,1,heights,12,fields);
    if (editing) {
        const ui_rect_t type = fields[0];
        ui_field(ui, type, flux_i18n(app->settings.lang, STR_FLOW),
                 flux_i18n_flow(app->settings.lang, (flux_flow_t)app->entry_form.flow),
                 false, false, false);
    } else {
        const ui_rect_t type = fields[0];
        ui_segment(ui, type, flux_i18n(app->settings.lang, STR_INCOME),
                   flux_i18n(app->settings.lang, STR_EXPENSE),
                   app->entry_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
        s_hit(app, ui_rect(type.x, type.y, type.w / 2, type.h), FLUX_ACT_SEG_IN, 0U);
        s_hit(app, ui_rect(type.x + type.w / 2, type.y, type.w / 2, type.h),
              FLUX_ACT_SEG_OUT, 0U);
    }
    form_field(app, fields[1],
               flux_i18n(app->settings.lang, STR_ENTRY_NAME),
               app->entry_form.name[0] != '\0' ? app->entry_form.name :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->entry_form.name[0] == '\0', FLUX_FIELD_ENTRY_NAME);
    char amount[48];
    if (app->entry_form.has_amount) {
        s_money_text(app, app->entry_form.amount_cents, false, amount, sizeof(amount));
    } else {
        flux_str_copy(amount, sizeof(amount),
                      flux_i18n(app->settings.lang, STR_NO_AMOUNT));
    }
    const ui_rect_t amount_rect = fields[2];
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_OPT),
               amount, !app->entry_form.has_amount, FLUX_FIELD_ENTRY_AMOUNT);
    if (app->entry_form.has_amount) {
        clear_button(app, amount_rect);
    }
    if (editing) {
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 18, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_TYPE_LOCKED), UI_FONT_12,
                    UI_BOLD);
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 40, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    } else {
        ui_text_fit(ui, UI_MARGIN, fields[3].y + 18, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    }
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ENTRY);
}

static int rule_day(const flux_rule_form_t *form)
{
    for (int i = 0; i < 31; i++) {
        if ((form->days & (1UL << i)) != 0U) {
            return i + 1;
        }
    }
    return 1;
}

static void draw_day_stepper(flux_app_t *app, int y)
{
    ui_t *ui = &app->ui;
    const ui_rect_t minus = ui_rect(UI_MARGIN, y, 64, 56);
    const ui_rect_t plus = ui_rect(ui->width - UI_MARGIN - 64, y, 64, 56);
    ui_button(ui, minus, "-", UI_BTN_SECONDARY);
    ui_button(ui, plus, "+", UI_BTN_SECONDARY);
    s_hit(app, minus, FLUX_ACT_DAY_DEC, 0U);
    s_hit(app, plus, FLUX_ACT_DAY_INC, 0U);

    const ui_rect_t value = ui_rect(minus.x + 72, y,
                                    plus.x - minus.x - 144, 56);
    ui_divider(ui, value.x, value.y + value.h - 1, value.w);
    char text[4];
    s_int_text(rule_day(&app->rule_form), text, sizeof(text));
    ui_text_centered(ui, value, text, UI_FONT_28, UI_BOLD);
}

static void draw_rule_form(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const bool editing = app->rule_form.editing;
    const bool is_in = app->rule_form.flow == (uint8_t)FLUX_FLOW_IN;
    if (editing) {
        s_header_delete(app, flux_i18n(app->settings.lang, STR_RULE_EDIT));
    } else {
        s_header(app, flux_i18n(app->settings.lang,
                                is_in ? STR_RULE_NEW_IN : STR_RULE_NEW_OUT), true);
    }
    ui_rect_t fields[6];
    const int heights[]={56,84,28,36,56,0};
    s_layout(ui,ui_rect(UI_MARGIN,76,ui->width-2*UI_MARGIN,ui->height-96),
             6,1,heights,8,fields);
    const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                      app->rule_form.entry_id);
    const ui_rect_t entry_rect = fields[0];
    ui_field(ui, entry_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
             entry != NULL ? entry->name : flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY),
             entry == NULL, false, app->error_field == FLUX_FIELD_ENTRY_NAME);
    s_hit(app, entry_rect, FLUX_ACT_PICK_ENTRY_RULE, 0U);
    ui_text(ui, UI_MARGIN, fields[1].y + 16, flux_i18n(app->settings.lang, STR_RULE_DAYS), UI_FONT_12,
            UI_REGULAR);
    draw_day_stepper(app, fields[1].y + 24);
    ui_text_fit(ui, UI_MARGIN, fields[2].y + 20, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_BUSINESS_DAY_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t check = fields[3];
    ui_checkbox(ui, check,
                flux_i18n(app->settings.lang,
                          is_in ? STR_RULE_SHIFT_IN : STR_RULE_SHIFT_OUT),
                app->rule_form.shift);
    s_hit(app, check, FLUX_ACT_CHK_SHIFT, 0U);
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->rule_form.account_id);
    const ui_rect_t account_rect = fields[4];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_RULE_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_RULE_ACCOUNT_NONE),
             account == NULL, false, false);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_RULE, 0U);
    const ui_rect_t save = ui_rect(fields[5].x, fields[5].y+fields[5].h-56, fields[5].w, 56);
    ui_button(ui, save, flux_i18n(app->settings.lang, STR_SAVE), UI_BTN_PRIMARY);
    s_hit(app, save, FLUX_ACT_SAVE_RULE, 0U);
}

bool flux_clay_txn_layout(flux_app_t *app, ui_rect_t *rects);

static void draw_new_txn(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_NEW_ENTRY), true);
    ui_rect_t slots[8];
    const bool editorial = flux_clay_txn_layout(app, slots);
    if(editorial) ++ui->clay_layouts; else ++ui->clay_fallbacks;
    const ui_rect_t flow = editorial ? slots[0] : ui_rect(UI_MARGIN, 74, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, flow, flux_i18n(app->settings.lang, STR_INCOME),
               flux_i18n(app->settings.lang, STR_EXPENSE),
               app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
    s_hit(app, ui_rect(flow.x, flow.y, flow.w / 2, flow.h), FLUX_ACT_SEG_IN, 0U);
    s_hit(app, ui_rect(flow.x + flow.w / 2, flow.y, flow.w / 2, flow.h),
          FLUX_ACT_SEG_OUT, 0U);
    const ui_rect_t source = editorial ? slots[1] : ui_rect(UI_MARGIN, 128, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, source, flux_i18n(app->settings.lang, STR_TXN_KNOWN),
               flux_i18n(app->settings.lang, STR_ONE_OFF), app->txn_form.known ? 0 : 1);
    s_hit(app, ui_rect(source.x, source.y, source.w / 2, source.h), FLUX_ACT_SEG_KNOWN,
          0U);
    s_hit(app, ui_rect(source.x + source.w / 2, source.y, source.w / 2, source.h),
          FLUX_ACT_SEG_ONE_OFF, 0U);

    const ui_rect_t name_rect = editorial ? slots[2] : ui_rect(UI_MARGIN, 184, ui->width - UI_MARGIN * 2, 56);
    if (app->txn_form.known) {
        const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                          app->txn_form.entry_id);
        ui_field(ui, name_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
                 entry != NULL ? entry->name :
                 flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY), entry == NULL, false,
                 app->error_field == FLUX_FIELD_TXN_NAME);
        s_hit(app, name_rect, FLUX_ACT_PICK_ENTRY_TXN, 0U);
    } else {
        form_field(app, name_rect, flux_i18n(app->settings.lang, STR_ENTRY_NAME),
                   app->txn_form.name[0] != '\0' ? app->txn_form.name :
                   flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
                   app->txn_form.name[0] == '\0', FLUX_FIELD_TXN_NAME);
    }
    char date[40];
    flux_i18n_date_full(app->settings.lang, app->txn_form.date, date, sizeof(date));
    form_field(app, editorial ? slots[3] : ui_rect(UI_MARGIN, 248, 356, 60),
               flux_i18n(app->settings.lang, STR_DATE), date, false, FLUX_FIELD_TXN_DATE);
    char amount[48];
    if (app->txn_form.amount_text[0] != '\0') {
        s_money_text(app, app->txn_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = editorial ? slots[4] : ui_rect(396, 248, ui->width - 396 - UI_MARGIN, 60);
    if (editorial) {
        const bool entered = amount[0] != 0;
        if (!entered) s_money_text(app, 0, false, amount, sizeof(amount));
        const int reserve = entered ? 54 : 0;
        ui_font_t font = UI_FONT_40;
        while (font > UI_FONT_12 &&
               ui_text_width(ui, amount, font, UI_BOLD) > amount_rect.w - reserve)
            font = (ui_font_t)(font - 1);
        ui_text(ui, amount_rect.x, amount_rect.y + 28,
                s_tr(app, STR_AMOUNT), UI_FONT_16, UI_REGULAR);
        ui_text(ui, amount_rect.x, amount_rect.y + 78, amount, font, UI_BOLD);
        if (amount_rect.h >= 136)
            ui_text_fit(ui, amount_rect.x, amount_rect.y + 110, amount_rect.w - reserve,
                        s_tr(app, STR_TAP_TO_TYPE), UI_FONT_12, UI_REGULAR);
        ui_line(ui, amount_rect.x, amount_rect.y + amount_rect.h - 2,
                amount_rect.x + amount_rect.w - 1, amount_rect.y + amount_rect.h - 2,
                app->error_field == FLUX_FIELD_TXN_AMOUNT ? 4 : 1);
        s_hit(app, ui_rect(amount_rect.x, amount_rect.y, amount_rect.w - reserve,
                           amount_rect.h), FLUX_ACT_FIELD, FLUX_FIELD_TXN_AMOUNT);
    } else {
        form_field(app, amount_rect, s_tr(app, STR_AMOUNT),
                   amount[0] != 0 ? amount : s_tr(app, STR_TAP_TO_TYPE),
                   amount[0] == 0, FLUX_FIELD_TXN_AMOUNT);
    }
    if (app->txn_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->txn_form.account_id);
    const ui_rect_t account_rect = editorial ? slots[5] : ui_rect(UI_MARGIN, 316, 496, 56);
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_CHOOSE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_TXN_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    const ui_rect_t settled_rect = editorial ? slots[6] : ui_rect(536, 316, ui->width - 536 - UI_MARGIN, 56);
    ui_checkbox(ui, settled_rect,
                flux_i18n(app->settings.lang,
                          app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_ALREADY_RECEIVED : STR_ALREADY_PAID),
                app->txn_form.settled);
    s_hit(app, settled_rect, FLUX_ACT_CHK_SETTLED, 0U);
    if (editorial) {
        ui_button(ui, slots[7], s_tr(app, STR_SAVE_TXN), UI_BTN_PRIMARY);
        s_hit(app, slots[7], FLUX_ACT_SAVE_TXN, 0U);
    } else form_save(app, s_tr(app, STR_SAVE_TXN), FLUX_ACT_SAVE_TXN);
    if (app->book.account_count == 0U) {
        ui_text_centered(ui, ui_rect(0, ui->height - 26, ui->width, 22),
                         flux_i18n(app->settings.lang, STR_NEED_ACCOUNT), UI_FONT_12,
                         UI_BOLD);
    }
}

/* Monetary columns adapt to real glyph widths while preserving room for names. */
static ui_font_t amount_font_for(ui_t *ui, const char *amount, int width,
                                 ui_font_t preferred)
{
    while (preferred > UI_FONT_12 &&
           ui_text_width(ui, amount, preferred, UI_BOLD) > width)
        preferred = (ui_font_t)(preferred - 1);
    return preferred;
}

static void draw_timeline(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_TIMELINE), FLUX_ACT_HOME_NEW);
    if (app->book.txn_count == 0U) {
        s_empty_state(app, UI_ICON_CLOCK,
                      flux_i18n(app->settings.lang, STR_TIMELINE_EMPTY),
                      flux_i18n(app->settings.lang, STR_TIMELINE_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_NEW_ENTRY), FLUX_ACT_HOME_NEW);
        return;
    }
    const bool portrait=ui->height>ui->width;
    const int stride=portrait?112:84;
    const int per_page = ui_page_capacity(ui->height, 82, stride);
    const int pages = (app->book.txn_count + per_page - 1) / per_page;
    if (app->timeline_page >= pages) {
        app->timeline_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 82, stride, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->timeline_page * per_page + i;
        if (index >= (int)app->book.txn_count) {
            break;
        }
        const flux_txn_t *txn = &app->book.txns[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        const int date_x = row.x + 10;
        const int date_w = ui->width < 600 ? 44 : 76;
        const int date_end = 18 + date_w;
        const int name_offset = date_end + 12;
        char day[8];
        s_int_text(txn->date.day, day, sizeof(day));
        ui_text_centered(ui, ui_rect(date_x, row.y + 12, date_w, 32), day, UI_FONT_28,
                         UI_BOLD);
        ui_text_centered(ui, ui_rect(date_x, row.y + 44, date_w, 20),
                         flux_i18n_month_short(app->settings.lang, txn->date.month),
                         UI_FONT_12, UI_BOLD);
        ui_line(ui, row.x + date_end, row.y + 14, row.x + date_end, row.y + row.h - 14, 1);
        char amount[48];
        s_money_text(app, txn->flow == (uint8_t)FLUX_FLOW_IN ? txn->amount_cents :
                     -txn->amount_cents, true, amount, sizeof(amount));
        const ui_font_t amount_font = amount_font_for(ui, amount, row.w / 2 - 20, UI_FONT_20);
        const char *status = txn->settled ? flux_i18n(app->settings.lang,
            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_RECEIVED : STR_PAID) :
            flux_i18n(app->settings.lang, STR_PENDING);
        int right_width = ui_text_width(ui, amount, amount_font, UI_BOLD);
        const int status_width = ui_text_width(ui, status, UI_FONT_12, UI_BOLD);
        if (status_width > right_width) right_width = status_width;
        const int right_x = row.x + row.w - 12 - right_width;
        const int name_width = portrait?row.w-name_offset-12:right_x-row.x-name_offset-12;
        ui_text_fit(ui, row.x + name_offset, row.y + 30, name_width, txn->name, UI_FONT_20,
                    UI_BOLD);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                txn->account_id);
        char detail[96];
        s_join3(detail, sizeof(detail), account != NULL ? account->name :
                flux_i18n(app->settings.lang, STR_NO_ACCOUNT), " · ",
                txn->rule_id != 0U ? flux_i18n(app->settings.lang, STR_RECURRING) :
                flux_i18n_flow(app->settings.lang, (flux_flow_t)txn->flow));
        ui_text_fit(ui,row.x+name_offset,row.y+(portrait?86:56),
                    portrait?row.w-name_offset-status_width-24:name_width,detail,UI_FONT_12,UI_REGULAR);
        ui_text(ui, row.x + row.w - 12 - ui_text_width(ui, amount, amount_font, UI_BOLD),
                row.y + (portrait?58:30), amount, amount_font, UI_BOLD);
        ui_text(ui, row.x + row.w - 12 - status_width, row.y + (portrait?86:56), status,
                UI_FONT_12, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_TXN, txn->id);
    }
    s_page_controls(app, app->timeline_page, (uint8_t)pages, app->book.txn_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_balance(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_BALANCE), FLUX_ACT_ADD_ACCOUNT);
    if (app->book.account_count == 0U) {
        s_empty_state(app, UI_ICON_WALLET,
                      flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY),
                      flux_i18n(app->settings.lang, STR_BALANCE_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_ADD_ACCOUNT),
                      FLUX_ACT_ADD_ACCOUNT);
        return;
    }
    const ui_rect_t total_card = ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 104);
    ui_divider(ui, total_card.x, total_card.y + total_card.h, total_card.w);
    ui_text(ui, total_card.x, total_card.y + 30,
                     flux_i18n(app->settings.lang, STR_TOTAL_BALANCE),
                     UI_FONT_16, UI_REGULAR);
    char total[48];
    s_money_text(app, flux_book_total_balance(&app->book), false, total, sizeof(total));
    ui_font_t total_font=UI_FONT_40;
    while(total_font>UI_FONT_12 && ui_text_width(ui,total,total_font,UI_BOLD)>total_card.w)
        total_font=(ui_font_t)(total_font-1);
    ui_text(ui,total_card.x,total_card.y+82,total,total_font,UI_BOLD);
    char count[48];
    s_int_text(app->book.account_count, count, sizeof(count));
    char count_line[48];
    s_join3(count_line, sizeof(count_line), count, " ",
            flux_i18n(app->settings.lang,
                      app->book.account_count == 1U ? STR_ACCOUNT_ONE : STR_ACCOUNT_COUNT));
    const int count_width = ui_text_width(ui, count_line, UI_FONT_12, UI_BOLD);
    ui_text(ui, total_card.x + total_card.w - count_width,
                     total_card.y + 30, count_line, UI_FONT_12, UI_BOLD);
    const int per_page = ui_page_capacity(ui->height, 198, 64);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->balance_page >= pages) {
        app->balance_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 198, 64, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->balance_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        ui_text_fit(ui, row.x, row.y + 24, row.w - 250, account->name, UI_FONT_16,
                    UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x, row.y + 50, row.w - 250, detail, UI_FONT_12,
                    UI_REGULAR);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 12, 224, 30), balance,
                      UI_FONT_20, UI_BOLD);
    }
    s_page_controls(app, app->balance_page, (uint8_t)pages, app->book.account_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
    if (pages <= 1) {
        ui_text_fit_centered(ui, ui_rect(UI_MARGIN, ui->height-38, ui->width-2*UI_MARGIN, 30),
                         flux_i18n(app->settings.lang, STR_BALANCE_HINT), UI_FONT_12,
                         UI_REGULAR);
    }
}

static void draw_reminders(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_REMINDERS), true);
    char summary[64];
    if (app->reminder_count > 0) {
        char count[12];
        s_int_text(app->reminder_count, count, sizeof(count));
        s_join3(summary, sizeof(summary), count, " ",
                flux_i18n(app->settings.lang, STR_DUE_TODAY));
    } else {
        flux_str_copy(summary, sizeof(summary),
                      flux_i18n(app->settings.lang, STR_NOTHING_TODAY));
    }
    if (app->reminder_count == 0) {
        s_empty_state(app, UI_ICON_BELL,
                      flux_i18n(app->settings.lang, STR_NOTHING_TODAY),
                      flux_i18n(app->settings.lang, STR_REMINDERS_EMPTY_HINT),
                      flux_i18n(app->settings.lang, STR_REGISTRATIONS),
                      FLUX_ACT_HOME_REGISTRATIONS);
        return;
    }
    ui_text_fit(ui, UI_MARGIN, 86, ui->width - UI_MARGIN * 2, summary,
                UI_FONT_16, UI_BOLD);
    const int per_page = ui_page_capacity(ui->height, 96, 108);
    const int pages = (app->reminder_count + per_page - 1) / per_page;
    if (app->reminder_page >= pages) {
        app->reminder_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui, 96, 108, per_page, rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->reminder_page * per_page + i;
        if (index >= app->reminder_count) {
            break;
        }
        const flux_reminder_t *reminder = &app->reminders[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        char amount[48] = {0};
        if (reminder->has_amount)
            s_money_text(app, reminder->flow == (uint8_t)FLUX_FLOW_IN ?
                         reminder->amount_cents : -reminder->amount_cents, true,
                         amount, sizeof(amount));
        const ui_font_t amount_font = amount_font_for(ui, amount, row.w / 2, UI_FONT_20);
        const int amount_width = reminder->has_amount ?
            ui_text_width(ui, amount, amount_font, UI_BOLD) : 0;
        ui_text_fit(ui, row.x, row.y + 32, row.w - amount_width - 16,
                    reminder->name, UI_FONT_20, UI_BOLD);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                reminder->account_id);
        char detail[96];
        s_join3(detail, sizeof(detail),
                account != NULL ? account->name :
                flux_i18n(app->settings.lang, STR_AT_CONFIRMATION), " · ",
                reminder->shift_business_day ?
                flux_i18n(app->settings.lang,
                          reminder->flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_RULE_SHIFT_IN : STR_RULE_SHIFT_OUT) :
                flux_i18n_flow(app->settings.lang, (flux_flow_t)reminder->flow));
        ui_text_fit(ui, row.x, row.y + 66, row.w - (ui->width<600?184:204), detail, UI_FONT_12,
                    UI_REGULAR);
        if (reminder->has_amount)
            ui_text(ui, row.x + row.w - amount_width, row.y + 32, amount,
                    amount_font, UI_BOLD);
        const ui_rect_t done = ui_rect(row.x + row.w - 184, row.y + row.h - 48, 184, 42);
        ui_button(ui, done, flux_i18n(app->settings.lang, STR_MARK_DONE), UI_BTN_PRIMARY);
        s_hit(app, done, FLUX_ACT_ROW_REMINDER, reminder->rule_id);
        s_hit(app, ui_rect(row.x, row.y, row.w - 194, row.h), FLUX_ACT_ROW_REMINDER,
              reminder->rule_id);
    }
    s_page_controls(app, app->reminder_page, (uint8_t)pages, app->reminder_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_txn_detail(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_TXN_DETAIL), true);
    const flux_txn_t *txn = flux_book_txn_const(&app->book, app->detail_txn_id);
    if (txn == NULL) {
        return;
    }
    char amount[48];
    s_money_text(app, txn->flow == (uint8_t)FLUX_FLOW_IN ? txn->amount_cents :
                 -txn->amount_cents, true, amount, sizeof(amount));
    ui_text(ui, UI_MARGIN, 122, amount, UI_FONT_40, UI_BOLD);
    const char *flow = flux_i18n_flow(app->settings.lang, (flux_flow_t)txn->flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
    ui_chip(ui, ui->width - UI_MARGIN - chip_w, 94, flow,
            txn->flow == (uint8_t)FLUX_FLOW_IN);
    ui_text_fit(ui, UI_MARGIN, 160, ui->width - UI_MARGIN * 2, txn->name, UI_FONT_24,
                UI_BOLD);
    ui_divider(ui, UI_MARGIN, 178, ui->width - UI_MARGIN * 2);
    char date[40];
    flux_i18n_date_full(app->settings.lang, txn->date, date, sizeof(date));
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            txn->account_id);
    struct Row {
        const char *label;
        const char *value;
    } rows[5];
    int row_count = 0;
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_DATE), date};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_ACCOUNT),
        account != NULL ? account->name : flux_i18n(app->settings.lang, STR_NO_ACCOUNT)};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_TXN_TYPE), flow};
    rows[row_count++] = (struct Row){flux_i18n(app->settings.lang, STR_TXN_STATUS),
        txn->settled ? flux_i18n(app->settings.lang,
            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_RECEIVED : STR_PAID) :
        flux_i18n(app->settings.lang, STR_PENDING)};
    char due[40];
    if (!flux_date_is_zero(txn->occurrence)) {
        flux_i18n_date_full(app->settings.lang, txn->occurrence, due, sizeof(due));
        rows[row_count++] = (struct Row){flux_i18n(app->settings.lang,
                                                  STR_TXN_OCCURRENCE), due};
    }
    ui_rect_t detail[7];
    const int heights[]={34,34,34,34,34,0,46};
    s_layout(ui,ui_rect(UI_MARGIN,188,ui->width-2*UI_MARGIN,ui->height-198),
             7,1,heights,4,detail);
    for (int i = 0; i < row_count; i++) {
        const int y = detail[i].y;
        ui_text(ui, UI_MARGIN, y + 18, rows[i].label, UI_FONT_12, UI_REGULAR);
        ui_text_right(ui, ui_rect(200, y, ui->width - 224, 28), rows[i].value,
                      UI_FONT_16, UI_BOLD);
    }
    if (txn->settled == 0U) {
        const ui_rect_t mark = detail[5];
        ui_button(ui, mark,
                  flux_i18n(app->settings.lang,
                            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_MARK_RECEIVED :
                            STR_MARK_PAID), UI_BTN_PRIMARY);
        s_hit(app, mark, FLUX_ACT_SETTLE_MARK, 0U);
    }
    const ui_rect_t remove = detail[6];
    ui_button(ui, remove, flux_i18n(app->settings.lang, STR_DELETE_TXN),
              UI_BTN_SECONDARY);
    s_hit(app, remove, FLUX_ACT_SETTLE_DELETE, 0U);
}

static void draw_settle(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTLE_TITLE), true);
    ui_rect_t fields[5];
    const int heights[]={82,64,56,32,0};
    s_layout(ui,ui_rect(UI_MARGIN,80,ui->width-2*UI_MARGIN,ui->height-100),
             5,1,heights,12,fields);
    const char *flow = flux_i18n_flow(app->settings.lang,
                                      (flux_flow_t)app->settle_form.flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
    ui_text_fit(ui, UI_MARGIN, fields[0].y+36, ui->width - UI_MARGIN * 2 - chip_w - 16,
                app->settle_form.name, UI_FONT_28, UI_BOLD);
    ui_chip(ui, ui->width - UI_MARGIN - chip_w, fields[0].y+8, flow,
            app->settle_form.flow == (uint8_t)FLUX_FLOW_IN);
    char due_date[40];
    flux_i18n_date_full(app->settings.lang, app->settle_form.due, due_date,
                        sizeof(due_date));
    char due[64];
    s_join3(due, sizeof(due), flux_i18n(app->settings.lang, STR_DUE), " ", due_date);
    ui_text(ui, UI_MARGIN, fields[0].y+66, due, UI_FONT_16, UI_REGULAR);
    char amount[48];
    if (app->settle_form.amount_text[0] != '\0') {
        s_money_text(app, app->settle_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = fields[1];
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_AMOUNT),
               amount[0] != '\0' ? amount :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               amount[0] == '\0', FLUX_FIELD_SETTLE_AMOUNT);
    if (app->settle_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->settle_form.account_id);
    const ui_rect_t account_rect = fields[2];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_SETTLE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_SETTLE_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_SETTLE, 0U);
    ui_text_fit(ui, UI_MARGIN, fields[3].y+20, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_SETTLE_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t confirm = ui_rect(fields[4].x,fields[4].y+fields[4].h-60,fields[4].w,60);
    ui_button(ui, confirm, flux_i18n(app->settings.lang, STR_CONFIRM), UI_BTN_PRIMARY);
    s_hit(app, confirm, FLUX_ACT_SAVE_SETTLE, 0U);
}

void flux_app_screens_render(flux_app_t *app)
{
    switch (app->screen) {
    case FLUX_SCREEN_HOME:
        draw_home(app);
        break;
    case FLUX_SCREEN_TIMELINE:
        draw_timeline(app);
        break;
    case FLUX_SCREEN_BALANCE:
        draw_balance(app);
        break;
    case FLUX_SCREEN_REMINDERS:
        draw_reminders(app);
        break;
    case FLUX_SCREEN_REGISTRATIONS:
        draw_registrations(app);
        break;
    case FLUX_SCREEN_SETTINGS:
        draw_settings(app);
        break;
    case FLUX_SCREEN_ACCOUNTS:
        draw_accounts(app);
        break;
    case FLUX_SCREEN_ACCOUNT_FORM:
        draw_account_form(app);
        break;
    case FLUX_SCREEN_ENTRIES:
        draw_entries(app);
        break;
    case FLUX_SCREEN_ENTRY_FORM:
        draw_entry_form(app);
        break;
    case FLUX_SCREEN_RULES_OUT:
        draw_rules(app, FLUX_FLOW_OUT);
        break;
    case FLUX_SCREEN_RULES_IN:
        draw_rules(app, FLUX_FLOW_IN);
        break;
    case FLUX_SCREEN_RULE_FORM:
        draw_rule_form(app);
        break;
    case FLUX_SCREEN_NEW_TXN:
        draw_new_txn(app);
        break;
    case FLUX_SCREEN_TXN_DETAIL:
        draw_txn_detail(app);
        break;
    case FLUX_SCREEN_SETTLE:
        draw_settle(app);
        break;
    default:
        draw_home(app);
        break;
    }
    flux_screens_modals_render(app);
    s_draw_toast(app);
}

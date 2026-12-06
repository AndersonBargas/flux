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
        u8g2_SetDrawColor(ui->g, 0);
        u8g2_DrawRFrame(ui->g, rect.x + 18, rect.y + 26, 50, 50, 12);
        u8g2_SetDrawColor(ui->g, 1);
        ui_icon(ui, icon, ui_rect(rect.x + 29, rect.y + 37, 28, 28), true);
        ui_set_font(ui, UI_FONT_20, UI_BOLD);
        const int baseline = rect.y + (106 - (u8g2_GetAscent(ui->g) -
                                              u8g2_GetDescent(ui->g))) / 2 +
            u8g2_GetAscent(ui->g) - 8;
        ui_inverted_text(ui, rect.x + 86, baseline, title, UI_FONT_20, UI_BOLD);
        ui_inverted_text(ui, rect.x + 86, rect.y + 74, sub, UI_FONT_12, UI_REGULAR);
    } else {
        ui_frame_round(ui, rect, 14, 2);
        ui_icon_tile(ui, ui_rect(rect.x + 18, rect.y + 26, 50, 50), icon, badge);
        ui_set_font(ui, UI_FONT_20, UI_BOLD);
        const int baseline = rect.y + (106 - (u8g2_GetAscent(ui->g) -
                                              u8g2_GetDescent(ui->g))) / 2 +
            u8g2_GetAscent(ui->g) - 8;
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

/* Compact editorial home: layout is derived from the viewport; drawing and
 * hit testing use the same rectangles. Keep the legacy layout for unsupported
 * small surfaces until the responsive engine is integrated. */
static ui_font_t home_font(ui_t *ui, const char *text, int width,
                           ui_font_t preferred, ui_weight_t weight)
{
    while (preferred > UI_FONT_12 &&
           ui_text_width(ui, text, preferred, weight) > width) {
        preferred = (ui_font_t)(preferred - 1);
    }
    return preferred;
}

static void home_label(ui_t *ui, int x, int baseline, int width,
                       const char *text, ui_font_t preferred, ui_weight_t weight)
{
    const ui_font_t font = home_font(ui, text, width, preferred, weight);
    ui_text_fit(ui, x, baseline, width, text, font, weight);
}

static void home_editorial_row(flux_app_t *app, ui_rect_t r,
                               const char *title, const char *subtitle,
                               flux_action_t action)
{
    ui_t *ui = &app->ui;
    const int text_width = r.w - 40;
    const int middle = r.y + r.h / 2;
    home_label(ui, r.x, middle - 4, text_width, title, UI_FONT_28, UI_BOLD);
    home_label(ui, r.x, middle + 25, text_width, subtitle, UI_FONT_20, UI_REGULAR);
    ui_icon(ui, UI_ICON_RIGHT, ui_rect(r.x + r.w - 27, middle - 13, 24, 26), false);
    ui_divider(ui, r.x, r.y + r.h - 1, r.w);
    s_hit(app, r, action, 0U);
}

static void draw_home(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const int w = app->width, h = app->height;
    const bool portrait = h > w;
    if ((!portrait && (w < 720 || h < 440)) ||
        (portrait && (w < 460 || h < 760))) {
        draw_home_legacy(app);
        return;
    }

    const int margin = 20, gap = 20;
    const int body_top = 82, bottom = h - margin;
    const int usable = w - 2 * margin;
    const int left_w = portrait ? usable : (usable - 2 * gap) * 48 / 100;
    const int right_x = portrait ? margin : margin + left_w + 2 * gap;
    const int right_w = w - margin - right_x;
    const int menu_top = portrait ? body_top + (bottom - body_top) * 53 / 100 : body_top;
    const int summary_bottom = portrait ? menu_top - 12 : bottom;
    const int summary_h = summary_bottom - body_top;
    const int balance_h = summary_h * 36 / 100;
    const int status_h = summary_h * 26 / 100;
    const int action_y = body_top + balance_h + status_h;
    const flux_lang_t lang = app->settings.lang;

    char date[40], total[48], status[80], count[16];
    flux_i18n_date_full(lang, app->today, date, sizeof(date));
    const char *weekday = flux_i18n_weekday_short(lang, flux_date_weekday(app->today));
    ui_text(ui, margin, 45, "flux.", UI_FONT_40, UI_BOLD);
    ui_text_right(ui, ui_rect(w / 2, 12, w / 2 - margin, 26), date, UI_FONT_20, UI_BOLD);
    ui_text_right(ui, ui_rect(w / 2, 39, w / 2 - margin, 22), weekday, UI_FONT_16, UI_REGULAR);
    ui_line(ui, margin, 65, w - margin - 1, 65, 2);

    flux_money_format(flux_book_total_balance(&app->book), lang,
                      app->settings.currency, total, sizeof(total));
    home_label(ui, margin, body_top + 23, left_w,
               flux_i18n(lang, STR_TOTAL_BALANCE), UI_FONT_20, UI_REGULAR);
    const ui_font_t money_font = home_font(ui, total, left_w, UI_FONT_40, UI_BOLD);
    /* Financial amounts must never use the ellipsis helper. */
    ui_text(ui, margin, body_top + balance_h * 57 / 100, total, money_font, UI_BOLD);
    home_label(ui, margin, body_top + balance_h - 19, left_w - 32,
               flux_i18n(lang, STR_BALANCE), UI_FONT_20, UI_REGULAR);
    const int ax = margin + left_w - 8, ay = body_top + balance_h - 32;
    ui_line(ui, ax - 17, ay + 17, ax, ay, 2);
    ui_line(ui, ax - 17, ay, ax, ay, 2);
    ui_line(ui, ax, ay, ax, ay + 17, 2);
    ui_divider(ui, margin, body_top + balance_h - 1, left_w);
    s_hit(app, ui_rect(margin, body_top, left_w, balance_h), FLUX_ACT_HOME_BALANCE, 0U);

    if (app->reminder_count > 0) {
        s_int_text(app->reminder_count, count, sizeof(count));
        s_join3(status, sizeof(status), count, " ", flux_i18n(lang, STR_DUE_TODAY));
    } else {
        flux_str_copy(status, sizeof(status), flux_i18n(lang, STR_NOTHING_TODAY));
    }
    const int sy = body_top + balance_h;
    home_label(ui, margin, sy + 26, left_w, flux_i18n(lang, STR_REMINDERS),
               UI_FONT_20, UI_REGULAR);
    home_label(ui, margin, sy + 61, left_w - (app->reminder_count > 0 ? 28 : 0),
               status, UI_FONT_28, UI_BOLD);
    if (app->reminder_count > 0) {
        ui_icon(ui, UI_ICON_ALERT, ui_rect(margin + left_w - 24, sy + 35, 24, 24), false);
    }
    s_hit(app, ui_rect(margin, sy, left_w, status_h), FLUX_ACT_HOME_REMINDERS, 0U);

    const ui_rect_t action = ui_rect(margin, action_y, left_w, summary_bottom - action_y);
    ui_fill_round(ui, action, 4);
    const char *title = flux_i18n(lang, STR_NEW_ENTRY);
    const char *hint = flux_i18n(lang, STR_HOME_NEW_HINT);
    const int tx = action.x + 16;
    const int tw = action.w - 32;
    ui_icon(ui, UI_ICON_PLUS, ui_rect(tx, action.y + 12, 32, 32), true);
    const ui_font_t title_font = home_font(ui, title, tw, UI_FONT_28, UI_BOLD);
    const ui_font_t hint_font = home_font(ui, hint, tw, UI_FONT_20, UI_REGULAR);
    ui_inverted_text(ui, tx, action.y + action.h - 39, title, title_font, UI_BOLD);
    if (ui_text_width(ui, hint, hint_font, UI_REGULAR) <= tw) {
        ui_inverted_text(ui, tx, action.y + action.h - 13, hint, hint_font, UI_REGULAR);
    }
    s_hit(app, action, FLUX_ACT_HOME_NEW, 0U);

    if (!portrait) {
        const int divider = margin + left_w + gap;
        ui_line(ui, divider, body_top, divider, bottom - 1, 1);
    }
    const flux_str_t titles[] = {STR_TIMELINE, STR_REMINDERS, STR_REGISTRATIONS, STR_SETTINGS};
    const flux_str_t hints[] = {STR_HOME_TIMELINE_HINT, STR_HOME_REMINDERS_HINT,
                                STR_HOME_REG_HINT, STR_HOME_SETTINGS_HINT};
    const flux_action_t actions[] = {FLUX_ACT_HOME_TIMELINE, FLUX_ACT_HOME_REMINDERS,
                                      FLUX_ACT_HOME_REGISTRATIONS, FLUX_ACT_HOME_SETTINGS};
    for (int i = 0; i < 4; ++i) {
        const int y = menu_top + (bottom - menu_top) * i / 4;
        const int next = menu_top + (bottom - menu_top) * (i + 1) / 4;
        home_editorial_row(app, ui_rect(right_x, y, right_w, next - y),
                           flux_i18n(lang, titles[i]), flux_i18n(lang, hints[i]), actions[i]);
    }
}

static void registration_card(flux_app_t *app, ui_rect_t rect, ui_icon_t icon,
                              const char *title, const char *hint, int count,
                              flux_action_t action)
{
    ui_t *ui = &app->ui;
    ui_frame_round(ui, rect, 14, 2);
    ui_icon_tile(ui, ui_rect(rect.x + 20, rect.y + 22, 52, 52), icon, false);
    ui_text_fit(ui, rect.x + 88, rect.y + 50, rect.w - 116, title, UI_FONT_20,
                UI_BOLD);
    char count_text[16];
    s_int_text(count, count_text, sizeof(count_text));
    ui_text_right(ui, ui_rect(rect.x + rect.w - 64, rect.y + 34, 44, 24), count_text,
                  UI_FONT_12, UI_BOLD);
    ui_text_fit(ui, rect.x + 20, rect.y + 106, rect.w - 40, hint, UI_FONT_12,
                UI_REGULAR);
    s_hit(app, rect, action, 0U);
}

static void draw_registrations(flux_app_t *app)
{
    s_header(app, flux_i18n(app->settings.lang, STR_REGISTRATIONS), true);
    const int w = (app->width - UI_MARGIN * 2 - 16) / 2;
    const int h = 148;
    const int x1 = UI_MARGIN;
    const int x2 = UI_MARGIN + w + 16;
    registration_card(app, ui_rect(x1, 80, w, h), UI_ICON_WALLET,
                      flux_i18n(app->settings.lang, STR_ACCOUNTS),
                      flux_i18n(app->settings.lang, STR_REG_ACCOUNTS_HINT),
                      app->book.account_count, FLUX_ACT_OPEN_ACCOUNTS);
    registration_card(app, ui_rect(x2, 80, w, h), UI_ICON_BOOK,
                      flux_i18n(app->settings.lang, STR_ENTRIES),
                      flux_i18n(app->settings.lang, STR_REG_ENTRIES_HINT),
                      app->book.entry_count, FLUX_ACT_OPEN_ENTRIES);
    registration_card(app, ui_rect(x1, 244, w, h), UI_ICON_OUT,
                      flux_i18n(app->settings.lang, STR_RECUR_OUT),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_OUT_HINT),
                      flux_app_rule_count_for_flow(app, FLUX_FLOW_OUT),
                      FLUX_ACT_OPEN_RULES_OUT);
    registration_card(app, ui_rect(x2, 244, w, h), UI_ICON_IN,
                      flux_i18n(app->settings.lang, STR_RECUR_IN),
                      flux_i18n(app->settings.lang, STR_REG_RECUR_IN_HINT),
                      flux_app_rule_count_for_flow(app, FLUX_FLOW_IN),
                      FLUX_ACT_OPEN_RULES_IN);
    ui_text_centered(&app->ui, ui_rect(0, 418, app->width, 28),
                     flux_i18n(app->settings.lang, STR_REG_HINT), UI_FONT_12,
                     UI_REGULAR);
}

static void draw_settings(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTINGS), true);
    const int x = UI_MARGIN;
    const int w = app->width - UI_MARGIN * 2;
    ui_frame_round(ui, ui_rect(x, 80, w, 116), 12, 2);
    ui_text(ui, x + 20, 108, flux_i18n(app->settings.lang, STR_LANGUAGE), UI_FONT_20,
            UI_BOLD);
    ui_text(ui, x + 20, 130, flux_i18n(app->settings.lang, STR_LANG_HINT), UI_FONT_12,
            UI_REGULAR);
    const ui_rect_t language = ui_rect(x + 20, 142, w - 40, 44);
    ui_segment(ui, language, "EN-US", "PT-BR", app->settings.lang == FLUX_LANG_PT ? 1 : 0);
    s_hit(app, ui_rect(language.x, language.y, language.w / 2, language.h),
          FLUX_ACT_LANG_EN, 0U);
    s_hit(app, ui_rect(language.x + language.w / 2, language.y, language.w / 2,
                       language.h), FLUX_ACT_LANG_PT, 0U);

    ui_frame_round(ui, ui_rect(x, 208, w, 116), 12, 2);
    ui_text(ui, x + 20, 236, flux_i18n(app->settings.lang, STR_CURRENCY), UI_FONT_20,
            UI_BOLD);
    ui_text(ui, x + 20, 258, flux_i18n(app->settings.lang, STR_CURRENCY_HINT),
            UI_FONT_12, UI_REGULAR);
    const ui_rect_t currency = ui_rect(x + 20, 270, w - 40, 44);
    ui_segment(ui, currency, "$", "R$", app->settings.currency == FLUX_CURRENCY_REAL ? 1 : 0);
    s_hit(app, ui_rect(currency.x, currency.y, currency.w / 2, currency.h),
          FLUX_ACT_CUR_DOLLAR, 0U);
    s_hit(app, ui_rect(currency.x + currency.w / 2, currency.y, currency.w / 2,
                       currency.h), FLUX_ACT_CUR_REAL, 0U);

    ui_frame_round(ui, ui_rect(x, 336, w, 118), 12, 2);
    ui_text(ui, x + 20, 364, flux_i18n(app->settings.lang, STR_ABOUT), UI_FONT_20,
            UI_BOLD);
    ui_text_fit(ui, x + 20, 388, w - 40,
                flux_i18n(app->settings.lang, STR_ABOUT_TEXT), UI_FONT_12,
                UI_REGULAR);
    char version[64];
    s_join3(version, sizeof(version), flux_i18n(app->settings.lang, STR_VERSION), " ",
            FLUX_VERSION);
    ui_text(ui, x + 20, 428, version, UI_FONT_12, UI_BOLD);
    ui_text_right(ui, ui_rect(x + 260, 414, w - 280, 20), app->data_path,
                  UI_FONT_12, UI_REGULAR);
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
    const int per_page = 4;
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = ui_rect(UI_MARGIN, 82 + i * 78, ui->width - UI_MARGIN * 2, 72);
        ui_frame_round(ui, row, 12, 2);
        ui_text_fit(ui, row.x + 16, row.y + 30, row.w - 190, account->name, UI_FONT_20,
                    UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x + 16, row.y + 54, row.w - 190, detail, UI_FONT_12,
                    UI_REGULAR);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 22, 224, 32), balance,
                      UI_FONT_20, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_ACCOUNT, account->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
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
    const int per_page = 4;
    const int pages = (app->book.entry_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.entry_count) {
            break;
        }
        const flux_entry_t *entry = &app->book.entries[index];
        const ui_rect_t row = ui_rect(UI_MARGIN, 82 + i * 78, ui->width - UI_MARGIN * 2, 72);
        ui_frame_round(ui, row, 12, 2);
        ui_text_fit(ui, row.x + 16, row.y + 30, row.w - 170, entry->name, UI_FONT_20,
                    UI_BOLD);
        char amount[48];
        if (entry->has_amount) {
            s_money_text(app, entry->amount_cents, false, amount, sizeof(amount));
        } else {
            flux_str_copy(amount, sizeof(amount),
                          flux_i18n(app->settings.lang, STR_NO_AMOUNT));
        }
        ui_text_fit(ui, row.x + 16, row.y + 54, row.w - 170, amount, UI_FONT_12,
                    UI_REGULAR);
        const char *flow = flux_i18n_flow(app->settings.lang, (flux_flow_t)entry->flow);
        const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
        ui_chip(ui, row.x + row.w - chip_w - 16, row.y + 18, flow,
                entry->flow == (uint8_t)FLUX_FLOW_IN);
        s_hit(app, row, FLUX_ACT_ROW_ENTRY, entry->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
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
    const int per_page = 4;
    const int pages = (count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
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
        const ui_rect_t row = ui_rect(UI_MARGIN, 82 + i * 80, ui->width - UI_MARGIN * 2, 74);
        ui_frame_round(ui, row, 12, 2);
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
        ui_text_fit(ui, row.x + 16, row.y + 56, row.w - 300, line, UI_FONT_12,
                    UI_REGULAR);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                rule->account_id);
        ui_text_right(ui, ui_rect(row.x + row.w - 300, row.y + 42, 284, 20),
                      account != NULL ? account->name :
                      flux_i18n(app->settings.lang, STR_AT_CONFIRMATION),
                      UI_FONT_12, UI_REGULAR);
        s_hit(app, row, FLUX_ACT_ROW_RULE, rule->id);
    }
    s_page_controls(app, app->list_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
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
    ui_frame_round(&app->ui, rect, 8, 2);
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
    char initial[48];
    s_money_text(app, app->account_form.initial_cents, false, initial, sizeof(initial));
    form_field(app, ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 60),
               flux_i18n(app->settings.lang, STR_NICKNAME),
               app->account_form.name[0] != '\0' ? app->account_form.name :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.name[0] == '\0', FLUX_FIELD_ACCOUNT_NAME);
    form_field(app, ui_rect(UI_MARGIN, 152, ui->width - UI_MARGIN * 2, 60),
               flux_i18n(app->settings.lang, STR_BANK),
               app->account_form.bank[0] != '\0' ? app->account_form.bank :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.bank[0] == '\0', FLUX_FIELD_ACCOUNT_BANK);
    form_field(app, ui_rect(UI_MARGIN, 224, ui->width - UI_MARGIN * 2, 60),
               flux_i18n(app->settings.lang, STR_OWNER),
               app->account_form.owner[0] != '\0' ? app->account_form.owner :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               app->account_form.owner[0] == '\0', FLUX_FIELD_ACCOUNT_OWNER);
    form_field(app, ui_rect(UI_MARGIN, 296, ui->width - UI_MARGIN * 2, 60),
               flux_i18n(app->settings.lang, STR_OPENING_BALANCE), initial, false,
               FLUX_FIELD_ACCOUNT_INITIAL);
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ACCOUNT);
    ui_text_centered(ui, ui_rect(0, 452, ui->width, 22),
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
    if (editing) {
        const ui_rect_t type = ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 52);
        ui_field(ui, type, flux_i18n(app->settings.lang, STR_FLOW),
                 flux_i18n_flow(app->settings.lang, (flux_flow_t)app->entry_form.flow),
                 false, false, false);
    } else {
        const ui_rect_t type = ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 52);
        ui_segment(ui, type, flux_i18n(app->settings.lang, STR_INCOME),
                   flux_i18n(app->settings.lang, STR_EXPENSE),
                   app->entry_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
        s_hit(app, ui_rect(type.x, type.y, type.w / 2, type.h), FLUX_ACT_SEG_IN, 0U);
        s_hit(app, ui_rect(type.x + type.w / 2, type.y, type.w / 2, type.h),
              FLUX_ACT_SEG_OUT, 0U);
    }
    form_field(app, ui_rect(UI_MARGIN, 144, ui->width - UI_MARGIN * 2, 60),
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
    const ui_rect_t amount_rect = ui_rect(UI_MARGIN, 216, ui->width - UI_MARGIN * 2, 60);
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_OPT),
               amount, !app->entry_form.has_amount, FLUX_FIELD_ENTRY_AMOUNT);
    if (app->entry_form.has_amount) {
        clear_button(app, amount_rect);
    }
    if (editing) {
        ui_text_fit(ui, UI_MARGIN, 306, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_TYPE_LOCKED), UI_FONT_12,
                    UI_BOLD);
        ui_text_fit(ui, UI_MARGIN, 328, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    } else {
        ui_text_fit(ui, UI_MARGIN, 306, ui->width - UI_MARGIN * 2,
                    flux_i18n(app->settings.lang, STR_ENTRY_AMOUNT_HINT), UI_FONT_12,
                    UI_REGULAR);
    }
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE), FLUX_ACT_SAVE_ENTRY);
}

static void draw_day_grid(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    const int x0 = UI_MARGIN;
    const int cell_w = 64;
    const int gap = 4;
    for (int day = 1; day <= 31; day++) {
        const int index = day - 1;
        const int col = index % 11;
        const int row = index / 11;
        const ui_rect_t cell = ui_rect(x0 + col * (cell_w + gap), 158 + row * 36,
                                       cell_w, 32);
        const bool selected = (app->rule_form.days & (1UL << index)) != 0U;
        if (selected) {
            ui_fill_round(ui, cell, 8);
            char text[4];
            s_int_text(day, text, sizeof(text));
            ui_set_font(ui, UI_FONT_16, UI_BOLD);
            const int width = (int)u8g2_GetUTF8Width(ui->g, text);
            const int baseline = cell.y + (cell.h - (u8g2_GetAscent(ui->g) -
                u8g2_GetDescent(ui->g))) / 2 + u8g2_GetAscent(ui->g);
            ui_inverted_text(ui, cell.x + (cell.w - width) / 2, baseline, text,
                             UI_FONT_16, UI_BOLD);
        } else {
            ui_frame_round(ui, cell, 8, 1);
            char text[4];
            s_int_text(day, text, sizeof(text));
            ui_text_centered(ui, cell, text, UI_FONT_16, UI_REGULAR);
        }
        s_hit(app, cell, FLUX_ACT_TOGGLE_DAY, (uint16_t)day);
    }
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
    const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                      app->rule_form.entry_id);
    const ui_rect_t entry_rect = ui_rect(UI_MARGIN, 76, ui->width - UI_MARGIN * 2, 56);
    ui_field(ui, entry_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
             entry != NULL ? entry->name : flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY),
             entry == NULL, false, app->error_field == FLUX_FIELD_ENTRY_NAME);
    s_hit(app, entry_rect, FLUX_ACT_PICK_ENTRY_RULE, 0U);
    ui_text(ui, UI_MARGIN, 152, flux_i18n(app->settings.lang, STR_RULE_DAYS), UI_FONT_12,
            UI_REGULAR);
    draw_day_grid(app);
    ui_text_fit(ui, UI_MARGIN, 286, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_BUSINESS_DAY_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t check = ui_rect(UI_MARGIN, 294, ui->width - UI_MARGIN * 2, 36);
    ui_checkbox(ui, check,
                flux_i18n(app->settings.lang,
                          is_in ? STR_RULE_SHIFT_IN : STR_RULE_SHIFT_OUT),
                app->rule_form.shift);
    s_hit(app, check, FLUX_ACT_CHK_SHIFT, 0U);
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->rule_form.account_id);
    const ui_rect_t account_rect = ui_rect(UI_MARGIN, 338, ui->width - UI_MARGIN * 2, 56);
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_RULE_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_RULE_ACCOUNT_NONE),
             account == NULL, false, false);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_RULE, 0U);
    const ui_rect_t save = ui_rect(UI_MARGIN, 404, ui->width - UI_MARGIN * 2, 56);
    ui_button(ui, save, flux_i18n(app->settings.lang, STR_SAVE), UI_BTN_PRIMARY);
    s_hit(app, save, FLUX_ACT_SAVE_RULE, 0U);
}

static void draw_new_txn(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_NEW_ENTRY), true);
    const ui_rect_t flow = ui_rect(UI_MARGIN, 74, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, flow, flux_i18n(app->settings.lang, STR_INCOME),
               flux_i18n(app->settings.lang, STR_EXPENSE),
               app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ? 0 : 1);
    s_hit(app, ui_rect(flow.x, flow.y, flow.w / 2, flow.h), FLUX_ACT_SEG_IN, 0U);
    s_hit(app, ui_rect(flow.x + flow.w / 2, flow.y, flow.w / 2, flow.h),
          FLUX_ACT_SEG_OUT, 0U);
    const ui_rect_t source = ui_rect(UI_MARGIN, 128, ui->width - UI_MARGIN * 2, 46);
    ui_segment(ui, source, flux_i18n(app->settings.lang, STR_TXN_KNOWN),
               flux_i18n(app->settings.lang, STR_ONE_OFF), app->txn_form.known ? 0 : 1);
    s_hit(app, ui_rect(source.x, source.y, source.w / 2, source.h), FLUX_ACT_SEG_KNOWN,
          0U);
    s_hit(app, ui_rect(source.x + source.w / 2, source.y, source.w / 2, source.h),
          FLUX_ACT_SEG_ONE_OFF, 0U);

    const ui_rect_t name_rect = ui_rect(UI_MARGIN, 184, ui->width - UI_MARGIN * 2, 56);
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
    form_field(app, ui_rect(UI_MARGIN, 248, 356, 60),
               flux_i18n(app->settings.lang, STR_DATE), date, false, FLUX_FIELD_TXN_DATE);
    char amount[48];
    if (app->txn_form.amount_text[0] != '\0') {
        s_money_text(app, app->txn_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = ui_rect(396, 248, ui->width - 396 - UI_MARGIN, 60);
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_AMOUNT),
               amount[0] != '\0' ? amount :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               amount[0] == '\0', FLUX_FIELD_TXN_AMOUNT);
    if (app->txn_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->txn_form.account_id);
    const ui_rect_t account_rect = ui_rect(UI_MARGIN, 316, 496, 56);
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_CHOOSE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_TXN_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    const ui_rect_t settled_rect = ui_rect(536, 316, ui->width - 536 - UI_MARGIN, 56);
    ui_checkbox(ui, settled_rect,
                flux_i18n(app->settings.lang,
                          app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_ALREADY_RECEIVED : STR_ALREADY_PAID),
                app->txn_form.settled);
    s_hit(app, settled_rect, FLUX_ACT_CHK_SETTLED, 0U);
    form_save(app, flux_i18n(app->settings.lang, STR_SAVE_TXN), FLUX_ACT_SAVE_TXN);
    if (app->book.account_count == 0U) {
        ui_text_centered(ui, ui_rect(0, 452, ui->width, 22),
                         flux_i18n(app->settings.lang, STR_NEED_ACCOUNT), UI_FONT_12,
                         UI_BOLD);
    }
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
    const int per_page = 4;
    const int pages = (app->book.txn_count + per_page - 1) / per_page;
    if (app->timeline_page >= pages) {
        app->timeline_page = (uint8_t)(pages - 1);
    }
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->timeline_page * per_page + i;
        if (index >= (int)app->book.txn_count) {
            break;
        }
        const flux_txn_t *txn = &app->book.txns[index];
        const ui_rect_t row = ui_rect(UI_MARGIN, 82 + i * 84, ui->width - UI_MARGIN * 2,
                                      78);
        ui_frame_round(ui, row, 12, 2);
        const int date_x = row.x + 10;
        const int date_w = 76;
        char day[8];
        s_int_text(txn->date.day, day, sizeof(day));
        ui_text_centered(ui, ui_rect(date_x, row.y + 12, date_w, 32), day, UI_FONT_28,
                         UI_BOLD);
        ui_text_centered(ui, ui_rect(date_x, row.y + 44, date_w, 20),
                         flux_i18n_month_short(app->settings.lang, txn->date.month),
                         UI_FONT_12, UI_BOLD);
        ui_divider(ui, row.x + 94, row.y + 14, 2);
        ui_line(ui, row.x + 94, row.y + 14, row.x + 94, row.y + row.h - 14, 2);
        ui_text_fit(ui, row.x + 108, row.y + 30, row.w - 360, txn->name, UI_FONT_20,
                    UI_BOLD);
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                txn->account_id);
        char detail[96];
        s_join3(detail, sizeof(detail), account != NULL ? account->name :
                flux_i18n(app->settings.lang, STR_NO_ACCOUNT), " · ",
                txn->rule_id != 0U ? flux_i18n(app->settings.lang, STR_RECURRING) :
                flux_i18n_flow(app->settings.lang, (flux_flow_t)txn->flow));
        ui_text_fit(ui, row.x + 108, row.y + 56, row.w - 360, detail, UI_FONT_12,
                    UI_REGULAR);
        char amount[48];
        s_money_text(app, txn->flow == (uint8_t)FLUX_FLOW_IN ? txn->amount_cents :
                     -txn->amount_cents, true, amount, sizeof(amount));
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 14, 224, 30), amount,
                      UI_FONT_20, UI_BOLD);
        const char *status = txn->settled ? flux_i18n(app->settings.lang,
            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_RECEIVED : STR_PAID) :
            flux_i18n(app->settings.lang, STR_PENDING);
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 46, 224, 20), status,
                      UI_FONT_12, UI_BOLD);
        s_hit(app, row, FLUX_ACT_ROW_TXN, txn->id);
    }
    s_page_controls(app, app->timeline_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_balance(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header_add(app, flux_i18n(app->settings.lang, STR_BALANCE), FLUX_ACT_ADD_ACCOUNT);
    const ui_rect_t total_card = ui_rect(UI_MARGIN, 80, ui->width - UI_MARGIN * 2, 104);
    ui_fill_round(ui, total_card, 14);
    u8g2_SetDrawColor(ui->g, 0);
    ui_set_font(ui, UI_FONT_16, UI_REGULAR);
    u8g2_DrawUTF8(ui->g, total_card.x + 20, total_card.y + 30,
                  flux_i18n(app->settings.lang, STR_TOTAL_BALANCE));
    char total[48];
    s_money_text(app, flux_book_total_balance(&app->book), false, total, sizeof(total));
    ui_set_font(ui, UI_FONT_40, UI_BOLD);
    u8g2_DrawUTF8(ui->g, total_card.x + 20, total_card.y + 82, total);
    char count[48];
    s_int_text(app->book.account_count, count, sizeof(count));
    char count_line[48];
    s_join3(count_line, sizeof(count_line), count, " ",
            flux_i18n(app->settings.lang,
                      app->book.account_count == 1U ? STR_ACCOUNT_ONE : STR_ACCOUNT_COUNT));
    ui_set_font(ui, UI_FONT_12, UI_BOLD);
    const int count_width = (int)u8g2_GetUTF8Width(ui->g, count_line);
    u8g2_DrawUTF8(ui->g, total_card.x + total_card.w - 20 - count_width,
                  total_card.y + 82, count_line);
    u8g2_SetDrawColor(ui->g, 1);
    if (app->book.account_count == 0U) {
        ui_icon_tile(ui, ui_rect(ui->width / 2 - 28, 202, 56, 56), UI_ICON_WALLET,
                     false);
        ui_text_fit_centered(ui, ui_rect(UI_MARGIN, 270, ui->width - UI_MARGIN * 2, 30),
                             flux_i18n(app->settings.lang, STR_ACCOUNT_EMPTY),
                             UI_FONT_20, UI_BOLD);
        ui_text_fit_centered(ui, ui_rect(UI_MARGIN, 306, ui->width - UI_MARGIN * 2, 22),
                             flux_i18n(app->settings.lang, STR_BALANCE_EMPTY_HINT),
                             UI_FONT_12, UI_REGULAR);
        const ui_rect_t add = ui_rect(ui->width / 2 - 130, 338, 260, 54);
        ui_button(ui, add, flux_i18n(app->settings.lang, STR_ADD_ACCOUNT), UI_BTN_PRIMARY);
        s_hit(app, add, FLUX_ACT_ADD_ACCOUNT, 0U);
        return;
    }
    const int per_page = 4;
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->balance_page >= pages) {
        app->balance_page = (uint8_t)(pages - 1);
    }
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->balance_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = ui_rect(UI_MARGIN, 198 + i * 58, ui->width - UI_MARGIN * 2,
                                      54);
        ui_frame_round(ui, row, 10, 1);
        ui_text_fit(ui, row.x + 16, row.y + 24, row.w - 250, account->name, UI_FONT_16,
                    UI_BOLD);
        char detail[72];
        s_join3(detail, sizeof(detail), account->bank, " · ", account->owner);
        ui_text_fit(ui, row.x + 16, row.y + 44, row.w - 250, detail, UI_FONT_12,
                    UI_REGULAR);
        char balance[48];
        s_money_text(app, flux_book_account_balance(&app->book, account->id), false,
                     balance, sizeof(balance));
        ui_text_right(ui, ui_rect(row.x + row.w - 240, row.y + 12, 224, 30), balance,
                      UI_FONT_20, UI_BOLD);
    }
    s_page_controls(app, app->balance_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
    if (pages <= 1) {
        ui_text_centered(ui, ui_rect(0, 442, ui->width, 24),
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
    ui_text(ui, UI_MARGIN, 78, summary, UI_FONT_16, UI_BOLD);
    const int per_page = 3;
    const int pages = (app->reminder_count + per_page - 1) / per_page;
    if (app->reminder_page >= pages) {
        app->reminder_page = (uint8_t)(pages - 1);
    }
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->reminder_page * per_page + i;
        if (index >= app->reminder_count) {
            break;
        }
        const flux_reminder_t *reminder = &app->reminders[index];
        const ui_rect_t row = ui_rect(UI_MARGIN, 96 + i * 108,
                                      ui->width - UI_MARGIN * 2, 100);
        ui_frame_round(ui, row, 12, 2);
        ui_text_fit(ui, row.x + 16, row.y + 32, row.w - 380, reminder->name,
                    UI_FONT_20, UI_BOLD);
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
        ui_text_fit(ui, row.x + 16, row.y + 58, row.w - 380, detail, UI_FONT_12,
                    UI_REGULAR);
        if (reminder->has_amount) {
            char amount[48];
            s_money_text(app, reminder->flow == (uint8_t)FLUX_FLOW_IN ?
                         reminder->amount_cents : -reminder->amount_cents, true,
                         amount, sizeof(amount));
            ui_text_right(ui, ui_rect(row.x + row.w - 360, row.y + 14, 220, 30), amount,
                          UI_FONT_20, UI_BOLD);
        }
        const ui_rect_t done = ui_rect(row.x + row.w - 166, row.y + row.h - 56, 150, 42);
        ui_button(ui, done, flux_i18n(app->settings.lang, STR_MARK_DONE), UI_BTN_PRIMARY);
        s_hit(app, done, FLUX_ACT_ROW_REMINDER, reminder->rule_id);
        s_hit(app, ui_rect(row.x, row.y, row.w - 176, row.h), FLUX_ACT_ROW_REMINDER,
              reminder->rule_id);
    }
    s_page_controls(app, app->reminder_page, (uint8_t)pages, FLUX_ACT_PAGE_PREV,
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
    if (!flux_date_is_zero(txn->occurrence)) {
        char due[40];
        flux_i18n_date_full(app->settings.lang, txn->occurrence, due, sizeof(due));
        rows[row_count++] = (struct Row){flux_i18n(app->settings.lang,
                                                  STR_TXN_OCCURRENCE), due};
    }
    for (int i = 0; i < row_count; i++) {
        const int y = 198 + i * 34;
        ui_text(ui, UI_MARGIN, y + 18, rows[i].label, UI_FONT_12, UI_REGULAR);
        ui_text_right(ui, ui_rect(200, y, ui->width - 224, 28), rows[i].value,
                      UI_FONT_16, UI_BOLD);
    }
    if (txn->settled == 0U) {
        const ui_rect_t mark = ui_rect(UI_MARGIN, 358, ui->width - UI_MARGIN * 2, 56);
        ui_button(ui, mark,
                  flux_i18n(app->settings.lang,
                            txn->flow == (uint8_t)FLUX_FLOW_IN ? STR_MARK_RECEIVED :
                            STR_MARK_PAID), UI_BTN_PRIMARY);
        s_hit(app, mark, FLUX_ACT_SETTLE_MARK, 0U);
    }
    const ui_rect_t remove = ui_rect(UI_MARGIN, 424, ui->width - UI_MARGIN * 2, 46);
    ui_button(ui, remove, flux_i18n(app->settings.lang, STR_DELETE_TXN),
              UI_BTN_SECONDARY);
    s_hit(app, remove, FLUX_ACT_SETTLE_DELETE, 0U);
}

static void draw_settle(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTLE_TITLE), true);
    ui_text_fit(ui, UI_MARGIN, 116, ui->width - UI_MARGIN * 2, app->settle_form.name,
                UI_FONT_28, UI_BOLD);
    const char *flow = flux_i18n_flow(app->settings.lang,
                                      (flux_flow_t)app->settle_form.flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 18;
    ui_chip(ui, ui->width - UI_MARGIN - chip_w, 88, flow,
            app->settle_form.flow == (uint8_t)FLUX_FLOW_IN);
    char due_date[40];
    flux_i18n_date_full(app->settings.lang, app->settle_form.due, due_date,
                        sizeof(due_date));
    char due[64];
    s_join3(due, sizeof(due), flux_i18n(app->settings.lang, STR_DUE), " ", due_date);
    ui_text(ui, UI_MARGIN, 146, due, UI_FONT_16, UI_REGULAR);
    char amount[48];
    if (app->settle_form.amount_text[0] != '\0') {
        s_money_text(app, app->settle_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = ui_rect(UI_MARGIN, 172, ui->width - UI_MARGIN * 2, 64);
    form_field(app, amount_rect, flux_i18n(app->settings.lang, STR_AMOUNT),
               amount[0] != '\0' ? amount :
               flux_i18n(app->settings.lang, STR_TAP_TO_TYPE),
               amount[0] == '\0', FLUX_FIELD_SETTLE_AMOUNT);
    if (app->settle_form.amount_text[0] != '\0') {
        clear_button(app, amount_rect);
    }
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->settle_form.account_id);
    const ui_rect_t account_rect = ui_rect(UI_MARGIN, 250, ui->width - UI_MARGIN * 2, 56);
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_SETTLE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_SETTLE_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_SETTLE, 0U);
    ui_text_fit(ui, UI_MARGIN, 332, ui->width - UI_MARGIN * 2,
                flux_i18n(app->settings.lang, STR_SETTLE_HINT), UI_FONT_12,
                UI_REGULAR);
    const ui_rect_t confirm = ui_rect(UI_MARGIN, 360, ui->width - UI_MARGIN * 2, 60);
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

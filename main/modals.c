#include "app.h"

#include <stddef.h>
#include <stdint.h>

#include "dates.h"
#include "i18n.h"
#include "money.h"
#include "screen_util.h"

static void modal_blocker(flux_app_t *app)
{
    s_hit(app, ui_rect(0, 0, app->width, app->height), FLUX_ACT_MODAL_BLOCK, 0U);
}

static void key_button(flux_app_t *app, ui_rect_t rect, const char *label,
                       flux_action_t action, uint16_t id, bool primary, bool filled)
{
    ui_t *ui = &app->ui;
    ui_button(ui, rect, label, (primary || filled) ? UI_BTN_PRIMARY : UI_BTN_SECONDARY);
    s_hit(app, rect, action, id);
}

static void draw_edit_value(flux_app_t *app, ui_rect_t area)
{
    ui_t *ui = &app->ui;
    const int max_width = area.w - 8;
    const char *text = app->edit_text;
    size_t start = 0U;
    const size_t length = flux_str_len(text);
    while (start < length &&
           ui_text_width(ui, text + start, UI_FONT_20, UI_BOLD) > max_width) {
        start++;
        while (start < length && ((unsigned char)text[start] & 0xC0U) == 0x80U) {
            start++;
        }
    }
    const char *shown = text + start;
    const int width = ui_text_width(ui, shown, UI_FONT_20, UI_BOLD);
    const int baseline = ui_text_baseline(ui, area, UI_FONT_20, UI_BOLD);
    ui_text(ui, area.x, baseline, shown, UI_FONT_20, UI_BOLD);
    const int cursor_x = area.x + width + 2;
    const int ascent = ui_font_ascent(ui, UI_FONT_20, UI_BOLD);
    ui_fill(ui, ui_rect(cursor_x, baseline - ascent, 2,
                       ui_font_height(ui, UI_FONT_20, UI_BOLD)));
}

static void draw_keyboard(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const bool portrait=ui->height>ui->width;
    const int sheet_h = portrait?520:316;
    const ui_rect_t sheet = ui_sheet_rect(ui, sheet_h);
    s_fill_white(ui, sheet);
    ui_line(ui, 0, sheet.y, ui->width, sheet.y, 3);
    const int action_w = 140;
    ui_text_fit(ui, 24, sheet.y + 24, ui->width - action_w - 64,
                app->edit_label, UI_FONT_12, UI_BOLD);
    draw_edit_value(app, ui_rect(24, sheet.y + 28, ui->width - action_w - 64, 40));
    key_button(app, ui_rect(ui->width - action_w - 24, sheet.y + 14, action_w, 48),
               s_tr(app, STR_DONE), FLUX_ACT_KB_DONE, 0U, true, false);
    ui_divider(ui, 24, sheet.y + 72, ui->width - 48);

    ui_rect_t rows[8], keys0[10], keys1[10], keys2[10], actions[5];
    s_layout(ui,ui_rect(10,sheet.y+82,ui->width-20,sheet.h-100),
             portrait?8:4,1,NULL,8,rows);
    const int n0=app->keyboard_page==FLUX_KEYBOARD_ACCENTS?7:10;
    const int n1=app->keyboard_page==FLUX_KEYBOARD_ACCENTS?7:9;
    const int n2=app->keyboard_page==FLUX_KEYBOARD_LETTERS?9:
                 app->keyboard_page==FLUX_KEYBOARD_DIGITS?8:10;
    if(portrait){
        const int a0=(n0+1)/2,a1=(n1+1)/2,a2=(n2+1)/2;
        s_layout(ui,rows[0],1,a0,NULL,6,keys0);
        s_layout(ui,rows[1],1,n0-a0,NULL,6,keys0+a0);
        s_layout(ui,rows[2],1,a1,NULL,6,keys1);
        s_layout(ui,rows[3],1,n1-a1,NULL,6,keys1+a1);
        s_layout(ui,rows[4],1,a2,NULL,6,keys2);
        s_layout(ui,rows[5],1,n2-a2,NULL,6,keys2+a2);
    }else{
        s_layout(ui,rows[0],1,n0,NULL,6,keys0);
        s_layout(ui,rows[1],1,n1,NULL,6,keys1);
        s_layout(ui,rows[2],1,n2,NULL,6,keys2);
    }
    const int action_count=app->keyboard_page==FLUX_KEYBOARD_LETTERS?4:5;
    if(portrait){
        s_layout(ui,rows[6],1,2,NULL,6,actions);
        s_layout(ui,rows[7],1,action_count-2,NULL,6,actions+2);
    }else s_layout(ui,rows[3],1,action_count,NULL,6,actions);
    if (app->keyboard_page == FLUX_KEYBOARD_LETTERS) {
        const char *row0 = "qwertyuiop";
        const char *row1 = "asdfghjkl";
        const char *row2 = "zxcvbnm";
        for (int i = 0; i < 10; i++) {
            char text[2] = {row0[i], '\0'};
            if (app->edit_shift && text[0] >= 'a' && text[0] <= 'z') {
                text[0] = (char)(text[0] - 'a' + 'A');
            }
            key_button(app, keys0[i], text,
                       FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text[0], false, false);
        }
        for (int i = 0; i < 9; i++) {
            char text[2] = {row1[i], '\0'};
            if (app->edit_shift) {
                text[0] = (char)(text[0] - 'a' + 'A');
            }
            key_button(app, keys1[i], text,
                       FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text[0], false, false);
        }
        key_button(app, keys2[0],
                   "Aa", FLUX_ACT_KB_SHIFT, 0U,
                   false, app->edit_shift);
        for (int i = 0; i < 7; i++) {
            char text[2] = {row2[i], '\0'};
            if (app->edit_shift) {
                text[0] = (char)(text[0] - 'a' + 'A');
            }
            key_button(app, keys2[i+1], text,
                       FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text[0], false, false);
        }
        key_button(app, keys2[8],
                   flux_i18n(app->settings.lang, STR_BACKSPACE), FLUX_ACT_KB_BACKSPACE,
                   0U, false, false);
        key_button(app, actions[0], "123", FLUX_ACT_KB_LAYOUT,
                   FLUX_KEYBOARD_DIGITS, false, false);
        key_button(app, actions[1], "Á", FLUX_ACT_KB_LAYOUT,
                   FLUX_KEYBOARD_ACCENTS, false, false);
        key_button(app, actions[2],
                   flux_i18n(app->settings.lang, STR_SPACE), FLUX_ACT_KB_SPACE, 0U,
                   false, false);
        key_button(app, actions[3],
                   flux_i18n(app->settings.lang, STR_CANCEL), FLUX_ACT_KB_CANCEL, 0U,
                   false, false);
    } else if (app->keyboard_page == FLUX_KEYBOARD_DIGITS) {
        const char *row0 = "1234567890";
        const char *row1 = "-/@#&()*.";
        const char *row2 = ",;:!?'\"+";
        for (int i = 0; i < 10; i++) {
            char text[2] = {row0[i], '\0'};
            key_button(app, keys0[i], text,
                       FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text[0], false, false);
            if (i < (int)flux_str_len(row1)) {
                char text1[2] = {row1[i], '\0'};
                key_button(app, keys1[i], text1,
                           FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text1[0], false, false);
            }
            if (i < (int)flux_str_len(row2)) {
                char text2[2] = {row2[i], '\0'};
                key_button(app, keys2[i], text2,
                           FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text2[0], false, false);
            }
        }
        key_button(app, actions[0], "ABC", FLUX_ACT_KB_LAYOUT,
                   FLUX_KEYBOARD_LETTERS, false, false);
        key_button(app, actions[1], "Á", FLUX_ACT_KB_LAYOUT,
                   FLUX_KEYBOARD_ACCENTS, false, false);
        key_button(app, actions[2],
                   flux_i18n(app->settings.lang, STR_SPACE), FLUX_ACT_KB_SPACE, 0U,
                   false, false);
        key_button(app, actions[3],
                   flux_i18n(app->settings.lang, STR_CANCEL), FLUX_ACT_KB_CANCEL, 0U,
                   false, false);
        key_button(app, actions[4],
                   flux_i18n(app->settings.lang, STR_BACKSPACE), FLUX_ACT_KB_BACKSPACE,
                   0U, false, false);
    } else {
        static const uint16_t lower[] = {0xE1, 0xE0, 0xE2, 0xE3, 0xE9, 0xEA, 0xED,
                                         0xF3, 0xF4, 0xF5, 0xFA, 0xFC, 0xE7, 0xE8};
        for (int i = 0; i < 14; i++) {
            const int col = i % 7;
            const int row = i / 7;
            uint16_t codepoint = lower[i];
            if (app->edit_shift) {
                codepoint = (uint16_t)(codepoint - 0x20U);
            }
            char label[4] = {0};
            if (codepoint < 0x800U) {
                label[0] = (char)(0xC0U | (codepoint >> 6U));
                label[1] = (char)(0x80U | (codepoint & 0x3FU));
            }
            key_button(app, (row==0?keys0[col]:keys1[col]), label,
                       FLUX_ACT_KB_CHAR, codepoint, false, false);
        }
        for (int i = 0; i < 10; i++) {
            char text[2] = {(char)('0' + i), '\0'};
            key_button(app, keys2[i], text,
                       FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)text[0], false, false);
        }
        key_button(app, actions[0], "ABC", FLUX_ACT_KB_LAYOUT,
                   FLUX_KEYBOARD_LETTERS, false, false);
        key_button(app, actions[1],
                   "Aa", FLUX_ACT_KB_SHIFT, 0U,
                   false, app->edit_shift);
        key_button(app, actions[2],
                   flux_i18n(app->settings.lang, STR_SPACE), FLUX_ACT_KB_SPACE, 0U,
                   false, false);
        key_button(app, actions[3],
                   flux_i18n(app->settings.lang, STR_CANCEL), FLUX_ACT_KB_CANCEL, 0U,
                   false, false);
        key_button(app, actions[4],
                   flux_i18n(app->settings.lang, STR_BACKSPACE), FLUX_ACT_KB_BACKSPACE,
                   0U, false, false);
    }
}

static void draw_amount_value(flux_app_t *app, ui_rect_t area)
{
    ui_t *ui = &app->ui;
    char text[64];
    int64_t cents = 0;
    (void)flux_money_parse(app->edit_text,
                          flux_money_decimal_separator(app->settings.lang), &cents);
    flux_money_format(cents, app->settings.lang, app->settings.currency,
                      text, sizeof(text));
    if (cents == 0 && app->edit_text[0] == '-') {
        const size_t len = flux_str_len(text);
        if (len + 1 < sizeof(text)) {
            for (size_t i = len + 1; i > 0; --i) text[i] = text[i - 1];
            text[0] = '-';
        }
    }
    ui_font_t font = UI_FONT_40;
    while(font > UI_FONT_12 && (ui_text_width(ui, text, font, UI_BOLD)>area.w - 8 ||
                                ui_font_height(ui, font, UI_BOLD)>area.h))
        font = (ui_font_t)(font-1);
    const char *shown = text;
    while (*shown && ui_text_width(ui, shown, font, UI_BOLD) > area.w - 8)
        ++shown; /* Currency symbols and numeric input are ASCII. */
    const int width = ui_text_width(ui, shown, font, UI_BOLD);
    const int baseline = ui_text_baseline(ui, area, font, UI_BOLD);
    const int x = area.x + area.w - width - 8;
    ui_text(ui, x, baseline, shown, font, UI_BOLD);
    ui_fill(ui, ui_rect(x + width + 2, baseline - ui_font_ascent(ui, font, UI_BOLD),
                       2, ui_font_height(ui, font, UI_BOLD)));
}

static void draw_keypad(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const bool portrait=ui->height>ui->width;
    const ui_rect_t card = ui_dialog_rect(ui, 540, portrait?470:400);
    s_fill_white(ui, card);
    ui_frame_round(ui, card, 4, 2);
    ui_text_fit(ui, card.x + 24, card.y + 30, card.w - 48, app->edit_label,
                UI_FONT_12, UI_BOLD);
    if (app->edit_sign) {
        const ui_rect_t sign = ui_rect(card.x + 24, card.y + 50, 58, 36);
        ui_frame_round(ui, sign, 4, 1);
        ui_text_centered(ui, sign, app->edit_text[0] == '-' ? "+" : "-", UI_FONT_16,
                         UI_BOLD);
        s_hit(app, sign, FLUX_ACT_KP_SIGN, 0U);
    }
    const int value_x = card.x + (app->edit_sign ? 90 : 24);
    draw_amount_value(app, ui_rect(value_x, card.y + 34,
                                  card.x + card.w - 24 - value_x, 54));
    ui_divider(ui, card.x + 24, card.y + 92, card.w - 48);
    ui_rect_t keys[15];
    if(portrait){
        s_layout(ui,ui_rect(card.x+24,card.y+108,card.w-48,240),4,3,NULL,8,keys);
        s_layout(ui,ui_rect(card.x+24,card.y+356,card.w-48,44),1,2,NULL,8,keys+12);
        s_layout(ui,ui_rect(card.x+24,card.y+408,card.w-48,46),1,1,NULL,0,keys+14);
    }else s_layout(ui,ui_rect(card.x+24,card.y+108,card.w-48,card.h-126),
             5,3,NULL,8,keys);
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 3; col++) {
            const ui_rect_t key = keys[row*3+col];
            char label[8];
            flux_action_t action = FLUX_ACT_KP_DIGIT;
            uint16_t id = 0U;
            if (row < 3) {
                label[0] = (char)('1' + row * 3 + col);
                label[1] = '\0';
                id = (uint16_t)(unsigned char)label[0];
            } else if (col == 0) {
                flux_str_copy(label, sizeof(label), "00");
                action = FLUX_ACT_KP_DECIMAL;
            } else if (col == 1) {
                flux_str_copy(label, sizeof(label), "0");
                id = (uint16_t)'0';
            } else {
                flux_str_copy(label, sizeof(label),
                              flux_i18n(app->settings.lang, STR_BACKSPACE));
                action = FLUX_ACT_KP_BACKSPACE;
            }
            key_button(app, key, label, action, id, false, false);
        }
    }
    key_button(app, keys[12],
               flux_i18n(app->settings.lang, STR_CLEAR), FLUX_ACT_KP_CLEAR, 0U, false,
               false);
    key_button(app, keys[13],
               flux_i18n(app->settings.lang, STR_CANCEL), FLUX_ACT_KP_CANCEL, 0U, false,
               false);
    key_button(app, keys[14], flux_i18n(app->settings.lang, STR_DONE),
               FLUX_ACT_KP_DONE, 0U, true, false);
}

static void draw_date_picker(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const bool portrait=ui->height>ui->width;
    const ui_rect_t card = ui_dialog_rect(ui, 640, portrait?500:400);
    s_fill_white(ui, card);
    ui_frame_round(ui, card, 4, 2);
    ui_text_centered(ui, ui_rect(card.x, card.y + 14, card.w, 28),
                     flux_i18n(app->settings.lang, STR_CHOOSE_DATE), UI_FONT_20,
                     UI_BOLD);
    ui_rect_t nav[4];
    s_layout(ui,ui_rect(card.x+20,card.y+50,card.w-40,36),1,4,NULL,8,nav);
    const ui_rect_t prev_year=nav[0],prev_month=nav[1],next_month=nav[2],next_year=nav[3];
    ui_frame_round(ui, prev_year, 8, 2);
    ui_text_centered(ui, prev_year, "<<", UI_FONT_16, UI_BOLD);
    ui_icon_button(ui, prev_month, UI_ICON_LEFT, false);
    ui_icon_button(ui, next_month, UI_ICON_RIGHT, false);
    ui_frame_round(ui, next_year, 8, 2);
    ui_text_centered(ui, next_year, ">>", UI_FONT_16, UI_BOLD);
    s_hit(app, prev_year, FLUX_ACT_DATE_PREV_YEAR, 0U);
    s_hit(app, prev_month, FLUX_ACT_DATE_PREV_MONTH, 0U);
    s_hit(app, next_month, FLUX_ACT_DATE_NEXT_MONTH, 0U);
    s_hit(app, next_year, FLUX_ACT_DATE_NEXT_YEAR, 0U);
    char year[8];
    s_int_text(app->date_view.year, year, sizeof(year));
    char month[48];
    s_join3(month, sizeof(month),
            flux_i18n_month_long(app->settings.lang, app->date_view.month), " ", year);
    const ui_rect_t month_rect=ui_rect(card.x+20,card.y+88,card.w-40,32);
    ui_font_t month_font=UI_FONT_20;
    while(month_font>UI_FONT_12 && ui_text_width(ui,month,month_font,UI_BOLD)>month_rect.w-4)
        month_font=(ui_font_t)(month_font-1);
    ui_text_fit_centered(ui,month_rect,month,month_font,UI_BOLD);

    ui_rect_t cells[49];
    s_layout(ui,ui_rect(card.x+20,card.y+124,card.w-40,card.h-192),
             7,7,NULL,4,cells);
    for (int weekday = 0; weekday < 7; weekday++) {
        const char *name=flux_i18n_weekday_short(app->settings.lang,weekday);
        char initial[2]={name[0],0};
        ui_text_fit_centered(ui,cells[weekday],portrait?initial:name,
                             UI_FONT_12,UI_BOLD);
    }
    const flux_date_t first = flux_date_make(app->date_view.year, app->date_view.month, 1);
    const int first_weekday = flux_date_weekday(first);
    const int days = flux_days_in_month(app->date_view.year, app->date_view.month);
    for (int day = 1; day <= days; day++) {
        const int slot = first_weekday + day - 1;
        const int col = slot % 7;
        const int row = slot / 7;
        const ui_rect_t cell = cells[7+row*7+col];
        const flux_date_t date = flux_date_make(app->date_view.year,
                                                app->date_view.month, day);
        const bool selected = flux_date_same(date, app->date_value);
        const bool today = flux_date_same(date, app->today);
        char text[4];
        s_int_text(day, text, sizeof(text));
        if (selected) {
            ui_fill_round(ui, cell, 4);
            ui_inverted_text_centered(ui, cell, text, UI_FONT_16, UI_BOLD);
        } else {
            if (today) {
                ui_frame_round(ui, cell, 8, 2);
            }
            ui_text_centered(ui, cell, text, UI_FONT_16, today ? UI_BOLD : UI_REGULAR);
        }
        s_hit(app, cell, FLUX_ACT_DATE_DAY, (uint16_t)day);
    }
    ui_rect_t buttons[2];
    s_layout(ui,ui_rect(card.x+24,card.y+card.h-58,card.w-48,44),1,2,NULL,12,buttons);
    const ui_rect_t today_button=buttons[0], cancel=buttons[1];
    ui_button(ui, today_button, flux_i18n(app->settings.lang, STR_TODAY),
              UI_BTN_SECONDARY);
    ui_button(ui, cancel, flux_i18n(app->settings.lang, STR_CANCEL), UI_BTN_SECONDARY);
    s_hit(app, today_button, FLUX_ACT_DATE_TODAY, 0U);
    s_hit(app, cancel, FLUX_ACT_DATE_CANCEL, 0U);
}

static void draw_picker(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    s_fill_white(ui, ui_rect(0, 0, ui->width, ui->height));
    const char *title = app->picker_kind == FLUX_PICK_ACCOUNT_TXN ||
        app->picker_kind == FLUX_PICK_ACCOUNT_SETTLE ||
        app->picker_kind == FLUX_PICK_ACCOUNT_RULE ?
        flux_i18n(app->settings.lang, STR_CHOOSE_ACCOUNT) :
        flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY);
    const ui_rect_t cancel = ui_rect(ui->width - 144, 12, 120, 40);
    const ui_rect_t heading=ui_rect(UI_MARGIN,0,cancel.x-UI_MARGIN-12,56);
    ui_font_t font=UI_FONT_24;
    while(font>UI_FONT_12 && ui_text_width(ui,title,font,UI_BOLD)>heading.w)
        font=(ui_font_t)(font-1);
    ui_text_fit(ui,heading.x,ui_text_baseline(ui,heading,font,UI_BOLD),heading.w,
                title,font,UI_BOLD);
    ui_divider(ui,UI_MARGIN,UI_HEADER_H-4,ui->width-2*UI_MARGIN);
    ui_button(ui, cancel, flux_i18n(app->settings.lang, STR_CANCEL), UI_BTN_SECONDARY);
    s_hit(app, cancel, FLUX_ACT_PICK_CANCEL, 0U);
    if (app->picker_count == 0) {
        const bool account_picker = app->picker_kind == FLUX_PICK_ACCOUNT_TXN ||
            app->picker_kind == FLUX_PICK_ACCOUNT_SETTLE ||
            app->picker_kind == FLUX_PICK_ACCOUNT_RULE;
        s_empty_state(app, account_picker ? UI_ICON_WALLET : UI_ICON_BOOK,
                      flux_i18n(app->settings.lang,
                                account_picker ? STR_ACCOUNT_EMPTY : STR_KNOWN_EMPTY),
                      flux_i18n(app->settings.lang,
                                account_picker ? STR_ACCOUNT_EMPTY_HINT :
                                STR_KNOWN_EMPTY_HINT),
                      NULL, FLUX_ACT_NONE);
        return;
    }
    const int per_page = ui_page_capacity(ui->height, 80, 80);
    const int pages = (app->picker_count + per_page - 1) / per_page;
    if (app->picker_page >= pages) app->picker_page = (uint8_t)(pages - 1);
    ui_rect_t rows[32];
    s_list_layout(ui,80,80,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->picker_page * per_page + i;
        if (index >= app->picker_count) {
            break;
        }
        const flux_pick_option_t *option = &app->picker[index];
        const ui_rect_t row = rows[i];
        ui_divider(ui, row.x, row.y + row.h - 1, row.w);
        const bool selected = option->id == app->picker_selected;
        const bool has_sub = option->sub[0] != '\0';
        const int text_width = row.w - (selected ? 80 : 32);
        const int title_baseline = has_sub ? row.y + 30 :
            ui_text_baseline(ui, row, UI_FONT_20, UI_BOLD);
        ui_text_fit(ui, row.x + 16, title_baseline, text_width, option->label,
                    UI_FONT_20, UI_BOLD);
        if (has_sub) {
            ui_text_fit(ui, row.x + 16, row.y + 54, text_width, option->sub,
                        UI_FONT_12, UI_REGULAR);
        }
        if (selected) {
            ui_icon(ui, UI_ICON_CHECK, ui_rect(row.x + row.w - 46, row.y + 22, 26, 26),
                    false);
        }
        s_hit(app, row, FLUX_ACT_PICK_OPTION, option->id);
    }
    s_page_controls(app, app->picker_page, (uint8_t)pages, app->picker_count, per_page, FLUX_ACT_PICK_PREV,
                    FLUX_ACT_PICK_NEXT);
}

static void draw_confirm(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const ui_rect_t card = ui_dialog_rect(ui, 560, 240);
    s_fill_white(ui, card);
    ui_frame_round(ui, card, 4, 2);
    const char *title = "";
    const char *hint = "";
    switch (app->confirm) {
    case FLUX_CONFIRM_DELETE_ACCOUNT:
        title = flux_i18n(app->settings.lang, STR_ACCOUNT_DELETE_Q);
        hint = flux_i18n(app->settings.lang, STR_ACCOUNT_DELETE_HINT);
        break;
    case FLUX_CONFIRM_DELETE_ENTRY:
        title = flux_i18n(app->settings.lang, STR_ENTRY_DELETE_Q);
        hint = flux_i18n(app->settings.lang, STR_ENTRY_DELETE_HINT);
        break;
    case FLUX_CONFIRM_DELETE_RULE:
        title = flux_i18n(app->settings.lang, STR_RULE_DELETE_Q);
        hint = flux_i18n(app->settings.lang, STR_RULE_DELETE_HINT);
        break;
    default:
        title = flux_i18n(app->settings.lang, STR_TXN_DELETE_Q);
        hint = flux_i18n(app->settings.lang, STR_TXN_DELETE_HINT);
        break;
    }
    const ui_rect_t title_rect=ui_rect(card.x+24,card.y+20,card.w-48,44);
    ui_font_t title_font=UI_FONT_24;
    while(title_font>UI_FONT_12 && ui_text_width(ui,title,title_font,UI_BOLD)>title_rect.w)
        title_font=(ui_font_t)(title_font-1);
    ui_text_fit_centered(ui,title_rect,title,title_font,UI_BOLD);
    /* Keep the explanation readable across two lines without splitting UTF-8. */
    const int hint_width = card.w - 48;
    if (ui_text_width(ui, hint, UI_FONT_16, UI_REGULAR) <= hint_width) {
        ui_text_fit_centered(ui, ui_rect(card.x + 24, card.y + 76, hint_width, 52),
                             hint, UI_FONT_16, UI_REGULAR);
    } else {
        char first[192];
        size_t split = 0;
        for (size_t i = 0; hint[i] && i < sizeof(first) - 1; ++i) {
            first[i] = hint[i];
            if (hint[i] == ' ') {
                first[i] = '\0';
                if (ui_text_width(ui, first, UI_FONT_16, UI_REGULAR) > hint_width)
                    break;
                split = i;
                first[i] = ' ';
            }
        }
        if (split > 0) {
            first[split] = '\0';
            ui_text_fit_centered(ui, ui_rect(card.x + 24, card.y + 76, hint_width, 28),
                                 first, UI_FONT_16, UI_REGULAR);
            ui_text_fit_centered(ui, ui_rect(card.x + 24, card.y + 108, hint_width, 28),
                                 hint + split + 1, UI_FONT_16, UI_REGULAR);
        } else {
            ui_text_fit_centered(ui, ui_rect(card.x + 24, card.y + 76, hint_width, 52),
                                 hint, UI_FONT_16, UI_REGULAR);
        }
    }
    ui_rect_t buttons[2];
    s_layout(ui,ui_rect(card.x+24,card.y+166,card.w-48,52),1,2,NULL,12,buttons);
    const ui_rect_t cancel=buttons[0],confirm=buttons[1];
    ui_button(ui, cancel, flux_i18n(app->settings.lang, STR_CANCEL), UI_BTN_SECONDARY);
    ui_button(ui, confirm, flux_i18n(app->settings.lang, STR_DELETE), UI_BTN_PRIMARY);
    s_hit(app, cancel, FLUX_ACT_CONFIRM_NO, 0U);
    s_hit(app, confirm, FLUX_ACT_CONFIRM_YES, 0U);
}

void flux_screens_modals_render(flux_app_t *app)
{
    if (app->os_text_active) {
        /* SolarOS keyboard covers the lower screen. Keep its live editor at
         * the top, independently of the original field's position. */
        ui_t *ui = &app->ui;
        const ui_rect_t panel = ui_rect(0, 0, ui->width, 82);
        s_fill_white(ui, panel);
        ui_text_fit(ui, 24, 24, ui->width - 48, app->edit_label, UI_FONT_12, UI_BOLD);
        draw_edit_value(app, ui_rect(24, 28, ui->width - 48, 44));
        ui_divider(ui, 24, 80, ui->width - 48);
    }
    switch (app->modal) {
    case FLUX_MODAL_TEXT:
        draw_keyboard(app);
        break;
    case FLUX_MODAL_AMOUNT:
        draw_keypad(app);
        break;
    case FLUX_MODAL_DATE:
        draw_date_picker(app);
        break;
    case FLUX_MODAL_PICKER:
        draw_picker(app);
        break;
    case FLUX_MODAL_CONFIRM:
        draw_confirm(app);
        break;
    default:
        break;
    }
}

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


static void draw_keyboard(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const bool portrait=ui->height>ui->width;
    /* Dedicated edit surface: never leave a partially occluded form visible.
     * Context and live value remain at the top of the screen. */
    const ui_rect_t sheet=ui_rect(0,0,ui->width,ui->height);
    s_fill_white(ui,sheet);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.pad_x=portrait?UI_SPACE_8:UI_SPACE_4,.pad_y=UI_SPACE_8,.gap=UI_SPACE_4},
        {.parent=0,.height=portrait?88:84},
        {.parent=0}
    };
    ui_rect_t b[3];
    if(!ui_component_layout(ui,sheet,nodes,3,b))return;
    ui_editor_geometry_t editor;
    if(!ui_layout_editor(ui,b[1],true,&editor))return;
    ui_label_box(ui,editor.label,app->edit_label,UI_TYPE_CAPTION,UI_BOLD,false,false,false);
    ui_editor_value(ui,editor.value,app->edit_text);
    key_button(app,editor.action,s_tr(app,STR_DONE),FLUX_ACT_KB_DONE,0U,true,false);
    ui_fill(ui,editor.rule);

    ui_rect_t rows[8], keys0[10], keys1[10], keys2[10], actions[5];
    s_layout(ui,b[2],portrait?8:4,1,NULL,UI_SPACE_4,rows);
    const int n0=app->keyboard_page==FLUX_KEYBOARD_ACCENTS?7:10;
    const int n1=app->keyboard_page==FLUX_KEYBOARD_ACCENTS?7:9;
    const int n2=app->keyboard_page==FLUX_KEYBOARD_LETTERS?9:
                 app->keyboard_page==FLUX_KEYBOARD_DIGITS?8:10;
    if(portrait){
        const int a0=(n0+1)/2,a1=(n1+1)/2,a2=(n2+1)/2;
        s_layout(ui,rows[0],1,a0,NULL,UI_SPACE_4,keys0);
        s_layout(ui,rows[1],1,n0-a0,NULL,UI_SPACE_4,keys0+a0);
        s_layout(ui,rows[2],1,a1,NULL,UI_SPACE_4,keys1);
        s_layout(ui,rows[3],1,n1-a1,NULL,UI_SPACE_4,keys1+a1);
        s_layout(ui,rows[4],1,a2,NULL,UI_SPACE_4,keys2);
        s_layout(ui,rows[5],1,n2-a2,NULL,UI_SPACE_4,keys2+a2);
    }else{
        s_layout(ui,rows[0],1,n0,NULL,UI_SPACE_4,keys0);
        s_layout(ui,rows[1],1,n1,NULL,UI_SPACE_4,keys1);
        s_layout(ui,rows[2],1,n2,NULL,UI_SPACE_4,keys2);
    }
    const int action_count=app->keyboard_page==FLUX_KEYBOARD_LETTERS?4:5;
    if(portrait){
        s_layout(ui,rows[6],1,2,NULL,UI_SPACE_4,actions);
        s_layout(ui,rows[7],1,action_count-2,NULL,UI_SPACE_4,actions+2);
    }else s_layout(ui,rows[3],1,action_count,NULL,UI_SPACE_4,actions);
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
    /* Landscape: use the full width for a persistent amount panel and
     * a five-row input grid. Portrait retains the stacked editor. */
    const ui_rect_t card=ui_rect(UI_SPACE_8,UI_SPACE_8,ui->width-2*UI_SPACE_8,ui->height-2*UI_SPACE_8);
    s_fill_white(ui,ui_rect(0,0,ui->width,ui->height));
    const int label_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_BOLD);
    ui_rect_t keys[15],label,value,rule,sign={0};
    if(portrait){
        ui_layout_node_t nodes[12]={
            {.parent=-1,.vertical=true,.pad_x=UI_SPACE_8,.pad_y=UI_SPACE_8,.gap=UI_SPACE_8},
            {.parent=0,.height=label_h},
            {.parent=0,.height=80,.gap=UI_SPACE_8,.center_y=true},
            {.parent=2},
            {.parent=0,.height=UI_RULE},
            {.parent=0},
            {.parent=0,.height=80,.gap=UI_SPACE_8},
            {.parent=6},
            {.parent=6},
            {.parent=0,.height=80}
        };
        int count=10;
        if(app->edit_sign)nodes[count++]=(ui_layout_node_t){.parent=2,.width=80,.height=80};
        ui_rect_t b[12];
        if(!ui_component_layout(ui,card,nodes,count,b))return;
        label=b[1];value=b[3];rule=b[4];if(app->edit_sign)sign=b[10];
        s_layout(ui,b[5],4,3,NULL,UI_SPACE_6,keys);
        keys[12]=b[7];keys[13]=b[8];keys[14]=b[9];
    }else{
        ui_layout_node_t nodes[14]={
            {.parent=-1,.gap=UI_SPACE_12},
            {.parent=0,.width=ui->width*2/5,.vertical=true,.pad_x=UI_SPACE_8,.pad_y=UI_SPACE_12,.gap=UI_SPACE_8},
            {.parent=1,.height=label_h},
            {.parent=1,.height=100},
            {.parent=1,.height=UI_RULE},
            {.parent=0,.width=UI_RULE},
            {.parent=0,.vertical=true,.gap=UI_SPACE_8},
            {.parent=6},
            {.parent=6,.height=80},
            {.parent=1,.height=80},
            {.parent=1,.height=80}
        };
        int count=11;
        /* Separate sign from the destructive clear action and cancel. */
        if(app->edit_sign)nodes[count++]=(ui_layout_node_t){.parent=1,.height=80};
        ui_rect_t b[14];
        if(!ui_component_layout(ui,card,nodes,count,b))return;
        label=b[2];value=b[3];rule=b[4];ui_fill(ui,b[5]);
        s_layout(ui,b[7],4,3,NULL,UI_SPACE_4,keys);
        keys[12]=b[9];keys[13]=b[10];keys[14]=b[8];
        if(app->edit_sign)sign=b[11];
    }
    ui_label_box(ui,label,app->edit_label,UI_TYPE_CAPTION,UI_BOLD,false,false,false);
    draw_amount_value(app,value);
    ui_fill(ui,rule);
    if(app->edit_sign)
        key_button(app,sign,app->edit_text[0]=='-'?"+":"-",FLUX_ACT_KP_SIGN,0U,false,false);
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
    const ui_rect_t card=ui_rect(UI_SPACE_8,UI_SPACE_8,ui->width-2*UI_SPACE_8,ui->height-2*UI_SPACE_8);
    s_fill_white(ui,ui_rect(0,0,ui->width,ui->height));
    const int title_h=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int weekday_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_BOLD);
    ui_rect_t title,month_area,nav[4],weekday_area,grid,today_button,cancel;
    if(portrait){
        const ui_layout_node_t nodes[]={
            {.parent=-1,.vertical=true,.pad_x=UI_SPACE_4,.pad_y=UI_SPACE_8,.gap=UI_SPACE_6},
            {.parent=0,.height=title_h},
            {.parent=0,.height=80,.gap=UI_SPACE_4},
            {.parent=2},{.parent=2},
            {.parent=0,.height=title_h+UI_SPACE_8},
            {.parent=2},{.parent=2},
            {.parent=0,.height=weekday_h},
            {.parent=0},
            {.parent=0,.height=80,.gap=UI_SPACE_8},
            {.parent=10},{.parent=10}
        };
        ui_rect_t b[13];
        if(!ui_component_layout(ui,card,nodes,13,b))return;
        title=b[1];month_area=b[5];nav[0]=b[3];nav[1]=b[4];nav[2]=b[6];nav[3]=b[7];
        weekday_area=b[8];grid=b[9];today_button=b[11];cancel=b[12];
    }else{
        const ui_layout_node_t nodes[]={
            {.parent=-1,.gap=UI_SPACE_12},
            {.parent=0,.width=200,.vertical=true,.gap=UI_SPACE_6},
            {.parent=1,.height=title_h},
            {.parent=1,.height=64},
            {.parent=1,.height=80,.gap=UI_SPACE_4},
            {.parent=4},{.parent=4},
            {.parent=1,.height=80,.gap=UI_SPACE_4},
            {.parent=7},{.parent=7},
            {.parent=1},
            {.parent=1,.height=80},
            {.parent=1,.height=80},
            {.parent=0,.vertical=true,.gap=UI_SPACE_4},
            {.parent=13,.height=weekday_h},
            {.parent=13}
        };
        ui_rect_t b[16];
        if(!ui_component_layout(ui,card,nodes,16,b))return;
        title=b[2];month_area=b[3];nav[0]=b[5];nav[1]=b[8];nav[2]=b[9];nav[3]=b[6];
        today_button=b[11];cancel=b[12];weekday_area=b[14];grid=b[15];
    }
    ui_label_box(ui,title,s_tr(app,portrait?STR_CHOOSE_DATE:STR_DATE),UI_TYPE_BODY_STRONG,UI_BOLD,false,true,false);
    key_button(app,nav[0],"<<",FLUX_ACT_DATE_PREV_YEAR,0U,false,false);
    ui_icon_button(ui,nav[1],UI_ICON_LEFT,false);s_hit(app,nav[1],FLUX_ACT_DATE_PREV_MONTH,0U);
    ui_icon_button(ui,nav[2],UI_ICON_RIGHT,false);s_hit(app,nav[2],FLUX_ACT_DATE_NEXT_MONTH,0U);
    key_button(app,nav[3],">>",FLUX_ACT_DATE_NEXT_YEAR,0U,false,false);
    char year[8],month[48];
    s_int_text(app->date_view.year,year,sizeof(year));
    s_join3(month,sizeof(month),flux_i18n_month_long(app->settings.lang,app->date_view.month)," ",year);
    ui_control_label(ui,month_area,month,UI_TYPE_BODY_STRONG,UI_BOLD,false);
    ui_rect_t weekdays[7],cells[42];
    s_layout(ui,weekday_area,1,7,NULL,UI_SPACE_2,weekdays);
    const flux_date_t first=flux_date_make(app->date_view.year,app->date_view.month,1);
    const int first_weekday=flux_date_weekday(first);
    const int days=flux_days_in_month(app->date_view.year,app->date_view.month);
    const int week_count=first_weekday+days>35?6:5;
    s_layout(ui,grid,week_count,7,NULL,UI_SPACE_2,cells);
    const char *en[]={"Sun","Mon","Tue","Wed","Thu","Fri","Sat"};
    const char *pt[]={"Dom","Seg","Ter","Qua","Qui","Sex","Sáb"};
    const char *en_short[]={"Su","Mo","Tu","We","Th","Fr","Sa"};
    const char *pt_short[]={"Do","Se","Te","Qa","Qi","Sx","Sá"};
    const bool portuguese=app->settings.lang==FLUX_LANG_PT;
    const char **names=portuguese?pt:en;
    bool compact_names=false;
    for(int weekday=0;weekday<7;++weekday)
        if(ui_text_width(ui,names[weekday],UI_TYPE_CAPTION,UI_BOLD)>weekdays[weekday].w)
            compact_names=true;
    if(compact_names)names=portuguese?pt_short:en_short;
    for(int weekday=0;weekday<7;++weekday)
        ui_label_box(ui,weekdays[weekday],names[weekday],UI_TYPE_CAPTION,UI_BOLD,false,true,false);
    for (int day = 1; day <= days; day++) {
        const int slot = first_weekday + day - 1;
        const int col = slot % 7;
        const int row = slot / 7;
        const ui_rect_t cell = cells[row*7+col];
        const flux_date_t date = flux_date_make(app->date_view.year,
                                                app->date_view.month, day);
        const bool selected = flux_date_same(date, app->date_value);
        const bool today = flux_date_same(date, app->today);
        char text[4];
        s_int_text(day, text, sizeof(text));
        if (selected) {
            ui_fill_round(ui, cell, UI_RADIUS);
            ui_label_box(ui,cell,text,UI_TYPE_BODY_STRONG,UI_BOLD,false,true,true);
        } else {
            if (today) {
                ui_frame_round(ui, cell, 8, 2);
            }
            ui_label_box(ui,cell,text,UI_TYPE_BODY_STRONG,today?UI_BOLD:UI_REGULAR,false,true,false);
        }
        s_hit(app, cell, FLUX_ACT_DATE_DAY, (uint16_t)day);
    }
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
    /* Reuse the normal optical header; back is the cancel action.
     * A full-width title is preferable to a second textual action. */
    ui_header(ui,title,true,false);
    s_hit(app,s_header_touch(ui,false),FLUX_ACT_PICK_CANCEL,0U);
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
    const int stride=UI_PICKER_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_PICKER_TOP,stride);
    const int pages = (app->picker_count + per_page - 1) / per_page;
    if (app->picker_page >= pages) app->picker_page = (uint8_t)(pages - 1);
    ui_rect_t rows[32];
    s_list_layout(ui,UI_PICKER_TOP,stride,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->picker_page * per_page + i;
        if (index >= app->picker_count) {
            break;
        }
        const flux_pick_option_t *option = &app->picker[index];
        const ui_rect_t row = rows[i];
        const bool selected=option->id==app->picker_selected;
        const bool has_sub=option->sub[0]!=0;
        ui_rect_t slots[3],head[2];
        s_row_layout(ui,row,has_sub?1:0,slots);
        if(selected){
            const int widths[]={0,32};
            s_tracks(ui,slots[0],false,0,UI_GAP,2,widths,head);
            s_cell_text(ui,head[0],option->label,UI_FONT_20,UI_BOLD,false);
            ui_icon(ui,UI_ICON_CHECK,head[1],false);
        }else s_cell_text(ui,slots[0],option->label,UI_FONT_20,UI_BOLD,false);
        if(has_sub) s_cell_text(ui,slots[1],option->sub,UI_FONT_12,UI_REGULAR,false);
        s_hit(app, row, FLUX_ACT_PICK_OPTION, option->id);
    }
    s_page_controls(app, app->picker_page, (uint8_t)pages, app->picker_count, per_page, FLUX_ACT_PICK_PREV,
                    FLUX_ACT_PICK_NEXT);
}

static void draw_confirm(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    modal_blocker(app);
    const ui_rect_t card = ui_dialog_rect(ui,640,ui->height>ui->width?320:288);
    s_fill_white(ui,ui_rect(0,0,ui->width,ui->height));
    ui_frame_round(ui, card, UI_RADIUS, UI_RULE);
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
    ui_dialog_geometry_t dialog;
    if(!ui_layout_confirmation(ui,card,title,&dialog))return;
    ui_control_label(ui,dialog.title,title,dialog.title_font,UI_BOLD,false);
    const ui_control_text_t message=ui_measure_control_text(ui,dialog.message,hint,UI_TYPE_BODY,UI_REGULAR);
    if(message.complete)ui_control_label(ui,dialog.message,hint,UI_TYPE_BODY,UI_REGULAR,false);
    else ui_text_wrap(ui,dialog.message,hint,UI_TYPE_BODY,UI_REGULAR,true);
    const ui_rect_t cancel=dialog.cancel,confirm=dialog.confirm;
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
        const ui_rect_t panel = ui_rect(0, 0, ui->width, 88);
        s_fill_white(ui,ui_rect(0,0,ui->width,ui->height));
        modal_blocker(app);
        ui_editor_geometry_t editor;
        if(ui_layout_editor(ui,ui_rect(UI_MARGIN,0,ui->width-2*UI_MARGIN,panel.h),true,&editor)){
            ui_label_box(ui,editor.label,app->edit_label,UI_TYPE_CAPTION,UI_BOLD,false,false,false);
            ui_editor_value(ui,editor.value,app->edit_text);
            ui_fill(ui,editor.rule);
            key_button(app,editor.action,s_tr(app,STR_DONE),FLUX_ACT_KB_DONE,0U,true,false);
        }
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

#include "app.h"

#include <stddef.h>
#include <stdint.h>

#include "dates.h"
#include "i18n.h"
#include "money.h"
#include "screen_util.h"

void flux_screens_modals_render(flux_app_t *app);

bool flux_clay_home(flux_app_t *app);

/* Recovery surface deliberately does not call Clay, including via header,
 * button or empty-state helpers. It is usable even if the arena fails.
 * Keep every Home destination and the complete balance when it fits. */
static void draw_home_recovery(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    const int margin=UI_SPACE_12;
    const int gap=UI_SPACE_8;
    const int width=ui->width-2*margin;
    const int title_h=ui_font_height(ui,UI_TYPE_TITLE,UI_BOLD);
    const int caption_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    char total[48],status[80],count[16];
    flux_money_format(flux_book_total_balance(&app->book),app->settings.lang,app->settings.currency,total,sizeof(total));
    if(app->reminder_count){
        s_int_text(app->reminder_count,count,sizeof(count));
        s_join3(status,sizeof(status),count," ",s_tr(app,STR_DUE_TODAY));
    }else flux_str_copy(status,sizeof(status),s_tr(app,STR_NOTHING_TODAY));
    ui_label_box(ui,ui_rect(margin,margin,width,title_h),"flux.",UI_TYPE_TITLE,UI_BOLD,false,false,false);
    int y=margin+title_h+gap;
    ui_label_box(ui,ui_rect(margin,y,width,caption_h),s_tr(app,STR_TOTAL_BALANCE),UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    y+=caption_h;
    const int money_h=ui_font_height(ui,UI_TYPE_HEADLINE,UI_BOLD);
    ui_label_box(ui,ui_rect(margin,y,width,money_h),total,UI_TYPE_HEADLINE,UI_BOLD,false,false,false);
    y+=money_h+gap;
    const int cols=ui->width>=240?2:1;
    const int rows=6/cols;
    const int h=(ui->height-margin-y-(rows-1)*gap)/rows;
    if(h<=0||width<=gap)return;
    const int cell_w=(width-(cols-1)*gap)/cols;
    const flux_str_t titles[]={STR_NEW_ENTRY,STR_TIMELINE,STR_BALANCE,STR_REMINDERS,STR_REGISTRATIONS,STR_SETTINGS};
    const flux_action_t actions[]={FLUX_ACT_HOME_NEW,FLUX_ACT_HOME_TIMELINE,FLUX_ACT_HOME_BALANCE,
        FLUX_ACT_HOME_REMINDERS,FLUX_ACT_HOME_REGISTRATIONS,FLUX_ACT_HOME_SETTINGS};
    for(int i=0;i<6;++i){
        const ui_rect_t cell=ui_rect(margin+(i%cols)*(cell_w+gap),y+(i/cols)*(h+gap),cell_w,h);
        const bool primary=i==0;
        if(primary)ui_fill_round(ui,cell,UI_RADIUS);
        else ui_frame_round(ui,cell,UI_RADIUS,UI_RULE);
        const ui_rect_t label=ui_rect(cell.x+UI_SPACE_4,cell.y+UI_SPACE_2,cell.w-UI_SPACE_8,cell.h-UI_SPACE_4);
        if(i==3&&label.h>=2*caption_h+UI_SPACE_4){
            const int upper=label.h-caption_h-UI_SPACE_4;
            ui_control_label(ui,ui_rect(label.x,label.y,label.w,upper),s_tr(app,titles[i]),UI_TYPE_BODY_STRONG,UI_BOLD,false);
            ui_label_box(ui,ui_rect(label.x,label.y+upper,label.w,caption_h),status,UI_TYPE_CAPTION,UI_REGULAR,false,true,false);
        }else ui_control_label(ui,label,s_tr(app,titles[i]),UI_TYPE_BODY_STRONG,UI_BOLD,primary);
        s_hit(app,cell,actions[i],0U);
    }
}

static void draw_home(flux_app_t *app)
{
    const int previous_hits=app->hit_count;
    if (!flux_clay_home(app) || app->hit_error) {
        ++app->ui.clay_fallbacks;
        app->hit_count=previous_hits;
        app->hit_error=false;
        ui_clear(&app->ui);
        draw_home_recovery(app);
    } else ++app->ui.clay_layouts;
}

static void registration_card(flux_app_t *app,ui_rect_t rect,ui_icon_t icon,
                              const char *title,const char *hint,flux_action_t action)
{
    ui_t *ui=&app->ui;
    const int text_w=rect.w-40-24-2*UI_SPACE_12;
    const ui_control_text_t title_fit=ui_measure_control_text(ui,ui_rect(0,0,text_w,80),title,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int title_h=title_fit.height;
    const int hint_h=2*ui_font_metrics(ui,UI_TYPE_CAPTION,UI_REGULAR).line_height;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_6},
        {.parent=0,.gap=UI_SPACE_12,.center_y=true},
        {.parent=1,.width=40,.height=40},
        {.parent=1,.height=title_h+hint_h+UI_SPACE_4,.vertical=true,.gap=UI_SPACE_4},
        {.parent=3,.height=title_h},
        {.parent=3,.height=hint_h},
        {.parent=1,.width=24,.height=24},
        {.parent=0,.height=UI_RULE}
    };
    ui_rect_t b[8];
    if(!ui_component_layout(ui,rect,nodes,8,b))return;
    ui_icon(ui,icon,b[2],false);
    ui_control_label_left(ui,b[4],title,title_fit.font,UI_BOLD,false);
    ui_text_wrap(ui,b[5],hint,UI_TYPE_CAPTION,UI_REGULAR,false);
    ui_icon(ui,UI_ICON_RIGHT,b[6],false);
    ui_fill(ui,b[7]);
    s_hit(app,b[0],action,0U);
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

static void draw_settings(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTINGS), true);
    ui_rect_t sections[4];
    const bool portrait=ui->height>ui->width;
    const ui_rect_t area=ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_12,ui->width-2*UI_MARGIN,ui->height-UI_HEADER_H-UI_SPACE_24);
    if(portrait){
        const int heights[]={208,208,208,0};
        s_layout(ui,area,4,1,heights,UI_SPACE_12,sections);
    }else{
        const int version_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR)+UI_SPACE_4;
        const int keyboard_h=156;
        const int top_h=area.h-keyboard_h-version_h-2*UI_SPACE_4;
        const ui_layout_node_t nodes[]={
            {.parent=-1,.vertical=true,.gap=UI_SPACE_4},
            {.parent=0,.height=top_h,.gap=UI_SPACE_24},
            {.parent=1},
            {.parent=1},
            {.parent=0,.height=keyboard_h},
            {.parent=0,.height=version_h}
        };
        ui_rect_t boxes[6];
        if(!ui_component_layout(ui,area,nodes,6,boxes))return;
        sections[0]=boxes[2];sections[1]=boxes[3];sections[2]=boxes[4];sections[3]=boxes[5];
    }
    const ui_segment_geometry_t language = ui_settings_section(ui,sections[0],
        s_tr(app, STR_LANGUAGE), s_tr(app, STR_LANG_HINT),
        "EN-US", "PT-BR", app->settings.lang == FLUX_LANG_PT ? 1 : 0);
    s_hit(app,language.hit[0],FLUX_ACT_LANG_EN,0U);
    s_hit(app,language.hit[1],FLUX_ACT_LANG_PT,0U);

    const ui_segment_geometry_t currency = ui_settings_section(ui,sections[1],
        s_tr(app, STR_CURRENCY), s_tr(app, STR_CURRENCY_HINT),
        "$", "R$", app->settings.currency == FLUX_CURRENCY_REAL ? 1 : 0);
    s_hit(app,currency.hit[0],FLUX_ACT_CUR_DOLLAR,0U);
    s_hit(app,currency.hit[1],FLUX_ACT_CUR_REAL,0U);

    const ui_segment_geometry_t keyboard = ui_settings_section(ui,sections[2],
        s_tr(app, STR_FLUX_KEYBOARD), s_tr(app, STR_FLUX_KEYBOARD_HINT),
        s_tr(app, STR_OFF), s_tr(app, STR_ON), app->settings.flux_keyboard ? 1 : 0);
    s_hit(app,keyboard.hit[0],FLUX_ACT_FLUX_KB_OFF,0U);
    s_hit(app,keyboard.hit[1],FLUX_ACT_FLUX_KB_ON,0U);

    char version[64];
    s_join3(version, sizeof(version), s_tr(app, STR_VERSION), " ", FLUX_VERSION);
    ui_label_box(ui,sections[3],version,UI_TYPE_CAPTION,UI_REGULAR,false,true,false);
}

static void draw_list_empty(flux_app_t *app, ui_icon_t icon, const char *title,
                            const char *hint, const char *cta, flux_action_t action)
{
    s_empty_state(app, icon, title, hint, cta, action);
}

static bool account_row(flux_app_t *app,ui_rect_t row,const flux_account_t *account)
{
    ui_t *ui=&app->ui;
    const bool portrait=ui->height>ui->width;
    char balance[48],detail[96];
    s_money_text(app,flux_book_account_balance(&app->book,account->id),false,balance,sizeof(balance));
    s_join3(detail,sizeof(detail),account->bank," · ",account->owner);
    const int meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    ui_font_t font=portrait?UI_TYPE_HEADLINE:UI_TYPE_TITLE;
    const int amount_limit=portrait?row.w:row.w/2;
    while(font>UI_TYPE_CAPTION&&ui_text_width(ui,balance,font,UI_BOLD)>amount_limit)
        font=(ui_font_t)(font-1);
    const int amount_w=ui_text_width(ui,balance,font,UI_BOLD);
    ui_layout_node_t n[8]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_4,.pad_y=portrait&&ui->scale==1?UI_SPACE_4:0},
        {.parent=0,.gap=UI_SPACE_8},
        {.parent=1},
        {.parent=1,.width=amount_w},
    };
    int count=4,bank_id,owner_id=-1,rule_id;
    if(portrait){
        /* Give the full line to the account name; avoid fighting the value. */
        n[1]=(ui_layout_node_t){.parent=0,.vertical=true,.gap=UI_SPACE_2};
        n[2].height=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
        n[3]=(ui_layout_node_t){.parent=1};
        bank_id=count++;n[bank_id]=(ui_layout_node_t){.parent=0,.height=meta};
        owner_id=count++;n[owner_id]=(ui_layout_node_t){.parent=0,.height=meta};
    }else{
        bank_id=count++;n[bank_id]=(ui_layout_node_t){.parent=0,.height=meta};
    }
    rule_id=count++;n[rule_id]=(ui_layout_node_t){.parent=0,.height=UI_RULE};
    ui_rect_t b[8];
    if(!ui_component_layout(ui,row,n,count,b))return false;
    ui_label_box(ui,b[2],account->name,UI_TYPE_BODY_STRONG,UI_BOLD,false,false,false);
    ui_label_box(ui,b[3],balance,font,UI_BOLD,true,false,false);
    ui_label_box(ui,b[bank_id],portrait?account->bank:detail,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    if(owner_id>=0)ui_label_box(ui,b[owner_id],account->owner,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    ui_fill(ui,b[rule_id]);
    return true;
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
    const int stride=UI_ACCOUNT_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_LIST_TOP,stride);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_LIST_TOP,stride,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        if(!account_row(app,row,account))continue;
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
    const int per_page = ui_page_capacity(ui->height,UI_LIST_TOP,UI_ENTRY_STRIDE);
    const int pages = (app->book.entry_count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_LIST_TOP,UI_ENTRY_STRIDE,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->list_page * per_page + i;
        if (index >= (int)app->book.entry_count) {
            break;
        }
        const flux_entry_t *entry = &app->book.entries[index];
        const ui_rect_t row = rows[i];
        ui_rect_t slots[3],head[2];
        s_row_layout(ui,row,1,slots);
        const char *flow=flux_i18n_flow(app->settings.lang,(flux_flow_t)entry->flow);
        const int chip_w=ui_text_width(ui,flow,UI_FONT_12,UI_BOLD)+2*UI_CHIP_PAD;
        const int widths[]={0,chip_w};
        s_tracks(ui,slots[0],false,0,UI_GAP,2,widths,head);
        s_cell_text(ui,head[0],entry->name,UI_FONT_20,UI_BOLD,false);
        ui_chip(ui,head[1].x,head[1].y+(head[1].h-UI_CHIP_H)/2,flow,entry->flow==(uint8_t)FLUX_FLOW_IN);
        char amount[48];
        if(entry->has_amount) s_money_text(app,entry->amount_cents,false,amount,sizeof(amount));
        else flux_str_copy(amount,sizeof(amount),s_tr(app,STR_NO_AMOUNT));
        s_cell_text(ui,slots[1],amount,UI_FONT_12,UI_REGULAR,false);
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
    const bool portrait=ui->height>ui->width;
    const int stride=UI_RULES_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_LIST_TOP,stride);
    const int pages = (count + per_page - 1) / per_page;
    if (app->list_page >= pages) {
        app->list_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_LIST_TOP,stride,per_page,rows);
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
        char days[64];
        flux_i18n_days_summary(app->settings.lang, rule->days, days, sizeof(days));
        char line[160];
        if (flux_str_same(days, flux_i18n(app->settings.lang, STR_EVERY_DAY))) {
            flux_str_copy(line, sizeof(line), days);
        } else {
            s_join3(line, sizeof(line), flux_i18n(app->settings.lang, STR_DAY), " ", days);
            if(!portrait)
                s_join3(line + flux_str_len(line),sizeof(line)-flux_str_len(line)," · ",
                        s_tr(app,STR_EACH_MONTH),"");
            if (rule->shift_business_day && !portrait) {
                s_join3(line + flux_str_len(line), sizeof(line) - flux_str_len(line),
                        " · ", flux_i18n(app->settings.lang,
                        flow == FLUX_FLOW_IN ? STR_SHIFT_IN_SHORT :
                        STR_SHIFT_OUT_SHORT), "");
            }
        }
        const char *shift=s_tr(app,flow==FLUX_FLOW_IN?STR_SHIFT_IN_SHORT:STR_SHIFT_OUT_SHORT);
        bool separate_shift=portrait&&rule->shift_business_day;
        if(separate_shift){
            char combined[160];
            s_join3(combined,sizeof(combined),line," · ",shift);
            if(ui_text_width(ui,combined,UI_TYPE_CAPTION,UI_REGULAR)<=row.w-2*UI_SPACE_12){
                flux_str_copy(line,sizeof(line),combined);
                separate_shift=false;
            }
        }
        ui_rect_t slots[6],head[2];
        if(portrait){
            const int meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
            const int title_h=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
            const ui_layout_node_t n[]={
                {.parent=-1,.vertical=true,.gap=UI_SPACE_4,.pad_y=UI_SPACE_4},
                {.parent=0,.vertical=true,.pad_x=UI_SPACE_12,.gap=UI_SPACE_2},
                {.parent=1,.height=title_h},
                {.parent=1},
                {.parent=1,.height=meta},
                {.parent=1,.height=meta},
                {.parent=1,.height=meta},
                {.parent=0,.height=UI_RULE}
            };
            ui_layout_node_t nodes[8];
            for(int k=0;k<8;++k)nodes[k]=n[k];
            const int used=separate_shift?8:7;
            if(!separate_shift)nodes[6]=nodes[7];
            ui_rect_t b[8];
            if(!ui_component_layout(ui,row,nodes,used,b))continue;
            for(int k=2;k<used;++k)slots[k-2]=b[k];
            ui_fill(ui,b[used-1]);
        }else s_row_layout(ui,row,2,slots);
        char amount[48];
        if(entry->has_amount) s_money_text(app,entry->amount_cents,false,amount,sizeof(amount));
        else flux_str_copy(amount,sizeof(amount),s_tr(app,STR_NO_AMOUNT));
        if(portrait){
            s_cell_text(ui,slots[0],entry->name,UI_FONT_20,UI_BOLD,false);
            s_cell_text(ui,slots[1],amount,entry->has_amount?UI_TYPE_HEADLINE:UI_TYPE_CAPTION,UI_BOLD,true);
        }else{
            ui_font_t font=UI_FONT_20;
            while(font>UI_FONT_12 && (ui_text_width(ui,amount,font,UI_BOLD)>slots[0].w/2 ||
                  ui_font_height(ui,font,UI_BOLD)>slots[0].h))font=(ui_font_t)(font-1);
            const int widths[]={0,ui_text_width(ui,amount,font,UI_BOLD)};
            s_tracks(ui,slots[0],false,0,UI_GAP,2,widths,head);
            s_cell_text(ui,head[0],entry->name,UI_FONT_20,UI_BOLD,false);
            s_cell_text(ui,head[1],amount,font,UI_BOLD,true);
        }
        const flux_account_t *account = flux_book_account_const(&app->book,
                                                                rule->account_id);
        s_cell_text(ui,slots[portrait?2:1],line,UI_TYPE_CAPTION,UI_REGULAR,false);
        if(separate_shift)
            s_cell_text(ui,slots[3],shift,
                        UI_TYPE_CAPTION,UI_REGULAR,false);
        s_cell_text(ui,slots[portrait?(separate_shift?4:3):2],account?account->name:s_tr(app,STR_AT_CONFIRMATION),
                    UI_TYPE_CAPTION,UI_REGULAR,false);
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

/* A single outer form tree owns the body and pinned primary action. */
static bool form_layout(ui_t *ui,const int *heights,int count,int gap,
                        ui_rect_t *fields,ui_rect_t *save)
{
    if(count<1||count>8)return false;
    ui_layout_node_t nodes[12]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_12},
        {.parent=0,.vertical=true,.gap=gap},
        {.parent=0,.height=ui->height>ui->width?UI_TOUCH_PREFERRED:UI_CONTROL_H}
    };
    const bool portrait=ui->height>ui->width;
    for(int i=0;i<count;++i)nodes[3+i]=(ui_layout_node_t){.parent=1,.height=heights[i]>0?heights[i]:portrait?100:0};
    /* Keep consistent field rhythm in portrait; surplus space is below
     * the content rather than between the value and its separator. */
    int used=count+3;
    if(portrait)nodes[used++]=(ui_layout_node_t){.parent=1};
    ui_rect_t b[12];
    if(!ui_component_layout(ui,ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_8,
             ui->width-2*UI_MARGIN,ui->height-UI_HEADER_H-UI_SPACE_8-UI_MARGIN),
             nodes,used,b))return false;
    for(int i=0;i<count;++i)fields[i]=b[i+3];
    *save=b[2];return true;
}

static void form_save(flux_app_t *app,ui_rect_t rect,const char *label,flux_action_t action)
{
    ui_button(&app->ui,rect,label,UI_BTN_PRIMARY);
    s_hit(app,rect,action,0U);
}

/* A clear affordance gets its own Clay leaf, so the formatted amount and
 * its hit target cannot extend underneath it. */
static void amount_field(flux_app_t *app,ui_rect_t rect,const char *label,
                         const char *value,bool placeholder,flux_field_t field,
                         bool clearable)
{
    if(!clearable){form_field(app,rect,label,value,placeholder,field);return;}
    ui_t *ui=&app->ui;
    const int side=rect.h<UI_TOUCH_PREFERRED?rect.h:UI_TOUCH_PREFERRED;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.gap=UI_SPACE_8,.center_y=true},
        {.parent=0},
        {.parent=0,.width=side,.height=side}
    };
    ui_rect_t b[3];
    if(!ui_component_layout(ui,rect,nodes,3,b))return;
    form_field(app,b[1],label,value,placeholder,field);
    ui_button(ui,b[2],"×",UI_BTN_SECONDARY);
    s_hit(app,b[2],FLUX_ACT_CLEAR_AMOUNT,0U);
}

/* Prominent transaction amount, with a dedicated label and value leaf.
 * The clear action does not consume or cover the value's text region. */
static void amount_hero(flux_app_t *app,ui_rect_t rect,const char *value,bool entered)
{
    ui_t *ui=&app->ui;
    const int label_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    const bool invalid=app->error_field==FLUX_FIELD_TXN_AMOUNT;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_4},
        {.parent=0,.height=label_h},
        {.parent=0,.gap=UI_SPACE_8,.center_y=true},
        {.parent=2},
        {.parent=0,.height=invalid?UI_RULE_STRONG:UI_RULE},
        {.parent=2,.width=UI_TOUCH_PREFERRED,.height=UI_HEADER_ACTION_SIZE}
    };
    ui_rect_t b[6];
    if(!ui_component_layout(ui,rect,nodes,entered?6:5,b))return;
    ui_label_box(ui,b[1],s_tr(app,STR_AMOUNT),UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    ui_label_box(ui,b[3],value,UI_TYPE_DISPLAY,entered?UI_BOLD:UI_REGULAR,false,false,false);
    ui_fill(ui,b[4]);
    /* One continuous target for the value and its label. A second column
     * contains the clear affordance, with no competing hit or dead gap. */
    const int edit_w=entered?b[3].w:rect.w;
    s_hit(app,ui_rect(rect.x,rect.y,edit_w,rect.h),FLUX_ACT_FIELD,FLUX_FIELD_TXN_AMOUNT);
    if(entered){
        ui_button(ui,b[5],"×",UI_BTN_SECONDARY);
        s_hit(app,ui_rect(b[5].x,rect.y,b[5].w,rect.h),FLUX_ACT_CLEAR_AMOUNT,0U);
    }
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
    ui_rect_t fields[4],save;
    const bool portrait=ui->height>ui->width;
    const int heights[]={0,0,0,0};
    if(!form_layout(ui,heights,4,portrait?UI_SPACE_16:UI_SPACE_4,fields,&save))return;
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
    form_save(app,save,s_tr(app,STR_SAVE),FLUX_ACT_SAVE_ACCOUNT);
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
    ui_rect_t fields[5],save;
    const bool portrait=ui->height>ui->width;
    const int width=ui->width-2*UI_MARGIN;
    const int line_h=ui_font_metrics(ui,UI_TYPE_CAPTION,UI_REGULAR).line_height;
    const int locked_h=ui_font_metrics(ui,UI_TYPE_CAPTION,UI_BOLD).line_height;
    const int hint_h=line_h*(ui_text_width(ui,s_tr(app,STR_ENTRY_AMOUNT_HINT),UI_TYPE_CAPTION,UI_REGULAR)>width?2:1);
    const int locked=locked_h*(ui_text_width(ui,s_tr(app,STR_TYPE_LOCKED),UI_TYPE_CAPTION,UI_BOLD)>width?2:1);
    const int heights[]={editing?68:UI_CONTROL_H,0,0,editing?locked:hint_h,hint_h};
    if(!form_layout(ui,heights,editing?5:4,portrait?UI_SPACE_12:UI_SPACE_4,fields,&save))return;
    if (editing) {
        const ui_rect_t type = fields[0];
        ui_field(ui, type, flux_i18n(app->settings.lang, STR_FLOW),
                 flux_i18n_flow(app->settings.lang, (flux_flow_t)app->entry_form.flow),
                 false, false, false);
    } else {
        const ui_rect_t type = fields[0];
        s_segment(app,type,s_tr(app,STR_INCOME),s_tr(app,STR_EXPENSE),
                  app->entry_form.flow==(uint8_t)FLUX_FLOW_IN?0:1,
                  FLUX_ACT_SEG_IN,FLUX_ACT_SEG_OUT);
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
    amount_field(app,amount_rect,s_tr(app,STR_ENTRY_AMOUNT_OPT),amount,
                 !app->entry_form.has_amount,FLUX_FIELD_ENTRY_AMOUNT,app->entry_form.has_amount);
    if(editing)ui_text_wrap(ui,fields[3],s_tr(app,STR_TYPE_LOCKED),UI_TYPE_CAPTION,UI_BOLD,false);
    ui_text_wrap(ui,fields[editing?4:3],s_tr(app,STR_ENTRY_AMOUNT_HINT),UI_TYPE_CAPTION,UI_REGULAR,false);
    form_save(app,save,s_tr(app,STR_SAVE),FLUX_ACT_SAVE_ENTRY);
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

static void draw_day_stepper(flux_app_t *app,ui_rect_t area)
{
    ui_t *ui=&app->ui;
    ui_stepper_geometry_t g;
    if(!ui_layout_stepper(ui,area,&g))return;
    ui_button(ui,g.minus,"-",UI_BTN_SECONDARY);
    ui_button(ui,g.plus,"+",UI_BTN_SECONDARY);
    s_hit(app,g.minus,FLUX_ACT_DAY_DEC,0U);
    s_hit(app,g.plus,FLUX_ACT_DAY_INC,0U);
    char text[4];
    s_int_text(rule_day(&app->rule_form),text,sizeof(text));
    ui_label_box(ui,g.value,text,UI_TYPE_HEADLINE,UI_BOLD,false,true,false);
    ui_fill(ui,g.rule);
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
    ui_rect_t fields[5],save;
    const bool portrait=ui->height>ui->width;
    const int label_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    const int step_h=portrait?UI_TOUCH_PREFERRED:UI_CONTROL_H;
    const int heights[]={0,label_h+UI_SPACE_4+step_h,portrait?64:28,portrait?80:36,0};
    if(!form_layout(ui,heights,5,portrait?UI_SPACE_12:UI_SPACE_2,fields,&save))return;
    const flux_entry_t *entry = flux_book_entry_const(&app->book,
                                                      app->rule_form.entry_id);
    const ui_rect_t entry_rect = fields[0];
    ui_field(ui, entry_rect, flux_i18n(app->settings.lang, STR_RULE_ENTRY),
             entry != NULL ? entry->name : flux_i18n(app->settings.lang, STR_CHOOSE_ENTRY),
             entry == NULL, false, app->error_field == FLUX_FIELD_ENTRY_NAME);
    s_hit(app, entry_rect, FLUX_ACT_PICK_ENTRY_RULE, 0U);
    ui_rect_t day[2];
    const int day_sizes[]={label_h,step_h};
    s_tracks(ui,fields[1],true,0,UI_SPACE_4,2,day_sizes,day);
    ui_label_box(ui,day[0],s_tr(app,STR_RULE_DAYS),UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    draw_day_stepper(app,day[1]);
    ui_text_wrap(ui,fields[2],s_tr(app,STR_BUSINESS_DAY_HINT),UI_FONT_12,UI_REGULAR,false);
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
    form_save(app,save,s_tr(app,STR_SAVE),FLUX_ACT_SAVE_RULE);
}

bool flux_clay_txn_layout(flux_app_t *app, ui_rect_t *rects);

static void draw_new_txn(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_NEW_ENTRY), true);
    ui_rect_t slots[9];
    if(!flux_clay_txn_layout(app,slots))return;
    const ui_rect_t flow=slots[0];
    s_segment(app,flow,s_tr(app,STR_INCOME),s_tr(app,STR_EXPENSE),
              app->txn_form.flow==(uint8_t)FLUX_FLOW_IN?0:1,
              FLUX_ACT_SEG_IN,FLUX_ACT_SEG_OUT);
    const ui_rect_t source = slots[1];
    s_segment(app,source,s_tr(app,STR_TXN_KNOWN),s_tr(app,STR_ONE_OFF),
              app->txn_form.known?0:1,FLUX_ACT_SEG_KNOWN,FLUX_ACT_SEG_ONE_OFF);

    const ui_rect_t name_rect = slots[2];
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
    form_field(app,slots[3],s_tr(app,STR_DATE),date,false,FLUX_FIELD_TXN_DATE);
    char amount[48];
    if (app->txn_form.amount_text[0] != '\0') {
        s_money_text(app, app->txn_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = slots[4];
    const bool entered=amount[0]!=0;
    if(!entered)s_money_text(app,0,false,amount,sizeof(amount));
    amount_hero(app,amount_rect,amount,entered);
    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->txn_form.account_id);
    const ui_rect_t account_rect = slots[5];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_CHOOSE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_TXN_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    const ui_rect_t settled_rect = slots[6];
    ui_checkbox(ui, settled_rect,
                flux_i18n(app->settings.lang,
                          app->txn_form.flow == (uint8_t)FLUX_FLOW_IN ?
                          STR_ALREADY_RECEIVED : STR_ALREADY_PAID),
                app->txn_form.settled);
    s_hit(app, settled_rect, FLUX_ACT_CHK_SETTLED, 0U);
    form_save(app,slots[7],s_tr(app,STR_SAVE_TXN),FLUX_ACT_SAVE_TXN);
    if(app->book.account_count==0U)
        ui_text_wrap(ui,slots[8],s_tr(app,STR_NEED_ACCOUNT),UI_TYPE_CAPTION,UI_BOLD,false);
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
    const int stride=UI_TIMELINE_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_TIMELINE_TOP,stride);
    const int pages = (app->book.txn_count + per_page - 1) / per_page;
    if (app->timeline_page >= pages) {
        app->timeline_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_TIMELINE_TOP,stride,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->timeline_page * per_page + i;
        if (index >= (int)app->book.txn_count) {
            break;
        }
        const flux_txn_t *txn = &app->book.txns[index];
        const ui_rect_t row = rows[i];
        char day[8],amount[48],detail[96];
        s_int_text(txn->date.day,day,sizeof(day));
        s_money_text(app,txn->flow==(uint8_t)FLUX_FLOW_IN?txn->amount_cents:-txn->amount_cents,
                     true,amount,sizeof(amount));
        const char *status=txn->settled?s_tr(app,txn->flow==(uint8_t)FLUX_FLOW_IN?STR_RECEIVED:STR_PAID):
                            s_tr(app,STR_PENDING);
        const flux_account_t *account=flux_book_account_const(&app->book,txn->account_id);
        const char *account_name=account?account->name:s_tr(app,STR_NO_ACCOUNT);
        const char *kind=txn->rule_id?s_tr(app,STR_RECURRING):flux_i18n_flow(app->settings.lang,(flux_flow_t)txn->flow);
        s_join3(detail,sizeof(detail),account_name," · ",kind);
        const int meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
        const int bold_meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_BOLD);
        const int caption_h=meta>bold_meta?meta:bold_meta;
        const int date_w=portrait?64:88;
        const ui_font_t date_font=portrait?UI_TYPE_HEADLINE:UI_TYPE_TITLE;
        const int content_w=row.w-date_w-UI_RULE-2*UI_SPACE_8;
        const ui_font_t money_font=amount_font_for(ui,amount,portrait?content_w:content_w/2,UI_TYPE_HEADLINE);
        const int money_w=ui_text_width(ui,amount,money_font,UI_BOLD);
        const ui_weight_t status_weight=txn->settled?UI_REGULAR:UI_BOLD;
        const int status_w=ui_text_width(ui,status,UI_TYPE_CAPTION,status_weight);
        ui_layout_node_t n[16]={
            {.parent=-1,.vertical=true,.gap=UI_SPACE_4,.pad_y=portrait&&ui->scale==1?UI_SPACE_4:0},
            {.parent=0,.gap=UI_SPACE_8},
            {.parent=1,.width=date_w,.vertical=true,.gap=UI_SPACE_2,.center_y=true},
            {.parent=2,.height=ui_font_height(ui,date_font,UI_BOLD)},
            {.parent=2,.height=bold_meta},
            {.parent=1,.width=UI_RULE},
            {.parent=1,.vertical=true,.gap=UI_SPACE_4},
            {.parent=0,.height=UI_RULE},
        };
        int count=8,name_id,money_id,account_id,status_id,kind_id=-1;
        if(portrait){
            name_id=count++;n[name_id]=(ui_layout_node_t){.parent=6,.height=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD)};
            money_id=count++;n[money_id]=(ui_layout_node_t){.parent=6};
            account_id=count++;n[account_id]=(ui_layout_node_t){.parent=6,.height=caption_h};
            const int foot=count++;n[foot]=(ui_layout_node_t){.parent=6,.height=caption_h,.gap=UI_SPACE_8};
            kind_id=count++;n[kind_id]=(ui_layout_node_t){.parent=foot};
            status_id=count++;n[status_id]=(ui_layout_node_t){.parent=foot,.width=status_w};
        }else{
            const int head=count++;n[head]=(ui_layout_node_t){.parent=6,.gap=UI_GAP};
            name_id=count++;n[name_id]=(ui_layout_node_t){.parent=head};
            money_id=count++;n[money_id]=(ui_layout_node_t){.parent=head,.width=money_w};
            const int foot=count++;n[foot]=(ui_layout_node_t){.parent=6,.height=caption_h,.gap=UI_SPACE_8};
            account_id=count++;n[account_id]=(ui_layout_node_t){.parent=foot};
            status_id=count++;n[status_id]=(ui_layout_node_t){.parent=foot,.width=status_w};
        }
        ui_rect_t b[16];
        if(!ui_component_layout(ui,row,n,count,b))continue;
        ui_label_box(ui,b[3],day,date_font,UI_BOLD,false,true,false);
        ui_label_box(ui,b[4],flux_i18n_month_short(app->settings.lang,txn->date.month),
                     UI_TYPE_CAPTION,UI_BOLD,false,true,false);
        /* The date column uses whitespace instead of a competing vertical rule. */
        ui_label_box(ui,b[name_id],txn->name,UI_TYPE_BODY_STRONG,UI_BOLD,false,false,false);
        ui_label_box(ui,b[money_id],amount,money_font,UI_BOLD,true,false,false);
        ui_label_box(ui,b[account_id],portrait?account_name:detail,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        if(portrait)ui_label_box(ui,b[kind_id],kind,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        ui_label_box(ui,b[status_id],status,UI_TYPE_CAPTION,status_weight,true,false,false);
        ui_fill(ui,b[7]);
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
    const ui_rect_t total_card=ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_12,
                                     ui->width-2*UI_MARGIN,110);
    char total[48],count[16],count_line[48];
    s_money_text(app,flux_book_total_balance(&app->book),false,total,sizeof(total));
    s_int_text(app->book.account_count,count,sizeof(count));
    s_join3(count_line,sizeof(count_line),count," ",s_tr(app,
        app->book.account_count==1U?STR_ACCOUNT_ONE:STR_ACCOUNT_COUNT));
    const int count_w=ui_text_width(ui,count_line,UI_TYPE_CAPTION,UI_BOLD);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_6},
        {.parent=0,.height=ui_font_height(ui,UI_TYPE_BODY,UI_REGULAR),.gap=UI_GAP,.center_y=true},
        {.parent=1},
        {.parent=1,.width=count_w},
        {.parent=0},
        {.parent=0,.height=UI_RULE}
    };
    ui_rect_t hero[6];
    if(!ui_component_layout(ui,total_card,nodes,6,hero))return;
    ui_label_box(ui,hero[2],s_tr(app,STR_TOTAL_BALANCE),UI_TYPE_BODY,UI_REGULAR,false,false,false);
    ui_label_box(ui,hero[3],count_line,UI_TYPE_CAPTION,UI_BOLD,true,false,false);
    ui_label_box(ui,hero[4],total,UI_TYPE_DISPLAY,UI_BOLD,false,false,false);
    ui_fill(ui,hero[5]);
    const int stride=UI_ACCOUNT_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_BALANCE_TOP,stride);
    const int pages = (app->book.account_count + per_page - 1) / per_page;
    if (app->balance_page >= pages) {
        app->balance_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_BALANCE_TOP,stride,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->balance_page * per_page + i;
        if (index >= (int)app->book.account_count) {
            break;
        }
        const flux_account_t *account = &app->book.accounts[index];
        const ui_rect_t row = rows[i];
        if(!account_row(app,row,account))continue;
    }
    s_page_controls(app, app->balance_page, (uint8_t)pages, app->book.account_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
    if (pages <= 1) {
        const bool portrait=ui->height>ui->width;
        ui_text_wrap(ui,ui_rect(UI_MARGIN,ui->height-(portrait?76:38),ui->width-2*UI_MARGIN,
                                portrait?72:30),s_tr(app,STR_BALANCE_HINT),UI_FONT_12,UI_REGULAR,true);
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
    ui_label_box(ui,ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_4,ui->width-2*UI_MARGIN,36),
                 summary,UI_TYPE_HEADLINE,UI_BOLD,false,false,false);
    const bool portrait=ui->height>ui->width;
    const int stride=UI_REMINDERS_STRIDE(ui->width,ui->height);
    const int per_page=ui_page_capacity(ui->height,UI_REMINDERS_TOP,stride);
    const int pages = (app->reminder_count + per_page - 1) / per_page;
    if (app->reminder_page >= pages) {
        app->reminder_page = (uint8_t)(pages - 1);
    }
    ui_rect_t rows[32];
    s_list_layout(ui,UI_REMINDERS_TOP,stride,per_page,rows);
    for (int i = 0; i < per_page; i++) {
        const int index = (int)app->reminder_page * per_page + i;
        if (index >= app->reminder_count) {
            break;
        }
        const flux_reminder_t *reminder = &app->reminders[index];
        const ui_rect_t row = rows[i];
        char amount[48]={0},detail[96];
        if(reminder->has_amount)
            s_money_text(app,reminder->flow==(uint8_t)FLUX_FLOW_IN?
                         reminder->amount_cents:-reminder->amount_cents,true,amount,sizeof(amount));
        const flux_account_t *account=flux_book_account_const(&app->book,reminder->account_id);
        s_join3(detail,sizeof(detail),account?account->name:s_tr(app,STR_AT_CONFIRMATION),
                " · ",reminder->shift_business_day?s_tr(app,reminder->flow==(uint8_t)FLUX_FLOW_IN?
                STR_SHIFT_IN_SHORT:STR_SHIFT_OUT_SHORT):flux_i18n_flow(app->settings.lang,(flux_flow_t)reminder->flow));
        const int meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
        const ui_font_t font=amount_font_for(ui,amount,row.w/2,UI_TYPE_BODY_STRONG);
        const int amount_w=ui_text_width(ui,amount,font,UI_BOLD);
        const char *account_name=account?account->name:s_tr(app,STR_AT_CONFIRMATION);
        const char *kind=reminder->shift_business_day?s_tr(app,reminder->flow==(uint8_t)FLUX_FLOW_IN?
                STR_SHIFT_IN_SHORT:STR_SHIFT_OUT_SHORT):flux_i18n_flow(app->settings.lang,(flux_flow_t)reminder->flow);
        ui_layout_node_t n[10]={
            {.parent=-1,.vertical=true,.gap=UI_SPACE_4},
            {.parent=0,.gap=UI_SPACE_4,.center_y=true},
            {.parent=1},
        };
        int count=3,amount_id=-1,detail_id,kind_id=-1,button_id,rule_id;
        if(reminder->has_amount){
            amount_id=count++;
            n[amount_id]=(ui_layout_node_t){.parent=1,.width=amount_w};
        }
        if(portrait){
            detail_id=count++;
            n[detail_id]=(ui_layout_node_t){.parent=0,.height=meta};
            kind_id=count++;
            n[kind_id]=(ui_layout_node_t){.parent=0,.height=meta};
            button_id=count++;
            n[button_id]=(ui_layout_node_t){.parent=0,.height=80};
        }else{
            const int foot=count++;
            n[foot]=(ui_layout_node_t){.parent=0,.height=48,.gap=UI_GAP,.center_y=true};
            detail_id=count++;
            n[detail_id]=(ui_layout_node_t){.parent=foot};
            button_id=count++;
            n[button_id]=(ui_layout_node_t){.parent=foot,.width=184};
        }
        rule_id=count++;
        n[rule_id]=(ui_layout_node_t){.parent=0,.height=UI_RULE};
        ui_rect_t b[10];
        if(!ui_component_layout(ui,row,n,count,b))continue;
        ui_label_box(ui,b[2],reminder->name,UI_TYPE_BODY_STRONG,UI_BOLD,false,false,false);
        if(amount_id>=0)ui_label_box(ui,b[amount_id],amount,font,UI_BOLD,true,false,false);
        ui_label_box(ui,b[detail_id],portrait?account_name:detail,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        if(kind_id>=0)ui_label_box(ui,b[kind_id],kind,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        /* Opening settlement is not itself a payment confirmation. Keep
         * the commit action visually dominant on the subsequent screen. */
        ui_button(ui,b[button_id],s_tr(app,STR_CONFIRM),UI_BTN_SECONDARY);
        ui_fill(ui,b[rule_id]);
        s_hit(app,row,FLUX_ACT_ROW_REMINDER,reminder->rule_id);
    }
    s_page_controls(app, app->reminder_page, (uint8_t)pages, app->reminder_count, per_page, FLUX_ACT_PAGE_PREV,
                    FLUX_ACT_PAGE_NEXT);
}

static void draw_txn_detail(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    s_header(app,s_tr(app,STR_TXN_DETAIL),true);
    const flux_txn_t *txn=flux_book_txn_const(&app->book,app->detail_txn_id);
    if(!txn)return;
    const bool portrait=ui->height>ui->width;
    const bool pending=txn->settled==0U;
    const char *flow=flux_i18n_flow(app->settings.lang,(flux_flow_t)txn->flow);
    const flux_account_t *account=flux_book_account_const(&app->book,txn->account_id);
    char amount[48],date[40],due[40];
    s_money_text(app,txn->flow==(uint8_t)FLUX_FLOW_IN?txn->amount_cents:-txn->amount_cents,
                 true,amount,sizeof(amount));
    flux_i18n_date_full(app->settings.lang,txn->date,date,sizeof(date));
    const char *labels[]={s_tr(app,STR_DATE),s_tr(app,STR_ACCOUNT),s_tr(app,STR_TXN_TYPE),
                          s_tr(app,STR_TXN_STATUS),s_tr(app,STR_TXN_OCCURRENCE)};
    const char *values[]={date,account?account->name:s_tr(app,STR_NO_ACCOUNT),flow,
        pending?s_tr(app,STR_PENDING):s_tr(app,txn->flow==(uint8_t)FLUX_FLOW_IN?STR_RECEIVED:STR_PAID),due};
    const int count=flux_date_is_zero(txn->occurrence)?4:5;
    if(count==5)flux_i18n_date_full(app->settings.lang,txn->occurrence,due,sizeof(due));
    /* Hero, metadata and footer are one screen tree. No blank occurrence row.
     * Landscape places the hero beside the metadata; portrait stacks them. */
    ui_layout_node_t n[26]={
        {.parent=-1,.vertical=true,.gap=UI_GAP},
        {.parent=0,.vertical=portrait,.gap=UI_SPACE_16},
        {.parent=1,.width=portrait?0:ui->width*2/5,.height=portrait?156:0,.vertical=true,.gap=UI_SPACE_8},
        {.parent=2,.height=portrait?80:88},
        {.parent=2,.height=40},
        {.parent=2,.height=UI_RULE_STRONG},
        {.parent=1,.vertical=true,.gap=UI_SPACE_4},
        {.parent=0,.height=portrait?UI_TOUCH_PREFERRED:UI_CONTROL_H,.gap=UI_GAP}
    };
    int used=8;
    const int mark=pending?used++:-1;
    if(pending)n[mark]=(ui_layout_node_t){.parent=7};
    const int remove=used++;
    n[remove]=(ui_layout_node_t){.parent=7};
    int rows[5],left[5],right[5];
    int label_w=0;
    for(int i=0;i<count;++i){
        const int w=ui_text_width(ui,labels[i],UI_TYPE_CAPTION,UI_REGULAR);
        if(w>label_w)label_w=w;
    }
    const int max_label=portrait?(ui->width-2*UI_MARGIN)/3:(ui->width*3/5-2*UI_MARGIN-UI_SPACE_16)/2;
    if(label_w>max_label)label_w=max_label;
    for(int i=0;i<count;++i){
        rows[i]=used++;left[i]=used++;right[i]=used++;
        n[rows[i]]=(ui_layout_node_t){.parent=6,.height=portrait?64:0,.gap=UI_SPACE_8,.center_y=true};
        n[left[i]]=(ui_layout_node_t){.parent=rows[i],.width=label_w};
        n[right[i]]=(ui_layout_node_t){.parent=rows[i]};
    }
    ui_rect_t b[26];
    /* 8 + 2 actions + 15 metadata nodes = 25 at most. */
    if(!ui_component_layout(ui,ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_12,ui->width-2*UI_MARGIN,
        ui->height-UI_HEADER_H-UI_SPACE_12-UI_MARGIN),n,used,b))return;
    ui_label_box(ui,b[3],amount,UI_TYPE_DISPLAY,UI_BOLD,false,false,false);
    ui_label_box(ui,b[4],txn->name,UI_TYPE_TITLE,UI_BOLD,false,false,false);
    ui_fill(ui,b[5]);
    for(int i=0;i<count;++i){
        ui_label_box(ui,b[left[i]],labels[i],UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        ui_label_box(ui,b[right[i]],values[i],UI_TYPE_BODY,UI_BOLD,true,false,false);
    }
    if(pending){
        form_save(app,b[mark],s_tr(app,txn->flow==(uint8_t)FLUX_FLOW_IN?STR_MARK_RECEIVED:STR_MARK_PAID),
                  FLUX_ACT_SETTLE_MARK);
    }
    ui_button(ui,b[remove],s_tr(app,STR_DELETE_TXN),UI_BTN_SECONDARY);
    s_hit(app,b[remove],FLUX_ACT_SETTLE_DELETE,0U);
}

static void draw_settle(flux_app_t *app)
{
    ui_t *ui = &app->ui;
    s_header(app, flux_i18n(app->settings.lang, STR_SETTLE_TITLE), true);
    ui_rect_t fields[4],confirm;
    const bool portrait=ui->height>ui->width;
    const int heights[]={portrait?112:84,0,0,portrait?64:32};
    if(!form_layout(ui,heights,4,portrait?UI_SPACE_12:UI_SPACE_4,fields,&confirm))return;
    const char *flow = flux_i18n_flow(app->settings.lang,
                                      (flux_flow_t)app->settle_form.flow);
    const int chip_w = ui_text_width(ui, flow, UI_FONT_12, UI_BOLD) + 2*UI_CHIP_PAD;
    ui_rect_t hero[2],head[2];
    const int hero_sizes[]={0,ui_font_height(ui,UI_TYPE_BODY,UI_REGULAR)};
    s_tracks(ui,fields[0],true,0,UI_SPACE_8,2,hero_sizes,hero);
    const int widths[]={0,chip_w};
    s_tracks(ui,hero[0],false,0,UI_GAP,2,widths,head);
    ui_label_box(ui,head[0],app->settle_form.name,UI_TYPE_HEADLINE,UI_BOLD,false,false,false);
    ui_chip(ui,head[1].x,head[1].y+(head[1].h-UI_CHIP_H)/2,flow,
            app->settle_form.flow==(uint8_t)FLUX_FLOW_IN);
    char due_date[40];
    flux_i18n_date_full(app->settings.lang, app->settle_form.due, due_date,
                        sizeof(due_date));
    char due[64];
    s_join3(due, sizeof(due), flux_i18n(app->settings.lang, STR_DUE), " ", due_date);
    ui_label_box(ui,hero[1],due,UI_TYPE_BODY,UI_REGULAR,false,false,false);
    char amount[48];
    if (app->settle_form.amount_text[0] != '\0') {
        s_money_text(app, app->settle_form.amount_cents, false, amount, sizeof(amount));
    } else {
        amount[0] = '\0';
    }
    const ui_rect_t amount_rect = fields[1];
    amount_field(app,amount_rect,s_tr(app,STR_AMOUNT),
                 amount[0]?amount:s_tr(app,STR_TAP_TO_TYPE),!amount[0],
                 FLUX_FIELD_SETTLE_AMOUNT,amount[0]!=0);

    const flux_account_t *account = flux_book_account_const(&app->book,
                                                            app->settle_form.account_id);
    const ui_rect_t account_rect = fields[2];
    ui_field(ui, account_rect, flux_i18n(app->settings.lang, STR_ACCOUNT),
             account != NULL ? account->name :
             flux_i18n(app->settings.lang, STR_SETTLE_ACCOUNT), account == NULL, false,
             app->error_field == FLUX_FIELD_SETTLE_ACCOUNT);
    s_hit(app, account_rect, FLUX_ACT_PICK_ACCOUNT_SETTLE, 0U);
    ui_text_wrap(ui,fields[3],s_tr(app,STR_SETTLE_HINT),UI_FONT_12,UI_REGULAR,false);
    form_save(app,confirm,s_tr(app,STR_CONFIRM),FLUX_ACT_SAVE_SETTLE);
}

/* Fail closed: if a screen or modal cannot produce its complete layout,
 * never expose a subset of its interactive controls. No Clay dependency,
 * no data mutation, and an explicit route back from the current context. */
static void draw_screen_recovery(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    app->hit_count=0;
    app->hit_error=false;
    ui_clear(ui);
    const int margin=UI_SPACE_12;
    const int w=ui->width-2*margin;
    const int h=ui->height;
    const bool pt=app->settings.lang==FLUX_LANG_PT;
    ui_control_label(ui,ui_rect(margin,margin,w,h/3),pt?"Tela indisponível":"Screen unavailable",
                     UI_TYPE_TITLE,UI_BOLD,false);
    ui_text_wrap(ui,ui_rect(margin,h/3,w,h/3-margin),
                 pt?"Volte e tente novamente.":"Go back and try again.",UI_TYPE_CAPTION,UI_REGULAR,true);
    const ui_rect_t button=ui_rect(margin,h-UI_TOUCH_PREFERRED-margin,w,UI_TOUCH_PREFERRED);
    ui_fill_round(ui,button,UI_RADIUS);
    ui_control_label(ui,ui_rect(button.x+4,button.y+4,button.w-8,button.h-8),
                     s_tr(app,STR_BACK),UI_TYPE_BODY_STRONG,UI_BOLD,true);
    s_hit(app,button,app->os_text_active?FLUX_ACT_KB_DONE:FLUX_ACT_BACK,0U);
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
    if(app->hit_error || (app->screen!=FLUX_SCREEN_HOME && app->ui.clay_fallbacks)){
        draw_screen_recovery(app);
        return;
    }
    const unsigned before_modal=app->ui.clay_fallbacks;
    flux_screens_modals_render(app);
    if(app->hit_error || app->ui.clay_fallbacks!=before_modal){
        draw_screen_recovery(app);
        return;
    }
    s_draw_toast(app);
}

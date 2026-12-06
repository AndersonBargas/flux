/* Clay owns layout; native Flux owns rendering and press/release dispatch. */
#define CLAY_IMPLEMENTATION
#define CLAY_DISABLE_SIMD
#include "vendor/clay/clay.h"
#include "screen_util.h"
#include "dates.h"

static _Alignas(64) unsigned char arena_memory[192 * 1024];
static Clay_Context *context;
static bool layout_error;
static const Clay_Color ink = {0,0,0,255};
static const Clay_Color paper = {255,255,255,255};

static void clay_error(Clay_ErrorData error)
{
    (void)error;
    layout_error = true;
}
static void copy_text(char *out, Clay_StringSlice slice)
{
    int n = slice.length;
    if (n < 0) n = 0;
    if (n > 255) n = 255;
    for (int i = 0; i < n; ++i) out[i] = slice.chars[i];
    out[n] = 0;
}
/* Financial display role: original glyphs, fixed-width digits, expanded
 * in one-bit pixels. Only ASCII money strings enter this role. */
#define HOME_MONEY_FONT 100
static int money_unit(ui_t *ui) { return ui->scale > 1 ? 4 : 5; }
static int money_cells(const char *text)
{
    int n = 0;
    for (; *text; ++text) n += (*text == ' ' || *text == '.' || *text == ',') ? 3 : 6;
    return n;
}
static int money_width(ui_t *ui, const char *text)
{
    return money_cells(text) * money_unit(ui);
}
/* 5x7 bitmap glyphs, drawn as horizontal runs. No new font asset or dependency. */
static const uint8_t money_digits[10][7] = {
    {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
    {14,17,1,2,4,8,31}, {30,1,1,14,1,1,30},
    {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8},
    {14,17,17,14,17,17,14}, {14,17,17,15,1,1,14}
};
static const uint8_t money_r[7]={30,17,17,30,20,18,17};
static const uint8_t money_dollar[7]={4,15,20,14,5,30,4};
static const uint8_t money_minus[7]={0,0,0,31,0,0,0};
static const uint8_t money_plus[7]={0,4,4,31,4,4,0};
static const uint8_t money_dot[7]={0,0,0,0,0,12,12};
static const uint8_t money_comma[7]={0,0,0,0,12,12,8};
static void money_draw(ui_t *ui, int x, int y, const char *text)
{
    int u=money_unit(ui);
    for (; *text; ++text) {
        const uint8_t *rows=NULL;
        if (*text>='0' && *text<='9') rows=money_digits[*text-'0'];
        else if (*text=='R') rows=money_r;
        else if (*text=='Clay_StringSlice slice, Clay_TextElementConfig *cfg, void *data)
{
    ui_t *ui = data;
    char text[256];
    copy_text(text, slice);
    if(cfg->fontId==HOME_MONEY_FONT) return (Clay_Dimensions){money_width(ui,text),7*money_unit(ui)};
    ui_font_t font = (ui_font_t)(cfg->fontId / 2);
    ui_weight_t weight = (ui_weight_t)(cfg->fontId % 2);
    return (Clay_Dimensions){ui_text_width(ui,text,font,weight),
                             ui_font_height(ui,font,weight)};
}
static ui_font_t fit(ui_t *ui, const char *text, int width, ui_font_t font, ui_weight_t weight)
{
    while (font > UI_FONT_12 && ui_text_width(ui,text,font,weight)>width)
        font = (ui_font_t)(font-1);
    return font;
}
static void label(ui_t *ui,const char *text,int width,ui_font_t preferred,ui_weight_t weight,bool inverse)
{
    ui_font_t font=fit(ui,text,width,preferred,weight);
    Clay_String str={.isStaticallyAllocated=false,.length=(int32_t)flux_str_len(text),.chars=text};
    CLAY_TEXT(str, CLAY_TEXT_CONFIG({.fontId=(uint16_t)(font*2+weight),
        .fontSize=(uint16_t)ui_font_height(ui,font,weight),
        .textColor=inverse?paper:ink,.wrapMode=CLAY_TEXT_WRAP_NONE}));
}
static void money_label(ui_t *ui,const char *text,int width)
{
    if (!money_supported(text) || money_width(ui,text)>width) {
        label(ui,text,width,UI_FONT_40,UI_BOLD,false);
        return;
    }
    Clay_String str={.isStaticallyAllocated=false,.length=(int32_t)flux_str_len(text),.chars=text};
    CLAY_TEXT(str,CLAY_TEXT_CONFIG({.fontId=HOME_MONEY_FONT,
        .fontSize=(uint16_t)(7*money_unit(ui)),.textColor=ink,.wrapMode=CLAY_TEXT_WRAP_NONE}));
}
#define GROW CLAY_SIZING_GROW(0)
#define FIX(n) CLAY_SIZING_FIXED(n)
#define FIT CLAY_SIZING_FIT(0)

static void rule(bool vertical, int index)
{
    CLAY(CLAY_IDI("HomeRule", index),{.layout={.sizing={.width=vertical?FIX(1):GROW,
                            .height=vertical?GROW:FIX(1)}},.backgroundColor=ink}) {}
}
static void nav_row(flux_app_t *app,int index,int width,const char *title,const char *hint,bool compact)
{
    ui_t *ui=&app->ui;
    CLAY(CLAY_IDI("HomeNavigation",index),{.layout={.sizing={.width=GROW,.height=GROW},
        .childAlignment={.y=CLAY_ALIGN_Y_CENTER},.childGap=8,.layoutDirection=CLAY_LEFT_TO_RIGHT},
        .border={.color=ink,.width={.bottom=1}}}) {
        CLAY(CLAY_IDI("NavigationText",index),{.layout={.sizing={.width=GROW,.height=FIT},.childGap=4,
            .layoutDirection=CLAY_TOP_TO_BOTTOM}}) {
            label(ui,title,width-34,compact?UI_FONT_20:UI_FONT_28,UI_BOLD,false);
            label(ui,hint,width-34,compact?UI_FONT_12:UI_FONT_16,UI_REGULAR,false);
        }
        CLAY(CLAY_IDI("HomeChevron",index),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}) {}
    }
}
static ui_rect_t bounds(Clay_BoundingBox b)
{
    int x=(int)(b.x+0.5f),y=(int)(b.y+0.5f);
    return ui_rect(x,y,(int)(b.x+b.width+0.5f)-x,(int)(b.y+b.height+0.5f)-y);
}
static void render(ui_t *ui,Clay_RenderCommandArray commands)
{
    for(int32_t i=0;i<commands.length;i++){
        Clay_RenderCommand *c=Clay_RenderCommandArray_Get(&commands,i);
        ui_rect_t r=bounds(c->boundingBox);
        if(r.w<=0||r.h<=0) continue;
        switch(c->commandType){
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            if(c->renderData.rectangle.backgroundColor.r<128)
                { int radius=(int)c->renderData.rectangle.cornerRadius.topLeft;
                    if(radius>0) ui_fill_round(ui,r,radius);
                    else if(r.w<=2) ui_line(ui,r.x,r.y,r.x,r.y+r.h-1,1);
                    else if(r.h<=2) ui_divider(ui,r.x,r.y,r.w);
                    else ui_fill(ui,r); }
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER:
            if(c->renderData.border.width.bottom)
                ui_divider(ui,r.x,r.y+r.h-1,r.w);
            break;
        case CLAY_RENDER_COMMAND_TYPE_TEXT:{
            Clay_TextRenderData t=c->renderData.text;
            char text[256];copy_text(text,t.stringContents);
            if(t.fontId==HOME_MONEY_FONT){money_draw(ui,r.x,r.y,text);break;}
            ui_font_t f=(ui_font_t)(t.fontId/2);
            ui_weight_t weight=(ui_weight_t)(t.fontId%2);
            int baseline=r.y+ui_font_ascent(ui,f,weight);
            if(t.textColor.r>128) ui_inverted_text(ui,r.x,baseline,text,f,weight);
            else ui_text(ui,r.x,baseline,text,f,weight);
            break;}
        default:break;
        }
    }
}
static bool hit(flux_app_t *app,Clay_ElementId id,flux_action_t action)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(!e.found) return false;
    ui_rect_t r=bounds(e.boundingBox);
    if(r.w<=0||r.h<=0||r.x<0||r.y<0||r.x+r.w>app->width||r.y+r.h>app->height)
        return false;
    s_hit(app,r,action,0);
    return true;
}
static void icon(ui_t *ui,Clay_ElementId id,ui_icon_t glyph,bool inverse)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(e.found) ui_icon(ui,glyph,bounds(e.boundingBox),inverse);
}

bool flux_clay_home(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    int w=app->width,h=app->height;
    if(w<360||h<240) return false;
    bool portrait=h>w,compact=(w<600&&!portrait)||ui->scale>1;
    int margin=20,gap=16;
    int available=w-2*margin;
    int column=portrait?available:(available-2*gap-2)*48/100;
    int menu_width=portrait?available:available-column-2*gap-2;
    int header_h=42;
    int balance_h=portrait?142:134;
    int reminder_h=portrait?80:78;
    int action_h=portrait?112:140;
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory)) return false;
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(sizeof(arena_memory),arena_memory),
            (Clay_Dimensions){w,h},(Clay_ErrorHandler){.errorHandlerFunction=clay_error});
        if(!context||layout_error) return false;
    }
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){w,h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_ResetMeasureTextCache(); /* Font metrics change with UI scale. */
    char date[40],total[48],status[80],count[16];
    flux_lang_t lang=app->settings.lang;
    flux_i18n_date_full(lang,app->today,date,sizeof(date));
    flux_money_format(flux_book_total_balance(&app->book),lang,app->settings.currency,total,sizeof(total));
    if(app->reminder_count>0){
        s_int_text(app->reminder_count,count,sizeof(count));
        s_join3(status,sizeof(status),count," ",lang==FLUX_LANG_PT?"para hoje":s_tr(app,STR_DUE_TODAY));
    }else flux_str_copy(status,sizeof(status),s_tr(app,STR_NOTHING_TODAY));
    /* Do not clip or abbreviate money. Unsupported widths use the existing fallback. */
    if(ui_text_width(ui,total,UI_FONT_12,UI_BOLD)>column) return false;
    Clay_BeginLayout();
    CLAY(CLAY_ID("HomeRoot"),{.layout={.sizing={.width=FIX(w),.height=FIX(h)},
        .padding={margin,margin,12,margin},.childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
        CLAY(CLAY_ID("HomeHeader"),{.layout={.sizing={.width=GROW,.height=FIX(header_h)},
            .layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
            label(ui,"flux.",available/3,UI_FONT_40,UI_BOLD,false);
            CLAY(CLAY_ID("HomeHeaderSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
            CLAY(CLAY_ID("HomeDate"),{.layout={.sizing={.width=FIT,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childGap=8,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                label(ui,flux_i18n_weekday_short(lang,flux_date_weekday(app->today)),80,UI_FONT_16,UI_REGULAR,false);
                label(ui,date,available/2,UI_FONT_20,UI_REGULAR,false);
            }
        }
        rule(false, 0);
        CLAY(CLAY_ID("HomeBody"),{.layout={.sizing={.width=GROW,.height=GROW},.childGap=gap,
            .layoutDirection=portrait?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT}}){
            CLAY(CLAY_ID("HomeSummary"),{.layout={.sizing={.width=portrait?GROW:FIX(column),.height=portrait?FIT:GROW},
                .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_ID("HomeBalance"),{.layout={.sizing={.width=GROW,.height=FIX(balance_h)},
                    .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_TOTAL_BALANCE),column,compact?UI_FONT_16:UI_FONT_20,UI_REGULAR,false);
                    money_label(ui,total,column);
                    CLAY(CLAY_ID("HomeAccountLink"),{.layout={.sizing={.width=GROW,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                        label(ui,lang==FLUX_LANG_PT?"Ver contas":"View accounts",column-32,UI_FONT_16,UI_REGULAR,false);
                        CLAY(CLAY_ID("HomeAccountSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
                        CLAY(CLAY_ID("HomeAccountArrow"),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}){}
                    }
                }
                rule(false, 1);
                CLAY(CLAY_ID("HomeReminderSummary"),{.layout={.sizing={.width=GROW,.height=FIX(reminder_h)},
                    .childGap=4,.layoutDirection=CLAY_TOP_TO_BOTTOM,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_REMINDERS),column,UI_FONT_16,UI_REGULAR,false);
                    label(ui,status,column,UI_FONT_28,UI_BOLD,false);
                }
                CLAY(CLAY_ID("HomeNew"),{.layout={.sizing={.width=GROW,.height=portrait?FIX(action_h):GROW},
                    .padding={18,18,14,14},.childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_TOP}},.backgroundColor=ink,.cornerRadius=CLAY_CORNER_RADIUS(4)}){
                    CLAY(CLAY_ID("HomePlus"),{.layout={.sizing={.width=FIX(36),.height=FIX(36)}}}){}
                    CLAY(CLAY_ID("HomeActionSpacer"),{.layout={.sizing={.width=FIX(1),.height=GROW}}}){}
                    label(ui,s_tr(app,STR_NEW_ENTRY),column-36,UI_FONT_28,UI_BOLD,true);
                    label(ui,s_tr(app,STR_HOME_NEW_HINT),column-36,UI_FONT_16,UI_REGULAR,true);
                }
            }
            if(!portrait) rule(true, 2);
            CLAY(CLAY_ID("HomeMenu"),{.layout={.sizing={.width=GROW,.height=GROW},.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                const flux_str_t titles[]={STR_TIMELINE,STR_REMINDERS,STR_REGISTRATIONS,STR_SETTINGS};
                const flux_str_t hints[]={STR_HOME_TIMELINE_HINT,STR_HOME_REMINDERS_HINT,STR_HOME_REG_HINT,STR_HOME_SETTINGS_HINT};
                for(int i=0;i<4;i++) nav_row(app,i,menu_width,s_tr(app,titles[i]),s_tr(app,hints[i]),compact);
            }
        }
    }
    Clay_RenderCommandArray commands=Clay_EndLayout(0);
    if(layout_error) return false;
    int previous_hits=app->hit_count;
    bool ok=hit(app,CLAY_ID("HomeBalance"),FLUX_ACT_HOME_BALANCE)
        &&hit(app,CLAY_ID("HomeReminderSummary"),FLUX_ACT_HOME_REMINDERS)
        &&hit(app,CLAY_ID("HomeNew"),FLUX_ACT_HOME_NEW);
    const flux_action_t actions[]={FLUX_ACT_HOME_TIMELINE,FLUX_ACT_HOME_REMINDERS,FLUX_ACT_HOME_REGISTRATIONS,FLUX_ACT_HOME_SETTINGS};
    for(int i=0;i<4&&ok;i++) ok=hit(app,CLAY_IDI("HomeNavigation",i),actions[i]);
    if(!ok){app->hit_count=previous_hits;return false;}
    render(ui,commands);
    Clay_ElementData plus=Clay_GetElementData(CLAY_ID("HomePlus"));
    if(plus.found){
        ui_rect_t r=bounds(plus.boundingBox);
        u8g2_SetDrawColor(ui->g,0);
        ui_line(ui,r.x,r.y+r.h/2,r.x+r.w-1,r.y+r.h/2,4);
        ui_line(ui,r.x+r.w/2,r.y,r.x+r.w/2,r.y+r.h-1,4);
        u8g2_SetDrawColor(ui->g,1);
    }
    icon(ui,CLAY_ID("HomeAccountArrow"),UI_ICON_RIGHT,false);
    for(int i=0;i<4;i++) icon(ui,CLAY_IDI("HomeChevron",i),UI_ICON_RIGHT,false);
    return true;
}
) rows=money_dollar;
        else if (*text=='-') rows=money_minus;
        else if (*text=='+') rows=money_plus;
        else if (*text=='.') rows=money_dot;
        else if (*text==',') rows=money_comma;
        if (rows) for (int row=0;row<7;++row)
            for(int col=0;col<5;++col)
                if(rows[row] & (1U<<(4-col)))
                    ui_fill(ui,ui_rect(x+col*u,y+row*u,u,u));
        x += ((*text==' '||*text=='.'||*text==',')?3:6)*u;
    }
}
static bool money_supported(const char *text)
{
    for (;*text;++text)
        if (!(*text>='0' && *text<='9') && *text!='R' && *text!='Clay_StringSlice slice, Clay_TextElementConfig *cfg, void *data)
{
    ui_t *ui = data;
    char text[256];
    copy_text(text, slice);
    ui_font_t font = (ui_font_t)(cfg->fontId / 2);
    ui_weight_t weight = (ui_weight_t)(cfg->fontId % 2);
    return (Clay_Dimensions){ui_text_width(ui,text,font,weight),
                             ui_font_height(ui,font,weight)};
}
static ui_font_t fit(ui_t *ui, const char *text, int width, ui_font_t font, ui_weight_t weight)
{
    while (font > UI_FONT_12 && ui_text_width(ui,text,font,weight)>width)
        font = (ui_font_t)(font-1);
    return font;
}
static void label(ui_t *ui,const char *text,int width,ui_font_t preferred,ui_weight_t weight,bool inverse)
{
    ui_font_t font=fit(ui,text,width,preferred,weight);
    Clay_String str={.isStaticallyAllocated=false,.length=(int32_t)flux_str_len(text),.chars=text};
    CLAY_TEXT(str, CLAY_TEXT_CONFIG({.fontId=(uint16_t)(font*2+weight),
        .fontSize=(uint16_t)ui_font_height(ui,font,weight),
        .textColor=inverse?paper:ink,.wrapMode=CLAY_TEXT_WRAP_NONE}));
}
#define GROW CLAY_SIZING_GROW(0)
#define FIX(n) CLAY_SIZING_FIXED(n)
#define FIT CLAY_SIZING_FIT(0)

static void rule(bool vertical, int index)
{
    CLAY(CLAY_IDI("HomeRule", index),{.layout={.sizing={.width=vertical?FIX(1):GROW,
                            .height=vertical?GROW:FIX(1)}},.backgroundColor=ink}) {}
}
static void nav_row(flux_app_t *app,int index,int width,const char *title,const char *hint,bool compact)
{
    ui_t *ui=&app->ui;
    CLAY(CLAY_IDI("HomeNavigation",index),{.layout={.sizing={.width=GROW,.height=GROW},
        .childAlignment={.y=CLAY_ALIGN_Y_CENTER},.childGap=8,.layoutDirection=CLAY_LEFT_TO_RIGHT},
        .border={.color=ink,.width={.bottom=1}}}) {
        CLAY(CLAY_IDI("NavigationText",index),{.layout={.sizing={.width=GROW,.height=FIT},.childGap=4,
            .layoutDirection=CLAY_TOP_TO_BOTTOM}}) {
            label(ui,title,width-34,compact?UI_FONT_20:UI_FONT_28,UI_BOLD,false);
            label(ui,hint,width-34,compact?UI_FONT_12:UI_FONT_16,UI_REGULAR,false);
        }
        CLAY(CLAY_IDI("HomeChevron",index),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}) {}
    }
}
static ui_rect_t bounds(Clay_BoundingBox b)
{
    int x=(int)(b.x+0.5f),y=(int)(b.y+0.5f);
    return ui_rect(x,y,(int)(b.x+b.width+0.5f)-x,(int)(b.y+b.height+0.5f)-y);
}
static void render(ui_t *ui,Clay_RenderCommandArray commands)
{
    for(int32_t i=0;i<commands.length;i++){
        Clay_RenderCommand *c=Clay_RenderCommandArray_Get(&commands,i);
        ui_rect_t r=bounds(c->boundingBox);
        if(r.w<=0||r.h<=0) continue;
        switch(c->commandType){
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            if(c->renderData.rectangle.backgroundColor.r<128)
                { int radius=(int)c->renderData.rectangle.cornerRadius.topLeft;
                    if(radius>0) ui_fill_round(ui,r,radius);
                    else if(r.w<=2) ui_line(ui,r.x,r.y,r.x,r.y+r.h-1,1);
                    else if(r.h<=2) ui_divider(ui,r.x,r.y,r.w);
                    else ui_fill(ui,r); }
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER:
            if(c->renderData.border.width.bottom)
                ui_divider(ui,r.x,r.y+r.h-1,r.w);
            break;
        case CLAY_RENDER_COMMAND_TYPE_TEXT:{
            Clay_TextRenderData t=c->renderData.text;
            char text[256];copy_text(text,t.stringContents);
            ui_font_t f=(ui_font_t)(t.fontId/2);
            ui_weight_t weight=(ui_weight_t)(t.fontId%2);
            int baseline=r.y+ui_font_ascent(ui,f,weight);
            if(t.textColor.r>128) ui_inverted_text(ui,r.x,baseline,text,f,weight);
            else ui_text(ui,r.x,baseline,text,f,weight);
            break;}
        default:break;
        }
    }
}
static bool hit(flux_app_t *app,Clay_ElementId id,flux_action_t action)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(!e.found) return false;
    ui_rect_t r=bounds(e.boundingBox);
    if(r.w<=0||r.h<=0||r.x<0||r.y<0||r.x+r.w>app->width||r.y+r.h>app->height)
        return false;
    s_hit(app,r,action,0);
    return true;
}
static void icon(ui_t *ui,Clay_ElementId id,ui_icon_t glyph,bool inverse)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(e.found) ui_icon(ui,glyph,bounds(e.boundingBox),inverse);
}

bool flux_clay_home(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    int w=app->width,h=app->height;
    if(w<360||h<240) return false;
    bool portrait=h>w,compact=(w<600&&!portrait)||ui->scale>1;
    int margin=20,gap=16;
    int available=w-2*margin;
    int column=portrait?available:(available-2*gap-2)*48/100;
    int menu_width=portrait?available:available-column-2*gap-2;
    int header_h=44;
    int balance_h=portrait?142:128;
    int reminder_h=portrait?80:76;
    int action_h=portrait?112:140;
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory)) return false;
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(sizeof(arena_memory),arena_memory),
            (Clay_Dimensions){w,h},(Clay_ErrorHandler){.errorHandlerFunction=clay_error});
        if(!context||layout_error) return false;
    }
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){w,h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_ResetMeasureTextCache(); /* Font metrics change with UI scale. */
    char date[40],total[48],status[80],count[16];
    flux_lang_t lang=app->settings.lang;
    flux_i18n_date_full(lang,app->today,date,sizeof(date));
    flux_money_format(flux_book_total_balance(&app->book),lang,app->settings.currency,total,sizeof(total));
    if(app->reminder_count>0){
        s_int_text(app->reminder_count,count,sizeof(count));
        s_join3(status,sizeof(status),count," ",s_tr(app,STR_DUE_TODAY));
    }else flux_str_copy(status,sizeof(status),s_tr(app,STR_NOTHING_TODAY));
    /* Do not clip or abbreviate money. Unsupported widths use the existing fallback. */
    if(ui_text_width(ui,total,UI_FONT_12,UI_BOLD)>column) return false;
    Clay_BeginLayout();
    CLAY(CLAY_ID("HomeRoot"),{.layout={.sizing={.width=FIX(w),.height=FIX(h)},
        .padding={margin,margin,12,margin},.childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
        CLAY(CLAY_ID("HomeHeader"),{.layout={.sizing={.width=GROW,.height=FIX(header_h)},
            .layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
            label(ui,"flux.",available/3,UI_FONT_40,UI_BOLD,false);
            CLAY(CLAY_ID("HomeHeaderSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
            CLAY(CLAY_ID("HomeDate"),{.layout={.sizing={.width=FIT,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childGap=8,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                label(ui,flux_i18n_weekday_short(lang,flux_date_weekday(app->today)),80,UI_FONT_16,UI_REGULAR,false);
                label(ui,date,available/2,UI_FONT_16,UI_REGULAR,false);
            }
        }
        rule(false, 0);
        CLAY(CLAY_ID("HomeBody"),{.layout={.sizing={.width=GROW,.height=GROW},.childGap=gap,
            .layoutDirection=portrait?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT}}){
            CLAY(CLAY_ID("HomeSummary"),{.layout={.sizing={.width=portrait?GROW:FIX(column),.height=portrait?FIT:GROW},
                .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_ID("HomeBalance"),{.layout={.sizing={.width=GROW,.height=FIX(balance_h)},
                    .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_TOTAL_BALANCE),column,compact?UI_FONT_16:UI_FONT_20,UI_REGULAR,false);
                    label(ui,total,column,UI_FONT_40,UI_BOLD,false);
                    CLAY(CLAY_ID("HomeAccountLink"),{.layout={.sizing={.width=GROW,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                        label(ui,lang==FLUX_LANG_PT?"Ver contas":"View accounts",column-32,UI_FONT_16,UI_REGULAR,false);
                        CLAY(CLAY_ID("HomeAccountSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
                        CLAY(CLAY_ID("HomeAccountArrow"),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}){}
                    }
                }
                rule(false, 1);
                CLAY(CLAY_ID("HomeReminderSummary"),{.layout={.sizing={.width=GROW,.height=FIX(reminder_h)},
                    .childGap=4,.layoutDirection=CLAY_TOP_TO_BOTTOM,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_REMINDERS),column,UI_FONT_16,UI_REGULAR,false);
                    label(ui,status,column,UI_FONT_28,UI_BOLD,false);
                }
                CLAY(CLAY_ID("HomeNew"),{.layout={.sizing={.width=GROW,.height=portrait?FIX(action_h):GROW},
                    .padding={18,18,12,12},.childGap=6,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_CENTER}},.backgroundColor=ink,.cornerRadius=CLAY_CORNER_RADIUS(4)}){
                    CLAY(CLAY_ID("HomePlus"),{.layout={.sizing={.width=FIX(28),.height=FIX(28)}}}){}
                    label(ui,s_tr(app,STR_NEW_ENTRY),column-36,UI_FONT_28,UI_BOLD,true);
                    label(ui,s_tr(app,STR_HOME_NEW_HINT),column-36,UI_FONT_16,UI_REGULAR,true);
                }
            }
            if(!portrait) rule(true, 2);
            CLAY(CLAY_ID("HomeMenu"),{.layout={.sizing={.width=GROW,.height=GROW},.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                const flux_str_t titles[]={STR_TIMELINE,STR_REMINDERS,STR_REGISTRATIONS,STR_SETTINGS};
                const flux_str_t hints[]={STR_HOME_TIMELINE_HINT,STR_HOME_REMINDERS_HINT,STR_HOME_REG_HINT,STR_HOME_SETTINGS_HINT};
                for(int i=0;i<4;i++) nav_row(app,i,menu_width,s_tr(app,titles[i]),s_tr(app,hints[i]),compact);
            }
        }
    }
    Clay_RenderCommandArray commands=Clay_EndLayout(0);
    if(layout_error) return false;
    int previous_hits=app->hit_count;
    bool ok=hit(app,CLAY_ID("HomeBalance"),FLUX_ACT_HOME_BALANCE)
        &&hit(app,CLAY_ID("HomeReminderSummary"),FLUX_ACT_HOME_REMINDERS)
        &&hit(app,CLAY_ID("HomeNew"),FLUX_ACT_HOME_NEW);
    const flux_action_t actions[]={FLUX_ACT_HOME_TIMELINE,FLUX_ACT_HOME_REMINDERS,FLUX_ACT_HOME_REGISTRATIONS,FLUX_ACT_HOME_SETTINGS};
    for(int i=0;i<4&&ok;i++) ok=hit(app,CLAY_IDI("HomeNavigation",i),actions[i]);
    if(!ok){app->hit_count=previous_hits;return false;}
    render(ui,commands);
    icon(ui,CLAY_ID("HomePlus"),UI_ICON_PLUS,true);
    icon(ui,CLAY_ID("HomeAccountArrow"),UI_ICON_RIGHT,false);
    for(int i=0;i<4;i++) icon(ui,CLAY_IDI("HomeChevron",i),UI_ICON_RIGHT,false);
    return true;
}
 &&
            *text!='-' && *text!='+' && *text!=' ' && *text!='.' && *text!=',') return false;
    return true;
}
static Clay_Dimensions measure(Clay_StringSlice slice, Clay_TextElementConfig *cfg, void *data)
{
    ui_t *ui = data;
    char text[256];
    copy_text(text, slice);
    ui_font_t font = (ui_font_t)(cfg->fontId / 2);
    ui_weight_t weight = (ui_weight_t)(cfg->fontId % 2);
    return (Clay_Dimensions){ui_text_width(ui,text,font,weight),
                             ui_font_height(ui,font,weight)};
}
static ui_font_t fit(ui_t *ui, const char *text, int width, ui_font_t font, ui_weight_t weight)
{
    while (font > UI_FONT_12 && ui_text_width(ui,text,font,weight)>width)
        font = (ui_font_t)(font-1);
    return font;
}
static void label(ui_t *ui,const char *text,int width,ui_font_t preferred,ui_weight_t weight,bool inverse)
{
    ui_font_t font=fit(ui,text,width,preferred,weight);
    Clay_String str={.isStaticallyAllocated=false,.length=(int32_t)flux_str_len(text),.chars=text};
    CLAY_TEXT(str, CLAY_TEXT_CONFIG({.fontId=(uint16_t)(font*2+weight),
        .fontSize=(uint16_t)ui_font_height(ui,font,weight),
        .textColor=inverse?paper:ink,.wrapMode=CLAY_TEXT_WRAP_NONE}));
}
#define GROW CLAY_SIZING_GROW(0)
#define FIX(n) CLAY_SIZING_FIXED(n)
#define FIT CLAY_SIZING_FIT(0)

static void rule(bool vertical, int index)
{
    CLAY(CLAY_IDI("HomeRule", index),{.layout={.sizing={.width=vertical?FIX(1):GROW,
                            .height=vertical?GROW:FIX(1)}},.backgroundColor=ink}) {}
}
static void nav_row(flux_app_t *app,int index,int width,const char *title,const char *hint,bool compact)
{
    ui_t *ui=&app->ui;
    CLAY(CLAY_IDI("HomeNavigation",index),{.layout={.sizing={.width=GROW,.height=GROW},
        .childAlignment={.y=CLAY_ALIGN_Y_CENTER},.childGap=8,.layoutDirection=CLAY_LEFT_TO_RIGHT},
        .border={.color=ink,.width={.bottom=1}}}) {
        CLAY(CLAY_IDI("NavigationText",index),{.layout={.sizing={.width=GROW,.height=FIT},.childGap=4,
            .layoutDirection=CLAY_TOP_TO_BOTTOM}}) {
            label(ui,title,width-34,compact?UI_FONT_20:UI_FONT_28,UI_BOLD,false);
            label(ui,hint,width-34,compact?UI_FONT_12:UI_FONT_16,UI_REGULAR,false);
        }
        CLAY(CLAY_IDI("HomeChevron",index),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}) {}
    }
}
static ui_rect_t bounds(Clay_BoundingBox b)
{
    int x=(int)(b.x+0.5f),y=(int)(b.y+0.5f);
    return ui_rect(x,y,(int)(b.x+b.width+0.5f)-x,(int)(b.y+b.height+0.5f)-y);
}
static void render(ui_t *ui,Clay_RenderCommandArray commands)
{
    for(int32_t i=0;i<commands.length;i++){
        Clay_RenderCommand *c=Clay_RenderCommandArray_Get(&commands,i);
        ui_rect_t r=bounds(c->boundingBox);
        if(r.w<=0||r.h<=0) continue;
        switch(c->commandType){
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            if(c->renderData.rectangle.backgroundColor.r<128)
                { int radius=(int)c->renderData.rectangle.cornerRadius.topLeft;
                    if(radius>0) ui_fill_round(ui,r,radius);
                    else if(r.w<=2) ui_line(ui,r.x,r.y,r.x,r.y+r.h-1,1);
                    else if(r.h<=2) ui_divider(ui,r.x,r.y,r.w);
                    else ui_fill(ui,r); }
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER:
            if(c->renderData.border.width.bottom)
                ui_divider(ui,r.x,r.y+r.h-1,r.w);
            break;
        case CLAY_RENDER_COMMAND_TYPE_TEXT:{
            Clay_TextRenderData t=c->renderData.text;
            char text[256];copy_text(text,t.stringContents);
            ui_font_t f=(ui_font_t)(t.fontId/2);
            ui_weight_t weight=(ui_weight_t)(t.fontId%2);
            int baseline=r.y+ui_font_ascent(ui,f,weight);
            if(t.textColor.r>128) ui_inverted_text(ui,r.x,baseline,text,f,weight);
            else ui_text(ui,r.x,baseline,text,f,weight);
            break;}
        default:break;
        }
    }
}
static bool hit(flux_app_t *app,Clay_ElementId id,flux_action_t action)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(!e.found) return false;
    ui_rect_t r=bounds(e.boundingBox);
    if(r.w<=0||r.h<=0||r.x<0||r.y<0||r.x+r.w>app->width||r.y+r.h>app->height)
        return false;
    s_hit(app,r,action,0);
    return true;
}
static void icon(ui_t *ui,Clay_ElementId id,ui_icon_t glyph,bool inverse)
{
    Clay_ElementData e=Clay_GetElementData(id);
    if(e.found) ui_icon(ui,glyph,bounds(e.boundingBox),inverse);
}

bool flux_clay_home(flux_app_t *app)
{
    ui_t *ui=&app->ui;
    int w=app->width,h=app->height;
    if(w<360||h<240) return false;
    bool portrait=h>w,compact=(w<600&&!portrait)||ui->scale>1;
    int margin=20,gap=16;
    int available=w-2*margin;
    int column=portrait?available:(available-2*gap-2)*48/100;
    int menu_width=portrait?available:available-column-2*gap-2;
    int header_h=44;
    int balance_h=portrait?142:128;
    int reminder_h=portrait?80:76;
    int action_h=portrait?112:140;
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory)) return false;
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(sizeof(arena_memory),arena_memory),
            (Clay_Dimensions){w,h},(Clay_ErrorHandler){.errorHandlerFunction=clay_error});
        if(!context||layout_error) return false;
    }
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){w,h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_ResetMeasureTextCache(); /* Font metrics change with UI scale. */
    char date[40],total[48],status[80],count[16];
    flux_lang_t lang=app->settings.lang;
    flux_i18n_date_full(lang,app->today,date,sizeof(date));
    flux_money_format(flux_book_total_balance(&app->book),lang,app->settings.currency,total,sizeof(total));
    if(app->reminder_count>0){
        s_int_text(app->reminder_count,count,sizeof(count));
        s_join3(status,sizeof(status),count," ",s_tr(app,STR_DUE_TODAY));
    }else flux_str_copy(status,sizeof(status),s_tr(app,STR_NOTHING_TODAY));
    /* Do not clip or abbreviate money. Unsupported widths use the existing fallback. */
    if(ui_text_width(ui,total,UI_FONT_12,UI_BOLD)>column) return false;
    Clay_BeginLayout();
    CLAY(CLAY_ID("HomeRoot"),{.layout={.sizing={.width=FIX(w),.height=FIX(h)},
        .padding={margin,margin,12,margin},.childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
        CLAY(CLAY_ID("HomeHeader"),{.layout={.sizing={.width=GROW,.height=FIX(header_h)},
            .layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
            label(ui,"flux.",available/3,UI_FONT_40,UI_BOLD,false);
            CLAY(CLAY_ID("HomeHeaderSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
            CLAY(CLAY_ID("HomeDate"),{.layout={.sizing={.width=FIT,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childGap=8,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                label(ui,flux_i18n_weekday_short(lang,flux_date_weekday(app->today)),80,UI_FONT_16,UI_REGULAR,false);
                label(ui,date,available/2,UI_FONT_16,UI_REGULAR,false);
            }
        }
        rule(false, 0);
        CLAY(CLAY_ID("HomeBody"),{.layout={.sizing={.width=GROW,.height=GROW},.childGap=gap,
            .layoutDirection=portrait?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT}}){
            CLAY(CLAY_ID("HomeSummary"),{.layout={.sizing={.width=portrait?GROW:FIX(column),.height=portrait?FIT:GROW},
                .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_ID("HomeBalance"),{.layout={.sizing={.width=GROW,.height=FIX(balance_h)},
                    .childGap=8,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_TOTAL_BALANCE),column,compact?UI_FONT_16:UI_FONT_20,UI_REGULAR,false);
                    label(ui,total,column,UI_FONT_40,UI_BOLD,false);
                    CLAY(CLAY_ID("HomeAccountLink"),{.layout={.sizing={.width=GROW,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                        label(ui,lang==FLUX_LANG_PT?"Ver contas":"View accounts",column-32,UI_FONT_16,UI_REGULAR,false);
                        CLAY(CLAY_ID("HomeAccountSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
                        CLAY(CLAY_ID("HomeAccountArrow"),{.layout={.sizing={.width=FIX(24),.height=FIX(24)}}}){}
                    }
                }
                rule(false, 1);
                CLAY(CLAY_ID("HomeReminderSummary"),{.layout={.sizing={.width=GROW,.height=FIX(reminder_h)},
                    .childGap=4,.layoutDirection=CLAY_TOP_TO_BOTTOM,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_REMINDERS),column,UI_FONT_16,UI_REGULAR,false);
                    label(ui,status,column,UI_FONT_28,UI_BOLD,false);
                }
                CLAY(CLAY_ID("HomeNew"),{.layout={.sizing={.width=GROW,.height=portrait?FIX(action_h):GROW},
                    .padding={18,18,12,12},.childGap=6,.layoutDirection=CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=CLAY_ALIGN_Y_CENTER}},.backgroundColor=ink,.cornerRadius=CLAY_CORNER_RADIUS(4)}){
                    CLAY(CLAY_ID("HomePlus"),{.layout={.sizing={.width=FIX(28),.height=FIX(28)}}}){}
                    label(ui,s_tr(app,STR_NEW_ENTRY),column-36,UI_FONT_28,UI_BOLD,true);
                    label(ui,s_tr(app,STR_HOME_NEW_HINT),column-36,UI_FONT_16,UI_REGULAR,true);
                }
            }
            if(!portrait) rule(true, 2);
            CLAY(CLAY_ID("HomeMenu"),{.layout={.sizing={.width=GROW,.height=GROW},.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                const flux_str_t titles[]={STR_TIMELINE,STR_REMINDERS,STR_REGISTRATIONS,STR_SETTINGS};
                const flux_str_t hints[]={STR_HOME_TIMELINE_HINT,STR_HOME_REMINDERS_HINT,STR_HOME_REG_HINT,STR_HOME_SETTINGS_HINT};
                for(int i=0;i<4;i++) nav_row(app,i,menu_width,s_tr(app,titles[i]),s_tr(app,hints[i]),compact);
            }
        }
    }
    Clay_RenderCommandArray commands=Clay_EndLayout(0);
    if(layout_error) return false;
    int previous_hits=app->hit_count;
    bool ok=hit(app,CLAY_ID("HomeBalance"),FLUX_ACT_HOME_BALANCE)
        &&hit(app,CLAY_ID("HomeReminderSummary"),FLUX_ACT_HOME_REMINDERS)
        &&hit(app,CLAY_ID("HomeNew"),FLUX_ACT_HOME_NEW);
    const flux_action_t actions[]={FLUX_ACT_HOME_TIMELINE,FLUX_ACT_HOME_REMINDERS,FLUX_ACT_HOME_REGISTRATIONS,FLUX_ACT_HOME_SETTINGS};
    for(int i=0;i<4&&ok;i++) ok=hit(app,CLAY_IDI("HomeNavigation",i),actions[i]);
    if(!ok){app->hit_count=previous_hits;return false;}
    render(ui,commands);
    icon(ui,CLAY_ID("HomePlus"),UI_ICON_PLUS,true);
    icon(ui,CLAY_ID("HomeAccountArrow"),UI_ICON_RIGHT,false);
    for(int i=0;i<4;i++) icon(ui,CLAY_IDI("HomeChevron",i),UI_ICON_RIGHT,false);
    return true;
}

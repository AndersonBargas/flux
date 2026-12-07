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
    CLAY(CLAY_IDI("HomeRule", index),{.layout={.sizing={.width=vertical?FIX(UI_RULE):GROW,
                            .height=vertical?GROW:FIX(UI_RULE)}},.backgroundColor=ink}) {}
}
static void nav_row(flux_app_t *app,int index,int width,const char *title,const char *hint,bool compact)
{
    ui_t *ui=&app->ui;
    CLAY(CLAY_IDI("HomeNavigation",index),{.layout={.sizing={.width=GROW,.height=GROW},
        .childAlignment={.y=CLAY_ALIGN_Y_CENTER},.childGap=UI_SPACE_12,.padding={0,0,6,6},
        .layoutDirection=CLAY_LEFT_TO_RIGHT},
        .border={.color=ink,.width={.bottom=UI_RULE}}}) {
        CLAY(CLAY_IDI("NavigationText",index),{.layout={.sizing={.width=GROW,.height=FIT},.childGap=UI_SPACE_4,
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
                    else ui_fill(ui,r); }
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER:
            if(c->renderData.border.width.bottom){
                const int thickness=c->renderData.border.width.bottom;
                ui_fill(ui,ui_rect(r.x,r.y+r.h-thickness,r.w,thickness));
            }
            break;
        case CLAY_RENDER_COMMAND_TYPE_TEXT:{
            Clay_TextRenderData t=c->renderData.text;
            char text[256];copy_text(text,t.stringContents);
            ui_font_t f=(ui_font_t)(t.fontId/2);
            ui_weight_t weight=(ui_weight_t)(t.fontId%2);
            int baseline=ui_text_baseline(ui,r,f,weight);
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
    int margin=UI_HOME_MARGIN,gap=UI_SPACE_16;
    int available=w-2*margin;
    int column=portrait?available:(available-2*gap-UI_RULE)*48/100;
    int menu_width=portrait?available:available-column-2*gap-UI_RULE;
    int header_h=44;
    int balance_h=portrait?142:134;
    int reminder_h=portrait?80:78;
    int action_h=portrait?100:140;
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
        .padding={margin,margin,12,margin},.childGap=UI_SPACE_8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
        CLAY(CLAY_ID("HomeHeader"),{.layout={.sizing={.width=GROW,.height=FIX(header_h)},
            .layoutDirection=CLAY_LEFT_TO_RIGHT,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
            label(ui,"flux.",available/3,UI_FONT_40,UI_BOLD,false);
            CLAY(CLAY_ID("HomeHeaderSpacer"),{.layout={.sizing={.width=GROW,.height=FIX(1)}}}){}
            CLAY(CLAY_ID("HomeDate"),{.layout={.sizing={.width=FIT,.height=FIT},.layoutDirection=CLAY_LEFT_TO_RIGHT,.childGap=UI_SPACE_8,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                label(ui,flux_i18n_weekday_short(lang,flux_date_weekday(app->today)),80,UI_FONT_16,UI_REGULAR,false);
                label(ui,date,available/2,UI_FONT_20,UI_REGULAR,false);
            }
        }
        rule(false, 0);
        CLAY(CLAY_ID("HomeBody"),{.layout={.sizing={.width=GROW,.height=GROW},.childGap=gap,
            .layoutDirection=portrait?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT}}){
            CLAY(CLAY_ID("HomeSummary"),{.layout={.sizing={.width=portrait?GROW:FIX(column),.height=portrait?FIT:GROW},
                .childGap=UI_SPACE_8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_ID("HomeBalance"),{.layout={.sizing={.width=GROW,.height=FIX(balance_h)},
                    .childGap=UI_SPACE_8,.layoutDirection=CLAY_TOP_TO_BOTTOM,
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
                    .childGap=UI_SPACE_4,.layoutDirection=CLAY_TOP_TO_BOTTOM,.childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){
                    label(ui,s_tr(app,STR_REMINDERS),column,UI_FONT_16,UI_REGULAR,false);
                    label(ui,status,column,UI_FONT_28,UI_BOLD,false);
                }
                CLAY(CLAY_ID("HomeNew"),{.layout={.sizing={.width=GROW,.height=portrait?FIX(action_h):GROW},
                    .padding={18,18,12,12},.childGap=UI_SPACE_12,
                    .layoutDirection=portrait?CLAY_LEFT_TO_RIGHT:CLAY_TOP_TO_BOTTOM,
                    .childAlignment={.y=portrait?CLAY_ALIGN_Y_CENTER:CLAY_ALIGN_Y_TOP}},
                    .backgroundColor=ink,.cornerRadius=CLAY_CORNER_RADIUS(UI_RADIUS)}){
                    CLAY(CLAY_ID("HomePlus"),{.layout={.sizing={.width=FIX(36),.height=FIX(36)}}}){}
                    if(!portrait) CLAY(CLAY_ID("HomeActionSpacer"),{.layout={
                        .sizing={.width=FIX(1),.height=GROW}}}){}
                    CLAY(CLAY_ID("HomeActionText"),{.layout={.sizing={.width=GROW,.height=FIT},
                        .layoutDirection=CLAY_TOP_TO_BOTTOM,.childGap=UI_SPACE_6}}){
                        const int text_width=column-(portrait?84:36);
                        label(ui,s_tr(app,STR_NEW_ENTRY),text_width,UI_FONT_28,UI_BOLD,true);
                        label(ui,s_tr(app,STR_HOME_NEW_HINT),text_width,UI_FONT_16,UI_REGULAR,true);
                    }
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

/* Layout-only adapter for the transaction editor. The native screen keeps
 * its field rendering and event semantics, including validation and modals. */
bool flux_clay_txn_layout(flux_app_t *app, ui_rect_t *rects)
{
    int w=app->width,h=app->height;
    bool portrait=h>w;
    if(w<460 || h<(portrait?740:440)) return false;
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
    Clay_SetMeasureTextFunction(measure,&app->ui);
    Clay_ResetMeasureTextCache();
    Clay_BeginLayout();
    CLAY(CLAY_ID("TxnRoot"),{.layout={.sizing={.width=FIX(w),.height=FIX(h)},
        .padding={UI_MARGIN,UI_MARGIN,UI_HEADER_H+10,UI_SPACE_32},.childGap=UI_SPACE_12,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
        CLAY(CLAY_ID("TxnBody"),{.layout={.sizing={.width=GROW,.height=GROW},
            .childGap=UI_SPACE_20,.layoutDirection=portrait?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT}}){
            CLAY(CLAY_ID("TxnAmountColumn"),{.layout={.sizing={.width=GROW,.height=portrait?FIT:GROW},
                .childGap=UI_SPACE_12,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_IDI("TxnField",0),{.layout={.sizing={.width=GROW,.height=FIX(56)}}}){}
                CLAY(CLAY_IDI("TxnField",4),{.layout={.sizing={.width=GROW,.height=portrait?FIX(112):GROW}}}){}
                CLAY(CLAY_IDI("TxnField",6),{.layout={.sizing={.width=GROW,.height=FIX(56)}}}){}
            }
            if(!portrait) CLAY(CLAY_ID("TxnSeparator"),{.layout={.sizing={.width=FIX(1),.height=GROW}}}){}
            CLAY(CLAY_ID("TxnDetailColumn"),{.layout={.sizing={.width=GROW,.height=GROW},
                .childGap=UI_SPACE_8,.layoutDirection=CLAY_TOP_TO_BOTTOM}}){
                CLAY(CLAY_IDI("TxnField",1),{.layout={.sizing={.width=GROW,.height=FIX(56)}}}){}
                CLAY(CLAY_IDI("TxnField",2),{.layout={.sizing={.width=GROW,.height=GROW}}}){}
                CLAY(CLAY_IDI("TxnField",5),{.layout={.sizing={.width=GROW,.height=GROW}}}){}
                CLAY(CLAY_IDI("TxnField",3),{.layout={.sizing={.width=GROW,.height=GROW}}}){}
            }
        }
        CLAY(CLAY_IDI("TxnField",7),{.layout={.sizing={.width=GROW,.height=FIX(64)}}}){}
    }
    Clay_EndLayout(0);
    if(layout_error) return false;
    for(int i=0;i<8;i++){
        Clay_ElementData e=Clay_GetElementData(CLAY_IDI("TxnField",i));
        if(!e.found) return false;
        rects[i]=bounds(e.boundingBox);
        ui_rect_t r=rects[i];
        if(r.w<=0||r.h<48||r.x<0||r.y<0||r.x+r.w>w||r.y+r.h>h) return false;
    }
    return true;
}

/* Layout-only grid: Clay distributes tracks in the supplied viewport.
 * Native widgets consume the returned bounds for both drawing and hit testing.
 * A zero row height means that row grows to fill remaining space. */
static bool grid_impl(ui_t *ui, ui_rect_t area, int rows, int columns,
                    const int *heights, int gap, ui_rect_t *out)
{
    if (rows < 1 || columns < 1 || rows * columns > 64 ||
        area.w <= 0 || area.h <= 0) return false;
    layout_error = false;
    if (!context) {
        Clay_SetMaxElementCount(128);
        if (Clay_MinMemorySize() > sizeof(arena_memory)) return false;
        context = Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(
            sizeof(arena_memory), arena_memory),
            (Clay_Dimensions){area.w, area.h},
            (Clay_ErrorHandler){.errorHandlerFunction=clay_error});
        if (!context || layout_error) return false;
    }
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){area.w, area.h});
    Clay_SetMeasureTextFunction(measure, ui);
    Clay_BeginLayout();
    CLAY(CLAY_ID("GridRoot"), {.layout={
        .sizing={.width=FIX(area.w),.height=FIX(area.h)},
        .layoutDirection=CLAY_TOP_TO_BOTTOM,.childGap=gap}}) {
        for (int i=0; i<rows; ++i) {
            CLAY(CLAY_IDI("GridRow",i), {.layout={
                .sizing={.width=GROW,.height=heights && heights[i]>0?FIX(heights[i]):GROW},
                .layoutDirection=CLAY_LEFT_TO_RIGHT,.childGap=gap}}) {
                for (int j=0; j<columns; ++j) {
                    CLAY(CLAY_IDI("GridCell",i*columns+j), {.layout={
                        .sizing={.width=GROW,.height=GROW}}}) {}
                }
            }
        }
    }
    Clay_EndLayout(0);
    if (layout_error) return false;
    for (int i=0; i<rows*columns; ++i) {
        Clay_ElementData e=Clay_GetElementData(CLAY_IDI("GridCell",i));
        if (!e.found) return false;
        ui_rect_t r=bounds(e.boundingBox);
        if (r.w<=0 || r.h<=0 || r.x<0 || r.y<0 ||
            r.x+r.w>area.w || r.y+r.h>area.h) return false;
        out[i]=ui_rect(area.x+r.x,area.y+r.y,r.w,r.h);
    }
    return true;
}

/* Record the actual layout path so host previews cannot silently pass through fallbacks. */
bool flux_clay_grid(ui_t *ui, ui_rect_t area, int rows, int columns,
                    const int *heights, int gap, ui_rect_t *out)
{
    const bool ok=grid_impl(ui,area,rows,columns,heights,gap,out);
    if(ok) ++ui->clay_layouts; else ++ui->clay_fallbacks;
    return ok;
}

/* Component-level layout. Tracks are measured or fixed by the component;
 * Clay owns padding, gaps, alignment and distribution of remaining space.
 * Zero means GROW. All returned boxes are relative to the original viewport. */
bool flux_clay_tracks(ui_t *ui, ui_rect_t area, bool vertical, int padding,
                      int gap, int count, const int *sizes, ui_rect_t *out)
{
    if(count<1 || count>32 || area.w<=2*padding || area.h<=2*padding) {
        ++ui->clay_fallbacks;
        return false;
    }
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory)) {
            ++ui->clay_fallbacks; return false;
        }
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(
            sizeof(arena_memory),arena_memory),(Clay_Dimensions){area.w,area.h},
            (Clay_ErrorHandler){.errorHandlerFunction=clay_error});
    }
    if(!context || layout_error){++ui->clay_fallbacks;return false;}
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){area.w,area.h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_BeginLayout();
    CLAY(CLAY_ID("TracksRoot"),{.layout={
        .sizing={.width=FIX(area.w),.height=FIX(area.h)},
        .padding=CLAY_PADDING_ALL(padding),.childGap=gap,
        .layoutDirection=vertical?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT,
        .childAlignment={.x=CLAY_ALIGN_X_CENTER,.y=CLAY_ALIGN_Y_CENTER}}}){
        for(int i=0;i<count;++i){
            CLAY(CLAY_IDI("Track",i),{.layout={.sizing={
                .width=vertical?GROW:(sizes[i]>0?FIX(sizes[i]):GROW),
                .height=vertical?(sizes[i]>0?FIX(sizes[i]):GROW):GROW}}}){}
        }
    }
    Clay_EndLayout(0);
    if(layout_error){++ui->clay_fallbacks;return false;}
    for(int i=0;i<count;++i){
        Clay_ElementData e=Clay_GetElementData(CLAY_IDI("Track",i));
        ui_rect_t r=bounds(e.boundingBox);
        if(!e.found || r.w<=0 || r.h<=0 || r.x<0 || r.y<0 ||
           r.x+r.w>area.w || r.y+r.h>area.h){
            ++ui->clay_fallbacks;return false;
        }
        out[i]=ui_rect(area.x+r.x,area.y+r.y,r.w,r.h);
    }
    ++ui->clay_layouts;
    return true;
}

/* Header composition is a single Clay tree, not independent absolute boxes.
 * The title is measured using the same font as the native renderer. */
bool flux_clay_header(ui_t *ui,const char *title,bool back,bool action,
                      ui_rect_t *back_rect,ui_rect_t *action_rect,
                      ui_rect_t *title_rect,ui_rect_t *divider_rect)
{
    const int w=ui->width,h=UI_HEADER_H;
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory)){
            ++ui->clay_fallbacks;return false;
        }
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(
            sizeof(arena_memory),arena_memory),(Clay_Dimensions){w,h},
            (Clay_ErrorHandler){.errorHandlerFunction=clay_error});
    }
    if(!context || layout_error){++ui->clay_fallbacks;return false;}
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){w,h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_BeginLayout();
    CLAY(CLAY_ID("HeaderRoot"),{.layout={
        .sizing={.width=FIX(w),.height=FIX(h)},
        .padding={UI_MARGIN,UI_MARGIN,0,0},
        .layoutDirection=CLAY_TOP_TO_BOTTOM,.childGap=0}}){
        CLAY(CLAY_ID("HeaderContent"),{.layout={
            .sizing={.width=GROW,.height=GROW},
            .childAlignment={.y=CLAY_ALIGN_Y_CENTER},.childGap=UI_GAP,
            .layoutDirection=CLAY_LEFT_TO_RIGHT}}){
            if(back) CLAY(CLAY_ID("HeaderBack"),{.layout={
                .sizing={.width=FIX(UI_HEADER_BACK_W),.height=FIX(UI_HEADER_ACTION_SIZE)}}}){}
            CLAY(CLAY_ID("HeaderTitle"),{.layout={
                .sizing={.width=GROW,.height=GROW},
                .childAlignment={.y=CLAY_ALIGN_Y_CENTER}}}){}
            if(action) CLAY(CLAY_ID("HeaderAction"),{.layout={
                .sizing={.width=FIX(UI_HEADER_ACTION_SIZE),.height=FIX(UI_HEADER_ACTION_SIZE)}}}){}
        }
        CLAY(CLAY_ID("HeaderDivider"),{.layout={
            .sizing={.width=GROW,.height=FIX(UI_RULE)}},
            .backgroundColor=ink}){}
    }
    Clay_EndLayout(0);
    if(layout_error){++ui->clay_fallbacks;return false;}
    const Clay_ElementId ids[]={CLAY_ID("HeaderBack"),CLAY_ID("HeaderAction"),
                               CLAY_ID("HeaderTitle"),CLAY_ID("HeaderDivider")};
    ui_rect_t *out[]={back_rect,action_rect,title_rect,divider_rect};
    for(int i=0;i<4;++i){
        if((i==0&&!back)||(i==1&&!action)){*out[i]=ui_rect(0,0,0,0);continue;}
        Clay_ElementData e=Clay_GetElementData(ids[i]);
        if(!e.found){++ui->clay_fallbacks;return false;}
        *out[i]=bounds(e.boundingBox);
        const ui_rect_t r=*out[i];
        if(r.x<0 || r.y<0 || r.w<=0 || r.h<=0 || r.x+r.w>w || r.y+r.h>h){
            ++ui->clay_fallbacks;return false;
        }
    }
    (void)title;
    ++ui->clay_layouts;
    return true;
}

/* One Clay tree per component, with no manual child-coordinate reconstruction.
 * Parent-relative nesting is expressed by node indices and sizing policies. */
static Clay_SizingAxis component_axis(int n)
{
    return n<0?FIT:n==0?GROW:FIX(n);
}

static void component_node(const ui_layout_node_t *nodes,int count,int i,
                           ui_rect_t area)
{
    const ui_layout_node_t n=nodes[i];
    const Clay_LayoutConfig config={
        .sizing={.width=i==0?FIX(area.w):component_axis(n.width),
                 .height=i==0?FIX(area.h):component_axis(n.height)},
        .padding={n.pad_x,n.pad_x,n.pad_y,n.pad_y},
        .childGap=n.gap,
        .layoutDirection=n.vertical?CLAY_TOP_TO_BOTTOM:CLAY_LEFT_TO_RIGHT,
        .childAlignment={.x=n.center_x?CLAY_ALIGN_X_CENTER:CLAY_ALIGN_X_LEFT,
                         .y=n.center_y?CLAY_ALIGN_Y_CENTER:CLAY_ALIGN_Y_TOP}};
    CLAY(CLAY_IDI("ComponentNode",i),{.layout=config}){
        for(int j=i+1;j<count;++j)
            if(nodes[j].parent==i)component_node(nodes,count,j,area);
    }
}

static bool component_impl(ui_t *ui,ui_rect_t area,const ui_layout_node_t *nodes,
                           int count,ui_rect_t *boxes)
{
    if(!nodes||!boxes||count<1||count>32||area.w<=0||area.h<=0||
       nodes[0].parent!=-1)return false;
    for(int i=0;i<count;++i){
        if((i>0&&(nodes[i].parent<0||nodes[i].parent>=i))||
           nodes[i].width < -1||nodes[i].height < -1||
           nodes[i].pad_x<0||nodes[i].pad_y<0||nodes[i].gap<0)return false;
    }
    layout_error=false;
    if(!context){
        Clay_SetMaxElementCount(128);
        if(Clay_MinMemorySize()>sizeof(arena_memory))return false;
        context=Clay_Initialize(Clay_CreateArenaWithCapacityAndMemory(
            sizeof(arena_memory),arena_memory),(Clay_Dimensions){area.w,area.h},
            (Clay_ErrorHandler){.errorHandlerFunction=clay_error});
    }
    if(!context||layout_error)return false;
    Clay_SetCurrentContext(context);
    Clay_SetLayoutDimensions((Clay_Dimensions){area.w,area.h});
    Clay_SetMeasureTextFunction(measure,ui);
    Clay_BeginLayout();
    component_node(nodes,count,0,area);
    Clay_EndLayout(0);
    if(layout_error)return false;
    for(int i=0;i<count;++i){
        const Clay_ElementData e=Clay_GetElementData(CLAY_IDI("ComponentNode",i));
        if(!e.found)return false;
        const ui_rect_t b=bounds(e.boundingBox);
        if(b.w<=0||b.h<=0||b.x<0||b.y<0||b.x+b.w>area.w||b.y+b.h>area.h)
            return false;
        boxes[i]=ui_rect(area.x+b.x,area.y+b.y,b.w,b.h);
        if(i){
            const ui_rect_t p=boxes[nodes[i].parent],c=boxes[i];
            if(c.x<p.x||c.y<p.y||c.x+c.w>p.x+p.w||c.y+c.h>p.y+p.h)return false;
            for(int j=1;j<i;++j){
                if(nodes[j].parent!=nodes[i].parent)continue;
                const ui_rect_t a=boxes[j];
                if(c.x<a.x+a.w&&a.x<c.x+c.w&&c.y<a.y+a.h&&a.y<c.y+c.h)return false;
            }
        }
    }
    return true;
}

bool ui_component_layout(ui_t *ui,ui_rect_t area,const ui_layout_node_t *nodes,
                         int count,ui_rect_t *boxes)
{
    const bool ok=component_impl(ui,area,nodes,count,boxes);
    if(ok)++ui->clay_layouts;else ++ui->clay_fallbacks;
    return ok;
}

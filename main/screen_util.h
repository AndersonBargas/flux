#pragma once

#include <stddef.h>
#include <stdint.h>

#include "app.h"
#include "i18n.h"
#include "money.h"

bool flux_clay_grid(ui_t *ui, ui_rect_t area, int rows, int columns,
                    const int *heights, int gap, ui_rect_t *out);

/* A bounded fallback keeps input usable if Clay exhausts its arena. */
static inline void s_layout(ui_t *ui, ui_rect_t area, int rows, int columns,
                           const int *heights, int gap, ui_rect_t *out)
{
    if (flux_clay_grid(ui, area, rows, columns, heights, gap, out)) return;
    int fixed = 0, flexible = 0, y = area.y;
    for (int i=0; i<rows; ++i) {
        if (heights && heights[i]>0) fixed += heights[i];
        else ++flexible;
    }
    const int remaining = area.h - fixed - (rows-1)*gap;
    const int grow = flexible && remaining>0 ? remaining/flexible : 1;
    for (int i=0; i<rows; ++i) {
        const int h = heights && heights[i]>0 ? heights[i] : grow;
        const int width = area.w - (columns-1)*gap;
        for (int j=0; j<columns; ++j) {
            const int left = j*width/columns;
            const int right = (j+1)*width/columns;
            out[i*columns+j]=ui_rect(area.x+left+j*gap,y,right-left,h);
        }
        y += h+gap;
    }
}

/* Shared component tracks. The fallback is counted by the Clay adapter. */
static inline void s_tracks(ui_t *ui,ui_rect_t rect,bool vertical,int padding,
                            int gap,int count,const int *sizes,ui_rect_t *out)
{
    if(flux_clay_tracks(ui,rect,vertical,padding,gap,count,sizes,out))return;
    int available=(vertical?rect.h:rect.w)-2*padding-(count-1)*gap;
    int grow=0;
    for(int i=0;i<count;++i){if(sizes[i]>0)available-=sizes[i];else ++grow;}
    int offset=padding;
    for(int i=0;i<count;++i){
        const int length=sizes[i]>0?sizes[i]:(grow?available/grow:0);
        out[i]=vertical?ui_rect(rect.x+padding,rect.y+offset,rect.w-2*padding,length):
                        ui_rect(rect.x+offset,rect.y+padding,length,rect.h-2*padding);
        offset+=length+gap;
    }
}

/* List rows use a shared separator track with explicit breathing room.
 * Title and trailing content are aligned in the same horizontal track. */
static inline void s_row_layout(ui_t *ui,ui_rect_t row,int metadata_rows,ui_rect_t *slots)
{
    const int meta=ui_font_height(ui,UI_FONT_12,UI_REGULAR);
    int sizes[5]={0,0,0,0,0};
    for(int i=1;i<=metadata_rows;++i)sizes[i]=meta;
    sizes[metadata_rows+1]=UI_RULE;
    const int gap=row.h>=meta*metadata_rows+48?UI_SPACE_6:UI_SPACE_4;
    s_tracks(ui,row,true,0,gap,metadata_rows+2,sizes,slots);
    ui_fill(ui,slots[metadata_rows+1]);
    for(int i=0;i<=metadata_rows;++i){slots[i].x+=12;slots[i].w-=24;}
}

static inline void s_cell_text(ui_t *ui,ui_rect_t cell,const char *text,
                               ui_font_t font,ui_weight_t weight,bool right)
{
    while(font>UI_FONT_12 && (ui_text_width(ui,text,font,weight)>cell.w ||
                             ui_font_height(ui,font,weight)>cell.h))
        font=(ui_font_t)(font-1);
    if(right && ui_text_width(ui,text,font,weight)<=cell.w)
        ui_text_right(ui,cell,text,font,weight);
    else ui_text_fit(ui,cell.x,ui_text_baseline(ui,cell,font,weight),
                    cell.w,text,font,weight);
}

static inline void s_list_layout(ui_t *ui, int top, int stride, int count,
                                ui_rect_t *rows)
{
    int heights[32];
    for (int i=0; i<count; ++i) heights[i]=stride-UI_SPACE_6;
    s_layout(ui, ui_rect(UI_MARGIN,top,ui->width-2*UI_MARGIN,
                         count*stride-UI_SPACE_6), count,1,heights,UI_SPACE_6,rows);
}

static inline const char *s_tr(const flux_app_t *app, flux_str_t id)
{
    return flux_i18n(app->settings.lang, id);
}

static inline void s_hit(flux_app_t *app, ui_rect_t rect, flux_action_t action, uint16_t id)
{
    flux_app_hit(app, rect, action, id);
}

static inline void s_fill_white(ui_t *ui, ui_rect_t rect)
{
    ui_fill_white(ui, rect);
}

static inline void s_int_text(int value, char *out, size_t capacity)
{
    if (out == NULL || capacity == 0U) {
        return;
    }
    char digits[12];
    int count = 0;
    unsigned number = value < 0 ? (unsigned)(-value) : (unsigned)value;
    do {
        digits[count++] = (char)('0' + (int)(number % 10U));
        number /= 10U;
    } while (number != 0U);
    size_t used = 0U;
    if (value < 0 && used + 1U < capacity) {
        out[used++] = '-';
    }
    while (count > 0 && used + 1U < capacity) {
        out[used++] = digits[--count];
    }
    out[used] = '\0';
}

static inline void s_join3(char *out, size_t capacity, const char *a, const char *b,
                           const char *c)
{
    size_t used = 0U;
    const char *parts[3] = {a, b, c};
    for (int p = 0; p < 3; p++) {
        const char *text = parts[p];
        if (text == NULL) {
            continue;
        }
        while (*text != '\0' && used + 1U < capacity) {
            out[used++] = *text++;
        }
    }
    if (capacity > 0U) {
        out[used < capacity ? used : capacity - 1U] = '\0';
    }
}

static inline void s_money_text(const flux_app_t *app, int64_t cents, bool sign,
                                char *out, size_t capacity)
{
    if (sign) {
        if (cents > 0) {
            char value[32];
            flux_money_format(cents, app->settings.lang, app->settings.currency, value,
                              sizeof(value));
            out[0] = '+';
            out[1] = ' ';
            flux_str_copy(out + 2, capacity > 2U ? capacity - 2U : 0U, value);
            return;
        }
    }
    flux_money_format(cents, app->settings.lang, app->settings.currency, out, capacity);
}

static inline void s_header(flux_app_t *app, const char *title, bool back)
{
    ui_header(&app->ui, title, back, false);
    if (back) {
        s_hit(app, app->ui.header_back, FLUX_ACT_BACK, 0U);
    }
}

static inline void s_header_add(flux_app_t *app, const char *title, flux_action_t action)
{
    ui_header(&app->ui,title,true,true);
    s_hit(app,app->ui.header_back,FLUX_ACT_BACK,0U);
    const ui_rect_t rect = app->ui.header_action;
    ui_icon_button(&app->ui, rect, UI_ICON_PLUS, true);
    s_hit(app, rect, action, 0U);
}

static inline void s_header_delete(flux_app_t *app, const char *title)
{
    ui_header(&app->ui,title,true,true);
    s_hit(app,app->ui.header_back,FLUX_ACT_BACK,0U);
    const ui_rect_t rect = app->ui.header_action;
    ui_icon_button(&app->ui, rect, UI_ICON_TRASH, false);
    s_hit(app, rect, FLUX_ACT_DELETE, 0U);
}

static inline void s_page_controls(flux_app_t *app, uint8_t page, uint8_t pages,
                                   int count, int per_page,
                                   flux_action_t prev_action, flux_action_t next_action)
{
    ui_page_footer(&app->ui, page, pages, count, per_page);
    if (pages <= 1U) return;
    if (page > 0U) s_hit(app, ui_page_button_rect(&app->ui, false), prev_action, 0U);
    if (page + 1U < pages) s_hit(app, ui_page_button_rect(&app->ui, true), next_action, 0U);
}

static inline void s_empty_state(flux_app_t *app, ui_icon_t icon, const char *title,
                                 const char *hint, const char *cta, flux_action_t action)
{
    ui_t *ui = &app->ui;
    const bool has_cta = cta && cta[0];
    const int group_h = has_cta ? 284 : 208;
    const int top = UI_HEADER_H + (ui->height-UI_HEADER_H-group_h)/2;
    const int heights[]={68,40,76,64};
    ui_rect_t slots[4];
    s_layout(ui,ui_rect(UI_MARGIN,top,ui->width-2*UI_MARGIN,group_h),
             has_cta?4:3,1,heights,12,slots);
    ui_icon_tile(ui,ui_rect(slots[0].x+(slots[0].w-68)/2,slots[0].y,68,68),icon,false);
    ui_font_t title_font=UI_FONT_24, hint_font=UI_FONT_16;
    while(title_font>UI_FONT_12 && ui_text_width(ui,title,title_font,UI_BOLD)>slots[1].w)
        title_font=(ui_font_t)(title_font-1);
    while(hint_font>UI_FONT_12 && ui_text_width(ui,hint,hint_font,UI_REGULAR)>slots[2].w)
        hint_font=(ui_font_t)(hint_font-1);
    ui_text_fit_centered(ui,slots[1],title,title_font,UI_BOLD);
    ui_text_wrap(ui,slots[2],hint,hint_font,UI_REGULAR,true);
    if (has_cta) {
        ui_rect_t button=slots[3];
        if(button.w>320){button.x+=(button.w-320)/2;button.w=320;}
        ui_button(ui,button,cta,UI_BTN_PRIMARY);
        s_hit(app,button,action,0U);
    }
}

static inline void s_draw_toast(flux_app_t *app)
{
    if (!app->toast_active) {
        return;
    }
    ui_t *ui = &app->ui;
    char text[112];
    if (app->toast_error) {
        text[0] = '!';
        text[1] = ' ';
        flux_str_copy(text + 2, sizeof(text) - 2U, app->toast);
    } else {
        flux_str_copy(text, sizeof(text), app->toast);
    }
    const int max_text_width = app->width - 96;
    char fit[112];
    flux_str_copy(fit, sizeof(fit), text);
    bool truncated = false;
    while (ui_text_width(ui, truncated ? fit : text, UI_FONT_16, UI_BOLD) > max_text_width) {
        size_t length = flux_str_len(fit);
        if (length <= 4U) {
            break;
        }
        length--;
        while (length > 0U && ((unsigned char)fit[length] & 0xC0U) == 0x80U) {
            length--;
        }
        fit[length] = '\0';
        truncated = true;
    }
    if (truncated) {
        size_t length = flux_str_len(fit);
        if (length + 3U < sizeof(fit)) {
            fit[length++] = '.';
            fit[length++] = '.';
            fit[length++] = '.';
            fit[length] = '\0';
        }
    }
    const int width = ui_text_width(ui, fit, UI_FONT_16, UI_BOLD) + 44;
    const int box_width = width < app->width - 48 ? width : app->width - 48;
    const ui_rect_t rect = ui_rect((app->width - box_width) / 2, app->height - 58,
                                   box_width, 44);
    ui_fill_round(ui, rect, 22);
    ui_inverted_text_centered(ui, rect, fit, UI_FONT_16, UI_BOLD);
}

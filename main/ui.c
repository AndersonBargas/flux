#include "ui.h"

#include <stddef.h>
#include <stdint.h>

#include "dates.h"
#include "money.h"

/* FreeUniversal proportional bitmap faces. Keep all sizes in a shared
 * table so text measurement and rasterization always use the same face. */
typedef struct {
    const uint8_t *native[2];
    const uint8_t *compact[2];
} ui_face_t;

#define FACE(legacy,n,c) [UI_FONT_##legacy] = { \
    {u8g2_font_fur##n##_tf,u8g2_font_fub##n##_tf}, \
    {u8g2_font_fur##c##_tf,u8g2_font_fub##c##_tf} },
static const ui_face_t faces[UI_FONT_COUNT] = { UI_FONT_FACE_TABLE(FACE) };
#undef FACE

static const uint8_t *font_data(const ui_t *ui,ui_font_t font,ui_weight_t weight)
{
    const unsigned index=(unsigned)font<UI_FONT_COUNT?(unsigned)font:UI_TYPE_BODY;
    const unsigned bold=weight==UI_BOLD;
    return ui->scale==2?faces[index].compact[bold]:faces[index].native[bold];
}

bool ui_rect_contains(ui_rect_t rect, int x, int y)
{
    return x >= rect.x && y >= rect.y && x < rect.x + rect.w && y < rect.y + rect.h;
}

ui_rect_t ui_rect(int x, int y, int w, int h)
{
    const ui_rect_t rect = {(int16_t)x, (int16_t)y, (int16_t)w, (int16_t)h};
    return rect;
}

ui_rect_t ui_content_rect(const ui_t *ui)
{
    return ui_rect(UI_MARGIN, UI_HEADER_H + 12, ui->width - UI_MARGIN * 2,
                   ui->height - UI_HEADER_H - 52);
}

ui_rect_t ui_back_rect(void)
{
    return ui_rect(12, 8, 52, UI_HEADER_H - 16);
}

ui_rect_t ui_header_action_rect(const ui_t *ui)
{
    return ui_rect(ui->width - 64, 8, 52, UI_HEADER_H - 16);
}

ui_rect_t ui_sheet_rect(const ui_t *ui, int height)
{
    return ui_rect(0, ui->height - height, ui->width, height);
}

ui_rect_t ui_dialog_rect(const ui_t *ui, int width, int height)
{
    if (width > ui->width - 2 * UI_MARGIN) width = ui->width - 2 * UI_MARGIN;
    if (height > ui->height - 2 * UI_MARGIN) height = ui->height - 2 * UI_MARGIN;
    return ui_rect((ui->width - width) / 2, (ui->height - height) / 2, width, height);
}

void ui_init(ui_t *ui, u8g2_t *g, int width, int height, flux_lang_t lang,
             flux_currency_t currency)
{
    ui->g = g;
    ui->width = width;
    ui->height = height;
    ui->lang = lang;
    ui->currency = currency;
    ui->scale = 1;
    ui->clay_layouts=0;
    ui->clay_fallbacks=0;
    ui->header_back=ui->header_action=ui->header_title=ui->header_divider=ui_rect(0,0,0,0);
    u8g2_SetFontMode(g, 1);
    u8g2_SetFontPosBaseline(g);
    u8g2_SetDrawColor(g, 1);
}

void ui_set_language(ui_t *ui, flux_lang_t lang, flux_currency_t currency)
{
    ui->lang = lang;
    ui->currency = currency;
}

void ui_set_scale(ui_t *ui, int scale)
{
    ui->scale = scale > 1 ? 2 : 1;
}

/* All virtual edges use the same quantizer. Adjacent rectangles stay
 * adjacent after scale conversion, even for odd coordinates. */
static int scaled(const ui_t *ui,int value)
{
    const int scale=ui->scale==2?2:1;
    return value>=0?value/scale:-((-value+scale-1)/scale);
}

static int scaled_thickness(const ui_t *ui,int value)
{
    if(value<=0)return 0;
    const int result=scaled(ui,value);
    return result>0?result:1;
}

ui_rect_t ui_raster_rect(const ui_t *ui,ui_rect_t rect)
{
    const int x=scaled(ui,rect.x),y=scaled(ui,rect.y);
    return ui_rect(x,y,scaled(ui,(int)rect.x+rect.w)-x,
                       scaled(ui,(int)rect.y+rect.h)-y);
}

void ui_clear(ui_t *ui)
{
    u8g2_ClearBuffer(ui->g);
    u8g2_SetDrawColor(ui->g, 1);
    u8g2_SetFontMode(ui->g, 1);
}

void ui_set_font(ui_t *ui, ui_font_t font, ui_weight_t weight)
{
    u8g2_SetFont(ui->g,font_data(ui,font,weight));
}

ui_font_metrics_t ui_font_metrics(ui_t *ui,ui_font_t font,ui_weight_t weight)
{
    ui_set_font(ui,font,weight);
    const int scale=ui->scale==2?2:1;
    const int ascent=u8g2_GetAscent(ui->g)*scale;
    const int descent=-u8g2_GetDescent(ui->g)*scale;
    const int cap=ui->g->font_info.ascent_A*scale;
    const int height=ascent+descent;
    return (ui_font_metrics_t){ascent,descent,cap,height,height+UI_LINE_GAP};
}

int ui_font_ascent(ui_t *ui,ui_font_t font,ui_weight_t weight)
{
    return ui_font_metrics(ui,font,weight).ascent;
}

int ui_font_height(ui_t *ui,ui_font_t font,ui_weight_t weight)
{
    return ui_font_metrics(ui,font,weight).height;
}

int ui_text_width(ui_t *ui,const char *text,ui_font_t font,ui_weight_t weight)
{
    ui_set_font(ui,font,weight);
    return (int)u8g2_GetUTF8Width(ui->g,text?text:"")*(ui->scale==2?2:1);
}

int ui_baseline(ui_t *ui,ui_rect_t rect,ui_font_t font,ui_weight_t weight,
                ui_text_axis_t axis)
{
    const ui_font_metrics_t m=ui_font_metrics(ui,font,weight);
    if(axis==UI_ALIGN_CAP_AXIS)
        return rect.y+(rect.h+m.cap_height)/2;
    return rect.y+(rect.h-m.height)/2+m.ascent;
}

static int baseline_for(ui_t *ui,ui_rect_t rect,ui_font_t font,ui_weight_t weight)
{
    return ui_baseline(ui,rect,font,weight,UI_ALIGN_FONT_BOX);
}

int ui_text_baseline(ui_t *ui,ui_rect_t rect,ui_font_t font,ui_weight_t weight)
{
    return ui_baseline(ui,rect,font,weight,UI_ALIGN_FONT_BOX);
}

void ui_text(ui_t *ui, int x, int baseline, const char *text, ui_font_t font,
             ui_weight_t weight)
{
    ui_set_font(ui, font, weight);
    u8g2_SetDrawColor(ui->g, 1);
    u8g2_DrawUTF8(ui->g, scaled(ui, x), scaled(ui, baseline),
                  text != NULL ? text : "");
}

void ui_text_centered(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                      ui_weight_t weight)
{
    const int width = ui_text_width(ui, text, font, weight);
    ui_text(ui, rect.x + (rect.w - width) / 2, baseline_for(ui, rect, font, weight),
            text, font, weight);
}

void ui_text_right(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                   ui_weight_t weight)
{
    const int width = ui_text_width(ui, text, font, weight);
    ui_text(ui, rect.x + rect.w - width, baseline_for(ui, rect, font, weight),
            text, font, weight);
}

static size_t utf8_step_back(const char *text, size_t length)
{
    if (length == 0U) {
        return 0U;
    }
    size_t index = length - 1U;
    while (index > 0U && ((unsigned char)text[index] & 0xC0U) == 0x80U) {
        index--;
    }
    return index;
}

/* Return the actual visible string so all alignment modes use its width.
 * Truncate only at UTF-8 boundaries, including inputs longer than the buffer. */
static const char *fit_text(ui_t *ui, const char *text, int max_width,
                            ui_font_t font, ui_weight_t weight,
                            char *buffer, size_t capacity)
{
    if (!text || max_width <= 0 || capacity < 4U) return NULL;
    if (ui_text_width(ui, text, font, weight) <= max_width) return text;
    if (ui_text_width(ui, "...", font, weight) > max_width) return NULL;

    size_t length = flux_str_len(text);
    const size_t limit = capacity - 4U;
    if (length > limit) {
        length = limit;
        while (length > 0U && ((unsigned char)text[length] & 0xC0U) == 0x80U)
            length--;
    } else {
        length = utf8_step_back(text, length);
    }
    for (;;) {
        for (size_t i = 0; i < length; i++) buffer[i] = text[i];
        buffer[length] = '.';
        buffer[length + 1U] = '.';
        buffer[length + 2U] = '.';
        buffer[length + 3U] = '\0';
        if (ui_text_width(ui, buffer, font, weight) <= max_width) return buffer;
        if (length == 0U) return NULL;
        length = utf8_step_back(text, length);
    }
}

void ui_text_fit(ui_t *ui, int x, int baseline, int max_width, const char *text,
                 ui_font_t font, ui_weight_t weight)
{
    char buffer[192];
    const char *shown = fit_text(ui, text, max_width, font, weight,
                                 buffer, sizeof(buffer));
    if (shown) ui_text(ui, x, baseline, shown, font, weight);
}

void ui_text_fit_centered(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                          ui_weight_t weight)
{
    char buffer[192];
    const char *shown = fit_text(ui, text, rect.w, font, weight,
                                 buffer, sizeof(buffer));
    if (shown) ui_text_centered(ui, rect, shown, font, weight);
}

void ui_fill(ui_t *ui, ui_rect_t rect)
{
    u8g2_SetDrawColor(ui->g, 1);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0){u8g2_SetDrawColor(ui->g,1);return;}
    u8g2_DrawBox(ui->g, rect.x, rect.y, rect.w, rect.h);
}

void ui_fill_white(ui_t *ui, ui_rect_t rect)
{
    u8g2_SetDrawColor(ui->g, 0);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0){u8g2_SetDrawColor(ui->g,1);return;}
    u8g2_DrawBox(ui->g, rect.x, rect.y, rect.w, rect.h);
    u8g2_SetDrawColor(ui->g, 1);
}

void ui_frame(ui_t *ui, ui_rect_t rect, int thickness)
{
    u8g2_SetDrawColor(ui->g, 1);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0)return;
    thickness = scaled_thickness(ui, thickness);
    const int limit=(rect.w<rect.h?rect.w:rect.h)/2;
    if(thickness>limit)thickness=limit;
    for (int i = 0; i < thickness; i++) {
        u8g2_DrawFrame(ui->g, rect.x + i, rect.y + i, rect.w - i * 2, rect.h - i * 2);
    }
}

void ui_fill_round(ui_t *ui, ui_rect_t rect, int radius)
{
    u8g2_SetDrawColor(ui->g, 1);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0){u8g2_SetDrawColor(ui->g,1);return;}
    radius=scaled(ui,radius);
    const int limit=(rect.w<rect.h?rect.w:rect.h)/2;
    if(radius>limit)radius=limit;
    if(radius<0)radius=0;
    u8g2_DrawRBox(ui->g, rect.x, rect.y, rect.w, rect.h, radius);
}

void ui_frame_round(ui_t *ui, ui_rect_t rect, int radius, int thickness)
{
    u8g2_SetDrawColor(ui->g, 1);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0){u8g2_SetDrawColor(ui->g,1);return;}
    radius=scaled(ui,radius);
    const int limit=(rect.w<rect.h?rect.w:rect.h)/2;
    if(radius>limit)radius=limit;
    if(radius<0)radius=0;
    thickness = scaled_thickness(ui, thickness);
    if(thickness>limit)thickness=limit;
    for (int i = 0; i < thickness; i++) {
        const int inset = i;
        u8g2_DrawRFrame(ui->g, rect.x + inset, rect.y + inset,
                        rect.w - inset * 2, rect.h - inset * 2,
                        radius > inset ? radius - inset : 0);
    }
}

void ui_inverted_frame_round(ui_t *ui, ui_rect_t rect, int radius, int thickness)
{
    u8g2_SetDrawColor(ui->g, 0);
    rect = ui_raster_rect(ui, rect);
    if(rect.w<=0 || rect.h<=0){u8g2_SetDrawColor(ui->g,1);return;}
    radius=scaled(ui,radius);
    const int limit=(rect.w<rect.h?rect.w:rect.h)/2;
    if(radius>limit)radius=limit;
    if(radius<0)radius=0;
    thickness = scaled_thickness(ui, thickness);
    if(thickness>limit)thickness=limit;
    for (int i = 0; i < thickness; i++) {
        const int inset = i;
        u8g2_DrawRFrame(ui->g, rect.x + inset, rect.y + inset,
                        rect.w - inset * 2, rect.h - inset * 2,
                        radius > inset ? radius - inset : 0);
    }
    u8g2_SetDrawColor(ui->g, 1);
}

void ui_line(ui_t *ui, int x0, int y0, int x1, int y1, int thickness)
{
    x0 = scaled(ui, x0);
    y0 = scaled(ui, y0);
    x1 = scaled(ui, x1);
    y1 = scaled(ui, y1);
    thickness = scaled_thickness(ui, thickness);
    if(thickness<=0)return;
    if (thickness == 1) {
        u8g2_DrawLine(ui->g, x0, y0, x1, y1);
        return;
    }
    if (y0 == y1) {
        const int top = y0 - thickness / 2;
        u8g2_DrawBox(ui->g, x0 < x1 ? x0 : x1, top,
                     (x0 < x1 ? x1 - x0 : x0 - x1) + 1, thickness);
    } else if (x0 == x1) {
        const int left = x0 - thickness / 2;
        u8g2_DrawBox(ui->g, left, y0 < y1 ? y0 : y1, thickness,
                     (y0 < y1 ? y1 - y0 : y0 - y1) + 1);
    } else {
        const int dx=x1>x0?x1-x0:x0-x1,dy=y1>y0?y1-y0:y0-y1;
        for(int i=0;i<thickness;++i){
            const int offset=i-thickness/2;
            if(dx>=dy) u8g2_DrawLine(ui->g,x0,y0+offset,x1,y1+offset);
            else u8g2_DrawLine(ui->g,x0+offset,y0,x1+offset,y1);
        }
    }
}

void ui_divider(ui_t *ui, int x, int y, int width)
{
    u8g2_SetDrawColor(ui->g, 1);
    if(width<=0)return;
    ui_fill(ui,ui_rect(x,y,width,UI_RULE));
}

void ui_inverted_text(ui_t *ui, int x, int baseline, const char *text,
                      ui_font_t font, ui_weight_t weight)
{
    ui_set_font(ui, font, weight);
    u8g2_SetDrawColor(ui->g, 0);
    u8g2_DrawUTF8(ui->g, scaled(ui, x), scaled(ui, baseline),
                  text != NULL ? text : "");
    u8g2_SetDrawColor(ui->g, 1);
}

void ui_inverted_text_centered(ui_t *ui, ui_rect_t rect, const char *text,
                               ui_font_t font, ui_weight_t weight)
{
    const int width = ui_text_width(ui, text, font, weight);
    const int y = baseline_for(ui,rect,font,weight);
    ui_inverted_text(ui, rect.x + (rect.w - width) / 2, y, text, font, weight);
}

/* Icons ------------------------------------------------------------------ */

static void icon_circle(ui_t *ui, int cx, int cy, int radius, int thickness)
{
    for (int i = 0; i < thickness; i++) {
        u8g2_DrawCircle(ui->g, cx, cy, radius - i, U8G2_DRAW_ALL);
    }
}

static void icon_arrow_head(ui_t *ui, int x, int y, int dir_x, int dir_y, int size,
                            int thickness)
{
    if (dir_x != 0) {
        ui_line(ui, x, y, x - dir_x * size, y - size, thickness);
        ui_line(ui, x, y, x - dir_x * size, y + size, thickness);
    } else {
        ui_line(ui, x, y, x - size, y - dir_y * size, thickness);
        ui_line(ui, x, y, x + size, y - dir_y * size, thickness);
    }
}

static void draw_icon(ui_t *ui, ui_icon_t icon, ui_rect_t rect, bool inverted)
{
    const int color = inverted ? 0 : 1;
    u8g2_SetDrawColor(ui->g, (uint8_t)color);
    const int size = rect.w < rect.h ? rect.w : rect.h;
    const int thickness = size >= 40 ? 3 : 2;
    const int cx = rect.x + rect.w / 2;
    const int cy = rect.y + rect.h / 2;
    const int r = size / 2 - 2;
    if(r<=0){u8g2_SetDrawColor(ui->g,1);return;}
    switch (icon) {
    case UI_ICON_PLUS:
        ui_line(ui, cx - r, cy, cx + r, cy, thickness);
        ui_line(ui, cx, cy - r, cx, cy + r, thickness);
        break;
    case UI_ICON_CLOCK:
        icon_circle(ui, cx, cy, r, thickness);
        ui_line(ui, cx, cy, cx, cy - r * 2 / 3, thickness);
        ui_line(ui, cx, cy, cx + r * 2 / 3, cy, thickness);
        break;
    case UI_ICON_WALLET:
        u8g2_DrawRFrame(ui->g, cx - r, cy - r * 2 / 3, r * 2, r * 4 / 3, 4);
        ui_line(ui, cx - r, cy - r / 4, cx + r, cy - r / 4, thickness - 1);
        u8g2_DrawDisc(ui->g, cx + r * 2 / 3, cy + r / 3, thickness + 1, U8G2_DRAW_ALL);
        break;
    case UI_ICON_BELL: {
        u8g2_DrawDisc(ui->g, cx, cy - r * 2 / 5, r * 2 / 5, U8G2_DRAW_ALL);
        u8g2_DrawTriangle(ui->g, cx - r * 3 / 4, cy + r / 2, cx + r * 3 / 4,
                          cy + r / 2, cx, cy - r / 2);
        ui_line(ui, cx - r * 4 / 5, cy + r / 2, cx + r * 4 / 5, cy + r / 2,
                thickness + 1);
        u8g2_DrawDisc(ui->g, cx, cy + r * 3 / 4, thickness, U8G2_DRAW_ALL);
        u8g2_DrawDisc(ui->g, cx, cy - r * 3 / 4, thickness - 1, U8G2_DRAW_ALL);
        break;
    }
    case UI_ICON_BOOK:
        u8g2_DrawRFrame(ui->g, cx - r, cy - r, r * 2, r * 2, 4);
        ui_line(ui, cx - r / 2, cy - r + 3, cx - r / 2, cy + r - 3, thickness - 1);
        ui_line(ui, cx - r / 4, cy - r / 2, cx + r / 2, cy - r / 2, thickness - 1);
        ui_line(ui, cx - r / 4, cy, cx + r / 2, cy, thickness - 1);
        ui_line(ui, cx - r / 4, cy + r / 2, cx + r / 2, cy + r / 2, thickness - 1);
        break;
    case UI_ICON_SLIDERS:
        for (int i = -1; i <= 1; i++) {
            const int y = cy + i * r / 2;
            ui_line(ui, cx - r, y, cx + r, y, thickness - 1);
            u8g2_DrawDisc(ui->g, cx + i * r / 2, y, thickness + 1, U8G2_DRAW_ALL);
        }
        break;
    case UI_ICON_BACK:
        ui_line(ui, cx + r / 2, cy - r, cx - r / 2, cy, thickness);
        ui_line(ui, cx - r / 2, cy, cx + r / 2, cy + r, thickness);
        break;
    case UI_ICON_RIGHT:
        ui_line(ui, cx - r / 2, cy - r, cx + r / 2, cy, thickness);
        ui_line(ui, cx + r / 2, cy, cx - r / 2, cy + r, thickness);
        break;
    case UI_ICON_LEFT:
        ui_line(ui, cx + r / 2, cy - r, cx - r / 2, cy, thickness);
        ui_line(ui, cx - r / 2, cy, cx + r / 2, cy + r, thickness);
        break;
    case UI_ICON_UP:
        ui_line(ui, cx - r, cy + r / 2, cx, cy - r / 2, thickness);
        ui_line(ui, cx, cy - r / 2, cx + r, cy + r / 2, thickness);
        break;
    case UI_ICON_DOWN:
        ui_line(ui, cx - r, cy - r / 2, cx, cy + r / 2, thickness);
        ui_line(ui, cx, cy + r / 2, cx + r, cy - r / 2, thickness);
        break;
    case UI_ICON_CHECK:
        ui_line(ui, cx - r, cy, cx - r / 3, cy + r / 2, thickness);
        ui_line(ui, cx - r / 3, cy + r / 2, cx + r, cy - r / 2, thickness);
        break;
    case UI_ICON_TRASH:
        ui_line(ui, cx - r, cy - r * 2 / 3, cx + r, cy - r * 2 / 3, thickness);
        ui_line(ui, cx - r / 2, cy - r * 2 / 3, cx - r / 2, cy - r, thickness - 1);
        ui_line(ui, cx + r / 2, cy - r * 2 / 3, cx + r / 2, cy - r, thickness - 1);
        u8g2_DrawRFrame(ui->g, cx - r * 3 / 4, cy - r / 2, r * 3 / 2, r * 3 / 2, 3);
        ui_line(ui, cx, cy - r / 4, cx, cy + r * 3 / 4, thickness - 1);
        break;
    case UI_ICON_CALENDAR:
        u8g2_DrawRFrame(ui->g, cx - r, cy - r * 2 / 3, r * 2, r * 3 / 2, 3);
        ui_line(ui, cx - r / 2, cy - r * 2 / 3, cx - r / 2, cy - r, thickness - 1);
        ui_line(ui, cx + r / 2, cy - r * 2 / 3, cx + r / 2, cy - r, thickness - 1);
        ui_line(ui, cx - r, cy - r / 6, cx + r, cy - r / 6, thickness - 1);
        u8g2_DrawDisc(ui->g, cx - r / 3, cy + r / 4, 1, U8G2_DRAW_ALL);
        u8g2_DrawDisc(ui->g, cx + r / 3, cy + r / 4, 1, U8G2_DRAW_ALL);
        break;
    case UI_ICON_REPEAT:
        ui_line(ui, cx - r, cy - r / 2, cx + r - 4, cy - r / 2, thickness);
        icon_arrow_head(ui, cx + r - 4, cy - r / 2, 1, 0, r / 3, thickness);
        ui_line(ui, cx + r, cy + r / 2, cx - r + 4, cy + r / 2, thickness);
        icon_arrow_head(ui, cx - r + 4, cy + r / 2, -1, 0, r / 3, thickness);
        break;
    case UI_ICON_ALERT:
        u8g2_DrawDisc(ui->g, cx, cy, r, U8G2_DRAW_ALL);
        u8g2_SetDrawColor(ui->g, 0);
        ui_line(ui, cx, cy - r / 2, cx, cy + r / 5, thickness);
        u8g2_DrawDisc(ui->g, cx, cy + r / 2, thickness, U8G2_DRAW_ALL);
        break;
    case UI_ICON_DOT:
        u8g2_DrawDisc(ui->g, cx, cy, r / 2, U8G2_DRAW_ALL);
        break;
    case UI_ICON_IN:
    case UI_ICON_OUT: {
        const int direction = icon == UI_ICON_IN ? 1 : -1;
        ui_line(ui, cx, cy - r, cx, cy + r, thickness);
        icon_arrow_head(ui, cx, cy + direction * r, 0, direction, r / 2, thickness);
        break;
    }
    default:
        break;
    }
    u8g2_SetDrawColor(ui->g, 1);
}

void ui_icon(ui_t *ui, ui_icon_t icon, ui_rect_t rect, bool inverted)
{
    ui_t raw = *ui;
    raw.scale = 1;
    draw_icon(&raw, icon, ui_raster_rect(ui, rect), inverted);
}

void ui_icon_tile(ui_t *ui, ui_rect_t rect, ui_icon_t icon, bool badge)
{
    ui_frame_round(ui, rect, UI_TILE_RADIUS, UI_RULE);
    const int inset = rect.w / 6;
    const ui_rect_t inner = ui_rect(rect.x + inset, rect.y + inset,
                                    rect.w - inset * 2, rect.h - inset * 2);
    ui_icon(ui, icon, inner, false);
    if (badge) {
        const int badge_size = 22;
        const int bx = rect.x + rect.w - badge_size + 4;
        const int by = rect.y - 4;
        ui_t raw = *ui;
        raw.scale = 1;
        const int sbx = scaled(ui, bx);
        const int sby = scaled(ui, by);
        const int sbadge = scaled(ui, badge_size);
        u8g2_SetDrawColor(raw.g, 1);
        u8g2_DrawDisc(raw.g, sbx + sbadge / 2, sby + sbadge / 2,
                      sbadge / 2, U8G2_DRAW_ALL);
        u8g2_SetDrawColor(raw.g, 0);
        ui_line(&raw, sbx + sbadge / 2, sby + scaled(ui, 5),
                sbx + sbadge / 2, sby + sbadge - scaled(ui, 8),
                scaled_thickness(ui, 3));
        u8g2_DrawDisc(raw.g, sbx + sbadge / 2, sby + sbadge - scaled(ui, 4),
                      1, U8G2_DRAW_ALL);
        u8g2_SetDrawColor(raw.g, 1);
    }
}

/* Shared bounded text fitting for normal and inverted controls. */
static void fit_centered_state(ui_t *ui, ui_rect_t rect, const char *text,
                               ui_font_t font, ui_weight_t weight, bool inverse)
{
    const int max_width = rect.w - 12;
    if (!text || max_width <= 0) return;
    while (font > UI_FONT_12 &&
           ui_text_width(ui, text, font, weight) > max_width)
        font = (ui_font_t)(font - 1);
    char buffer[192];
    const char *shown = fit_text(ui, text, max_width, font, weight,
                                 buffer, sizeof(buffer));
    if (!shown) return;
    const int width=ui_text_width(ui,shown,font,weight);
    const int x=rect.x+(rect.w-width)/2;
    const int y=baseline_for(ui,rect,font,weight);
    if(inverse) ui_inverted_text(ui,x,y,shown,font,weight);
    else ui_text(ui,x,y,shown,font,weight);
}

void ui_button(ui_t *ui, ui_rect_t rect, const char *label, ui_button_style_t style)
{
    ui_font_t font = rect.h >= UI_CONTROL_H ? UI_TYPE_BODY_STRONG : UI_TYPE_BODY;
    while (font > UI_FONT_12 && ui_text_width(ui,label,font,UI_BOLD)>rect.w-12)
        font=(ui_font_t)(font-1);
    if (style == UI_BTN_PRIMARY) {
        ui_fill_round(ui, rect, UI_RADIUS);
        fit_centered_state(ui, rect, label, font, UI_BOLD, true);
    } else if (style == UI_BTN_SECONDARY) {
        ui_frame_round(ui, rect, UI_RADIUS, UI_RULE);
        fit_centered_state(ui, rect, label, font, UI_BOLD, false);
    } else {
        fit_centered_state(ui, rect, label, font, UI_REGULAR, false);
    }
}

void ui_icon_button(ui_t *ui, ui_rect_t rect, ui_icon_t icon, bool filled)
{
    if (filled) {
        ui_fill_round(ui, rect, UI_RADIUS);
    } else {
        ui_frame_round(ui, rect, UI_RADIUS, UI_RULE);
    }
    const int side=rect.w<rect.h?rect.w:rect.h;
    const int inset=side/5;
    const int glyph=side-2*inset;
    ui_icon(ui,icon,ui_rect(rect.x+(rect.w-glyph)/2,rect.y+(rect.h-glyph)/2,
                           glyph,glyph),filled);
}

bool flux_clay_header(ui_t *ui,const char *title,bool back,bool action,
                      ui_rect_t *back_rect,ui_rect_t *action_rect,
                      ui_rect_t *title_rect,ui_rect_t *divider_rect);

void ui_header(ui_t *ui, const char *title, bool back, bool action)
{
    if(!flux_clay_header(ui,title,back,action,&ui->header_back,&ui->header_action,
                         &ui->header_title,&ui->header_divider)){
        const int x=back?UI_MARGIN+40+UI_GAP:UI_MARGIN;
        ui->header_back=back?ui_rect(UI_MARGIN,7,40,48):ui_rect(0,0,0,0);
        ui->header_action=action?ui_rect(ui->width-UI_MARGIN-48,7,48,48):ui_rect(0,0,0,0);
        ui->header_title=ui_rect(x,0,ui->width-UI_MARGIN-x-(action?48+UI_GAP:0),62);
        ui->header_divider=ui_rect(UI_MARGIN,62,ui->width-2*UI_MARGIN,2);
    }
    const ui_rect_t title_box=ui->header_title;
    ui_font_t font=UI_FONT_24;
    while(font>UI_FONT_12 &&
          (ui_text_width(ui,title,font,UI_BOLD)>title_box.w ||
           ui_font_height(ui,font,UI_BOLD)>title_box.h))
        font=(ui_font_t)(font-1);
    /* Text and glyph use the same center of the Clay content row. */
    ui_text_fit(ui,title_box.x,ui_baseline(ui,title_box,font,UI_BOLD,UI_ALIGN_CAP_AXIS),
                title_box.w,title,font,UI_BOLD);
    if(back){
        const ui_rect_t r=ui->header_back;
        const int glyph=UI_HEADER_GLYPH;
        ui_icon(ui,UI_ICON_BACK,ui_rect(r.x+(r.w-glyph)/2,r.y+(r.h-glyph)/2,
                                       glyph,glyph),false);
    }
    ui_fill(ui,ui->header_divider);
}

void ui_text_wrap(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                  ui_weight_t weight, bool centered)
{
    if (!text || rect.w<=0 || rect.h<=0) return;
    const int line_h=ui_font_metrics(ui,font,weight).line_height;
    const int lines=rect.h/line_h;
    if (lines<1) {
        if(centered) ui_text_fit_centered(ui,rect,text,font,weight);
        else ui_text_fit(ui,rect.x,ui_text_baseline(ui,rect,font,weight),rect.w,text,font,weight);
        return;
    }
    for(int line=0;line<lines && *text;++line){
        while(*text==' ') ++text;
        if(!*text) break;
        const ui_rect_t slot=ui_rect(rect.x,rect.y+line*line_h,rect.w,line_h);
        if(line==lines-1 || ui_text_width(ui,text,font,weight)<=rect.w){
            if(centered) ui_text_fit_centered(ui,slot,text,font,weight);
            else ui_text_fit(ui,slot.x,ui_text_baseline(ui,slot,font,weight),slot.w,text,font,weight);
            break;
        }
        char part[192];
        size_t n=0,fit=0,space=0;
        while(text[n] && n<sizeof(part)-1){
            ++n;
            while(text[n] && ((unsigned char)text[n]&0xc0U)==0x80U) ++n;
            if(n>=sizeof(part)) break;
            for(size_t j=0;j<n;++j) part[j]=text[j];
            part[n]=0;
            if(ui_text_width(ui,part,font,weight)>rect.w) break;
            fit=n;
            if(text[n]==' ') space=n;
        }
        if(space) fit=space;
        if(!fit){
            ui_text_fit(ui,slot.x,ui_text_baseline(ui,slot,font,weight),slot.w,text,font,weight);
            break;
        }
        for(size_t j=0;j<fit;++j) part[j]=text[j];
        part[fit]=0;
        if(centered) ui_text_fit_centered(ui,slot,part,font,weight);
        else ui_text(ui,slot.x,ui_text_baseline(ui,slot,font,weight),part,font,weight);
        text+=fit;
    }
}

void ui_field(ui_t *ui, ui_rect_t rect, const char *label, const char *value,
              bool placeholder, bool focused, bool invalid)
{
    const bool has_label=label && label[0];
    const ui_weight_t weight=placeholder?UI_REGULAR:UI_BOLD;
    ui_font_t font=placeholder?UI_FONT_16:UI_FONT_20;
    const int label_h=has_label?ui_font_height(ui,UI_FONT_12,UI_REGULAR):0;
    const int line_h=(focused||invalid)?UI_RULE_STRONG:UI_RULE;
    const int width=rect.w-8;
    while(font>UI_FONT_12 &&
          (ui_text_width(ui,value,font,weight)>width ||
           ui_font_height(ui,font,weight)+label_h+line_h+6>rect.h))
        font=(ui_font_t)(font-1);
    const int value_h=ui_font_height(ui,font,weight);
    const int gap=rect.h>=label_h+value_h+line_h+12?6:2;
    const int rule_gap=rect.h>=label_h+value_h+line_h+gap+8?8:2;
    const int sizes[]={0,line_h};
    ui_rect_t outer[2];
    if(!flux_clay_tracks(ui,rect,true,0,rule_gap,2,sizes,outer)){
        outer[0]=ui_rect(rect.x,rect.y,rect.w,rect.h-line_h-rule_gap);
        outer[1]=ui_rect(rect.x,rect.y+rect.h-line_h,rect.w,line_h);
    }
    /* The label/value stack is centered as a group; the divider is an
     * independent track, never painted through the content. */
    const int group_h=label_h+value_h+(has_label?gap:0);
    ui_rect_t group=ui_rect(rect.x+4,outer[0].y+(outer[0].h-group_h)/2,
                            width,group_h);
    if(group.y<outer[0].y) group.y=outer[0].y;
    if(group.h>outer[0].h) group.h=outer[0].h;
    ui_rect_t cells[2];
    if(has_label){
        const int text_sizes[]={label_h,0};
        if(!flux_clay_tracks(ui,group,true,0,gap,2,text_sizes,cells)){
            cells[0]=ui_rect(group.x,group.y,group.w,label_h);
            cells[1]=ui_rect(group.x,group.y+label_h+gap,group.w,group.h-label_h-gap);
        }
        ui_text_fit(ui,cells[0].x,baseline_for(ui,cells[0],UI_FONT_12,UI_REGULAR),
                    cells[0].w,label,UI_FONT_12,UI_REGULAR);
    }else cells[1]=group;
    ui_text_fit(ui,cells[1].x,baseline_for(ui,cells[1],font,weight),
                cells[1].w,value,font,weight);
    ui_fill(ui,outer[1]);
}

void ui_checkbox(ui_t *ui, ui_rect_t rect, const char *label, bool checked)
{
    const int box=30;
    const int sizes[]={box,0};
    ui_rect_t slots[2];
    if(!flux_clay_tracks(ui,rect,false,0,UI_GAP,2,sizes,slots)){
        slots[0]=ui_rect(rect.x,rect.y,box,rect.h);
        slots[1]=ui_rect(rect.x+box+UI_GAP,rect.y,rect.w-box-UI_GAP,rect.h);
    }
    const int bx=slots[0].x;
    const int by=slots[0].y+(slots[0].h-box)/2;
    ui_frame_round(ui, ui_rect(bx, by, box, box), 2, 2);
    if (checked) {
        ui_fill_round(ui, ui_rect(bx, by, box, box), 2);
        ui_icon(ui, UI_ICON_CHECK, ui_rect(bx + 4, by + 4, box - 8, box - 8), true);
    }
    const ui_rect_t label_rect=slots[1];
    const ui_font_t font=UI_FONT_16;
    if(ui_text_width(ui,label,font,UI_REGULAR)>label_rect.w && rect.h>=60)
        ui_text_wrap(ui,label_rect,label,UI_FONT_12,UI_REGULAR,false);
    else {
        ui_font_t fitted=font;
        while(fitted>UI_FONT_12 && ui_text_width(ui,label,fitted,UI_REGULAR)>label_rect.w)
            fitted=(ui_font_t)(fitted-1);
        ui_text_fit(ui,label_rect.x,baseline_for(ui,label_rect,fitted,UI_REGULAR),
                    label_rect.w,label,fitted,UI_REGULAR);
    }
}

void ui_segment(ui_t *ui, ui_rect_t rect, const char *left, const char *right,
                int selected)
{
    ui_frame_round(ui, rect, UI_RADIUS, UI_RULE);
    const int half = rect.w / 2;
    const ui_rect_t cells[2] = {
        ui_rect(rect.x + 2, rect.y + 2, half - 3, rect.h - 4),
        ui_rect(rect.x + half + 1, rect.y + 2, rect.w - half - 3, rect.h - 4)
    };
    const char *labels[2] = {left,right};
    for(int i=0;i<2;i++){
        const ui_weight_t weight=i==selected?UI_BOLD:UI_REGULAR;
        ui_font_t font=rect.h>=52?UI_FONT_20:UI_FONT_16;
        while(font>UI_FONT_12 && ui_text_width(ui,labels[i],font,weight)>cells[i].w-8)
            font=(ui_font_t)(font-1);
        if(i==selected) ui_fill_round(ui,cells[i],UI_SMALL_RADIUS);
        fit_centered_state(ui,cells[i],labels[i],font,weight,i==selected);
    }
}

void ui_chip(ui_t *ui, int x, int y, const char *text, bool filled)
{
    const ui_font_t font = UI_FONT_12;
    const int width = ui_text_width(ui, text, font, UI_BOLD) + 2*UI_CHIP_PAD;
    const ui_rect_t rect = ui_rect(x, y, width, UI_CHIP_H);
    if (filled) {
        ui_fill_round(ui, rect, UI_CHIP_RADIUS);
        ui_inverted_text(ui,x+UI_CHIP_PAD,baseline_for(ui,rect,font,UI_BOLD),text,font,UI_BOLD);
    } else {
        ui_frame_round(ui, rect, UI_CHIP_RADIUS, UI_RULE);
        ui_text(ui,x+UI_CHIP_PAD,baseline_for(ui,rect,font,UI_BOLD),text,font,UI_BOLD);
    }
}

void ui_pill(ui_t *ui, ui_rect_t rect, const char *text, bool filled, ui_font_t font)
{
    if (filled) {
        ui_fill_round(ui, rect, rect.h / 2);
        ui_inverted_text(ui, rect.x + 12, baseline_for(ui, rect, font, UI_BOLD), text,
                         font, UI_BOLD);
    } else {
        ui_frame_round(ui, rect, rect.h / 2, 1);
        ui_text_fit(ui, rect.x + 12, baseline_for(ui, rect, font, UI_BOLD),
                    rect.w - 24, text, font, UI_BOLD);
    }
}

static void build_money(int64_t cents, flux_lang_t lang, flux_currency_t currency,
                        bool signed_amount, char *out, size_t capacity)
{
    char buffer[40];
    flux_money_format(cents, lang, currency, buffer, sizeof(buffer));
    if (signed_amount && cents > 0) {
        out[0] = '+';
        out[1] = ' ';
        flux_str_copy(out + 2, capacity > 2U ? capacity - 2U : 0U, buffer);
        return;
    }
    flux_str_copy(out, capacity, buffer);
}

void ui_money(ui_t *ui, ui_rect_t rect, int64_t cents, ui_font_t font,
              ui_weight_t weight, bool signed_amount)
{
    char buffer[48];
    build_money(cents, ui->lang, ui->currency, signed_amount, buffer, sizeof(buffer));
    const int width = ui_text_width(ui, buffer, font, weight);
    ui_text(ui, rect.x + rect.w - width, baseline_for(ui, rect, font, weight),
            buffer, font, weight);
}

void ui_money_left(ui_t *ui, int x, int baseline, int64_t cents, ui_font_t font,
                   ui_weight_t weight, bool signed_amount)
{
    char buffer[48];
    build_money(cents, ui->lang, ui->currency, signed_amount, buffer, sizeof(buffer));
    ui_text(ui, x, baseline, buffer, font, weight);
}

bool flux_clay_grid(ui_t *ui, ui_rect_t area, int rows, int columns,
                    const int *heights, int gap, ui_rect_t *out);

ui_rect_t ui_page_button_rect(ui_t *ui, bool next)
{
    const ui_rect_t area = ui_rect(UI_MARGIN,ui->height-UI_PAGE_FOOTER_H+10,
                                   ui->width-2*UI_MARGIN,64);
    ui_rect_t slots[4];
    if (flux_clay_grid(ui,area,1,4,NULL,0,slots)) return slots[next?3:0];
    const int w=area.w/4;
    return ui_rect(next?area.x+area.w-w:area.x,area.y,w,area.h);
}

static void page_append_number(char *out, size_t *used, int value)
{
    char digits[12];
    int n = 0;
    do { digits[n++] = (char)('0' + value % 10); value /= 10; } while (value);
    while (n) out[(*used)++] = digits[--n];
    out[*used] = '\0';
}

void ui_page_footer(ui_t *ui, int page, int page_count, int count, int per_page)
{
    if (page_count <= 1) return;
    const int y = ui->height - UI_PAGE_FOOTER_H;
    ui_fill_white(ui, ui_rect(0, y, ui->width, UI_PAGE_FOOTER_H));
    /* The last visible list row already supplies the section divider. */
    const ui_rect_t prev = ui_page_button_rect(ui, false);
    const ui_rect_t next = ui_page_button_rect(ui, true);
    const char *previous=ui->lang==FLUX_LANG_PT?"< Anterior":"< Previous";
    const char *following=ui->lang==FLUX_LANG_PT?"Próxima >":"Next >";
    if (page > 0) {
        if(ui_text_width(ui,previous,UI_FONT_12,UI_BOLD)>prev.w-12)
            ui_icon_button(ui,prev,UI_ICON_LEFT,false);
        else ui_button(ui,prev,previous,UI_BTN_SECONDARY);
    }
    if (page + 1 < page_count) {
        if(ui_text_width(ui,following,UI_FONT_12,UI_BOLD)>next.w-12)
            ui_icon_button(ui,next,UI_ICON_RIGHT,true);
        else ui_button(ui,next,following,UI_BTN_PRIMARY);
    }

    char label[32], range[40];
    size_t used = 0;
    page_append_number(label, &used, page + 1);
    label[used++] = ' '; label[used++] = '/'; label[used++] = ' ';
    page_append_number(label, &used, page_count);
    used = 0;
    page_append_number(range, &used, page * per_page + 1);
    range[used++] = '-';
    const int end = (page + 1) * per_page;
    page_append_number(range, &used, end < count ? end : count);
    const char *sep = ui->lang == FLUX_LANG_PT ? " de " : " of ";
    while (*sep) range[used++] = *sep++;
    page_append_number(range, &used, count);
    const int x = prev.x + prev.w + 8;
    const int w = next.x - x - 8;
    ui_rect_t slots[2];
    const int sizes[]={ui_font_height(ui,UI_FONT_20,UI_BOLD),
                       ui_font_height(ui,UI_FONT_12,UI_REGULAR)};
    const int gap=UI_SPACE_4, height=sizes[0]+sizes[1]+gap;
    const ui_rect_t area=ui_rect(x,y+(UI_PAGE_FOOTER_H-height)/2,w,height);
    if(!flux_clay_tracks(ui,area,true,0,gap,2,sizes,slots)){
        slots[0]=ui_rect(area.x,area.y,area.w,sizes[0]);
        slots[1]=ui_rect(area.x,area.y+sizes[0]+gap,area.w,sizes[1]);
    }
    ui_text_fit_centered(ui,slots[0],label,UI_FONT_20,UI_BOLD);
    ui_text_fit_centered(ui,slots[1],range,UI_FONT_12,UI_REGULAR);
}

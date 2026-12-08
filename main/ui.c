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
    if(axis==UI_ALIGN_ASCENT_AXIS && rect.h>=m.height){
        /* Center the useful ascent; keep the entire font envelope inside
         * the allocated leaf. Quantization happens only in the renderer. */
        const int ideal=rect.y+(rect.h+m.ascent)/2;
        const int bottom=rect.y+rect.h-m.descent;
        return ideal<bottom?ideal:bottom;
    }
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
    ui_text(ui, rect.x + (rect.w - width) / 2,
            ui_baseline(ui,rect,font,weight,UI_ALIGN_ASCENT_AXIS),
            text, font, weight);
}

void ui_text_right(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                   ui_weight_t weight)
{
    const int width = ui_text_width(ui, text, font, weight);
    ui_text(ui, rect.x + rect.w - width,
            ui_baseline(ui,rect,font,weight,UI_ALIGN_ASCENT_AXIS),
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
    const int y=ui_baseline(ui,rect,font,weight,UI_ALIGN_ASCENT_AXIS);
    ui_inverted_text(ui,rect.x+(rect.w-width)/2,y,text,font,weight);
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

/* Native rasterization consumes component geometry. Never recompute child
 * boxes here; only the final baseline and glyph raster are renderer concerns. */
void ui_label_box(ui_t *ui,ui_rect_t rect,const char *text,ui_font_t preferred,
                  ui_weight_t weight,bool right,bool centered,bool inverse)
{
    if(!text||rect.w<=0||rect.h<=0)return;
    const ui_font_t font=ui_fit_font(ui,rect,text,preferred,weight);
    if(ui_font_height(ui,font,weight)>rect.h)return;
    char buffer[192];
    const char *shown=fit_text(ui,text,rect.w,font,weight,buffer,sizeof(buffer));
    if(!shown)return;
    const int width=ui_text_width(ui,shown,font,weight);
    const int x=right?rect.x+rect.w-width:centered?rect.x+(rect.w-width)/2:rect.x;
    const int y=ui_baseline(ui,rect,font,weight,UI_ALIGN_ASCENT_AXIS);
    if(inverse)ui_inverted_text(ui,x,y,shown,font,weight);
    else ui_text(ui,x,y,shown,font,weight);
}

static void control_label_aligned(ui_t *ui,ui_rect_t area,const char *text,ui_font_t preferred,
                      ui_weight_t weight,bool inverse,bool centered)
{
    const ui_control_text_t m=ui_measure_control_text(ui,area,text,preferred,weight);
    if(!m.split){
        ui_label_box(ui,area,text,m.font,weight,false,centered,inverse);
        return;
    }
    char line[192];
    for(int i=0;i<m.split;++i)line[i]=text[i];
    line[m.split]=0;
    const ui_font_metrics_t fm=ui_font_metrics(ui,m.font,weight);
    const int pitch=fm.line_height;
    /* Center the span from first ascent to last baseline. Keep full line
     * pitch, so descenders cannot collide with the following line. */
    const int useful=pitch+fm.ascent;
    int y=area.y+(area.h-useful)/2;
    const int limit=area.y+area.h-m.height;
    if(y>limit)y=limit;
    const char *parts[]={line,text+m.split+1};
    for(int i=0;i<2;++i){
        const int width=ui_text_width(ui,parts[i],m.font,weight);
        const int x=centered?area.x+(area.w-width)/2:area.x;
        const int baseline=y+fm.ascent+i*pitch;
        if(inverse)ui_inverted_text(ui,x,baseline,parts[i],m.font,weight);
        else ui_text(ui,x,baseline,parts[i],m.font,weight);
    }
}

void ui_control_label(ui_t *ui,ui_rect_t area,const char *text,ui_font_t preferred,
                      ui_weight_t weight,bool inverse)
{
    control_label_aligned(ui,area,text,preferred,weight,inverse,true);
}

void ui_editor_value(ui_t *ui,ui_rect_t area,const char *text)
{
    const int max_width=area.w-UI_SPACE_8;
    while(*text&&ui_text_width(ui,text,UI_TYPE_BODY_STRONG,UI_BOLD)>max_width){
        ++text;while(((unsigned char)*text&0xc0U)==0x80U)++text;
    }
    const int width=ui_text_width(ui,text,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int baseline=ui_text_baseline(ui,area,UI_TYPE_BODY_STRONG,UI_BOLD);
    ui_text(ui,area.x,baseline,text,UI_TYPE_BODY_STRONG,UI_BOLD);
    ui_fill(ui,ui_rect(area.x+width+UI_SPACE_2,
                      baseline-ui_font_ascent(ui,UI_TYPE_BODY_STRONG,UI_BOLD),
                      UI_RULE,ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD)));
}

void ui_button(ui_t *ui,ui_rect_t rect,const char *label,ui_button_style_t style)
{
    const ui_font_t font=rect.h>=UI_CONTROL_H?UI_TYPE_BODY_STRONG:UI_TYPE_BODY;
    const ui_weight_t weight=style==UI_BTN_GHOST?UI_REGULAR:UI_BOLD;
    ui_button_geometry_t g;
    if(!ui_layout_button(ui,rect,label,font,weight,false,&g))return;
    if(style==UI_BTN_PRIMARY)ui_fill_round(ui,g.hit,UI_RADIUS);
    else if(style==UI_BTN_SECONDARY)ui_frame_round(ui,g.hit,UI_RADIUS,UI_RULE);
    ui_control_label(ui,g.label,label,font,weight,style==UI_BTN_PRIMARY);
}

void ui_icon_button(ui_t *ui,ui_rect_t rect,ui_icon_t icon,bool filled)
{
    ui_button_geometry_t g;
    if(!ui_layout_button(ui,rect,NULL,UI_TYPE_BODY,UI_REGULAR,true,&g))return;
    if(filled)ui_fill_round(ui,g.hit,UI_RADIUS);
    else ui_frame_round(ui,g.hit,UI_RADIUS,UI_RULE);
    ui_icon(ui,icon,g.glyph,filled);
}

void ui_header(ui_t *ui,const char *title,bool back,bool action)
{
    ui_header_geometry_t g;
    if(!ui_layout_header(ui,back,action,&g)){
        ui->header_back=ui->header_action=ui->header_title=ui->header_divider=ui_rect(0,0,0,0);
        return;
    }
    ui->header_back=g.back;ui->header_action=g.action;
    ui->header_title=g.title;ui->header_divider=g.rule;
    const ui_font_t font=ui_fit_font(ui,g.title,title,UI_TYPE_TITLE,UI_BOLD);
    if(ui_text_width(ui,title,font,UI_BOLD)>g.title.w)
        control_label_aligned(ui,g.title,title,UI_TYPE_TITLE,UI_BOLD,false,false);
    else
        ui_text_fit(ui,g.title.x,ui_baseline(ui,g.title,font,UI_BOLD,UI_ALIGN_CAP_AXIS),
                    g.title.w,title,font,UI_BOLD);
    if(back)ui_icon(ui,UI_ICON_BACK,g.glyph,false);
    ui_fill(ui,g.rule);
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

void ui_field(ui_t *ui,ui_rect_t rect,const char *label,const char *value,
              bool placeholder,bool focused,bool invalid)
{
    ui_field_geometry_t g;
    if(!ui_layout_field(ui,rect,label,value,placeholder,focused||invalid,&g))return;
    if(label&&label[0])ui_label_box(ui,g.label,label,UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
    ui_label_box(ui,g.value,value,g.value_font,placeholder?UI_REGULAR:UI_BOLD,false,false,false);
    ui_fill(ui,g.rule);
}

void ui_checkbox(ui_t *ui,ui_rect_t rect,const char *label,bool checked)
{
    ui_checkbox_geometry_t g;
    if(!ui_layout_checkbox(ui,rect,&g))return;
    if(checked){
        ui_fill_round(ui,g.content,UI_SMALL_RADIUS);
        ui_icon(ui,UI_ICON_CHECK,g.mark,true);
    }else ui_frame_round(ui,g.content,UI_SMALL_RADIUS,UI_RULE);
    if(ui_text_width(ui,label,UI_TYPE_BODY,UI_REGULAR)>g.label.w && g.label.h>=60)
        ui_text_wrap(ui,g.label,label,UI_TYPE_CAPTION,UI_REGULAR,false);
    else ui_label_box(ui,g.label,label,UI_TYPE_BODY,UI_REGULAR,false,false,false);
}

ui_segment_geometry_t ui_segment(ui_t *ui,ui_rect_t rect,const char *left,const char *right,
                                 int selected)
{
    ui_segment_geometry_t g;
    if(!ui_layout_segment(ui,rect,&g))return g;
    ui_frame_round(ui,rect,UI_RADIUS,UI_RULE);
    const char *labels[]={left,right};
    const ui_font_t preferred=rect.h>=52?UI_TYPE_BODY_STRONG:UI_TYPE_BODY;
    /* Both options use the same size and weight; selected is expressed by fill,
     * not by a change of text width or baseline. */
    ui_font_t font=preferred;
    for(int i=0;i<2;++i){
        const ui_control_text_t m=ui_measure_control_text(ui,g.label[i],labels[i],font,UI_BOLD);
        if(m.font<font)font=m.font;
    }
    for(int i=0;i<2;++i){
        if(i==selected)ui_fill_round(ui,g.face[i],UI_SMALL_RADIUS);
        ui_control_label(ui,g.label[i],labels[i],font,UI_BOLD,i==selected);
    }
    return g;
}

void ui_chip(ui_t *ui, int x, int y, const char *text, bool filled)
{
    const ui_font_t font = UI_FONT_12;
    const int width = ui_text_width(ui, text, font, UI_BOLD) + 2*UI_CHIP_PAD;
    const ui_rect_t rect = ui_rect(x, y, width, UI_CHIP_H);
    if (filled) {
        ui_fill_round(ui, rect, UI_CHIP_RADIUS);
        ui_label_box(ui,ui_rect(x+UI_CHIP_PAD,y+UI_RULE,rect.w-2*UI_CHIP_PAD,rect.h-2*UI_RULE),
                     text,font,UI_BOLD,false,true,true);
    } else {
        ui_frame_round(ui, rect, UI_CHIP_RADIUS, UI_RULE);
        ui_label_box(ui,ui_rect(x+UI_CHIP_PAD,y+UI_RULE,rect.w-2*UI_CHIP_PAD,rect.h-2*UI_RULE),
                     text,font,UI_BOLD,false,true,false);
    }
}

void ui_pill(ui_t *ui, ui_rect_t rect, const char *text, bool filled, ui_font_t font)
{
    if (filled) {
        ui_fill_round(ui, rect, rect.h / 2);
        ui_label_box(ui,ui_rect(rect.x+UI_SPACE_12,rect.y+UI_RULE,rect.w-2*UI_SPACE_12,rect.h-2*UI_RULE),
                     text,font,UI_BOLD,false,false,true);
    } else {
        ui_frame_round(ui, rect, rect.h / 2, 1);
        ui_label_box(ui,ui_rect(rect.x+UI_SPACE_12,rect.y+UI_RULE,rect.w-2*UI_SPACE_12,rect.h-2*UI_RULE),
                     text,font,UI_BOLD,false,false,false);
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

ui_rect_t ui_page_button_rect(ui_t *ui,bool next)
{
    ui_pagination_geometry_t g;
    if(!ui_layout_pagination(ui,&g))return ui_rect(0,0,0,0);
    return next?g.next:g.prev;
}

static void page_append_number(char *out, size_t *used, int value)
{
    char digits[12];
    int n = 0;
    do { digits[n++] = (char)('0' + value % 10); value /= 10; } while (value);
    while (n) out[(*used)++] = digits[--n];
    out[*used] = '\0';
}

ui_pagination_geometry_t ui_page_footer(ui_t *ui, int page, int page_count, int count, int per_page)
{
    ui_pagination_geometry_t g={0};
    if(page_count<=1||!ui_layout_pagination(ui,&g))return g;
    const int y = ui->height - UI_PAGE_FOOTER_H;
    ui_fill_white(ui, ui_rect(0, y, ui->width, UI_PAGE_FOOTER_H));
    /* The last visible list row already supplies the section divider. */
    const ui_rect_t prev=g.prev,next=g.next;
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
    ui_label_box(ui,g.page,label,UI_TYPE_BODY_STRONG,UI_BOLD,false,true,false);
    ui_label_box(ui,g.range,range,UI_TYPE_CAPTION,UI_REGULAR,false,true,false);
    return g;
}

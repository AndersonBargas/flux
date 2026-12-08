#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common.h"
#include "u8g2.h"
#include "ui_tokens.h"

/* Shared screen pagination geometry, including non-touch navigation. */
#define UI_LIST_TOP (UI_HEADER_H+18)
#define UI_BALANCE_TOP 198
#define UI_TIMELINE_TOP (UI_HEADER_H+18)
#define UI_TIMELINE_STRIDE(w,h) ((h)>(w)?156:90)
#define UI_REMINDERS_TOP (UI_HEADER_H+48)
#define UI_REMINDERS_STRIDE(w,h) ((h)>(w)?196:108)
#define UI_ACCOUNT_STRIDE(w,h) ((h)>(w)?164:86)
#define UI_ENTRY_STRIDE 86
#define UI_RULES_STRIDE(w,h) ((h)>(w)?180:104)
#define UI_PICKER_TOP (UI_HEADER_H+UI_SPACE_16)
#define UI_PICKER_STRIDE(w,h) ((h)>(w)?92:86)


typedef enum {
    UI_FONT_12 = 0,
    UI_FONT_16,
    UI_FONT_20,
    UI_FONT_24,
    UI_FONT_28,
    UI_FONT_40,
    UI_FONT_COUNT,
} ui_font_t;

typedef enum {
    UI_REGULAR = 0,
    UI_BOLD = 1,
} ui_weight_t;

/* Semantic roles are stable even when a bitmap face changes. */
#define UI_TYPE_CAPTION UI_FONT_12
#define UI_TYPE_BODY UI_FONT_16
#define UI_TYPE_BODY_STRONG UI_FONT_20
#define UI_TYPE_TITLE UI_FONT_24
#define UI_TYPE_HEADLINE UI_FONT_28
#define UI_TYPE_DISPLAY UI_FONT_40

typedef struct {
    int ascent;
    int descent; /* positive distance below baseline */
    int cap_height;
    int height;
    int line_height;
} ui_font_metrics_t;

typedef enum {
    UI_ALIGN_FONT_BOX,
    UI_ALIGN_CAP_AXIS,
    UI_ALIGN_ASCENT_AXIS, /* optical center; clamp to keep descenders in bounds */
} ui_text_axis_t;

typedef enum {
    UI_BTN_PRIMARY = 0,
    UI_BTN_SECONDARY,
    UI_BTN_GHOST,
} ui_button_style_t;

typedef enum {
    UI_ICON_PLUS = 0,
    UI_ICON_CLOCK,
    UI_ICON_WALLET,
    UI_ICON_BELL,
    UI_ICON_BOOK,
    UI_ICON_SLIDERS,
    UI_ICON_BACK,
    UI_ICON_RIGHT,
    UI_ICON_LEFT,
    UI_ICON_UP,
    UI_ICON_DOWN,
    UI_ICON_CHECK,
    UI_ICON_TRASH,
    UI_ICON_CALENDAR,
    UI_ICON_REPEAT,
    UI_ICON_ALERT,
    UI_ICON_DOT,
    UI_ICON_IN,
    UI_ICON_OUT,
} ui_icon_t;

typedef struct {
    int16_t x;
    int16_t y;
    int16_t w;
    int16_t h;
} ui_rect_t;

typedef struct {
    u8g2_t *g;
    int width;
    int height;
    flux_lang_t lang;
    flux_currency_t currency;
    int scale; /* 1 = native layout, 2 = compact 400x240/240x400 layout */
    unsigned clay_layouts;
    unsigned clay_fallbacks;
    ui_rect_t header_back, header_action, header_title, header_divider;
} ui_t;

void ui_init(ui_t *ui, u8g2_t *g, int width, int height, flux_lang_t lang,
             flux_currency_t currency);
void ui_set_language(ui_t *ui, flux_lang_t lang, flux_currency_t currency);
void ui_set_scale(ui_t *ui, int scale);

bool ui_rect_contains(ui_rect_t rect, int x, int y);
ui_rect_t ui_rect(int x, int y, int w, int h);
ui_rect_t ui_content_rect(const ui_t *ui);
ui_rect_t ui_back_rect(void);
ui_rect_t ui_header_action_rect(const ui_t *ui);
ui_rect_t ui_sheet_rect(const ui_t *ui, int height);
ui_rect_t ui_dialog_rect(const ui_t *ui, int width, int height);

/* Rasterize shared edges, never independently round positions and lengths. */
ui_rect_t ui_raster_rect(const ui_t *ui, ui_rect_t rect);
void ui_clear(ui_t *ui);
void ui_set_font(ui_t *ui, ui_font_t font, ui_weight_t weight);
ui_font_metrics_t ui_font_metrics(ui_t *ui, ui_font_t font, ui_weight_t weight);
int ui_baseline(ui_t *ui, ui_rect_t rect, ui_font_t font, ui_weight_t weight,
                ui_text_axis_t axis);
int ui_font_ascent(ui_t *ui, ui_font_t font, ui_weight_t weight);
int ui_font_height(ui_t *ui, ui_font_t font, ui_weight_t weight);
int ui_text_baseline(ui_t *ui, ui_rect_t rect, ui_font_t font, ui_weight_t weight);
int ui_text_width(ui_t *ui, const char *text, ui_font_t font, ui_weight_t weight);
void ui_text(ui_t *ui, int x, int baseline, const char *text, ui_font_t font,
             ui_weight_t weight);
void ui_text_centered(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                      ui_weight_t weight);
void ui_text_right(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                   ui_weight_t weight);
/* Draws a UTF-8 prefix that fits max_width, appending "..." when truncated. */
void ui_text_fit(ui_t *ui, int x, int baseline, int max_width, const char *text,
                 ui_font_t font, ui_weight_t weight);
void ui_text_fit_centered(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                          ui_weight_t weight);
/* Word-wrap within a bounded rectangle; never split a UTF-8 sequence. */
void ui_text_wrap(ui_t *ui, ui_rect_t rect, const char *text, ui_font_t font,
                  ui_weight_t weight, bool centered);

void ui_fill(ui_t *ui, ui_rect_t rect);
void ui_fill_white(ui_t *ui, ui_rect_t rect);
void ui_frame(ui_t *ui, ui_rect_t rect, int thickness);
void ui_fill_round(ui_t *ui, ui_rect_t rect, int radius);
void ui_frame_round(ui_t *ui, ui_rect_t rect, int radius, int thickness);
void ui_inverted_frame_round(ui_t *ui, ui_rect_t rect, int radius, int thickness);
void ui_line(ui_t *ui, int x0, int y0, int x1, int y1, int thickness);
void ui_divider(ui_t *ui, int x, int y, int width);
void ui_inverted_text(ui_t *ui, int x, int baseline, const char *text,
                      ui_font_t font, ui_weight_t weight);
void ui_inverted_text_centered(ui_t *ui, ui_rect_t rect, const char *text,
                               ui_font_t font, ui_weight_t weight);

void ui_icon(ui_t *ui, ui_icon_t icon, ui_rect_t rect, bool inverted);
void ui_icon_tile(ui_t *ui, ui_rect_t rect, ui_icon_t icon, bool badge);
void ui_button(ui_t *ui, ui_rect_t rect, const char *label, ui_button_style_t style);
void ui_icon_button(ui_t *ui, ui_rect_t rect, ui_icon_t icon, bool filled);
void ui_header(ui_t *ui, const char *title, bool back, bool action);
/* A declarative component tree. Parent indices precede their children.
 * width/height: 0 = GROW, -1 = FIT, positive = FIXED. Layout only. */
typedef struct {
    int parent, width, height;
    int pad_x, pad_y, gap;
    bool vertical, center_x, center_y;
} ui_layout_node_t;

void ui_clay_memory_stats(uint32_t *capacity,uint32_t *minimum,uint32_t *peak);
bool ui_component_layout(ui_t *ui, ui_rect_t area,
                         const ui_layout_node_t *nodes, int count,
                         ui_rect_t *boxes);

typedef struct { ui_rect_t hit[2], face[2], label[2]; } ui_segment_geometry_t;
typedef struct { ui_rect_t hit, label, value, rule; ui_font_t value_font; } ui_field_geometry_t;
typedef struct { ui_rect_t hit, content, mark, label; } ui_checkbox_geometry_t;
typedef struct { ui_rect_t hit, label, glyph; } ui_button_geometry_t;
typedef struct { ui_rect_t prev, next, page, range; } ui_pagination_geometry_t;
typedef struct { ui_rect_t back, glyph, title, action, rule; } ui_header_geometry_t;
typedef struct { ui_rect_t minus, plus, value, rule; } ui_stepper_geometry_t;
typedef struct { ui_rect_t label, value, action, rule; } ui_editor_geometry_t;
typedef struct { ui_rect_t title, message, cancel, confirm; ui_font_t title_font; } ui_dialog_geometry_t;
bool ui_layout_header(ui_t *ui, bool back, bool action, ui_header_geometry_t *out);
bool ui_layout_stepper(ui_t *ui, ui_rect_t area, ui_stepper_geometry_t *out);
bool ui_layout_editor(ui_t *ui, ui_rect_t area, bool action, ui_editor_geometry_t *out);
bool ui_layout_confirmation(ui_t *ui, ui_rect_t card, const char *title, ui_dialog_geometry_t *out);
ui_segment_geometry_t ui_settings_section(ui_t *ui, ui_rect_t area, const char *title,
                                         const char *hint, const char *left,
                                         const char *right, int selected);


bool ui_layout_button(ui_t *ui, ui_rect_t rect, const char *label,
                      ui_font_t font, ui_weight_t weight, bool icon,
                      ui_button_geometry_t *out);
bool ui_layout_field(ui_t *ui, ui_rect_t rect, const char *label,
                     const char *value, bool placeholder, bool active,
                     ui_field_geometry_t *out);
bool ui_layout_checkbox(ui_t *ui, ui_rect_t rect, ui_checkbox_geometry_t *out);
bool ui_layout_segment(ui_t *ui, ui_rect_t rect, ui_segment_geometry_t *out);
bool ui_layout_pagination(ui_t *ui, ui_pagination_geometry_t *out);
bool ui_layout_row(ui_t *ui, ui_rect_t row, int metadata_rows, ui_rect_t *slots);
ui_rect_t ui_empty_state(ui_t *ui, ui_rect_t area, ui_icon_t icon,
                         const char *title, const char *hint, const char *cta);
/* Bounded two-line action/title text. Complete=false exposes unavoidable
 * ellipsis rather than silently treating truncated essential labels as valid. */
typedef struct {
    ui_font_t font;
    int width, height, split;
    bool complete;
} ui_control_text_t;
ui_control_text_t ui_measure_control_text(ui_t *ui, ui_rect_t area,
                                         const char *text, ui_font_t preferred,
                                         ui_weight_t weight);
void ui_control_label_left(ui_t *ui,ui_rect_t area,const char *text,ui_font_t preferred,
                           ui_weight_t weight,bool inverse);
void ui_control_label(ui_t *ui, ui_rect_t area, const char *text,
                      ui_font_t preferred, ui_weight_t weight, bool inverse);
void ui_editor_value(ui_t *ui, ui_rect_t area, const char *text);
ui_font_t ui_fit_font(ui_t *ui, ui_rect_t rect, const char *text,
                      ui_font_t preferred, ui_weight_t weight);
void ui_label_box(ui_t *ui, ui_rect_t rect, const char *text,
                  ui_font_t preferred, ui_weight_t weight,
                  bool right, bool centered, bool inverse);

bool flux_clay_tracks(ui_t *ui, ui_rect_t area, bool vertical, int padding,
                      int gap, int count, const int *sizes, ui_rect_t *out);
void ui_field(ui_t *ui, ui_rect_t rect, const char *label, const char *value,
              bool placeholder, bool focused, bool invalid);
void ui_checkbox(ui_t *ui, ui_rect_t rect, const char *label, bool checked);
ui_segment_geometry_t ui_segment(ui_t *ui, ui_rect_t rect, const char *left, const char *right,
                int selected);
void ui_chip(ui_t *ui, int x, int y, const char *text, bool filled);
void ui_money(ui_t *ui, ui_rect_t rect, int64_t cents, ui_font_t font,
              ui_weight_t weight, bool signed_amount);
void ui_money_left(ui_t *ui, int x, int baseline, int64_t cents, ui_font_t font,
                   ui_weight_t weight, bool signed_amount);
void ui_pill(ui_t *ui, ui_rect_t rect, const char *text, bool filled, ui_font_t font);
/* Shared geometry for rendering and navigation, in virtual pixels. */
static inline int ui_page_capacity(int height, int top, int stride)
{
    const int count = (height - UI_PAGE_FOOTER_H - top) / stride;
    return count > 0 ? count : 1;
}
ui_rect_t ui_page_button_rect(ui_t *ui, bool next);
ui_pagination_geometry_t ui_page_footer(ui_t *ui, int page, int page_count, int count, int per_page);

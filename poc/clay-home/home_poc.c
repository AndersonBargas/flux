/*
 * Experimental Clay home-layout PoC. Not linked into Flux.
 *
 * One component tree is rendered at five logical sizes. The renderer is
 * intentionally a small 1-bit adapter over Flux's canvas/u8g2 fonts; it does
 * not use the production screens, app state, financial model or persistence.
 */
#define CLAY_IMPLEMENTATION
#include "clay.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "canvas.h"
#include "u8g2.h"

extern const uint8_t u8g2_font_solar_os_default_b_12_tf[];
extern const uint8_t u8g2_font_solar_os_default_b_16_tf[];
extern const uint8_t u8g2_font_solar_os_default_b_20_tf[];
extern const uint8_t u8g2_font_solar_os_default_b_28_tf[];
extern const uint8_t u8g2_font_solar_os_default_b_40_tf[];
extern const uint8_t u8g2_font_solar_os_default_r_12_tf[];
extern const uint8_t u8g2_font_solar_os_default_r_16_tf[];
extern const uint8_t u8g2_font_solar_os_default_r_20_tf[];
extern const uint8_t u8g2_font_solar_os_default_r_28_tf[];
extern const uint8_t u8g2_font_solar_os_default_r_40_tf[];

enum {
    FONT_B12 = 0,
    FONT_B16,
    FONT_B20,
    FONT_B28,
    FONT_B40,
    FONT_R12,
    FONT_R16,
    FONT_R20,
    FONT_R28,
    FONT_R40,
};

static const uint8_t *font_data(int id)
{
    switch (id) {
    case FONT_B12: return u8g2_font_solar_os_default_b_12_tf;
    case FONT_B16: return u8g2_font_solar_os_default_b_16_tf;
    case FONT_B20: return u8g2_font_solar_os_default_b_20_tf;
    case FONT_B28: return u8g2_font_solar_os_default_b_28_tf;
    case FONT_B40: return u8g2_font_solar_os_default_b_40_tf;
    case FONT_R16: return u8g2_font_solar_os_default_r_16_tf;
    case FONT_R20: return u8g2_font_solar_os_default_r_20_tf;
    case FONT_R28: return u8g2_font_solar_os_default_r_28_tf;
    case FONT_R40: return u8g2_font_solar_os_default_r_40_tf;
    case FONT_R12:
    default: return u8g2_font_solar_os_default_r_12_tf;
    }
}

static void set_font(u8g2_t *g, int id)
{
    u8g2_SetFont(g, font_data(id));
}

static Clay_String clay_string(const char *text)
{
    return (Clay_String){
        .isStaticallyAllocated = true,
        .length = (int32_t)strlen(text),
        .chars = text
    };
}

static void copy_slice(char *out, size_t cap, Clay_StringSlice slice)
{
    if (cap == 0U) {
        return;
    }
    size_t n = (size_t)slice.length;
    if (n >= cap) {
        n = cap - 1U;
    }
    if (n > 0U) {
        memcpy(out, slice.chars, n);
    }
    out[n] = '\0';
}

static Clay_Dimensions measure_text(Clay_StringSlice text,
                                    Clay_TextElementConfig *config,
                                    void *user_data)
{
    (void)user_data;
    char buffer[256];
    copy_slice(buffer, sizeof(buffer), text);
    (void)config;
    u8g2_t *g = (u8g2_t *)user_data;
    set_font(g, (int)config->fontId);
    const int width = (int)u8g2_GetUTF8Width(g, buffer);
    const int height = (int)(u8g2_GetAscent(g) - u8g2_GetDescent(g));
    return (Clay_Dimensions){.width = (float)width, .height = (float)height};
}

static void set_ink(u8g2_t *g, Clay_Color color)
{
    const float luminance = color.r + color.g + color.b;
    u8g2_SetDrawColor(g, luminance < 384.0f ? 1 : 0);
}

static void draw_rectangle(u8g2_t *g, Clay_BoundingBox box,
                           Clay_Color color, float radius)
{
    if (color.a <= 0.0f) {
        return;
    }
    set_ink(g, color);
    const int x = (int)(box.x + 0.5f);
    const int y = (int)(box.y + 0.5f);
    const int w = (int)(box.width + 0.5f);
    const int h = (int)(box.height + 0.5f);
    if (radius > 0.5f) {
        u8g2_DrawRBox(g, x, y, w, h, (int)(radius + 0.5f));
    } else {
        u8g2_DrawBox(g, x, y, w, h);
    }
}

static void draw_border(u8g2_t *g, Clay_BoundingBox box, Clay_Color color,
                        float radius, int thickness)
{
    if (color.a <= 0.0f || thickness <= 0) {
        return;
    }
    set_ink(g, color);
    const int x = (int)(box.x + 0.5f);
    const int y = (int)(box.y + 0.5f);
    const int w = (int)(box.width + 0.5f);
    const int h = (int)(box.height + 0.5f);
    const int r = radius > 0.5f ? (int)(radius + 0.5f) : 1;
    for (int i = 0; i < thickness; i++) {
        u8g2_DrawRFrame(g, x + i, y + i, w - i * 2, h - i * 2, r);
    }
}

static void draw_text(u8g2_t *g, Clay_BoundingBox box,
                      Clay_TextRenderData data)
{
    char buffer[256];
    copy_slice(buffer, sizeof(buffer), data.stringContents);
    set_font(g, (int)data.fontId);
    set_ink(g, data.textColor);
    const int x = (int)(box.x + 0.5f);
    const int baseline = (int)(box.y + 0.5f) + (int)u8g2_GetAscent(g);
    u8g2_DrawUTF8(g, x, baseline, buffer);
}

static void render_commands(u8g2_t *g, Clay_RenderCommandArray commands)
{
    for (int32_t i = 0; i < commands.length; i++) {
        Clay_RenderCommand *cmd = Clay_RenderCommandArray_Get(&commands, i);
        switch (cmd->commandType) {
        case CLAY_RENDER_COMMAND_TYPE_RECTANGLE:
            draw_rectangle(g, cmd->boundingBox,
                           cmd->renderData.rectangle.backgroundColor,
                           cmd->renderData.rectangle.cornerRadius.topLeft);
            break;
        case CLAY_RENDER_COMMAND_TYPE_BORDER: {
            const int thickness = (int)cmd->renderData.border.width.left;
            draw_border(g, cmd->boundingBox, cmd->renderData.border.color,
                        cmd->renderData.border.cornerRadius.topLeft, thickness);
            break;
        }
        case CLAY_RENDER_COMMAND_TYPE_TEXT:
            draw_text(g, cmd->boundingBox, cmd->renderData.text);
            break;
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_START:
        case CLAY_RENDER_COMMAND_TYPE_SCISSOR_END:
        case CLAY_RENDER_COMMAND_TYPE_IMAGE:
        case CLAY_RENDER_COMMAND_TYPE_CUSTOM:
        case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_START:
        case CLAY_RENDER_COMMAND_TYPE_OVERLAY_COLOR_END:
        case CLAY_RENDER_COMMAND_TYPE_NONE:
        default:
            break;
        }
    }
}

typedef struct {
    const char *title;
    const char *hint;
    const char *glyph;
    bool primary;
} HomeCard;

static const HomeCard HOME_CARDS[] = {
    {"New entry", "Record money in or out", "+", true},
    {"Timeline", "What happened, in order", "T", false},
    {"Balance", "$ 15,584.30", "$", false},
    {"Reminders", "2 due today", "!", false},
    {"Registrations", "Accounts, entries, repeats", "=", false},
    {"Settings", "Language and currency", "*", false},
};

typedef struct {
    int width;
    int height;
    int columns;
    int card_height;
    int icon_size;
    int gap;
    int margin;
    int brand_font;
    int title_font;
    int hint_font;
    int header_font;
    bool compact;
    bool portrait;
} Layout;

static Layout layout_for(int width, int height)
{
    const bool compact = width < 420 || height < 420;
    const bool portrait = height > width;
    Layout l = {
        .width = width,
        .height = height,
        .columns = width >= 1100 ? 3 : (width >= 700 ? 2 : (width >= 360 ? 2 : 1)),
        .compact = compact,
        .portrait = portrait,
        .gap = compact ? 8 : 12,
        .margin = compact ? 16 : 24,
        .icon_size = compact ? 22 : 32,
        .brand_font = compact ? FONT_B20 : (width >= 1100 ? FONT_B40 : FONT_B28),
        .title_font = compact ? FONT_B16 : (width >= 1100 ? FONT_B28 : FONT_B20),
        .hint_font = width >= 1100 ? FONT_R16 : FONT_R12,
        .header_font = FONT_R12,
    };
    if (portrait && width < 600) {
        l.columns = 1;
    }
    if (portrait) {
        l.card_height = 90;
    } else if (compact) {
        l.card_height = 62;
    } else if (height >= 1000) {
        l.card_height = 210;
    } else if (height >= 700) {
        l.card_height = 140;
    } else {
        l.card_height = 106;
    }
    return l;
}

static Clay_Color ink(void)
{
    return (Clay_Color){0, 0, 0, 255};
}

static Clay_Color paper(void)
{
    return (Clay_Color){255, 255, 255, 255};
}

static void home_card(const Layout *l, const HomeCard *card, int index)
{
    const Clay_Color fg = card->primary ? paper() : ink();
    const Clay_Color bg = card->primary ? ink() : paper();
    const int pad = l->compact ? 8 : 12;
    CLAY(CLAY_IDI("card", index), {
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_GROW(0),
                .height = CLAY_SIZING_FIXED(l->card_height)
            },
            .padding = {pad, pad, pad, pad},
            .childGap = l->compact ? 4 : 8,
            .childAlignment = {
                .x = CLAY_ALIGN_X_LEFT,
                .y = CLAY_ALIGN_Y_CENTER
            },
            .layoutDirection = CLAY_LEFT_TO_RIGHT
        },
        .backgroundColor = bg,
        .cornerRadius = CLAY_CORNER_RADIUS(10),
        .border = {
            .width = CLAY_BORDER_OUTSIDE(2),
            .color = fg
        }
    }) {
        CLAY(CLAY_IDI("icon-box", index), {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_FIXED(l->icon_size),
                    .height = CLAY_SIZING_FIXED(l->icon_size)
                },
                .childAlignment = {
                    .x = CLAY_ALIGN_X_CENTER,
                    .y = CLAY_ALIGN_Y_CENTER
                }
            },
            .cornerRadius = CLAY_CORNER_RADIUS(6),
            .border = {
                .width = CLAY_BORDER_OUTSIDE(2),
                .color = fg
            }
        }) {
            CLAY_TEXT(clay_string(card->glyph), CLAY_TEXT_CONFIG({
                .fontId = FONT_B16,
                .fontSize = 16,
                .textColor = fg
            }));
        }
        CLAY(CLAY_IDI("text-column", index), {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIT(0)
                },
                .childGap = 2,
                .layoutDirection = CLAY_TOP_TO_BOTTOM
            }
        }) {
            CLAY_TEXT(clay_string(card->title), CLAY_TEXT_CONFIG({
                .fontId = l->title_font,
                .fontSize = (uint16_t)(l->title_font == FONT_B16 ? 16 :
                                      (l->title_font == FONT_B28 ? 28 : 20)),
                .textColor = fg,
                .wrapMode = CLAY_TEXT_WRAP_NONE
            }));
            if (!l->compact) {
                CLAY_TEXT(clay_string(card->hint), CLAY_TEXT_CONFIG({
                    .fontId = l->hint_font,
                    .fontSize = (uint16_t)(l->hint_font == FONT_R16 ? 16 : 12),
                    .textColor = fg,
                    .wrapMode = CLAY_TEXT_WRAP_NONE
                }));
            }
        }
    }
}

static void build_home(const Layout *l)
{
    CLAY(CLAY_ID("Root"), {
        .layout = {
            .sizing = {
                .width = CLAY_SIZING_FIXED(l->width),
                .height = CLAY_SIZING_FIXED(l->height)
            },
            .padding = {l->margin, l->margin, l->margin, l->margin},
            .childGap = l->compact ? 8 : 12,
            .layoutDirection = CLAY_TOP_TO_BOTTOM
        },
        .backgroundColor = paper()
    }) {
        CLAY(CLAY_ID("Header"), {
            .layout = {
                .sizing = {
                    .width = CLAY_SIZING_GROW(0),
                    .height = CLAY_SIZING_FIXED(l->compact ? 40 : 56)
                },
                .childGap = 8,
                .childAlignment = {.y = CLAY_ALIGN_Y_CENTER},
                .layoutDirection = CLAY_LEFT_TO_RIGHT
            }
        }) {
            CLAY_TEXT(CLAY_STRING("Flux"), CLAY_TEXT_CONFIG({
                .fontId = l->brand_font,
                .fontSize = (uint16_t)(l->brand_font == FONT_B40 ? 40 : (l->compact ? 20 : 28)),
                .textColor = ink()
            }));
            CLAY(CLAY_ID("HeaderSpacer"), {
                .layout = {.sizing = {.width = CLAY_SIZING_GROW(0)}}
            }) {}
            CLAY_TEXT(CLAY_STRING("Dec 20, 2026"), CLAY_TEXT_CONFIG({
                .fontId = l->header_font,
                .fontSize = 12,
                .textColor = ink(),
                .wrapMode = CLAY_TEXT_WRAP_NONE
            }));
        }
        const int columns = l->columns;
        const int rows = (int)(sizeof(HOME_CARDS) / sizeof(HOME_CARDS[0]) + columns - 1) / columns;
        for (int row = 0; row < rows; row++) {
            CLAY(CLAY_IDI("Row", row), {
                .layout = {
                    .sizing = {
                        .width = CLAY_SIZING_GROW(0),
                        .height = CLAY_SIZING_FIXED(l->card_height)
                    },
                    .childGap = l->gap,
                    .layoutDirection = CLAY_LEFT_TO_RIGHT
                }
            }) {
                for (int col = 0; col < columns; col++) {
                    const int index = row * columns + col;
                    if (index < (int)(sizeof(HOME_CARDS) / sizeof(HOME_CARDS[0]))) {
                        home_card(l, &HOME_CARDS[index], index);
                    } else {
                        CLAY(CLAY_IDI("Spacer", index), {
                            .layout = {
                                .sizing = {
                                    .width = CLAY_SIZING_GROW(0),
                                    .height = CLAY_SIZING_FIXED(l->card_height)
                                }
                            }
                        }) {}
                    }
                }
            }
        }
    }
}

static bool write_pbm(const char *dir, const char *name, const uint8_t *frame,
                      int width, int height)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.pbm", dir, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        return false;
    }
    fprintf(file, "P4\n%d %d\n", width, height);
    const int stride = flux_canvas_stride(width);
    for (int y = 0; y < height; y++) {
        for (int xb = 0; xb < stride; xb++) {
            const uint8_t value = frame[y * stride + xb];
            uint8_t reversed = 0;
            for (int bit = 0; bit < 8; bit++) {
                if ((value & (1U << bit)) != 0U) {
                    reversed |= (uint8_t)(0x80U >> bit);
                }
            }
            fwrite(&reversed, 1, 1, file);
        }
    }
    fclose(file);
    return true;
}

static void run_size(const Layout *l, const char *name, const char *dir)
{
    u8g2_t g;
    const int bytes = flux_canvas_bytes(l->width, l->height);
    uint8_t *frame = (uint8_t *)calloc((size_t)bytes, 1);
    if (frame == NULL) {
        fprintf(stderr, "out of memory for %s\n", name);
        return;
    }
    flux_canvas_setup(&g, frame, l->width, l->height);
    u8g2_SetFontMode(&g, 1);
    u8g2_ClearBuffer(&g);
    Clay_SetLayoutDimensions((Clay_Dimensions){(float)l->width, (float)l->height});
    Clay_SetMeasureTextFunction(measure_text, &g);
    Clay_BeginLayout();
    build_home(l);
    Clay_RenderCommandArray commands = Clay_EndLayout(0.016f);
    render_commands(&g, commands);
    if (write_pbm(dir, name, frame, l->width, l->height)) {
        printf("%s: %dx%d, columns=%d, card=%dpx, commands=%d\n",
               name, l->width, l->height, l->columns, l->card_height, commands.length);
    }
    free(frame);
}

static void error_handler(Clay_ErrorData error)
{
    fprintf(stderr, "Clay error %d: %.*s\n", error.errorType,
            error.errorText.length, error.errorText.chars);
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : "out";
    Clay_SetMaxElementCount(128);
    const uint32_t arena_size = Clay_MinMemorySize();
    void *arena_memory = malloc(arena_size);
    if (arena_memory == NULL) {
        fprintf(stderr, "cannot allocate Clay arena (%u bytes)\n", arena_size);
        return 1;
    }
    Clay_Arena arena = Clay_CreateArenaWithCapacityAndMemory(arena_size, arena_memory);
    Clay_Initialize(arena, (Clay_Dimensions){800, 480},
                    (Clay_ErrorHandler){.errorHandlerFunction = error_handler});
    printf("Clay arena: %u bytes for 128 elements\n", arena_size);

    const struct {
        int w, h;
        const char *name;
    } sizes[] = {
        {800, 480, "home-800x480"},
        {480, 800, "home-480x800"},
        {400, 300, "home-400x300"},
        {1200, 800, "home-1200x800"},
        {1600, 1200, "home-1600x1200"},
    };
    for (size_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        Layout l = layout_for(sizes[i].w, sizes[i].h);
        run_size(&l, sizes[i].name, dir);
    }
    free(arena_memory);
    return 0;
}

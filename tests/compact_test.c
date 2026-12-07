#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui.h"

#include "app.h"
#include "canvas.h"
#include "dates.h"

static uint8_t frame[400 * 240 / 8];

static flux_io_result_t missing_read(void *context, const char *path, char *buffer,
                                     size_t capacity, size_t *length)
{
    (void)context;
    (void)path;
    (void)buffer;
    (void)capacity;
    (void)length;
    return FLUX_IO_MISSING;
}

static bool ignored_write(void *context, const char *path, const char *data,
                          size_t length)
{
    (void)context;
    (void)path;
    (void)data;
    (void)length;
    return false;
}

static void tap(flux_app_t *app, int x, int y)
{
    (void)flux_app_pointer(app, x, y, true);
    (void)flux_app_pointer(app, x, y, false);
}

static void tap_home_action(flux_app_t *app, flux_action_t action)
{
    for (int i = 0; i < app->hit_count; ++i) {
        const flux_hit_t *hit = &app->hits[i];
        if (hit->action == action) {
            int x = (hit->rect.x + hit->rect.w / 2) / 2;
            int y = (hit->rect.y + hit->rect.h / 2) / 2;
            assert(x >= 0 && x < 400 && y >= 0 && y < 240);
            tap(app, x, y);
            return;
        }
    }
    assert(!"Missing home action");
}

/* Inspect actual pixels, not only the presence of Clay boxes. */
static void ink_y_bounds(const uint8_t *pixels,int width,int scale,ui_rect_t rect,
                          int *lo,int *hi)
{
    *lo=10000;*hi=-1;
    const int stride=flux_canvas_stride(width);
    for(int y=rect.y/scale;y<(rect.y+rect.h)/scale;++y)
        for(int x=rect.x/scale;x<(rect.x+rect.w)/scale;++x)
            if(pixels[y*stride+x/8] & (1U<<(x%8))){
                if(y<*lo)*lo=y;
                if(y>*hi)*hi=y;
            }
    assert(*hi>=*lo);
}

static void test_header_geometry(void)
{
    static uint8_t pixels[800*480/8];
    const int sizes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i){
        const int w=sizes[i][0],h=sizes[i][1],scale=sizes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_EN,FLUX_CURRENCY_DOLLAR);
        ui_set_scale(&ui,scale);
        for(int action=0;action<2;++action){
            ui_clear(&ui);
            ui_header(&ui,"Accounts",true,action!=0);
            assert(ui.clay_fallbacks==0);
            const ui_rect_t back=ui.header_back,title=ui.header_title,rule=ui.header_divider;
            assert(back.y*2+back.h==title.y*2+title.h);
            assert(title.x-back.x-back.w==UI_GAP);
            assert(rule.y==title.y+title.h);
            if(action){
                assert(ui.header_action.y*2+ui.header_action.h==title.y*2+title.h);
                assert(ui.header_action.x-title.x-title.w==UI_GAP);
            }
            int a,b,c,d;
            ink_y_bounds(pixels,w,scale,back,&a,&b);
            ink_y_bounds(pixels,w,scale,title,&c,&d);
            const int delta=(a+b)-(c+d);
            /* A maximum 1.5 physical pixel center deviation. */
            assert(delta>=-3 && delta<=3);
            assert(rule.y/scale-b>=3 && rule.y/scale-d>=3);
        }
    }
}

int main(void)
{
    test_header_geometry();
    flux_app_t app;
    u8g2_t canvas;
    const flux_io_t io = {missing_read, ignored_write, NULL};
    flux_app_init(&app, &io, "/tmp/flux-compact-test.tsv",
                  flux_date_make(2026, 12, 20), 800, 480, 0);
    flux_app_set_ui_scale(&app, 2);
    flux_canvas_setup(&canvas, frame, 400, 240);

    /* Long UTF-8 labels must render rather than silently disappear. */
    ui_t ui;
    ui_init(&ui, &canvas, 800, 480, app.settings.lang, app.settings.currency);
    ui_set_scale(&ui, 2);
    /* Compact typography must retain distinct semantic tiers. */
    for (int weight = UI_REGULAR; weight <= UI_BOLD; ++weight) {
        const ui_weight_t w = (ui_weight_t)weight;
        assert(ui_font_height(&ui, UI_FONT_12, w) <
               ui_font_height(&ui, UI_FONT_20, w));
        assert(ui_font_height(&ui, UI_FONT_20, w) <
               ui_font_height(&ui, UI_FONT_28, w));
        assert(ui_font_height(&ui, UI_FONT_28, w) <
               ui_font_height(&ui, UI_FONT_40, w));
    }
    char long_label[401];
    for (size_t i = 0; i < sizeof(long_label) - 1; i += 2) {
        long_label[i] = (char)0xc3;
        long_label[i + 1] = (char)0xa7;
    }
    long_label[400] = '\0';
    ui_clear(&ui);
    ui_text_fit(&ui, 20, 60, 140, long_label, UI_FONT_20, UI_REGULAR);
    bool ink = false;
    for (size_t i = 0; i < sizeof(frame); ++i) ink |= frame[i] != 0;
    assert(ink);

    /* Convert the computed virtual hit center to physical coordinates. */
    flux_app_render(&app, &canvas);
    assert(app.screen == FLUX_SCREEN_HOME);
    tap_home_action(&app, FLUX_ACT_HOME_REGISTRATIONS);
    assert(app.screen == FLUX_SCREEN_REGISTRATIONS);

    /* Verify the primary action through the same physical touch path. */
    flux_app_go_home(&app);
    flux_app_render(&app, &canvas);
    tap_home_action(&app, FLUX_ACT_HOME_NEW);
    assert(app.screen == FLUX_SCREEN_NEW_TXN);

    return 0;
}

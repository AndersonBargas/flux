#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

int main(void)
{
    flux_app_t app;
    u8g2_t canvas;
    const flux_io_t io = {missing_read, ignored_write, NULL};
    flux_app_init(&app, &io, "/tmp/flux-compact-test.tsv",
                  flux_date_make(2026, 12, 20), 800, 480, 0);
    flux_app_set_ui_scale(&app, 2);
    flux_canvas_setup(&canvas, frame, 400, 240);

    /* Registrations is the bottom-left card in the virtual 800x480 layout.
     * Its 400x240 touch center is (100, 196); the app must scale it back. */
    flux_app_render(&app, &canvas);
    assert(app.screen == FLUX_SCREEN_HOME);
    tap(&app, 100, 196);
    assert(app.screen == FLUX_SCREEN_REGISTRATIONS);

    /* New entry is the dark top-left card; touching its actual center must
     * open the new-entry screen, not the card below it. */
    flux_app_go_home(&app);
    flux_app_render(&app, &canvas);
    tap(&app, 100, 76);
    assert(app.screen == FLUX_SCREEN_NEW_TXN);

    return 0;
}

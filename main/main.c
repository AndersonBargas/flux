#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "app.h"
#include "canvas.h"
#include "dates.h"
#include "i18n.h"
#include "solar_os_native_abi.h"
#include "solar_os_native_app_abi.h"

SOLAR_OS_NATIVE_APP_MANIFEST = {
    .magic = SOLAR_OS_NATIVE_APP_MANIFEST_MAGIC,
    .lifecycle_abi = SOLAR_OS_NATIVE_APP_LIFECYCLE_ABI,
    .struct_size = sizeof(solar_os_native_app_manifest_v2_t),
    .app_class = SOLAR_OS_NATIVE_APP_CLASS_GUI,
    .flags = SOLAR_OS_NATIVE_APP_RESUMABLE | SOLAR_OS_NATIVE_APP_POINTER_EVENTS,
    .worker_stack_bytes = 12U * 1024U,
    .worker_priority = 1U,
    .minimum_internal_bytes = 8U * 1024U,
    .minimum_psram_bytes = 512U * 1024U,
    .tick_interval_ms = 20U,
    .id = "flux",
    .summary = "Local-first personal finance",
    .file_extensions = "",
};

#define HAS_METHOD(table, method) \
    ((table)->struct_size >= offsetof(__typeof__(*(table)), method) + sizeof((table)->method) && \
     (table)->method != NULL)

typedef struct {
    const solar_os_native_host_api_v1_t *host;
    const solar_os_native_foreground_api_v1_t *app;
    uint8_t *frame;
    int width;
    int height;
    char path[FLUX_PATH_MAX];
    uint64_t last_calendar_us;
    uint16_t pointer_x;
    uint16_t pointer_y;
    bool suspend_enabled;
    bool scale2;
} flux_device_t;

static flux_app_t app;
static flux_device_t device;
static u8g2_t canvas;

static void say(const char *text)
{
    if (device.host != NULL && device.host->write_utf8 != NULL) {
        (void)device.host->write_utf8(text, flux_str_len(text));
    }
}

static flux_io_result_t device_read(void *context, const char *path, char *buffer,
                                    size_t capacity, size_t *length)
{
    (void)context;
    if (!HAS_METHOD(device.app, file_size) || !HAS_METHOD(device.app, read_file)) {
        return FLUX_IO_ERROR;
    }
    uint32_t size = 0U;
    const int result = device.app->file_size(path, &size);
    if (result != SOLAR_OS_NATIVE_OK) {
        return result == SOLAR_OS_NATIVE_ERROR_NOT_FOUND ? FLUX_IO_MISSING : FLUX_IO_ERROR;
    }
    if (size >= capacity) {
        return FLUX_IO_ERROR;
    }
    size_t read = 0U;
    if (device.app->read_file(path, 0U, buffer, size, &read) != SOLAR_OS_NATIVE_OK ||
        read != size) {
        return FLUX_IO_ERROR;
    }
    *length = read;
    return FLUX_IO_OK;
}

static bool device_write(void *context, const char *path, const char *data, size_t length)
{
    (void)context;
    if (!HAS_METHOD(device.app, replace_file)) {
        return false;
    }
    return device.app->replace_file(path, data, length) == SOLAR_OS_NATIVE_OK;
}

static bool device_read_calendar(flux_date_t *today)
{
    if (!HAS_METHOD(device.app, calendar_read)) {
        return false;
    }
    solar_os_native_foreground_calendar_v1_t calendar;
    if (device.app->calendar_read(&calendar) != SOLAR_OS_NATIVE_OK) {
        return false;
    }
    const flux_date_t date = {(uint16_t)calendar.year, calendar.month, calendar.day};
    if (!flux_date_valid(date)) {
        return false;
    }
    *today = date;
    return true;
}

static bool device_present(void)
{
    flux_app_render(&app, &canvas);
    if (!HAS_METHOD(device.app, video_exchange)) {
        return false;
    }
    if (device.app->video_exchange(&device.frame) != SOLAR_OS_NATIVE_OK ||
        device.frame == NULL) {
        return false;
    }
    flux_canvas_setup(&canvas, device.frame, device.width, device.height);
    return true;
}

static void device_read_pointer(void)
{
    if (!HAS_METHOD(device.app, read_pointer)) {
        return;
    }
    for (int i = 0; i < 32; i++) {
        solar_os_native_foreground_pointer_v1_t pointer;
        bool available = false;
        if (device.app->read_pointer(&pointer, &available) != SOLAR_OS_NATIVE_OK ||
            !available) {
            break;
        }
        if (pointer.reset) {
            flux_app_pointer_reset(&app);
            continue;
        }
        if (pointer.mode == SOLAR_OS_NATIVE_POINTER_ABSOLUTE) {
            const int32_t px = pointer.x;
            const int32_t py = pointer.y;
            device.pointer_x = (uint16_t)(px < 0 ? 0 : (px >= device.width ? device.width - 1 : px));
            device.pointer_y = (uint16_t)(py < 0 ? 0 : (py >= device.height ? device.height - 1 : py));
        } else {
            const int32_t x = (int32_t)device.pointer_x + pointer.delta_x;
            const int32_t y = (int32_t)device.pointer_y + pointer.delta_y;
            device.pointer_x = (uint16_t)(x < 0 ? 0 : (x >= device.width ? device.width - 1 : x));
            device.pointer_y = (uint16_t)(y < 0 ? 0 : (y >= device.height ? device.height - 1 : y));
        }
        if (pointer.action == SOLAR_OS_NATIVE_POINTER_PRESS) {
            (void)flux_app_pointer(&app, device.pointer_x, device.pointer_y, true);
        } else if (pointer.action == SOLAR_OS_NATIVE_POINTER_RELEASE) {
            (void)flux_app_pointer(&app, device.pointer_x, device.pointer_y, false);
        }
    }
}

static void device_read_key(void)
{
    if (!HAS_METHOD(device.app, read_key)) {
        return;
    }
    for (int i = 0; i < 16; i++) {
        solar_os_native_foreground_key_v1_t key;
        bool available = false;
        if (device.app->read_key(&key, &available) != SOLAR_OS_NATIVE_OK || !available) {
            break;
        }
        if (key.action != SOLAR_OS_NATIVE_FOREGROUND_KEY_PRESS || key.key == 0U) {
            continue;
        }
        switch (key.key) {
        case SOLAR_OS_KEY_UP:
            (void)flux_app_key(&app, FLUX_KEY_UP);
            break;
        case SOLAR_OS_KEY_DOWN:
            (void)flux_app_key(&app, FLUX_KEY_DOWN);
            break;
        case SOLAR_OS_KEY_LEFT:
            (void)flux_app_key(&app, FLUX_KEY_LEFT);
            break;
        case SOLAR_OS_KEY_RIGHT:
            (void)flux_app_key(&app, FLUX_KEY_RIGHT);
            break;
        case SOLAR_OS_KEY_ESCAPE:
            (void)flux_app_key(&app, FLUX_KEY_ESCAPE);
            break;
        default:
            break;
        }
    }
}

static bool device_refresh_calendar(uint64_t now_us, bool force)
{
    if (!force && now_us - device.last_calendar_us < 30000000ULL) {
        return false;
    }
    device.last_calendar_us = now_us;
    flux_date_t today;
    if (device_read_calendar(&today)) {
        return flux_app_set_today(&app, today);
    }
    return false;
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    device.host = solar_os_native_host_v1();
    if (device.host == NULL || device.host->abi_version != SOLAR_OS_NATIVE_ABI_VERSION ||
        device.host->struct_size < sizeof(solar_os_native_host_api_v1_t) ||
        device.host->get_service == NULL) {
        return 1;
    }
    device.app = device.host->get_service(SOLAR_OS_NATIVE_FOREGROUND_SERVICE,
                                          SOLAR_OS_NATIVE_FOREGROUND_ABI,
                                          sizeof(solar_os_native_foreground_api_v1_t));
    if (device.app == NULL || !HAS_METHOD(device.app, video_open_mono1) ||
        !HAS_METHOD(device.app, video_dimensions) ||
        !HAS_METHOD(device.app, video_acquire) ||
        !HAS_METHOD(device.app, video_exchange) ||
        !HAS_METHOD(device.app, read_pointer) ||
        !HAS_METHOD(device.app, calendar_read) ||
        !HAS_METHOD(device.app, file_size) ||
        !HAS_METHOD(device.app, read_file) ||
        !HAS_METHOD(device.app, replace_file) ||
        !HAS_METHOD(device.app, stop_requested) ||
        !HAS_METHOD(device.app, time_us) ||
        !HAS_METHOD(device.app, sleep_ms)) {
        return 2;
    }
    uint16_t width = 0U;
    uint16_t height = 0U;
    if (device.app->video_dimensions(&width, &height) != SOLAR_OS_NATIVE_OK ||
        width < 320U || height < 240U) {
        return 3;
    }
    device.height = (int)(height / 8U) * 8U;
    device.width = width;
    if (device.height < 240) {
        return 4;
    }
    if (device.app->video_open_mono1(width, (uint16_t)device.height, 8U) !=
        SOLAR_OS_NATIVE_OK) {
        say("flux: this firmware has no mono foreground surface\n");
        return 5;
    }
    size_t length = 0U;
    if (device.app->video_acquire(&device.frame, &length) != SOLAR_OS_NATIVE_OK ||
        device.frame == NULL) {
        return 6;
    }
    const size_t expected = (size_t)flux_canvas_stride(device.width) *
        (size_t)device.height;
    if (length < expected) {
        return 7;
    }
    memset(device.frame, 0, length);
    flux_canvas_setup(&canvas, device.frame, device.width, device.height);

    char resolved[FLUX_PATH_MAX];
    if (device.app->resolve_path(FLUX_PATH_DEFAULT, resolved, sizeof(resolved)) ==
        SOLAR_OS_NATIVE_OK) {
        flux_str_copy(device.path, sizeof(device.path), resolved);
    } else {
        flux_str_copy(device.path, sizeof(device.path), FLUX_PATH_DEFAULT);
    }
    flux_date_t today = flux_date_make(2000, 1, 1);
    (void)device_read_calendar(&today);
    const flux_io_t io = {device_read, device_write, &device};
    const uint64_t start_us = device.app->time_us();
    device.scale2 = device.width == 400 && device.height == 240;
    const int layout_width = device.scale2 ? 800 : device.width;
    const int layout_height = device.scale2 ? 480 : device.height;
    flux_app_init(&app, &io, device.path, today, layout_width, layout_height, start_us);
    flux_app_set_ui_scale(&app, device.scale2 ? 2 : 1);
    device.last_calendar_us = start_us;
    device.suspend_enabled = HAS_METHOD(device.app, suspend) &&
        HAS_METHOD(device.app, suspend_requested) &&
        HAS_METHOD(device.app, enable_suspend) &&
        device.app->enable_suspend() == SOLAR_OS_NATIVE_OK;

    if (!device_present()) {
        say("flux: frame exchange failed\n");
        return 8;
    }
    for (;;) {
        const uint64_t now_us = device.app->time_us();
        (void)flux_app_tick(&app, now_us);
        device_read_pointer();
        device_read_key();
        (void)device_refresh_calendar(now_us, false);
        if (device.app->stop_requested()) {
            break;
        }
        if (device.suspend_enabled && device.app->suspend_requested()) {
            (void)flux_app_flush(&app);
            (void)device.app->suspend();
            flux_app_pointer_reset(&app);
            (void)device_refresh_calendar(device.app->time_us(), true);
            app.dirty = true;
            continue;
        }
        if (app.dirty) {
            if (!device_present()) {
                say("flux: display update failed\n");
                break;
            }
        }
        device.app->sleep_ms(20U);
    }
    (void)flux_app_flush(&app);
    return 0;
}

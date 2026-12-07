#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "solar_os_native_abi.h"
#include "solar_os_native_app_abi.h"

#define FRAME_BYTES (800 * 480 / 8)

static uint8_t framebuffer_a[FRAME_BYTES];
static uint8_t framebuffer_b[FRAME_BYTES];
static uint8_t *current_frame;
static int frame_count;
static uint16_t test_width=800,test_height=480;
static int loop_count;
static int stop_after = 32;
static bool suspend_once;
static bool suspend_seen;
static char stored_path[160];
static char stored_data[32768];
static size_t stored_length;

static const char initial_data[] =
    "FLUX\t1\n"
    "L\t0\n"
    "C\t0\n"
    "A\t1\t20000\tPicPay\tPicPay\tAnderson\n"
    "E\t1\t0\t1\t12000\tAcademia\n"
    "R\t1\t1\t524288\t0\t1\n"
    "T\t1\t0\t1000\t2026-12-10\t1\t1\t0\t0000-00-00\tCafe\n";

typedef struct {
    int loop;
    uint8_t action;
    int16_t x;
    int16_t y;
} pointer_step_t;

/* Open Reminders from the editorial home (second navigation row),
 * open its confirmation, then dismiss/back as in the original scenario. */
static const pointer_step_t pointer_steps[] = {
    {4, SOLAR_OS_NATIVE_POINTER_PRESS, 592, 224},
    {5, SOLAR_OS_NATIVE_POINTER_RELEASE, 592, 224},
    {8, SOLAR_OS_NATIVE_POINTER_PRESS, 685, 161},
    {9, SOLAR_OS_NATIVE_POINTER_RELEASE, 685, 161},
    {12, SOLAR_OS_NATIVE_POINTER_PRESS, 36, 36},
    {13, SOLAR_OS_NATIVE_POINTER_RELEASE, 36, 36},
};
static size_t pointer_index;
static void action_pointer(int loop,int16_t *x,int16_t *y);

static void write_pbm(const char *path, const uint8_t *buffer)
{
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }
    fprintf(file,"P4\n%u %u\n",test_width,test_height);
    const int stride=(test_width+7)/8;
    for (int y=0;y<test_height;y++) {
        for (int xb = 0; xb < stride; xb++) {
            const uint8_t value = buffer[y * stride + xb];
            uint8_t reversed = 0U;
            for (int bit = 0; bit < 8; bit++) {
                if ((value & (1U << bit)) != 0U) {
                    reversed |= (uint8_t)(0x80U >> bit);
                }
            }
            fwrite(&reversed, 1, 1, file);
        }
    }
    fclose(file);
}

static uint64_t fake_time_us(void)
{
    return (uint64_t)(loop_count + 1) * 20000ULL;
}

static void fake_sleep_ms(uint32_t ms)
{
    (void)ms;
    loop_count++;
}

static bool fake_stop_requested(void)
{
    return loop_count >= stop_after;
}

static int fake_enable_suspend(void)
{
    return SOLAR_OS_NATIVE_OK;
}

static bool fake_suspend_requested(void)
{
    return suspend_once && !suspend_seen && loop_count == 20;
}

static int fake_suspend(void)
{
    suspend_seen = true;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_video_dimensions(uint16_t *width, uint16_t *height)
{
    *width=test_width;
    *height=test_height;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_video_open_mono1(uint16_t width, uint16_t height, uint16_t fps)
{
    assert(width==test_width && height==test_height);
    (void)fps;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_video_acquire(uint8_t **pixels, size_t *length)
{
    current_frame = framebuffer_a;
    *pixels = framebuffer_a;
    *length = FRAME_BYTES;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_video_exchange(uint8_t **pixels)
{
    frame_count++;
    char path[64];
    snprintf(path,sizeof(path),"/tmp/flux-device-%ux%u-%02d.pbm",
             test_width,test_height,frame_count);
    write_pbm(path, current_frame);
    current_frame = current_frame == framebuffer_a ? framebuffer_b : framebuffer_a;
    memset(current_frame, 0, FRAME_BYTES);
    *pixels = current_frame;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_calendar_read(solar_os_native_foreground_calendar_v1_t *calendar)
{
    *calendar = (solar_os_native_foreground_calendar_v1_t){
        .year = 2026, .month = 12, .day = 20, .hour = 10, .minute = 30,
    };
    return SOLAR_OS_NATIVE_OK;
}

static int fake_read_pointer(solar_os_native_foreground_pointer_v1_t *pointer,
                             bool *available)
{
    while (pointer_index < sizeof(pointer_steps) / sizeof(pointer_steps[0])) {
        const pointer_step_t *step = &pointer_steps[pointer_index];
        if (step->loop != loop_count) {
            break;
        }
        pointer->x = step->x;
        pointer->y = step->y;
        int16_t x=step->x,y=step->y;
        action_pointer(step->loop,&x,&y);
        pointer->x=x;
        pointer->y=y;
        pointer->action = step->action;
        pointer->mode = SOLAR_OS_NATIVE_POINTER_ABSOLUTE;
        pointer->buttons = step->action == SOLAR_OS_NATIVE_POINTER_PRESS ? 1U : 0U;
        pointer->reset = false;
        pointer_index++;
        *available = true;
        return SOLAR_OS_NATIVE_OK;
    }
    *available = false;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_file_size(const char *path, uint32_t *size)
{
    if (strcmp(path, stored_path) != 0) {
        return SOLAR_OS_NATIVE_ERROR_NOT_FOUND;
    }
    *size = (uint32_t)stored_length;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_read_file(const char *path, uint32_t offset, void *buffer,
                          size_t length, size_t *read_length)
{
    if (strcmp(path, stored_path) != 0) {
        return SOLAR_OS_NATIVE_ERROR_NOT_FOUND;
    }
    if (offset > stored_length || length > stored_length - offset) {
        return SOLAR_OS_NATIVE_ERROR_INVALID_SIZE;
    }
    memcpy(buffer, stored_data + offset, length);
    *read_length = length;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_replace_file(const char *path, const void *data, size_t length)
{
    if (strcmp(path, stored_path) != 0 || length > sizeof(stored_data)) {
        return SOLAR_OS_NATIVE_ERROR_INVALID_ARGUMENT;
    }
    memcpy(stored_data, data, length);
    stored_length = length;
    return SOLAR_OS_NATIVE_OK;
}

static int fake_resolve_path(const char *path, char *resolved, size_t size)
{
    if (strcmp(path, "/.flux.tsv") == 0) {
        snprintf(resolved, size, "%s", stored_path);
    } else {
        snprintf(resolved, size, "%s", path);
    }
    return SOLAR_OS_NATIVE_OK;
}

static solar_os_native_foreground_api_v1_t fake_foreground = {
    .abi_version = 1,
    .struct_size = sizeof(solar_os_native_foreground_api_v1_t),
    .time_us = fake_time_us,
    .sleep_ms = fake_sleep_ms,
    .video_open_mono1 = fake_video_open_mono1,
    .video_dimensions = fake_video_dimensions,
    .video_acquire = fake_video_acquire,
    .video_exchange = fake_video_exchange,
    .read_pointer = fake_read_pointer,
    .calendar_read = fake_calendar_read,
    .file_size = fake_file_size,
    .read_file = fake_read_file,
    .replace_file = fake_replace_file,
    .resolve_path = fake_resolve_path,
    .stop_requested = fake_stop_requested,
    .enable_suspend = fake_enable_suspend,
    .suspend_requested = fake_suspend_requested,
    .suspend = fake_suspend,
};

static const void *fake_get_service(const char *name, uint32_t abi, uint32_t minimum)
{
    (void)abi;
    (void)minimum;
    if (strcmp(name, SOLAR_OS_NATIVE_FOREGROUND_SERVICE) == 0) {
        return &fake_foreground;
    }
    return NULL;
}

static int fake_write_utf8(const char *text, size_t length)
{
    (void)text;
    (void)length;
    return 0;
}

static const solar_os_native_host_api_v1_t fake_host = {
    .abi_version = SOLAR_OS_NATIVE_ABI_VERSION,
    .struct_size = sizeof(solar_os_native_host_api_v1_t),
    .target = "esp32s3",
    .firmware_version = "test",
    .write_utf8 = fake_write_utf8,
    .get_service = fake_get_service,
};

const solar_os_native_host_api_v1_t *solar_os_native_host_v1(void)
{
    return &fake_host;
}

#define main flux_app_main
#include "../main/main.c"
#undef main

/* Resolve the action from the current layout, then exercise real pointer events. */
static void action_pointer(int loop,int16_t *x,int16_t *y)
{
    const flux_action_t action=loop<8?FLUX_ACT_HOME_REMINDERS:
                               loop<12?FLUX_ACT_ROW_REMINDER:FLUX_ACT_BACK;
    for(int i=app.hit_count-1;i>=0;--i){
        const flux_hit_t *hit=&app.hits[i];
        if(hit->action==action){
            *x=(hit->rect.x+hit->rect.w/2)/app.ui_scale;
            *y=(hit->rect.y+hit->rect.h/2)/app.ui_scale;
            assert(*x>=0 && *x<test_width && *y>=0 && *y<test_height);
            return;
        }
    }
    assert(!"Expected action missing");
}

int main(void)
{
    const uint16_t sizes[][2]={{800,480},{400,240},{480,800},{240,400}};
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i){
        test_width=sizes[i][0]; test_height=sizes[i][1];
        frame_count=loop_count=0;pointer_index=0;
        suspend_once=true;suspend_seen=false;
        memset(&device,0,sizeof(device));
        snprintf(stored_path,sizeof(stored_path),"/sdcard/.flux.tsv");
        memcpy(stored_data,initial_data,sizeof(initial_data)-1U);
        stored_length=sizeof(initial_data)-1U;
        assert(flux_app_main(0,NULL)==0);
        assert(frame_count>2 && suspend_seen);
        assert(app.reminder_count==1);
        assert(app.screen==FLUX_SCREEN_REMINDERS);
        assert(device.width==test_width && device.height==test_height);
        assert(app.width==test_width*app.ui_scale && app.height==test_height*app.ui_scale);
        assert(strcmp(device.path,"/sdcard/.flux.tsv")==0);
        printf("device harness %ux%u passed: %d frames, %d loops\n",
               test_width,test_height,frame_count,loop_count);
    }
    return 0;
}

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common.h"

typedef enum {
    FLUX_IO_OK = 0,
    FLUX_IO_MISSING = 1,
    FLUX_IO_ERROR = 2,
} flux_io_result_t;

typedef struct {
    flux_io_result_t (*read)(void *context, const char *path, char *buffer,
                             size_t capacity, size_t *length);
    bool (*write)(void *context, const char *path, const char *data, size_t length);
    void *context;
} flux_io_t;

/* Parses the text format in place. data_error is set when the file exists but
 * cannot be understood. */
bool flux_store_parse(flux_book_t *book, flux_settings_t *settings, char *text,
                      size_t length, bool *data_error);
/* Serializes into out. Returns the text length, or zero if the buffer is too
 * small. */
size_t flux_store_format(const flux_book_t *book, const flux_settings_t *settings,
                         char *out, size_t capacity);
bool flux_store_load(flux_book_t *book, flux_settings_t *settings, const flux_io_t *io,
                     const char *path, char *buffer, size_t capacity, bool *data_error);
bool flux_store_save(const flux_book_t *book, const flux_settings_t *settings,
                     const flux_io_t *io, const char *path, char *buffer, size_t capacity);

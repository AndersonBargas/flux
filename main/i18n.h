#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common.h"

typedef enum {
#define X(id, en, pt) id,
#include "strings.inc"
#undef X
    FLUX_STR_COUNT
} flux_str_t;

const char *flux_i18n(flux_lang_t lang, flux_str_t id);
const char *flux_i18n_month_short(flux_lang_t lang, int month);
const char *flux_i18n_month_long(flux_lang_t lang, int month);
const char *flux_i18n_weekday_short(flux_lang_t lang, int weekday);
const char *flux_i18n_weekday_long(flux_lang_t lang, int weekday);
const char *flux_i18n_flow(flux_lang_t lang, flux_flow_t flow);

void flux_i18n_date_short(flux_lang_t lang, flux_date_t date, char *out, size_t capacity);
void flux_i18n_date_full(flux_lang_t lang, flux_date_t date, char *out, size_t capacity);
void flux_i18n_date_relative(flux_lang_t lang, flux_date_t date, flux_date_t today,
                             char *out, size_t capacity);
/* Free-form summaries such as "20" or "1, 15, 31"; writes "Every day" when all
 * valid days are selected. */
void flux_i18n_days_summary(flux_lang_t lang, uint32_t days, char *out, size_t capacity);

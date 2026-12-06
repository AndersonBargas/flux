#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common.h"

#define FLUX_MONEY_CENTS_MAX 99999999999LL /* 999,999,999.99 */

/* Appends the configured symbol and locale grouping. Negative values put the
 * sign before the symbol. Buffer capacity of 32 bytes is always enough. */
void flux_money_format(int64_t cents, flux_lang_t lang, flux_currency_t currency,
                       char *out, size_t capacity);
/* Plain value without symbol, used while editing. */
void flux_money_format_plain(int64_t cents, flux_lang_t lang, char *out, size_t capacity);
const char *flux_money_symbol(flux_currency_t currency);
char flux_money_decimal_separator(flux_lang_t lang);
/* Parses keypad text such as "120", "120,50", "120.50" or "-10,00". */
bool flux_money_parse(const char *text, char decimal_separator, int64_t *cents);
/* Formats an existing value into keypad text without grouping. */
void flux_money_edit_text(int64_t cents, char decimal_separator, char *out, size_t capacity);

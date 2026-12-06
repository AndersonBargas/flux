#include "money.h"

const char *flux_money_symbol(flux_currency_t currency)
{
    return currency == FLUX_CURRENCY_REAL ? "R$" : "$";
}

char flux_money_decimal_separator(flux_lang_t lang)
{
    return lang == FLUX_LANG_PT ? ',' : '.';
}

static void append_char(char *out, size_t capacity, size_t *used, char value)
{
    if (*used + 1U < capacity) {
        out[*used] = value;
        (*used)++;
        out[*used] = '\0';
    }
}

static void append_text(char *out, size_t capacity, size_t *used, const char *text)
{
    while (text != NULL && *text != '\0') {
        append_char(out, capacity, used, *text++);
    }
}

static void append_unsigned(char *out, size_t capacity, size_t *used,
                            uint64_t value, int minimum_digits)
{
    char digits[24];
    int count = 0;
    do {
        digits[count++] = (char)('0' + (int)(value % 10U));
        value /= 10U;
    } while (value != 0U);
    while (count < minimum_digits) {
        digits[count++] = '0';
    }
    while (count > 0) {
        append_char(out, capacity, used, digits[--count]);
    }
}

/* Builds the grouped integer part. */
static void append_grouped(char *out, size_t capacity, size_t *used,
                           uint64_t value, char group_separator)
{
    char digits[24];
    int count = 0;
    do {
        digits[count++] = (char)('0' + (int)(value % 10U));
        value /= 10U;
    } while (value != 0U);
    while (count > 0) {
        append_char(out, capacity, used, digits[--count]);
        if (count > 0 && count % 3 == 0) {
            append_char(out, capacity, used, group_separator);
        }
    }
}

static void format_impl(int64_t cents, flux_lang_t lang, const char *symbol,
                        bool grouped, char *out, size_t capacity)
{
    size_t used = 0U;
    if (out == NULL || capacity == 0U) {
        return;
    }
    out[0] = '\0';
    const bool negative = cents < 0;
    uint64_t absolute = negative ? (uint64_t)(-(cents + 1)) + 1U : (uint64_t)cents;
    const uint64_t whole = absolute / 100U;
    const unsigned fraction = (unsigned)(absolute % 100U);
    const char decimal = flux_money_decimal_separator(lang);
    const char group = decimal == ',' ? '.' : ',';
    if (negative) {
        append_char(out, capacity, &used, '-');
    }
    if (symbol != NULL && symbol[0] != '\0') {
        append_text(out, capacity, &used, symbol);
        append_char(out, capacity, &used, ' ');
    }
    if (grouped) {
        append_grouped(out, capacity, &used, whole, group);
    } else {
        append_unsigned(out, capacity, &used, whole, 1);
    }
    append_char(out, capacity, &used, decimal);
    append_unsigned(out, capacity, &used, fraction, 2);
}

void flux_money_format(int64_t cents, flux_lang_t lang, flux_currency_t currency,
                       char *out, size_t capacity)
{
    format_impl(cents, lang, flux_money_symbol(currency), true, out, capacity);
}

void flux_money_format_plain(int64_t cents, flux_lang_t lang, char *out, size_t capacity)
{
    format_impl(cents, lang, NULL, true, out, capacity);
}

void flux_money_edit_text(int64_t cents, char decimal_separator, char *out, size_t capacity)
{
    size_t used = 0U;
    if (out == NULL || capacity == 0U) {
        return;
    }
    out[0] = '\0';
    const bool negative = cents < 0;
    uint64_t absolute = negative ? (uint64_t)(-(cents + 1)) + 1U : (uint64_t)cents;
    if (negative) {
        append_char(out, capacity, &used, '-');
    }
    append_unsigned(out, capacity, &used, absolute / 100U, 1);
    append_char(out, capacity, &used, decimal_separator);
    append_unsigned(out, capacity, &used, absolute % 100U, 2);
}

bool flux_money_parse(const char *text, char decimal_separator, int64_t *cents)
{
    if (text == NULL || cents == NULL) {
        return false;
    }
    bool negative = false;
    bool seen_separator = false;
    bool seen_digit = false;
    int whole_digits = 0;
    int fraction_digits = 0;
    uint64_t whole = 0U;
    uint64_t fraction = 0U;
    for (const char *cursor = text; *cursor != '\0'; cursor++) {
        const char ch = *cursor;
        if (ch == ' ' || ch == '\t') {
            continue;
        }
        if (ch == '-' && !seen_digit && !negative) {
            negative = true;
            continue;
        }
        if (ch == '.' || ch == ',') {
            if (seen_separator) {
                return false;
            }
            seen_separator = true;
            continue;
        }
        if (ch < '0' || ch > '9') {
            return false;
        }
        seen_digit = true;
        if (!seen_separator) {
            if (whole_digits >= FLUX_AMOUNT_DIGITS_MAX) {
                return false;
            }
            whole = whole * 10U + (uint64_t)(ch - '0');
            whole_digits++;
        } else {
            if (fraction_digits >= 2) {
                return false;
            }
            fraction = fraction * 10U + (uint64_t)(ch - '0');
            fraction_digits++;
        }
    }
    if (!seen_digit) {
        return false;
    }
    while (fraction_digits < 2) {
        fraction *= 10U;
        fraction_digits++;
    }
    if (whole > (uint64_t)FLUX_MONEY_CENTS_MAX / 100U) {
        return false;
    }
    const int64_t value = (int64_t)(whole * 100U + fraction);
    if (value > FLUX_MONEY_CENTS_MAX) {
        return false;
    }
    *cents = negative ? -value : value;
    return true;
}

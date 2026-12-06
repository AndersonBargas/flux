#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define FLUX_VERSION "1.1.0"

#define FLUX_ACCOUNTS_MAX 16
#define FLUX_ENTRIES_MAX 48
#define FLUX_RULES_MAX 48
#define FLUX_TXNS_MAX 192
#define FLUX_REMINDERS_MAX 24
#define FLUX_HITS_MAX 160

#define FLUX_NAME_MAX 32
#define FLUX_BANK_MAX 32
#define FLUX_OWNER_MAX 32
#define FLUX_TEXT_MAX 48
#define FLUX_PATH_MAX 96
#define FLUX_AMOUNT_DIGITS_MAX 11

typedef enum {
    FLUX_FLOW_OUT = 0,
    FLUX_FLOW_IN = 1,
} flux_flow_t;

typedef enum {
    FLUX_LANG_EN = 0,
    FLUX_LANG_PT = 1,
} flux_lang_t;

typedef enum {
    FLUX_CURRENCY_DOLLAR = 0,
    FLUX_CURRENCY_REAL = 1,
} flux_currency_t;

typedef struct {
    uint16_t year;
    uint8_t month;
    uint8_t day;
} flux_date_t;

typedef struct {
    uint16_t id;
    int64_t initial_cents;
    char name[FLUX_NAME_MAX];
    char bank[FLUX_BANK_MAX];
    char owner[FLUX_OWNER_MAX];
} flux_account_t;

typedef struct {
    uint16_t id;
    int64_t amount_cents;
    uint8_t flow;
    uint8_t has_amount;
    char name[FLUX_NAME_MAX];
} flux_entry_t;

/* Day bits use index (day - 1), so day 1 is 0x00000001 and day 31 is
 * 0x40000000. Day 31 means the last day in months with fewer days. */
typedef struct {
    uint16_t id;
    uint16_t entry_id;
    uint16_t account_id; /* Zero selects an account at confirmation. */
    uint32_t days;
    uint8_t shift_business_day;
} flux_rule_t;

typedef struct {
    uint16_t id;
    uint16_t rule_id;     /* Zero for one-off entries. */
    uint16_t account_id;
    int64_t amount_cents;
    flux_date_t date;       /* Settlement or record date. */
    flux_date_t occurrence; /* Scheduled rule date, or zero. */
    uint8_t flow;
    uint8_t settled;
    char name[FLUX_NAME_MAX];
} flux_txn_t;

typedef struct {
    flux_lang_t lang;
    flux_currency_t currency;
    bool flux_keyboard;
} flux_settings_t;

typedef struct {
    flux_account_t accounts[FLUX_ACCOUNTS_MAX];
    flux_entry_t entries[FLUX_ENTRIES_MAX];
    flux_rule_t rules[FLUX_RULES_MAX];
    flux_txn_t txns[FLUX_TXNS_MAX];
    uint16_t account_count;
    uint16_t entry_count;
    uint16_t rule_count;
    uint16_t txn_count;
    uint16_t next_account_id;
    uint16_t next_entry_id;
    uint16_t next_rule_id;
    uint16_t next_txn_id;
} flux_book_t;

typedef struct {
    uint16_t rule_id;
    uint16_t entry_id;
    uint16_t account_id;
    int64_t amount_cents;
    uint8_t flow;
    uint8_t has_amount;
    uint8_t shift_business_day;
    flux_date_t due;
    char name[FLUX_NAME_MAX];
} flux_reminder_t;

static inline bool flux_date_is_zero(flux_date_t date)
{
    return date.year == 0U && date.month == 0U && date.day == 0U;
}

static inline flux_date_t flux_date_zero(void)
{
    const flux_date_t date = {0U, 0U, 0U};
    return date;
}

static inline bool flux_date_same(flux_date_t a, flux_date_t b)
{
    return a.year == b.year && a.month == b.month && a.day == b.day;
}

static inline void flux_str_copy(char *dst, size_t cap, const char *src)
{
    size_t i = 0U;
    if (dst == NULL || cap == 0U) {
        return;
    }
    if (src != NULL) {
        while (i + 1U < cap && src[i] != '\0') {
            dst[i] = src[i];
            i++;
        }
    }
    dst[i] = '\0';
}

static inline size_t flux_str_len(const char *text)
{
    size_t len = 0U;
    if (text != NULL) {
        while (text[len] != '\0') {
            len++;
        }
    }
    return len;
}

static inline bool flux_str_same(const char *a, const char *b)
{
    size_t i = 0U;
    if (a == NULL || b == NULL) {
        return a == b;
    }
    while (a[i] != '\0' && b[i] != '\0') {
        if (a[i] != b[i]) {
            return false;
        }
        i++;
    }
    return a[i] == b[i];
}

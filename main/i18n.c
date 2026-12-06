#include "i18n.h"

#include "dates.h"

static const char *const english[FLUX_STR_COUNT] = {
#define X(id, en, pt) en,
#include "strings.inc"
#undef X
};

static const char *const portuguese[FLUX_STR_COUNT] = {
#define X(id, en, pt) pt,
#include "strings.inc"
#undef X
};

static const char *const months_short_en[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
};
static const char *const months_short_pt[12] = {
    "jan", "fev", "mar", "abr", "mai", "jun",
    "jul", "ago", "set", "out", "nov", "dez",
};
static const char *const months_long_en[12] = {
    "January", "February", "March", "April", "May", "June",
    "July", "August", "September", "October", "November", "December",
};
static const char *const months_long_pt[12] = {
    "janeiro", "fevereiro", "março", "abril", "maio", "junho",
    "julho", "agosto", "setembro", "outubro", "novembro", "dezembro",
};
static const char *const weekdays_short_en[7] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat",
};
static const char *const weekdays_short_pt[7] = {
    "dom", "seg", "ter", "qua", "qui", "sex", "sáb",
};
static const char *const weekdays_long_en[7] = {
    "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday",
};
static const char *const weekdays_long_pt[7] = {
    "domingo", "segunda", "terça", "quarta", "quinta", "sexta", "sábado",
};

const char *flux_i18n(flux_lang_t lang, flux_str_t id)
{
    if (id >= FLUX_STR_COUNT) {
        return "";
    }
    return lang == FLUX_LANG_PT ? portuguese[id] : english[id];
}

const char *flux_i18n_month_short(flux_lang_t lang, int month)
{
    if (month < 1 || month > 12) {
        return "";
    }
    return lang == FLUX_LANG_PT ? months_short_pt[month - 1] : months_short_en[month - 1];
}

const char *flux_i18n_month_long(flux_lang_t lang, int month)
{
    if (month < 1 || month > 12) {
        return "";
    }
    return lang == FLUX_LANG_PT ? months_long_pt[month - 1] : months_long_en[month - 1];
}

const char *flux_i18n_weekday_short(flux_lang_t lang, int weekday)
{
    if (weekday < 0 || weekday > 6) {
        return "";
    }
    return lang == FLUX_LANG_PT ? weekdays_short_pt[weekday] : weekdays_short_en[weekday];
}

const char *flux_i18n_weekday_long(flux_lang_t lang, int weekday)
{
    if (weekday < 0 || weekday > 6) {
        return "";
    }
    return lang == FLUX_LANG_PT ? weekdays_long_pt[weekday] : weekdays_long_en[weekday];
}

const char *flux_i18n_flow(flux_lang_t lang, flux_flow_t flow)
{
    return flux_i18n(lang, flow == FLUX_FLOW_IN ? STR_INCOME : STR_EXPENSE);
}

static void append(char *out, size_t capacity, size_t *used, const char *text)
{
    while (text != NULL && *text != '\0' && *used + 1U < capacity) {
        out[(*used)++] = *text++;
    }
    out[*used] = '\0';
}

static void append_number(char *out, size_t capacity, size_t *used, int value)
{
    char digits[12];
    int count = 0;
    if (value < 0) {
        append(out, capacity, used, "-");
        value = -value;
    }
    do {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    } while (value > 0);
    while (count > 0 && *used + 1U < capacity) {
        out[(*used)++] = digits[--count];
    }
    out[*used] = '\0';
}

void flux_i18n_date_short(flux_lang_t lang, flux_date_t date, char *out, size_t capacity)
{
    size_t used = 0U;
    if (out == NULL || capacity == 0U) {
        return;
    }
    out[0] = '\0';
    if (lang == FLUX_LANG_PT) {
        append_number(out, capacity, &used, date.day);
        append(out, capacity, &used, " ");
        append(out, capacity, &used, flux_i18n_month_short(lang, date.month));
    } else {
        append(out, capacity, &used, flux_i18n_month_short(lang, date.month));
        append(out, capacity, &used, " ");
        append_number(out, capacity, &used, date.day);
    }
}

void flux_i18n_date_full(flux_lang_t lang, flux_date_t date, char *out, size_t capacity)
{
    size_t used = 0U;
    if (out == NULL || capacity == 0U) {
        return;
    }
    out[0] = '\0';
    if (lang == FLUX_LANG_PT) {
        append_number(out, capacity, &used, date.day);
        append(out, capacity, &used, " ");
        append(out, capacity, &used, flux_i18n_month_short(lang, date.month));
        append(out, capacity, &used, " ");
        append_number(out, capacity, &used, date.year);
    } else {
        append(out, capacity, &used, flux_i18n_month_short(lang, date.month));
        append(out, capacity, &used, " ");
        append_number(out, capacity, &used, date.day);
        append(out, capacity, &used, ", ");
        append_number(out, capacity, &used, date.year);
    }
}

void flux_i18n_date_relative(flux_lang_t lang, flux_date_t date, flux_date_t today,
                             char *out, size_t capacity)
{
    if (flux_date_same(date, today)) {
        flux_str_copy(out, capacity, flux_i18n(lang, STR_TODAY));
        return;
    }
    if (flux_date_same(date, flux_date_add_days(today, -1))) {
        flux_str_copy(out, capacity, flux_i18n(lang, STR_YESTERDAY));
        return;
    }
    flux_i18n_date_full(lang, date, out, capacity);
}

void flux_i18n_days_summary(flux_lang_t lang, uint32_t days, char *out, size_t capacity)
{
    size_t used = 0U;
    if (out == NULL || capacity == 0U) {
        return;
    }
    out[0] = '\0';
    if (days == 0x7FFFFFFFU) {
        flux_str_copy(out, capacity, flux_i18n(lang, STR_EVERY_DAY));
        return;
    }
    int count = 0;
    for (int day = 1; day <= 31; day++) {
        if ((days & (1UL << (day - 1))) != 0U) {
            count++;
        }
    }
    if (count == 0) {
        return;
    }
    if (count > 8) {
        append_number(out, capacity, &used, count);
        append(out, capacity, &used, " ");
        append(out, capacity, &used, flux_i18n(lang, STR_DAYS));
        return;
    }
    bool first = true;
    for (int day = 1; day <= 31; day++) {
        if ((days & (1UL << (day - 1))) == 0U) {
            continue;
        }
        if (!first) {
            append(out, capacity, &used, ", ");
        }
        append_number(out, capacity, &used, day);
        first = false;
    }
}

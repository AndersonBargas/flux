#include "dates.h"

static int clamp_int(int value, int low, int high)
{
    if (value < low) {
        return low;
    }
    if (value > high) {
        return high;
    }
    return value;
}

bool flux_is_leap_year(int year)
{
    return (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
}

int flux_days_in_month(int year, int month)
{
    static const uint8_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (month < 1 || month > 12) {
        return 0;
    }
    if (month == 2 && flux_is_leap_year(year)) {
        return 29;
    }
    return days[month - 1];
}

bool flux_date_valid(flux_date_t date)
{
    return date.year >= 1970U && date.year <= 2200U &&
        date.month >= 1U && date.month <= 12U &&
        date.day >= 1U && date.day <= (uint8_t)flux_days_in_month(date.year, date.month);
}

flux_date_t flux_date_make(int year, int month, int day)
{
    flux_date_t date;
    date.year = (uint16_t)clamp_int(year, 1970, 2200);
    date.month = (uint8_t)clamp_int(month, 1, 12);
    date.day = (uint8_t)clamp_int(day, 1, flux_days_in_month(date.year, date.month));
    return date;
}

flux_date_t flux_date_in_month(int year, int month, int day)
{
    return flux_date_make(year, month, day);
}

int flux_date_weekday(flux_date_t date)
{
    /* Sakamoto's method. Sunday is zero. */
    static const int offsets[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    int y = date.year;
    const int m = date.month;
    const int d = date.day;
    if (m < 3) {
        y -= 1;
    }
    const int w = (y + y / 4 - y / 100 + y / 400 + offsets[m - 1] + d) % 7;
    return w < 0 ? w + 7 : w;
}

int flux_date_compare(flux_date_t a, flux_date_t b)
{
    if (a.year != b.year) {
        return a.year < b.year ? -1 : 1;
    }
    if (a.month != b.month) {
        return a.month < b.month ? -1 : 1;
    }
    if (a.day != b.day) {
        return a.day < b.day ? -1 : 1;
    }
    return 0;
}

flux_date_t flux_date_add_days(flux_date_t date, int days)
{
    while (days > 0) {
        date.day++;
        if (date.day > flux_days_in_month(date.year, date.month)) {
            date.day = 1U;
            date.month++;
            if (date.month > 12U) {
                date.month = 1U;
                if (date.year < 2200U) {
                    date.year++;
                }
            }
        }
        days--;
    }
    while (days < 0) {
        if (date.day > 1U) {
            date.day--;
        } else {
            if (date.month > 1U) {
                date.month--;
            } else {
                date.month = 12U;
                if (date.year > 1970U) {
                    date.year--;
                }
            }
            date.day = (uint8_t)flux_days_in_month(date.year, date.month);
        }
        days++;
    }
    return date;
}

bool flux_date_is_weekend(flux_date_t date)
{
    const int weekday = flux_date_weekday(date);
    return weekday == 0 || weekday == 6;
}

/* Gregorian Easter, returned as a day offset from January 1. */
static int easter_offset(int year)
{
    const int a = year % 19;
    const int b = year / 100;
    const int c = year % 100;
    const int d = b / 4;
    const int e = b % 4;
    const int f = (b + 8) / 25;
    const int g = (b - f + 1) / 3;
    const int h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4;
    const int k = c % 4;
    const int l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int month = (h + l - 7 * m + 114) / 31;
    const int day = ((h + l - 7 * m + 114) % 31) + 1;
    int offset = day - 1;
    for (int month_index = 1; month_index < month; month_index++) {
        offset += flux_days_in_month(year, month_index);
    }
    return offset;
}

static int easter_cache_year;
static flux_date_t easter_cache;

static flux_date_t easter_date(int year)
{
    if (easter_cache_year != year) {
        easter_cache = flux_date_add_days(flux_date_make(year, 1, 1), easter_offset(year));
        easter_cache_year = year;
    }
    return easter_cache;
}

static bool is_easter_relative(flux_date_t date, int relative_days)
{
    const flux_date_t target = flux_date_add_days(easter_date(date.year), relative_days);
    return flux_date_same(target, date);
}

bool flux_date_is_holiday(flux_date_t date)
{
    static const uint8_t fixed_month[] = {1, 4, 5, 9, 10, 11, 11, 11, 12};
    static const uint8_t fixed_day[] = {1, 21, 1, 7, 12, 2, 15, 20, 25};
    for (size_t i = 0U; i < sizeof(fixed_month); i++) {
        if (date.month == fixed_month[i] && date.day == fixed_day[i]) {
            return true;
        }
    }
    /* Bank holidays derived from Easter: Carnival Monday and Tuesday,
     * Good Friday, and Corpus Christi. */
    return is_easter_relative(date, -48) || is_easter_relative(date, -47) ||
        is_easter_relative(date, -2) || is_easter_relative(date, 60);
}

bool flux_date_is_business_day(flux_date_t date)
{
    return !flux_date_is_weekend(date) && !flux_date_is_holiday(date);
}

flux_date_t flux_date_adjust_business_day(flux_date_t date, int direction)
{
    const int step = direction < 0 ? -1 : 1;
    for (int attempt = 0; attempt < 10; attempt++) {
        if (flux_date_is_business_day(date)) {
            return date;
        }
        date = flux_date_add_days(date, step);
    }
    return date;
}

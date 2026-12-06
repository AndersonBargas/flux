#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "common.h"

#define FLUX_WEEKDAY_SUNDAY 0U

int flux_days_in_month(int year, int month);
bool flux_is_leap_year(int year);
bool flux_date_valid(flux_date_t date);
int flux_date_weekday(flux_date_t date);
int flux_date_compare(flux_date_t a, flux_date_t b);
flux_date_t flux_date_add_days(flux_date_t date, int days);
flux_date_t flux_date_make(int year, int month, int day);
bool flux_date_is_weekend(flux_date_t date);
/* Brazilian national and bank holidays observed by this app. */
bool flux_date_is_holiday(flux_date_t date);
bool flux_date_is_business_day(flux_date_t date);
/* direction is +1 for the next business day and -1 for the previous one. */
flux_date_t flux_date_adjust_business_day(flux_date_t date, int direction);
/* Clamp day 29..31 to the last valid day of the month. */
flux_date_t flux_date_in_month(int year, int month, int day);

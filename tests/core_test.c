#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "book.h"
#include "dates.h"
#include "i18n.h"
#include "money.h"
#include "store.h"

static void test_dates(void)
{
    assert(flux_days_in_month(2024, 2) == 29);
    assert(flux_days_in_month(2026, 2) == 28);
    assert(flux_days_in_month(2100, 2) == 28);
    assert(flux_days_in_month(2000, 2) == 29);
    assert(flux_date_weekday(flux_date_make(2026, 12, 6)) == 0);
    assert(flux_date_weekday(flux_date_make(2024, 1, 1)) == 1);
    assert(flux_date_same(flux_date_make(2026, 2, 31), flux_date_make(2026, 2, 28)));
    assert(flux_date_same(flux_date_add_days(flux_date_make(2026, 12, 31), 1),
                          flux_date_make(2027, 1, 1)));
    assert(flux_date_is_holiday(flux_date_make(2026, 12, 25)));
    assert(flux_date_is_holiday(flux_date_make(2026, 1, 1)));
    /* Good Friday 2026 is April 3. */
    assert(flux_date_is_holiday(flux_date_make(2026, 4, 3)));
    assert(flux_date_is_holiday(flux_date_make(2026, 2, 17))); /* Carnival Tuesday */
    assert(flux_date_is_holiday(flux_date_make(2026, 6, 4)));  /* Corpus Christi */
    assert(!flux_date_is_business_day(flux_date_make(2026, 12, 20)));
    assert(flux_date_same(flux_date_adjust_business_day(flux_date_make(2026, 12, 25), 1),
                          flux_date_make(2026, 12, 28)));
    assert(flux_date_same(flux_date_adjust_business_day(flux_date_make(2026, 5, 1), -1),
                          flux_date_make(2026, 4, 30)));
    assert(flux_date_same(flux_date_adjust_business_day(flux_date_make(2026, 12, 20), 1),
                          flux_date_make(2026, 12, 21)));
    assert(flux_date_same(flux_date_adjust_business_day(flux_date_make(2026, 5, 31), -1),
                          flux_date_make(2026, 5, 29)));
}

static void test_money(void)
{
    char buffer[40];
    flux_money_format(20000, FLUX_LANG_EN, FLUX_CURRENCY_DOLLAR, buffer, sizeof(buffer));
    assert(strcmp(buffer, "$ 200.00") == 0);
    flux_money_format(352140, FLUX_LANG_PT, FLUX_CURRENCY_REAL, buffer, sizeof(buffer));
    assert(strcmp(buffer, "R$ 3.521,40") == 0);
    flux_money_format(-123456, FLUX_LANG_EN, FLUX_CURRENCY_DOLLAR, buffer, sizeof(buffer));
    assert(strcmp(buffer, "-$ 1,234.56") == 0);
    int64_t cents = 0;
    assert(flux_money_parse("120", '.', &cents) && cents == 12000);
    assert(flux_money_parse("120,5", ',', &cents) && cents == 12050);
    assert(flux_money_parse("-10,00", ',', &cents) && cents == -1000);
    assert(!flux_money_parse("1.2.3", '.', &cents));
    flux_money_edit_text(12005, ',', buffer, sizeof(buffer));
    assert(strcmp(buffer, "120,05") == 0);
}

static flux_book_t book;
static char storage[32768];
static flux_settings_t settings;

static void test_store_roundtrip(void)
{
    flux_book_init(&book);
    settings.lang = FLUX_LANG_PT;
    settings.currency = FLUX_CURRENCY_REAL;
    settings.flux_keyboard = true;
    assert(flux_book_add_account(&book, "Conta Ágil", "Banco do Brasil", "João", -1500) != 0U);
    const uint16_t picpay = flux_book_add_account(&book, "PicPay", "PicPay", "Anderson", 20000);
    const uint16_t mercado = flux_book_add_account(&book, "MercadoPago", "Mercado Pago", "Andrea", 352140);
    assert(picpay != 0U && mercado != 0U);
    const uint16_t academia = flux_book_add_entry(&book, "Academia", FLUX_FLOW_OUT, true, 12000);
    const uint16_t salario = flux_book_add_entry(&book, "Salário", FLUX_FLOW_IN, true, 520000);
    const uint16_t mercado_entry = flux_book_add_entry(&book, "Mercado", FLUX_FLOW_OUT, false, 0);
    const uint16_t rule = flux_book_add_rule(&book, academia, 1UL << 19, true, mercado);
    assert(rule != 0U);
    assert(flux_book_add_rule(&book, salario, 1UL << 30, true, 0U) != 0U);
    assert(flux_book_add_rule(&book, mercado_entry, 0x7FFFFFFFU, false, 0U) != 0U);
    assert(flux_book_add_txn(&book, "Academia", FLUX_FLOW_OUT, 12000,
                             flux_date_make(2026, 12, 20), mercado, true,
                             0U, flux_date_zero()) != 0U);
    assert(flux_book_add_txn(&book, "Mercado", FLUX_FLOW_OUT, 5000,
                             flux_date_make(2026, 12, 21), picpay, false,
                             0U, flux_date_zero()) != 0U);
    assert(flux_book_add_txn(&book, "Salário", FLUX_FLOW_IN, 520000,
                             flux_date_make(2026, 12, 29), mercado, true,
                             0U, flux_date_zero()) != 0U);

    const size_t length = flux_store_format(&book, &settings, storage, sizeof(storage));
    assert(length > 0U);
    char copy[32768];
    memcpy(copy, storage, length + 1U);
    flux_book_t loaded;
    flux_settings_t loaded_settings;
    bool error = false;
    assert(flux_store_parse(&loaded, &loaded_settings, copy, length, &error));
    assert(!error);
    assert(loaded_settings.lang == FLUX_LANG_PT);
    assert(loaded_settings.currency == FLUX_CURRENCY_REAL);
    assert(loaded_settings.flux_keyboard);
    assert(loaded.account_count == 3U);
    assert(loaded.entry_count == 3U);
    assert(loaded.rule_count == 3U);
    assert(loaded.txn_count == 3U);
    assert(strcmp(loaded.accounts[0].name, "Conta Ágil") == 0);
    assert(loaded.accounts[0].initial_cents == -1500);
    assert(strcmp(loaded.accounts[0].owner, "João") == 0);
    assert(strcmp(loaded.accounts[1].name, "PicPay") == 0);
    assert(strcmp(loaded.accounts[2].owner, "Andrea") == 0);
    assert(loaded.entries[1].flow == FLUX_FLOW_IN);
    assert(loaded.entries[2].has_amount == 0U);
    assert(loaded.txns[0].date.year == 2026U);
    assert(loaded.txns[0].settled == 1U);
    assert(flux_book_account_balance(&loaded, picpay) == 20000);
    assert(flux_book_account_balance(&loaded, mercado) == 352140 - 12000 + 520000);
    assert(flux_book_total_balance(&loaded) == -1500 + 20000 + 352140 - 12000 + 520000);
}

static void test_reminders(void)
{
    flux_book_init(&book);
    const uint16_t account = flux_book_add_account(&book, "Conta", "Banco", "Dono", 0);
    const uint16_t gym = flux_book_add_entry(&book, "Academia", FLUX_FLOW_OUT, true, 12000);
    const uint16_t bill = flux_book_add_entry(&book, "CPFL", FLUX_FLOW_OUT, true, 9000);
    const uint16_t salary = flux_book_add_entry(&book, "Salário", FLUX_FLOW_IN, true, 500000);
    const uint16_t gym_rule = flux_book_add_rule(&book, gym, 1UL << 19, false, account);
    const uint16_t bill_rule = flux_book_add_rule(&book, bill, 1UL << 19, true, 0U);
    const uint16_t salary_rule = flux_book_add_rule(&book, salary, 1UL << 30, true, 0U);
    flux_reminder_t reminders[FLUX_REMINDERS_MAX];
    int count = flux_book_reminders(&book, flux_date_make(2026, 12, 20), reminders,
                                    FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(reminders[0].rule_id == gym_rule);
    assert(reminders[0].amount_cents == 12000);
    count = flux_book_reminders(&book, flux_date_make(2026, 12, 21), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(reminders[0].rule_id == bill_rule);
    count = flux_book_reminders(&book, flux_date_make(2026, 5, 29), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(reminders[0].rule_id == salary_rule);

    /* Labor Day, 1 May 2026, shifts income back to 30 April. */
    flux_book_t labor;
    flux_book_init(&labor);
    (void)flux_book_add_account(&labor, "C", "B", "O", 0);
    const uint16_t labor_entry = flux_book_add_entry(&labor, "Salário", FLUX_FLOW_IN,
                                                     true, 100);
    const uint16_t labor_rule = flux_book_add_rule(&labor, labor_entry, 1UL, true, 0U);
    count = flux_book_reminders(&labor, flux_date_make(2026, 4, 30), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(reminders[0].rule_id == labor_rule);

    /* February 2026 has 28 days; day 31 maps to the 28th, which is a Saturday.
     * The expense shift moves it to Monday, March 2. */
    flux_book_t feb;
    flux_book_init(&feb);
    const uint16_t feb_account = flux_book_add_account(&feb, "C", "B", "O", 0);
    const uint16_t feb_entry = flux_book_add_entry(&feb, "Conta", FLUX_FLOW_OUT, true, 100);
    const uint16_t feb_rule = flux_book_add_rule(&feb, feb_entry, 1UL << 30, true, feb_account);
    count = flux_book_reminders(&feb, flux_date_make(2026, 3, 2), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(reminders[0].rule_id == feb_rule);

    /* Duplicate occurrence days are collapsed. */
    flux_book_t dup;
    flux_book_init(&dup);
    const uint16_t dup_entry = flux_book_add_entry(&dup, "Dup", FLUX_FLOW_OUT, true, 100);
    assert(flux_book_add_rule(&dup, dup_entry, (1UL << 29) | (1UL << 30), false, 0U) != 0U);
    count = flux_book_reminders(&dup, flux_date_make(2026, 2, 28), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);

    count = flux_book_reminders(&book, flux_date_make(2026, 12, 20), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 1);
    assert(flux_book_add_txn(&book, "Academia", FLUX_FLOW_OUT, 12000,
                             flux_date_make(2026, 12, 20), account, true,
                             gym_rule, flux_date_make(2026, 12, 20)) != 0U);
    count = flux_book_reminders(&book, flux_date_make(2026, 12, 20), reminders,
                                FLUX_REMINDERS_MAX);
    assert(count == 0);
    assert(flux_book_occurrence_settled(&book, gym_rule, flux_date_make(2026, 12, 20)));

    assert(flux_book_account_in_use(&book, account));
    assert(!flux_book_delete_account(&book, account));
    assert(flux_book_entry_in_use(&book, gym));
    assert(!flux_book_delete_entry(&book, gym));
}

static void test_days_summary(void)
{
    char buffer[64];
    flux_i18n_days_summary(FLUX_LANG_EN, (1UL << 0) | (1UL << 14) | (1UL << 30),
                           buffer, sizeof(buffer));
    assert(strcmp(buffer, "1, 15, 31") == 0);
    flux_i18n_days_summary(FLUX_LANG_PT, 0x7FFFFFFFU, buffer, sizeof(buffer));
    assert(strcmp(buffer, "Todo dia") == 0);
}

int main(void)
{
    test_dates();
    test_money();
    test_store_roundtrip();
    test_reminders();
    test_days_summary();
    printf("core tests passed\n");
    return 0;
}

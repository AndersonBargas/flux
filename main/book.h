#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "common.h"

void flux_book_init(flux_book_t *book);

flux_account_t *flux_book_account(flux_book_t *book, uint16_t id);
const flux_account_t *flux_book_account_const(const flux_book_t *book, uint16_t id);
flux_entry_t *flux_book_entry(flux_book_t *book, uint16_t id);
const flux_entry_t *flux_book_entry_const(const flux_book_t *book, uint16_t id);
flux_rule_t *flux_book_rule(flux_book_t *book, uint16_t id);
const flux_rule_t *flux_book_rule_const(const flux_book_t *book, uint16_t id);
flux_txn_t *flux_book_txn(flux_book_t *book, uint16_t id);
const flux_txn_t *flux_book_txn_const(const flux_book_t *book, uint16_t id);

/* Creates and returns the new ID, or zero when the book is full. The caller
 * supplies validated and trimmed strings. */
uint16_t flux_book_add_account(flux_book_t *book, const char *name, const char *bank,
                               const char *owner, int64_t initial_cents);
bool flux_book_update_account(flux_book_t *book, uint16_t id, const char *name,
                              const char *bank, const char *owner, int64_t initial_cents);
bool flux_book_account_in_use(const flux_book_t *book, uint16_t id);
bool flux_book_delete_account(flux_book_t *book, uint16_t id);

uint16_t flux_book_add_entry(flux_book_t *book, const char *name, flux_flow_t flow,
                             bool has_amount, int64_t amount_cents);
bool flux_book_update_entry(flux_book_t *book, uint16_t id, const char *name,
                            bool has_amount, int64_t amount_cents);
bool flux_book_entry_in_use(const flux_book_t *book, uint16_t id);
bool flux_book_delete_entry(flux_book_t *book, uint16_t id);

uint16_t flux_book_add_rule(flux_book_t *book, uint16_t entry_id, uint32_t days,
                            bool shift_business_day, uint16_t account_id);
bool flux_book_update_rule(flux_book_t *book, uint16_t id, uint16_t entry_id,
                           uint32_t days, bool shift_business_day, uint16_t account_id);
bool flux_book_delete_rule(flux_book_t *book, uint16_t id);
int flux_book_rules_for_flow(const flux_book_t *book, flux_flow_t flow,
                             const flux_rule_t **out, int capacity);

uint16_t flux_book_add_txn(flux_book_t *book, const char *name, flux_flow_t flow,
                           int64_t amount_cents, flux_date_t date, uint16_t account_id,
                           bool settled, uint16_t rule_id, flux_date_t occurrence);
bool flux_book_settle_txn(flux_book_t *book, uint16_t id, uint16_t account_id);
bool flux_book_delete_txn(flux_book_t *book, uint16_t id);

int64_t flux_book_account_balance(const flux_book_t *book, uint16_t account_id);
int64_t flux_book_total_balance(const flux_book_t *book);
int flux_book_settled_txn_count(const flux_book_t *book);

/* Scheduled rule occurrences that land on today and are not settled yet. */
int flux_book_reminders(const flux_book_t *book, flux_date_t today,
                        flux_reminder_t *out, int capacity);
int flux_book_reminder_count(const flux_book_t *book, flux_date_t today);
bool flux_book_occurrence_settled(const flux_book_t *book, uint16_t rule_id,
                                  flux_date_t due);

/* Newest first, then by ID so the order is stable. */
void flux_book_sort_txns(flux_book_t *book);

#include "book.h"

#include "dates.h"

static uint16_t next_id(uint16_t *value)
{
    const uint16_t result = *value;
    if (*value < UINT16_MAX) {
        (*value)++;
    }
    return result;
}

void flux_book_init(flux_book_t *book)
{
    if (book == NULL) {
        return;
    }
    *book = (flux_book_t){0};
    book->next_account_id = 1U;
    book->next_entry_id = 1U;
    book->next_rule_id = 1U;
    book->next_txn_id = 1U;
}

flux_account_t *flux_book_account(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return NULL;
    }
    for (uint16_t i = 0U; i < book->account_count; i++) {
        if (book->accounts[i].id == id) {
            return &book->accounts[i];
        }
    }
    return NULL;
}

const flux_account_t *flux_book_account_const(const flux_book_t *book, uint16_t id)
{
    return flux_book_account((flux_book_t *)book, id);
}

flux_entry_t *flux_book_entry(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return NULL;
    }
    for (uint16_t i = 0U; i < book->entry_count; i++) {
        if (book->entries[i].id == id) {
            return &book->entries[i];
        }
    }
    return NULL;
}

const flux_entry_t *flux_book_entry_const(const flux_book_t *book, uint16_t id)
{
    return flux_book_entry((flux_book_t *)book, id);
}

flux_rule_t *flux_book_rule(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return NULL;
    }
    for (uint16_t i = 0U; i < book->rule_count; i++) {
        if (book->rules[i].id == id) {
            return &book->rules[i];
        }
    }
    return NULL;
}

const flux_rule_t *flux_book_rule_const(const flux_book_t *book, uint16_t id)
{
    return flux_book_rule((flux_book_t *)book, id);
}

flux_txn_t *flux_book_txn(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return NULL;
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        if (book->txns[i].id == id) {
            return &book->txns[i];
        }
    }
    return NULL;
}

const flux_txn_t *flux_book_txn_const(const flux_book_t *book, uint16_t id)
{
    return flux_book_txn((flux_book_t *)book, id);
}

uint16_t flux_book_add_account(flux_book_t *book, const char *name, const char *bank,
                               const char *owner, int64_t initial_cents)
{
    if (book == NULL || book->account_count >= FLUX_ACCOUNTS_MAX) {
        return 0U;
    }
    flux_account_t *account = &book->accounts[book->account_count++];
    account->id = next_id(&book->next_account_id);
    account->initial_cents = initial_cents;
    flux_str_copy(account->name, sizeof(account->name), name);
    flux_str_copy(account->bank, sizeof(account->bank), bank);
    flux_str_copy(account->owner, sizeof(account->owner), owner);
    return account->id;
}

bool flux_book_update_account(flux_book_t *book, uint16_t id, const char *name,
                              const char *bank, const char *owner, int64_t initial_cents)
{
    flux_account_t *account = flux_book_account(book, id);
    if (account == NULL) {
        return false;
    }
    account->initial_cents = initial_cents;
    flux_str_copy(account->name, sizeof(account->name), name);
    flux_str_copy(account->bank, sizeof(account->bank), bank);
    flux_str_copy(account->owner, sizeof(account->owner), owner);
    return true;
}

bool flux_book_account_in_use(const flux_book_t *book, uint16_t id)
{
    if (book == NULL || id == 0U) {
        return false;
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        if (book->txns[i].account_id == id) {
            return true;
        }
    }
    for (uint16_t i = 0U; i < book->rule_count; i++) {
        if (book->rules[i].account_id == id) {
            return true;
        }
    }
    return false;
}

static void remove_at(void *items, size_t item_size, size_t count, size_t index)
{
    uint8_t *base = (uint8_t *)items;
    if (index + 1U < count) {
        for (size_t i = index; i + 1U < count; i++) {
            for (size_t byte = 0U; byte < item_size; byte++) {
                base[i * item_size + byte] = base[(i + 1U) * item_size + byte];
            }
        }
    }
}

bool flux_book_delete_account(flux_book_t *book, uint16_t id)
{
    if (book == NULL || flux_book_account_in_use(book, id)) {
        return false;
    }
    for (uint16_t i = 0U; i < book->account_count; i++) {
        if (book->accounts[i].id == id) {
            remove_at(book->accounts, sizeof(book->accounts[0]), book->account_count, i);
            book->account_count--;
            return true;
        }
    }
    return false;
}

uint16_t flux_book_add_entry(flux_book_t *book, const char *name, flux_flow_t flow,
                             bool has_amount, int64_t amount_cents)
{
    if (book == NULL || book->entry_count >= FLUX_ENTRIES_MAX) {
        return 0U;
    }
    flux_entry_t *entry = &book->entries[book->entry_count++];
    entry->id = next_id(&book->next_entry_id);
    entry->flow = (uint8_t)flow;
    entry->has_amount = has_amount ? 1U : 0U;
    entry->amount_cents = has_amount ? amount_cents : 0;
    flux_str_copy(entry->name, sizeof(entry->name), name);
    return entry->id;
}

bool flux_book_update_entry(flux_book_t *book, uint16_t id, const char *name,
                            bool has_amount, int64_t amount_cents)
{
    flux_entry_t *entry = flux_book_entry(book, id);
    if (entry == NULL) {
        return false;
    }
    entry->has_amount = has_amount ? 1U : 0U;
    entry->amount_cents = has_amount ? amount_cents : 0;
    flux_str_copy(entry->name, sizeof(entry->name), name);
    return true;
}

bool flux_book_entry_in_use(const flux_book_t *book, uint16_t id)
{
    if (book == NULL || id == 0U) {
        return false;
    }
    for (uint16_t i = 0U; i < book->rule_count; i++) {
        if (book->rules[i].entry_id == id) {
            return true;
        }
    }
    return false;
}

bool flux_book_delete_entry(flux_book_t *book, uint16_t id)
{
    if (book == NULL || flux_book_entry_in_use(book, id)) {
        return false;
    }
    for (uint16_t i = 0U; i < book->entry_count; i++) {
        if (book->entries[i].id == id) {
            remove_at(book->entries, sizeof(book->entries[0]), book->entry_count, i);
            book->entry_count--;
            return true;
        }
    }
    return false;
}

uint16_t flux_book_add_rule(flux_book_t *book, uint16_t entry_id, uint32_t days,
                            bool shift_business_day, uint16_t account_id)
{
    if (book == NULL || book->rule_count >= FLUX_RULES_MAX ||
        flux_book_entry_const(book, entry_id) == NULL) {
        return 0U;
    }
    flux_rule_t *rule = &book->rules[book->rule_count++];
    rule->id = next_id(&book->next_rule_id);
    rule->entry_id = entry_id;
    rule->days = days;
    rule->shift_business_day = shift_business_day ? 1U : 0U;
    rule->account_id = account_id;
    return rule->id;
}

bool flux_book_update_rule(flux_book_t *book, uint16_t id, uint16_t entry_id,
                           uint32_t days, bool shift_business_day, uint16_t account_id)
{
    flux_rule_t *rule = flux_book_rule(book, id);
    if (rule == NULL || flux_book_entry_const(book, entry_id) == NULL) {
        return false;
    }
    rule->entry_id = entry_id;
    rule->days = days;
    rule->shift_business_day = shift_business_day ? 1U : 0U;
    rule->account_id = account_id;
    return true;
}

bool flux_book_delete_rule(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return false;
    }
    for (uint16_t i = 0U; i < book->rule_count; i++) {
        if (book->rules[i].id == id) {
            remove_at(book->rules, sizeof(book->rules[0]), book->rule_count, i);
            book->rule_count--;
            return true;
        }
    }
    return false;
}

int flux_book_rules_for_flow(const flux_book_t *book, flux_flow_t flow,
                             const flux_rule_t **out, int capacity)
{
    int count = 0;
    if (book == NULL || out == NULL) {
        return 0;
    }
    for (uint16_t i = 0U; i < book->rule_count && count < capacity; i++) {
        const flux_entry_t *entry = flux_book_entry_const(book, book->rules[i].entry_id);
        if (entry != NULL && entry->flow == (uint8_t)flow) {
            out[count++] = &book->rules[i];
        }
    }
    return count;
}

uint16_t flux_book_add_txn(flux_book_t *book, const char *name, flux_flow_t flow,
                           int64_t amount_cents, flux_date_t date, uint16_t account_id,
                           bool settled, uint16_t rule_id, flux_date_t occurrence)
{
    if (book == NULL || book->txn_count >= FLUX_TXNS_MAX) {
        return 0U;
    }
    flux_txn_t *txn = &book->txns[book->txn_count++];
    txn->id = next_id(&book->next_txn_id);
    txn->rule_id = rule_id;
    txn->account_id = account_id;
    txn->amount_cents = amount_cents;
    txn->date = date;
    txn->occurrence = occurrence;
    txn->flow = (uint8_t)flow;
    txn->settled = settled ? 1U : 0U;
    flux_str_copy(txn->name, sizeof(txn->name), name);
    flux_book_sort_txns(book);
    return txn->id;
}

bool flux_book_settle_txn(flux_book_t *book, uint16_t id, uint16_t account_id)
{
    flux_txn_t *txn = flux_book_txn(book, id);
    if (txn == NULL) {
        return false;
    }
    if (account_id != 0U && flux_book_account_const(book, account_id) == NULL) {
        return false;
    }
    if (account_id != 0U) {
        txn->account_id = account_id;
    }
    txn->settled = 1U;
    return true;
}

bool flux_book_delete_txn(flux_book_t *book, uint16_t id)
{
    if (book == NULL) {
        return false;
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        if (book->txns[i].id == id) {
            remove_at(book->txns, sizeof(book->txns[0]), book->txn_count, i);
            book->txn_count--;
            return true;
        }
    }
    return false;
}

int64_t flux_book_account_balance(const flux_book_t *book, uint16_t account_id)
{
    const flux_account_t *account = flux_book_account_const(book, account_id);
    if (account == NULL) {
        return 0;
    }
    int64_t balance = account->initial_cents;
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        const flux_txn_t *txn = &book->txns[i];
        if (txn->settled == 0U || txn->account_id != account_id) {
            continue;
        }
        if (txn->flow == (uint8_t)FLUX_FLOW_IN) {
            balance += txn->amount_cents;
        } else {
            balance -= txn->amount_cents;
        }
    }
    return balance;
}

int64_t flux_book_total_balance(const flux_book_t *book)
{
    int64_t total = 0;
    if (book == NULL) {
        return 0;
    }
    for (uint16_t i = 0U; i < book->account_count; i++) {
        total += flux_book_account_balance(book, book->accounts[i].id);
    }
    return total;
}

int flux_book_settled_txn_count(const flux_book_t *book)
{
    int count = 0;
    if (book == NULL) {
        return 0;
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        if (book->txns[i].settled != 0U) {
            count++;
        }
    }
    return count;
}

bool flux_book_occurrence_settled(const flux_book_t *book, uint16_t rule_id, flux_date_t due)
{
    if (book == NULL) {
        return false;
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        const flux_txn_t *txn = &book->txns[i];
        if (txn->rule_id == rule_id && txn->settled != 0U &&
            flux_date_same(txn->occurrence, due)) {
            return true;
        }
    }
    return false;
}

/* Returns true and fills due for one selected day of the month. */
static bool rule_occurrence(const flux_book_t *book, const flux_rule_t *rule,
                            int year, int month, int day, flux_date_t *due)
{
    const flux_entry_t *entry = flux_book_entry_const(book, rule->entry_id);
    if (entry == NULL) {
        return false;
    }
    flux_date_t date = flux_date_in_month(year, month, day);
    if (rule->shift_business_day != 0U) {
        date = flux_date_adjust_business_day(date,
            entry->flow == (uint8_t)FLUX_FLOW_IN ? -1 : 1);
    }
    *due = date;
    return true;
}

static bool reminder_exists(const flux_reminder_t *out, int count, uint16_t rule_id)
{
    for (int i = 0; i < count; i++) {
        if (out[i].rule_id == rule_id) {
            return true;
        }
    }
    return false;
}

int flux_book_reminders(const flux_book_t *book, flux_date_t today,
                        flux_reminder_t *out, int capacity)
{
    if (book == NULL || out == NULL || capacity <= 0) {
        return 0;
    }
    int count = 0;
    for (uint16_t i = 0U; i < book->rule_count && count < capacity; i++) {
        const flux_rule_t *rule = &book->rules[i];
        const flux_entry_t *entry = flux_book_entry_const(book, rule->entry_id);
        if (entry == NULL) {
            continue;
        }
        for (int month_offset = -1; month_offset <= 1 && count < capacity; month_offset++) {
            int year = today.year;
            int month = (int)today.month + month_offset;
            while (month < 1) {
                month += 12;
                year--;
            }
            while (month > 12) {
                month -= 12;
                year++;
            }
            for (int day = 1; day <= 31 && count < capacity; day++) {
                if ((rule->days & (1UL << (day - 1))) == 0U) {
                    continue;
                }
                flux_date_t due;
                if (!rule_occurrence(book, rule, year, month, day, &due)) {
                    continue;
                }
                if (!flux_date_same(due, today)) {
                    continue;
                }
                if (flux_book_occurrence_settled(book, rule->id, due)) {
                    continue;
                }
                if (reminder_exists(out, count, rule->id)) {
                    continue;
                }
                flux_reminder_t *reminder = &out[count++];
                reminder->rule_id = rule->id;
                reminder->entry_id = entry->id;
                reminder->account_id = rule->account_id;
                reminder->amount_cents = entry->amount_cents;
                reminder->flow = entry->flow;
                reminder->has_amount = entry->has_amount;
                reminder->shift_business_day = rule->shift_business_day;
                reminder->due = due;
                flux_str_copy(reminder->name, sizeof(reminder->name), entry->name);
            }
        }
    }
    /* Expenses first, then income; keep insertion order inside each group. */
    for (int i = 1; i < count; i++) {
        flux_reminder_t value = out[i];
        int j = i - 1;
        while (j >= 0 && out[j].flow > value.flow) {
            out[j + 1] = out[j];
            j--;
        }
        out[j + 1] = value;
    }
    return count;
}

int flux_book_reminder_count(const flux_book_t *book, flux_date_t today)
{
    flux_reminder_t reminders[FLUX_REMINDERS_MAX];
    return flux_book_reminders(book, today, reminders, FLUX_REMINDERS_MAX);
}

void flux_book_sort_txns(flux_book_t *book)
{
    if (book == NULL) {
        return;
    }
    for (uint16_t i = 1U; i < book->txn_count; i++) {
        flux_txn_t value = book->txns[i];
        int j = (int)i - 1;
        while (j >= 0) {
            const int cmp = flux_date_compare(book->txns[j].date, value.date);
            if (cmp > 0 || (cmp == 0 && book->txns[j].id > value.id)) {
                break;
            }
            book->txns[j + 1] = book->txns[j];
            j--;
        }
        book->txns[j + 1] = value;
    }
}

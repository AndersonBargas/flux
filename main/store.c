#include "store.h"

#include "book.h"
#include "dates.h"

#define STORE_FIELDS_MAX 12

typedef struct {
    char *value[STORE_FIELDS_MAX];
    int count;
} store_fields_t;

static void set_error(bool *data_error, bool value)
{
    if (data_error != NULL) {
        *data_error = value;
    }
}

static bool parse_u32(const char *text, uint32_t *value)
{
    if (text == NULL || value == NULL || text[0] == '\0') {
        return false;
    }
    uint32_t result = 0U;
    for (size_t i = 0U; text[i] != '\0'; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        if (result > (UINT32_MAX - (uint32_t)(text[i] - '0')) / 10U) {
            return false;
        }
        result = result * 10U + (uint32_t)(text[i] - '0');
    }
    *value = result;
    return true;
}

static bool parse_i64(const char *text, int64_t *value)
{
    if (text == NULL || value == NULL || text[0] == '\0') {
        return false;
    }
    bool negative = false;
    size_t i = 0U;
    if (text[0] == '-') {
        negative = true;
        i = 1U;
        if (text[i] == '\0') {
            return false;
        }
    }
    uint64_t result = 0U;
    for (; text[i] != '\0'; i++) {
        if (text[i] < '0' || text[i] > '9') {
            return false;
        }
        if (result > (uint64_t)INT64_MAX / 10U) {
            return false;
        }
        result = result * 10U + (uint64_t)(text[i] - '0');
        if (result > (uint64_t)INT64_MAX) {
            return false;
        }
    }
    *value = negative ? -(int64_t)result : (int64_t)result;
    return true;
}

static bool parse_date(const char *text, flux_date_t *date)
{
    if (text == NULL || date == NULL) {
        return false;
    }
    /* YYYY-MM-DD */
    for (int i = 0; i < 11; i++) {
        const char ch = text[i];
        if (i == 10) {
            if (ch != '\0') {
                return false;
            }
            break;
        }
        if (i == 4 || i == 7) {
            if (ch != '-') {
                return false;
            }
        } else if (ch < '0' || ch > '9') {
            return false;
        }
    }
    const int year = (text[0] - '0') * 1000 + (text[1] - '0') * 100 +
        (text[2] - '0') * 10 + (text[3] - '0');
    const int month = (text[5] - '0') * 10 + (text[6] - '0');
    const int day = (text[8] - '0') * 10 + (text[9] - '0');
    flux_date_t parsed = {(uint16_t)year, (uint8_t)month, (uint8_t)day};
    if (!flux_date_valid(parsed)) {
        return false;
    }
    *date = parsed;
    return true;
}

static void split_fields(char *line, store_fields_t *fields)
{
    fields->count = 0;
    char *cursor = line;
    while (fields->count < STORE_FIELDS_MAX) {
        fields->value[fields->count++] = cursor;
        char *tab = cursor;
        while (*tab != '\0' && *tab != '\t') {
            tab++;
        }
        if (*tab == '\0') {
            break;
        }
        *tab = '\0';
        cursor = tab + 1;
    }
}

static void copy_field(char *dst, size_t capacity, const char *src)
{
    flux_str_copy(dst, capacity, src != NULL ? src : "");
}

static void bump_id(uint16_t *next, uint16_t value)
{
    if (value >= *next && value < UINT16_MAX) {
        *next = (uint16_t)(value + 1U);
    }
}

bool flux_store_parse(flux_book_t *book, flux_settings_t *settings, char *text,
                      size_t length, bool *data_error)
{
    set_error(data_error, false);
    if (book == NULL || settings == NULL || text == NULL) {
        set_error(data_error, true);
        return false;
    }
    if (length == 0U) {
        return false;
    }
    text[length] = '\0';
    settings->lang = FLUX_LANG_EN;
    settings->currency = FLUX_CURRENCY_DOLLAR;
    settings->flux_keyboard = false;

    bool header_seen = false;
    size_t offset = 0U;
    while (offset < length) {
        char *line = &text[offset];
        size_t line_length = 0U;
        while (offset + line_length < length && line[line_length] != '\n') {
            line_length++;
        }
        offset += line_length + 1U;
        if (line_length > 0U && line[line_length - 1U] == '\r') {
            line[--line_length] = '\0';
        } else if (line_length < length) {
            line[line_length] = '\0';
        }
        if (line_length == 0U) {
            continue;
        }
        if (!header_seen) {
            store_fields_t fields;
            split_fields(line, &fields);
            if (fields.count < 2 || !flux_str_same(fields.value[0], "FLUX") ||
                !flux_str_same(fields.value[1], "1")) {
                set_error(data_error, true);
                return false;
            }
            header_seen = true;
            continue;
        }
        store_fields_t fields;
        split_fields(line, &fields);
        if (fields.count < 2) {
            continue;
        }
        const char *tag = fields.value[0];
        if (flux_str_same(tag, "L") && fields.count >= 2) {
            uint32_t value;
            if (parse_u32(fields.value[1], &value) && value <= 1U) {
                settings->lang = (flux_lang_t)value;
            }
        } else if (flux_str_same(tag, "C") && fields.count >= 2) {
            uint32_t value;
            if (parse_u32(fields.value[1], &value) && value <= 1U) {
                settings->currency = (flux_currency_t)value;
            }
        } else if (flux_str_same(tag, "K") && fields.count >= 2) {
            uint32_t value;
            if (parse_u32(fields.value[1], &value) && value <= 1U) {
                settings->flux_keyboard = value != 0U;
            }
        } else if (flux_str_same(tag, "A") && fields.count >= 5) {
            uint32_t id;
            int64_t initial;
            if (!parse_u32(fields.value[1], &id) || id == 0U ||
                !parse_i64(fields.value[2], &initial) || book->account_count >= FLUX_ACCOUNTS_MAX) {
                continue;
            }
            flux_account_t *account = &book->accounts[book->account_count++];
            account->id = (uint16_t)id;
            account->initial_cents = initial;
            copy_field(account->name, sizeof(account->name), fields.value[3]);
            copy_field(account->bank, sizeof(account->bank), fields.value[4]);
            copy_field(account->owner, sizeof(account->owner),
                       fields.count >= 6 ? fields.value[5] : "");
            bump_id(&book->next_account_id, (uint16_t)id);
        } else if (flux_str_same(tag, "E") && fields.count >= 6) {
            uint32_t id, flow, has_amount;
            int64_t amount;
            if (!parse_u32(fields.value[1], &id) || id == 0U ||
                !parse_u32(fields.value[2], &flow) || flow > 1U ||
                !parse_u32(fields.value[3], &has_amount) || has_amount > 1U ||
                !parse_i64(fields.value[4], &amount) || book->entry_count >= FLUX_ENTRIES_MAX) {
                continue;
            }
            flux_entry_t *entry = &book->entries[book->entry_count++];
            entry->id = (uint16_t)id;
            entry->flow = (uint8_t)flow;
            entry->has_amount = (uint8_t)has_amount;
            entry->amount_cents = has_amount ? amount : 0;
            copy_field(entry->name, sizeof(entry->name), fields.value[5]);
            bump_id(&book->next_entry_id, (uint16_t)id);
        } else if (flux_str_same(tag, "R") && fields.count >= 6) {
            uint32_t id, entry_id, days, shift, account_id;
            if (!parse_u32(fields.value[1], &id) || id == 0U ||
                !parse_u32(fields.value[2], &entry_id) || entry_id == 0U ||
                !parse_u32(fields.value[3], &days) ||
                !parse_u32(fields.value[4], &shift) || shift > 1U ||
                !parse_u32(fields.value[5], &account_id) ||
                book->rule_count >= FLUX_RULES_MAX) {
                continue;
            }
            flux_rule_t *rule = &book->rules[book->rule_count++];
            rule->id = (uint16_t)id;
            rule->entry_id = (uint16_t)entry_id;
            rule->days = days;
            rule->shift_business_day = (uint8_t)shift;
            rule->account_id = (uint16_t)account_id;
            bump_id(&book->next_rule_id, (uint16_t)id);
        } else if (flux_str_same(tag, "T") && fields.count >= 10) {
            uint32_t id, flow, settled, rule_id, account_id;
            int64_t amount;
            flux_date_t date, occurrence;
            if (!parse_u32(fields.value[1], &id) || id == 0U ||
                !parse_u32(fields.value[2], &flow) || flow > 1U ||
                !parse_i64(fields.value[3], &amount) ||
                !parse_date(fields.value[4], &date) ||
                !parse_u32(fields.value[5], &settled) || settled > 1U ||
                !parse_u32(fields.value[6], &rule_id)) {
                continue;
            }
            if (!parse_date(fields.value[7], &occurrence)) {
                occurrence = flux_date_zero();
            }
            if (!parse_u32(fields.value[8], &account_id) ||
                book->txn_count >= FLUX_TXNS_MAX) {
                continue;
            }
            flux_txn_t *txn = &book->txns[book->txn_count++];
            txn->id = (uint16_t)id;
            txn->flow = (uint8_t)flow;
            txn->amount_cents = amount;
            txn->date = date;
            txn->settled = (uint8_t)settled;
            txn->rule_id = (uint16_t)rule_id;
            txn->occurrence = occurrence;
            txn->account_id = (uint16_t)account_id;
            copy_field(txn->name, sizeof(txn->name), fields.value[9]);
            bump_id(&book->next_txn_id, (uint16_t)id);
        }
    }
    if (!header_seen) {
        set_error(data_error, true);
        return false;
    }
    flux_book_sort_txns(book);
    return true;
}

typedef struct {
    char *out;
    size_t capacity;
    size_t used;
    bool failed;
} store_writer_t;

static void writer_char(store_writer_t *writer, char value)
{
    if (writer->used + 1U < writer->capacity) {
        writer->out[writer->used++] = value;
    } else {
        writer->failed = true;
    }
}

static void writer_text(store_writer_t *writer, const char *text)
{
    if (text == NULL) {
        return;
    }
    for (size_t i = 0U; text[i] != '\0'; i++) {
        const char ch = text[i];
        if (ch == '\t' || ch == '\n' || ch == '\r') {
            writer_char(writer, ' ');
        } else {
            writer_char(writer, ch);
        }
    }
}

static void writer_raw(store_writer_t *writer, const char *text)
{
    while (text != NULL && *text != '\0') {
        writer_char(writer, *text++);
    }
}

static void writer_uint(store_writer_t *writer, uint64_t value)
{
    char digits[24];
    int count = 0;
    do {
        digits[count++] = (char)('0' + (int)(value % 10U));
        value /= 10U;
    } while (value != 0U);
    while (count > 0) {
        writer_char(writer, digits[--count]);
    }
}

static void writer_i64(store_writer_t *writer, int64_t value)
{
    if (value < 0) {
        writer_char(writer, '-');
        writer_uint(writer, (uint64_t)(-(value + 1)) + 1U);
    } else {
        writer_uint(writer, (uint64_t)value);
    }
}

static void writer_date(store_writer_t *writer, flux_date_t date)
{
    char buffer[11];
    buffer[0] = (char)('0' + (date.year / 1000) % 10);
    buffer[1] = (char)('0' + (date.year / 100) % 10);
    buffer[2] = (char)('0' + (date.year / 10) % 10);
    buffer[3] = (char)('0' + date.year % 10);
    buffer[4] = '-';
    buffer[5] = (char)('0' + (date.month / 10) % 10);
    buffer[6] = (char)('0' + date.month % 10);
    buffer[7] = '-';
    buffer[8] = (char)('0' + (date.day / 10) % 10);
    buffer[9] = (char)('0' + date.day % 10);
    buffer[10] = '\0';
    writer_text(writer, buffer);
}

size_t flux_store_format(const flux_book_t *book, const flux_settings_t *settings,
                         char *out, size_t capacity)
{
    if (book == NULL || settings == NULL || out == NULL || capacity < 64U) {
        return 0U;
    }
    store_writer_t writer = {out, capacity, 0U, false};
    writer_raw(&writer, "FLUX\t1\n");
    writer_raw(&writer, "L\t");
    writer_uint(&writer, (uint32_t)settings->lang);
    writer_char(&writer, '\n');
    writer_raw(&writer, "C\t");
    writer_uint(&writer, (uint32_t)settings->currency);
    writer_char(&writer, '\n');
    writer_raw(&writer, "K\t");
    writer_uint(&writer, settings->flux_keyboard ? 1U : 0U);
    writer_char(&writer, '\n');
    for (uint16_t i = 0U; i < book->account_count; i++) {
        const flux_account_t *account = &book->accounts[i];
        writer_raw(&writer, "A\t");
        writer_uint(&writer, account->id);
        writer_char(&writer, '\t');
        writer_i64(&writer, account->initial_cents);
        writer_char(&writer, '\t');
        writer_text(&writer, account->name);
        writer_char(&writer, '\t');
        writer_text(&writer, account->bank);
        writer_char(&writer, '\t');
        writer_text(&writer, account->owner);
        writer_char(&writer, '\n');
    }
    for (uint16_t i = 0U; i < book->entry_count; i++) {
        const flux_entry_t *entry = &book->entries[i];
        writer_raw(&writer, "E\t");
        writer_uint(&writer, entry->id);
        writer_char(&writer, '\t');
        writer_uint(&writer, entry->flow);
        writer_char(&writer, '\t');
        writer_uint(&writer, entry->has_amount);
        writer_char(&writer, '\t');
        writer_i64(&writer, entry->amount_cents);
        writer_char(&writer, '\t');
        writer_text(&writer, entry->name);
        writer_char(&writer, '\n');
    }
    for (uint16_t i = 0U; i < book->rule_count; i++) {
        const flux_rule_t *rule = &book->rules[i];
        writer_raw(&writer, "R\t");
        writer_uint(&writer, rule->id);
        writer_char(&writer, '\t');
        writer_uint(&writer, rule->entry_id);
        writer_char(&writer, '\t');
        writer_uint(&writer, rule->days);
        writer_char(&writer, '\t');
        writer_uint(&writer, rule->shift_business_day);
        writer_char(&writer, '\t');
        writer_uint(&writer, rule->account_id);
        writer_char(&writer, '\n');
    }
    for (uint16_t i = 0U; i < book->txn_count; i++) {
        const flux_txn_t *txn = &book->txns[i];
        writer_raw(&writer, "T\t");
        writer_uint(&writer, txn->id);
        writer_char(&writer, '\t');
        writer_uint(&writer, txn->flow);
        writer_char(&writer, '\t');
        writer_i64(&writer, txn->amount_cents);
        writer_char(&writer, '\t');
        writer_date(&writer, txn->date);
        writer_char(&writer, '\t');
        writer_uint(&writer, txn->settled);
        writer_char(&writer, '\t');
        writer_uint(&writer, txn->rule_id);
        writer_char(&writer, '\t');
        if (flux_date_is_zero(txn->occurrence)) {
            writer_text(&writer, "0000-00-00");
        } else {
            writer_date(&writer, txn->occurrence);
        }
        writer_char(&writer, '\t');
        writer_uint(&writer, txn->account_id);
        writer_char(&writer, '\t');
        writer_text(&writer, txn->name);
        writer_char(&writer, '\n');
    }
    if (writer.failed) {
        return 0U;
    }
    writer.out[writer.used] = '\0';
    return writer.used;
}

bool flux_store_load(flux_book_t *book, flux_settings_t *settings, const flux_io_t *io,
                     const char *path, char *buffer, size_t capacity, bool *data_error)
{
    set_error(data_error, false);
    if (book == NULL || settings == NULL || io == NULL || io->read == NULL ||
        path == NULL || buffer == NULL || capacity < 2U) {
        set_error(data_error, true);
        return false;
    }
    flux_book_init(book);
    settings->lang = FLUX_LANG_EN;
    settings->currency = FLUX_CURRENCY_DOLLAR;
    settings->flux_keyboard = false;
    size_t length = 0U;
    const flux_io_result_t result = io->read(io->context, path, buffer, capacity, &length);
    if (result == FLUX_IO_MISSING) {
        return false;
    }
    if (result != FLUX_IO_OK || length >= capacity) {
        set_error(data_error, true);
        return false;
    }
    bool parse_error = false;
    const bool loaded = flux_store_parse(book, settings, buffer, length, &parse_error);
    if (parse_error) {
        set_error(data_error, true);
        flux_book_init(book);
        settings->lang = FLUX_LANG_EN;
        settings->currency = FLUX_CURRENCY_DOLLAR;
    }
    return loaded;
}

bool flux_store_save(const flux_book_t *book, const flux_settings_t *settings,
                     const flux_io_t *io, const char *path, char *buffer, size_t capacity)
{
    if (io == NULL || io->write == NULL || path == NULL) {
        return false;
    }
    const size_t length = flux_store_format(book, settings, buffer, capacity);
    if (length == 0U) {
        return false;
    }
    return io->write(io->context, path, buffer, length);
}

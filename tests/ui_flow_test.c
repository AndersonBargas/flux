#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "canvas.h"
#include "dates.h"
#include "i18n.h"

static uint8_t frame[800 * 480 / 8];
static u8g2_t g;
static flux_app_t app;
static char data_path[256];

static flux_io_result_t test_read(void *context, const char *path, char *buffer,
                                  size_t capacity, size_t *length)
{
    (void)context;
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return FLUX_IO_MISSING;
    }
    const size_t read = fread(buffer, 1, capacity, file);
    fclose(file);
    *length = read;
    return FLUX_IO_OK;
}

static bool test_write(void *context, const char *path, const char *data, size_t length)
{
    (void)context;
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    const bool ok = fwrite(data, 1, length, file) == length && fclose(file) == 0;
    return ok;
}

static void draw(void)
{
    flux_app_render(&app, &g);
}

static bool tap(flux_action_t action, uint16_t id)
{
    draw();
    const flux_hit_t *found = NULL;
    for (int i = app.hit_count - 1; i >= 0; i--) {
        if (app.hits[i].action == (uint8_t)action && app.hits[i].id == id) {
            found = &app.hits[i];
            break;
        }
    }
    assert(found != NULL);
    const int x = found->rect.x + found->rect.w / 2;
    const int y = found->rect.y + found->rect.h / 2;
    (void)flux_app_pointer(&app, x, y, true);
    (void)flux_app_pointer(&app, x, y, false);
    draw();
    return true;
}


static bool tap_any(flux_action_t action, uint16_t id)
{
    draw();
    const flux_hit_t *found = NULL;
    for (int i = app.hit_count - 1; i >= 0; i--) {
        if (app.hits[i].action == (uint8_t)action && app.hits[i].id == id) {
            found = &app.hits[i];
            break;
        }
    }
    if (found == NULL) {
        return false;
    }
    const int x = found->rect.x + found->rect.w / 2;
    const int y = found->rect.y + found->rect.h / 2;
    (void)flux_app_pointer(&app, x, y, true);
    (void)flux_app_pointer(&app, x, y, false);
    draw();
    return true;
}

static void type_string(const char *text)
{
    for (size_t i = 0U; text[i] != '\0'; i++) {
        const char ch = text[i];
        if (ch == ' ') {
            tap(FLUX_ACT_KB_SPACE, 0U);
        } else {
            tap(FLUX_ACT_KB_CHAR, (uint16_t)(unsigned char)ch);
        }
    }
    tap(FLUX_ACT_KB_DONE, 0U);
}

static void type_amount(const char *text)
{
    /* Whole-unit fixtures now use the cents-first keypad. */
    for (size_t i = 0U; text[i] != '\0'; i++) {
        assert(text[i] >= '0' && text[i] <= '9');
        tap(FLUX_ACT_KP_DIGIT, (uint16_t)(unsigned char)text[i]);
    }
    tap(FLUX_ACT_KP_DECIMAL, 0U); /* 00 */
    tap(FLUX_ACT_KP_DONE, 0U);
}

static void test_keypad_edges(void)
{
    const flux_lang_t original=app.settings.lang;
    for(int locale=0;locale<2;++locale){
        app.settings.lang=locale?FLUX_LANG_PT:FLUX_LANG_EN;
        const char *zero=locale?"0,00":"0.00";
        const char *negative_zero=locale?"-0,00":"-0.00";
        flux_app_open_account_form(&app,0);
        flux_app_amount_edit(&app,FLUX_FIELD_ACCOUNT_INITIAL);
        tap(FLUX_ACT_KP_CLEAR,0);
        assert(app.edit_length==0&&app.edit_text[0]==0);
        tap(FLUX_ACT_KP_SIGN,0);
        assert(strcmp(app.edit_text,negative_zero)==0);
        tap(FLUX_ACT_KP_DIGIT,'1');
        assert(strcmp(app.edit_text,locale?"-0,01":"-0.01")==0);
        tap(FLUX_ACT_KP_DIGIT,'2');
        assert(strcmp(app.edit_text,locale?"-0,12":"-0.12")==0);
        tap(FLUX_ACT_KP_BACKSPACE,0);
        assert(strcmp(app.edit_text,locale?"-0,01":"-0.01")==0);
        tap(FLUX_ACT_KP_BACKSPACE,0);
        assert(strcmp(app.edit_text,negative_zero)==0);
        tap(FLUX_ACT_KP_DECIMAL,0);
        assert(strcmp(app.edit_text,negative_zero)==0);
        tap(FLUX_ACT_KP_SIGN,0);
        assert(strcmp(app.edit_text,zero)==0);
        tap(FLUX_ACT_KP_CLEAR,0);
        for(int i=0;i<11;++i)tap(FLUX_ACT_KP_DIGIT,'9');
        const char *maximum=locale?"999999999,99":"999999999.99";
        assert(strcmp(app.edit_text,maximum)==0);
        tap(FLUX_ACT_KP_DIGIT,'9');
        tap(FLUX_ACT_KP_DECIMAL,0);
        assert(strcmp(app.edit_text,maximum)==0);
        tap(FLUX_ACT_KP_SIGN,0);
        const char *negative_maximum=locale?"-999999999,99":"-999999999.99";
        assert(strcmp(app.edit_text,negative_maximum)==0);
        tap(FLUX_ACT_KP_DIGIT,'1');
        tap(FLUX_ACT_KP_DECIMAL,0);
        assert(strcmp(app.edit_text,negative_maximum)==0);
        tap(FLUX_ACT_KP_DONE,0);
        assert(app.account_form.initial_cents==-99999999999LL);
        assert(app.modal==FLUX_MODAL_NONE&&app.field==FLUX_FIELD_NONE);
        flux_app_amount_edit(&app,FLUX_FIELD_ACCOUNT_INITIAL);
        tap(FLUX_ACT_KP_CLEAR,0);
        tap(FLUX_ACT_KP_SIGN,0);
        tap(FLUX_ACT_KP_DONE,0);
        assert(app.account_form.initial_cents==0);
        assert(strcmp(app.account_form.initial_text,zero)==0);
        flux_app_open_entry_form(&app,0,FLUX_FLOW_OUT);
        flux_app_amount_edit(&app,FLUX_FIELD_ENTRY_AMOUNT);
        tap(FLUX_ACT_KP_CLEAR,0);
        tap(FLUX_ACT_KP_DONE,0);
        assert(!app.entry_form.has_amount&&app.entry_form.amount_text[0]==0);
        assert(app.modal==FLUX_MODAL_NONE&&app.field==FLUX_FIELD_NONE);
    }
    app.settings.lang=original;
}

static void test_native_editor_exit(void)
{
    app.settings.flux_keyboard=false;
    flux_app_open_account_form(&app,0);
    flux_app_text_edit(&app,FLUX_FIELD_ACCOUNT_NAME);
    assert(flux_app_text_key(&app,'Z'));
    tap(FLUX_ACT_MODAL_BLOCK,0);
    assert(app.os_text_active&&app.field==FLUX_FIELD_ACCOUNT_NAME);
    tap(FLUX_ACT_KB_DONE,0);
    assert(app.screen==FLUX_SCREEN_ACCOUNT_FORM);
    assert(!app.os_text_active&&app.request_screen_keyboard_hide&&app.field==FLUX_FIELD_NONE);
    assert(strcmp(app.account_form.name,"Z")==0);
    flux_app_text_edit(&app,FLUX_FIELD_ACCOUNT_BANK);
    assert(flux_app_text_key(&app,'B'));
    assert(flux_app_key(&app,FLUX_KEY_ESCAPE));
    assert(app.screen==FLUX_SCREEN_ACCOUNT_FORM&&!app.os_text_active);
    assert(strcmp(app.account_form.bank,"B")==0);
    app.settings.flux_keyboard=true;
}

int main(void)
{
    snprintf(data_path, sizeof(data_path), "/tmp/flux-ui-flow.tsv");
    remove(data_path);
    const flux_io_t io = {test_read, test_write, NULL};
    flux_app_init(&app, &io, data_path, flux_date_make(2026, 12, 20), 800, 480, 0);
    assert(!app.settings.flux_keyboard);
    app.settings.flux_keyboard = false;
    flux_app_open_account_form(&app, 0);
    flux_app_text_edit(&app, FLUX_FIELD_ACCOUNT_NAME);
    assert(app.os_text_active && app.request_screen_keyboard);
    assert(flux_app_text_key(&app, 'A'));
    assert(flux_app_text_key(&app, 'n'));
    assert(strcmp(app.account_form.name, "An") == 0);
    assert(flux_app_text_key(&app, 8));
    assert(strcmp(app.account_form.name, "A") == 0);
    assert(flux_app_text_key(&app, '\r'));
    assert(!app.os_text_active && app.request_screen_keyboard_hide);
    app.request_screen_keyboard = false;
    app.request_screen_keyboard_hide = false;
    app.settings.flux_keyboard = true;
    flux_app_go_home(&app);
    flux_canvas_setup(&g, frame, 800, 480);
    test_keypad_edges();
    test_native_editor_exit();
    flux_app_go_home(&app);

    /* Empty state: add an account from the home registration path. */
    flux_app_go_accounts(&app);
    assert(app.book.account_count == 0U);
    tap(FLUX_ACT_ADD_ACCOUNT, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ACCOUNT_NAME);
    type_string("Conta");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ACCOUNT_BANK);
    type_string("Banco");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ACCOUNT_OWNER);
    type_string("Dono");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ACCOUNT_INITIAL);
    tap(FLUX_ACT_KP_CLEAR, 0U);
    tap(FLUX_ACT_KP_DIGIT, '1');
    assert(strcmp(app.edit_text, "0.01") == 0);
    tap(FLUX_ACT_KP_DIGIT, '2');
    assert(strcmp(app.edit_text, "0.12") == 0);
    tap(FLUX_ACT_KP_DIGIT, '3');
    assert(strcmp(app.edit_text, "1.23") == 0);
    tap(FLUX_ACT_KP_BACKSPACE, 0U);
    assert(strcmp(app.edit_text, "0.12") == 0);
    tap(FLUX_ACT_KP_SIGN, 0U);
    assert(strcmp(app.edit_text, "-0.12") == 0);
    tap(FLUX_ACT_KP_SIGN, 0U);
    tap(FLUX_ACT_KP_CLEAR, 0U);
    type_amount("200");
    tap(FLUX_ACT_SAVE_ACCOUNT, 0U);
    assert(app.book.account_count == 1U);
    assert(strcmp(app.book.accounts[0].name, "Conta") == 0);
    assert(strcmp(app.book.accounts[0].bank, "Banco") == 0);
    assert(strcmp(app.book.accounts[0].owner, "Dono") == 0);
    assert(app.book.accounts[0].initial_cents == 20000);
    const uint16_t account_id = app.book.accounts[0].id;

    /* Entry with a fixed amount. */
    flux_app_go_entries(&app);
    tap(FLUX_ACT_ADD_ENTRY, 0U);
    tap(FLUX_ACT_SEG_IN, 0U);
    tap(FLUX_ACT_SEG_OUT, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ENTRY_NAME);
    type_string("Academia");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ENTRY_AMOUNT);
    type_amount("120");
    tap(FLUX_ACT_SAVE_ENTRY, 0U);
    assert(app.book.entry_count == 1U);
    assert(app.book.entries[0].flow == FLUX_FLOW_OUT);
    assert(app.book.entries[0].has_amount == 1U);
    assert(app.book.entries[0].amount_cents == 12000);
    const uint16_t entry_id = app.book.entries[0].id;

    /* Entry with no amount. */
    tap(FLUX_ACT_ADD_ENTRY, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_ENTRY_NAME);
    type_string("Mercado");
    tap(FLUX_ACT_SAVE_ENTRY, 0U);
    assert(app.book.entry_count == 2U);
    assert(app.book.entries[1].has_amount == 0U);

    /* Monthly rule: day 20, next business day, fixed account. */
    flux_app_go_rules(&app, FLUX_FLOW_OUT);
    tap(FLUX_ACT_ADD_RULE, 0U);
    tap(FLUX_ACT_PICK_ENTRY_RULE, 0U);
    tap(FLUX_ACT_PICK_OPTION, entry_id);
    for (int day = 1; day < 20; day++) tap(FLUX_ACT_DAY_INC, 0U);
    tap(FLUX_ACT_CHK_SHIFT, 0U);
    tap(FLUX_ACT_PICK_ACCOUNT_RULE, 0U);
    tap(FLUX_ACT_PICK_OPTION, account_id);
    tap(FLUX_ACT_SAVE_RULE, 0U);
    assert(app.book.rule_count == 1U);
    assert(app.book.rules[0].days == (1UL << 19));
    assert(app.book.rules[0].account_id == account_id);
    assert(app.book.rules[0].shift_business_day == 1U);

    /* Today is Dec 20, a Sunday. The shifted rule is due tomorrow, but the
     * unshifted rule would be due today; here it shifts, so no reminder. */
    assert(app.reminder_count == 0);

    /* Add a one-off settled expense through the new-entry screen. */
    flux_app_open_new_txn(&app);
    tap(FLUX_ACT_SEG_ONE_OFF, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_NAME);
    type_string("Cafe");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_AMOUNT);
    type_amount("10");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_DATE);
    tap(FLUX_ACT_DATE_DAY, 15U);
    tap(FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    tap(FLUX_ACT_PICK_OPTION, account_id);
    tap(FLUX_ACT_CHK_SETTLED, 0U);
    tap(FLUX_ACT_SAVE_TXN, 0U);
    assert(app.book.txn_count == 1U);
    assert(app.book.txns[0].settled == 1U);
    assert(app.book.txns[0].amount_cents == 1000);
    assert(flux_book_account_balance(&app.book, account_id) == 19000);

    /* A pending one-off does not affect the balance. */
    flux_app_open_new_txn(&app);
    tap(FLUX_ACT_SEG_ONE_OFF, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_NAME);
    type_string("Livro");
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_AMOUNT);
    type_amount("30");
    tap(FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    tap(FLUX_ACT_PICK_OPTION, account_id);
    tap(FLUX_ACT_SAVE_TXN, 0U);
    assert(app.book.txn_count == 2U);
    assert(app.book.txns[0].settled == 0U);
    assert(flux_book_account_balance(&app.book, account_id) == 19000);

    /* Mark the pending entry paid from the timeline detail. */
    flux_app_go_timeline(&app);
    const uint16_t pending_id = app.book.txns[0].id;
    tap(FLUX_ACT_ROW_TXN, pending_id);
    tap(FLUX_ACT_SETTLE_MARK, 0U);
    assert(flux_book_txn_const(&app.book, pending_id)->settled == 1U);
    assert(flux_book_account_balance(&app.book, account_id) == 16000);

    /* A rule without an account requires an ad-hoc account when settling. */
    flux_app_go_rules(&app, FLUX_FLOW_OUT);
    tap(FLUX_ACT_ADD_RULE, 0U);
    tap(FLUX_ACT_PICK_ENTRY_RULE, 0U);
    tap(FLUX_ACT_PICK_OPTION, app.book.entries[1].id);
    for (int day = 1; day < 20; day++) tap(FLUX_ACT_DAY_INC, 0U);
    tap(FLUX_ACT_PICK_ACCOUNT_RULE, 0U);
    tap(FLUX_ACT_PICK_OPTION, 0U);
    tap(FLUX_ACT_SAVE_RULE, 0U);
    assert(app.book.rule_count == 2U);
    assert(app.reminder_count == 1);

    flux_app_go_reminders(&app);
    tap(FLUX_ACT_ROW_REMINDER, app.reminders[0].rule_id);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_SETTLE_AMOUNT);
    type_amount("45");
    tap(FLUX_ACT_PICK_ACCOUNT_SETTLE, 0U);
    tap(FLUX_ACT_PICK_OPTION, account_id);
    tap(FLUX_ACT_SAVE_SETTLE, 0U);
    assert(app.reminder_count == 0);
    assert(app.book.txn_count == 3U);
    assert(flux_book_account_balance(&app.book, account_id) == 11500);

    /* Settings actions apply and persist. */
    flux_app_go_settings(&app);
    tap(FLUX_ACT_LANG_PT, 0U);
    assert(app.settings.lang == FLUX_LANG_PT);
    tap(FLUX_ACT_CUR_REAL, 0U);
    assert(app.settings.currency == FLUX_CURRENCY_REAL);
    tap(FLUX_ACT_FLUX_KB_OFF, 0U);
    assert(!app.settings.flux_keyboard);
    tap(FLUX_ACT_FLUX_KB_ON, 0U);
    assert(app.settings.flux_keyboard);
    assert(flux_app_flush(&app));

    /* The persisted file loads the same data. */
    flux_app_t reloaded;
    flux_app_init(&reloaded, &io, data_path, flux_date_make(2026, 12, 20), 800, 480, 0);
    reloaded.settings.flux_keyboard = true;
    assert(reloaded.book.account_count == 1U);
    assert(reloaded.book.entry_count == 2U);
    assert(reloaded.book.rule_count == 2U);
    assert(reloaded.book.txn_count == 3U);
    assert(reloaded.settings.lang == FLUX_LANG_PT);
    assert(reloaded.settings.currency == FLUX_CURRENCY_REAL);

    /* An account referenced by entries cannot be deleted through the UI. */
    flux_app_go_accounts(&app);
    flux_app_open_account_form(&app, account_id);
    assert(tap_any(FLUX_ACT_DELETE, 0U));
    assert(app.modal == FLUX_MODAL_NONE);
    assert(flux_book_account_const(&app.book, account_id) != NULL);

    /* Deleting an entry through the confirmation dialog updates the list. */
    const uint16_t deleted_txn = app.book.txns[0].id;
    const uint16_t before = app.book.txn_count;
    flux_app_go_timeline(&app);
    tap(FLUX_ACT_ROW_TXN, deleted_txn);
    tap(FLUX_ACT_SETTLE_DELETE, 0U);
    assert(app.modal == FLUX_MODAL_CONFIRM);
    tap(FLUX_ACT_CONFIRM_YES, 0U);
    assert(app.book.txn_count == before - 1U);
    assert(flux_book_txn_const(&app.book, deleted_txn) == NULL);
    assert(app.screen == FLUX_SCREEN_TIMELINE);

    /* Back from the timeline returns home, and Escape follows the same path. */
    tap(FLUX_ACT_BACK, 0U);
    assert(app.screen == FLUX_SCREEN_HOME);
    flux_app_go_timeline(&app);
    assert(flux_app_key(&app, FLUX_KEY_ESCAPE));
    assert(app.screen == FLUX_SCREEN_HOME);

    /* A known entry prefills its amount and can be saved in one pass. */
    flux_app_open_new_txn(&app);
    tap(FLUX_ACT_PICK_ENTRY_TXN, 0U);
    tap(FLUX_ACT_PICK_OPTION, entry_id);
    assert(app.txn_form.entry_id == entry_id);
    assert(app.txn_form.amount_cents == 12000);
    tap(FLUX_ACT_PICK_ACCOUNT_TXN, 0U);
    tap(FLUX_ACT_PICK_OPTION, account_id);
    tap(FLUX_ACT_CHK_SETTLED, 0U);
    tap(FLUX_ACT_SAVE_TXN, 0U);
    assert(app.book.txns[0].amount_cents == 12000);
    assert(strcmp(app.book.txns[0].name, "Academia") == 0);
    assert(app.book.txns[0].settled == 1U);

    /* Portuguese accents are two-byte UTF-8 and insert as one character. */
    flux_app_open_new_txn(&app);
    tap(FLUX_ACT_SEG_ONE_OFF, 0U);
    tap(FLUX_ACT_FIELD, FLUX_FIELD_TXN_NAME);
    tap(FLUX_ACT_KB_SHIFT, 0U);
    tap(FLUX_ACT_KB_LAYOUT, FLUX_KEYBOARD_ACCENTS);
    tap(FLUX_ACT_KB_CHAR, 0xE7U);
    tap(FLUX_ACT_KB_DONE, 0U);
    assert(strcmp(app.txn_form.name, "\xC3\xA7") == 0);

    /* Backing out of a form returns to its list. */
    flux_app_go_accounts(&app);
    flux_app_open_account_form(&app, account_id);
    tap(FLUX_ACT_BACK, 0U);
    assert(app.screen == FLUX_SCREEN_ACCOUNTS);

    /* Deleting a recurring rule goes through the same confirmation dialog. */
    const uint16_t deleted_rule = app.book.rules[0].id;
    const uint16_t rules_before = app.book.rule_count;
    flux_app_go_rules(&app, FLUX_FLOW_OUT);
    tap(FLUX_ACT_ROW_RULE, deleted_rule);
    tap(FLUX_ACT_DELETE, 0U);
    assert(app.modal == FLUX_MODAL_CONFIRM);
    tap(FLUX_ACT_CONFIRM_YES, 0U);
    assert(app.book.rule_count == rules_before - 1U);
    assert(flux_book_rule_const(&app.book, deleted_rule) == NULL);

    printf("ui flow tests passed\n");
    return 0;
}

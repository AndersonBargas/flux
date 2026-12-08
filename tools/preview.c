#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "book.h"
#include "canvas.h"
#include "dates.h"
#include "i18n.h"
#include "money.h"

static uint8_t frame[800 * 480 / 8];
static uint8_t small_frame[400 * 240 / 8];
static u8g2_t g;
static u8g2_t small_g;
static flux_app_t app;
static char out_dir[256];
static FILE *audit_file;

static flux_io_result_t demo_read(void *context, const char *path, char *buffer,
                                  size_t capacity, size_t *length)
{
    (void)context;
    FILE *file = fopen(path, "rb");
    if (file == NULL) {
        return FLUX_IO_MISSING;
    }
    const size_t read = fread(buffer, 1, capacity, file);
    const bool failed = ferror(file) != 0;
    fclose(file);
    if (failed) {
        return FLUX_IO_ERROR;
    }
    *length = read;
    return FLUX_IO_OK;
}

static bool demo_write(void *context, const char *path, const char *data, size_t length)
{
    (void)context;
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return false;
    }
    const size_t written = fwrite(data, 1, length, file);
    const bool ok = written == length && fclose(file) == 0;
    return ok;
}

static void write_pbm_at(const char *name, const uint8_t *bitmap, int width, int height)
{
    int first=0,small=0;
    for(int i=0;i<app.hit_count;++i)
        if(app.hits[i].action==FLUX_ACT_MODAL_BLOCK)first=i+1;
    fprintf(audit_file,"{\"file\":\"%s.png\",\"width\":%d,\"height\":%d,\"scale\":%d,\"layouts\":%u,\"fallbacks\":%u,\"targets\":[",name,width,height,app.ui_scale,app.ui.clay_layouts,app.ui.clay_fallbacks);
    for(int i=first;i<app.hit_count;++i){
        const ui_rect_t r=app.hits[i].rect;
        const bool undersized=r.w<UI_TOUCH_PREFERRED||r.h<UI_TOUCH_PREFERRED;
        small+=undersized;
        fprintf(audit_file,"%s{\"action\":%u,\"id\":%u,\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d}",i==first?"":",",(unsigned)app.hits[i].action,(unsigned)app.hits[i].id,r.x,r.y,r.w,r.h);
    }
    fprintf(audit_file,"],\"smallTargets\":%d}\n",small);
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.pbm", out_dir, name);
    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        return;
    }
    fprintf(file, "P4\n%d %d\n", width, height);
    const int stride = flux_canvas_stride(width);
    for (int y = 0; y < height; y++) {
        for (int xb = 0; xb < stride; xb++) {
            const uint8_t value = bitmap[y * stride + xb];
            uint8_t reversed = 0;
            for (int bit = 0; bit < 8; bit++) {
                if ((value & (1U << bit)) != 0U) {
                    reversed |= (uint8_t)(0x80U >> bit);
                }
            }
            fwrite(&reversed, 1, 1, file);
        }
    }
    fclose(file);
}

static void audit_layout(const char *name)
{
    if(!app.ui.clay_layouts || app.ui.clay_fallbacks){
        fprintf(stderr,"%s %dx%d scale=%d: Clay layouts=%u fallbacks=%u\n",
                name,app.width,app.height,app.ui_scale,app.ui.clay_layouts,app.ui.clay_fallbacks);
        exit(1);
    }
    /* Active controls must be disjoint. A modal blocker intentionally covers
     * the screen; underlying controls cannot receive touches. */
    int first=0;
    for(int i=0;i<app.hit_count;++i)
        if(app.hits[i].action==FLUX_ACT_MODAL_BLOCK)first=i+1;
    if(app.modal==FLUX_MODAL_AMOUNT){
        const int expected=app.edit_sign?16:15;
        if(app.hit_count-first!=expected){
            fprintf(stderr,"%s: monetary keypad has %d targets, expected %d\n",name,app.hit_count-first,expected);
            exit(1);
        }
        for(int i=first;i<app.hit_count;++i){
            const ui_rect_t r=app.hits[i].rect;
            if(r.w<UI_TOUCH_PREFERRED||r.h<UI_TOUCH_PREFERRED){
                fprintf(stderr,"%s: monetary keypad target below preferred size: %dx%d\n",name,r.w,r.h);
                exit(1);
            }
        }
    }
    if(app.modal==FLUX_MODAL_DATE){
        const int days=flux_days_in_month(app.date_view.year,app.date_view.month);
        unsigned long long seen=0;
        for(int i=first;i<app.hit_count;++i){
            if(app.hits[i].action!=FLUX_ACT_DATE_DAY)continue;
            const int day=app.hits[i].id;
            if(day<1||day>days||(seen&(1ULL<<(day-1)))){
                fprintf(stderr,"%s: invalid or duplicated calendar day %d\n",name,day);
                exit(1);
            }
            seen|=1ULL<<(day-1);
        }
        if(seen!=((1ULL<<days)-1ULL)){
            fprintf(stderr,"%s: calendar has missing day targets\n",name);
            exit(1);
        }
    }
    for(int i=first;i<app.hit_count;++i){
        const ui_rect_t a=app.hits[i].rect;
        for(int j=first;j<i;++j){
            const ui_rect_t b=app.hits[j].rect;
            if(a.x<b.x+b.w && b.x<a.x+a.w && a.y<b.y+b.h && b.y<a.y+a.h){
                fprintf(stderr,"%s %dx%d scale=%d: overlapping active hits %d/%d actions %d/%d\n",
                        name,app.width,app.height,app.ui_scale,i,j,app.hits[i].action,app.hits[j].action);
                exit(1);
            }
        }
    }
    for(int i=0;i<app.hit_count;++i){
        const ui_rect_t r=app.hits[i].rect;
        if(r.x<0 || r.y<0 || r.w<=0 || r.h<=0 || r.x+r.w>app.width || r.y+r.h>app.height){
            fprintf(stderr,"%s %dx%d scale=%d: invalid hit %d at %d,%d %dx%d\n",
                    name,app.width,app.height,app.ui_scale,i,r.x,r.y,r.w,r.h);
            exit(1);
        }
    }
}

static void render(const char *name)
{
    flux_canvas_setup(&g, frame, 800, 480);
    flux_app_set_ui_scale(&app, 1);
    flux_app_render(&app, &g);
    audit_layout(name);
    write_pbm_at(name, frame, 800, 480);
    flux_canvas_setup(&small_g, small_frame, 400, 240);
    flux_app_set_ui_scale(&app, 2);
    flux_app_render(&app, &small_g);
    audit_layout(name);
    char small_name[300];
    snprintf(small_name, sizeof(small_name), "%s-small", name);
    write_pbm_at(small_name, small_frame, 400, 240);
    /* Real portrait layout, not a rotated landscape screenshot. Keep the
     * same demo state and restore dimensions before the next screen. */
    app.width = 480;
    app.height = 800;
    flux_canvas_setup(&g, frame, 480, 800);
    flux_app_set_ui_scale(&app, 1);
    flux_app_render(&app, &g);
    audit_layout(name);
    char portrait_name[300];
    snprintf(portrait_name, sizeof(portrait_name), "%s-portrait", name);
    write_pbm_at(portrait_name, frame, 480, 800);
    flux_canvas_setup(&small_g, small_frame, 240, 400);
    flux_app_set_ui_scale(&app, 2);
    flux_app_render(&app, &small_g);
    audit_layout(name);
    snprintf(portrait_name, sizeof(portrait_name), "%s-portrait-small", name);
    write_pbm_at(portrait_name, small_frame, 240, 400);
    app.width = 800;
    app.height = 480;
    flux_app_set_ui_scale(&app, 1);
}

static void seed_demo(void)
{
    flux_book_t *book = &app.book;
    const uint16_t picpay = flux_book_add_account(book, "Conta A", "Conta A", "Demo A",
                                                  12345);
    const uint16_t mercadopago = flux_book_add_account(book, "Conta B",
                                                       "Banco B", "Demo B", 234567);
    const uint16_t nubank = flux_book_add_account(book, "Conta C", "Conta C", "Demo A",
                                                  345678);
    const uint16_t academia = flux_book_add_entry(book, "Academia", FLUX_FLOW_OUT, true,
                                                  8900);
    (void)flux_book_add_entry(book, "Mercado", FLUX_FLOW_OUT, false, 0);
    const uint16_t internet = flux_book_add_entry(book, "Internet", FLUX_FLOW_OUT, true,
                                                  9990);
    const uint16_t cpfl = flux_book_add_entry(book, "Energia", FLUX_FLOW_OUT, true, 18050);
    const uint16_t salario = flux_book_add_entry(book, "Salário", FLUX_FLOW_IN, true,
                                                 450000);
    const uint16_t adiantamento = flux_book_add_entry(book, "Adiantamento", FLUX_FLOW_IN,
                                                      true, 65000);
    (void)flux_book_add_entry(book, "Freela", FLUX_FLOW_IN, false, 0);
    flux_book_add_rule(book, academia, 1UL << 19, false, mercadopago);
    flux_book_add_rule(book, internet, 1UL << 19, false, 0);
    flux_book_add_rule(book, cpfl, 1UL << 19, true, 0);
    flux_book_add_rule(book, salario, 1UL << 30, true, mercadopago);
    flux_book_add_rule(book, adiantamento, 1UL << 14, true, picpay);

    flux_book_add_txn(book, "Mercado", FLUX_FLOW_OUT, 18745,
                      flux_date_make(2026, 12, 19), picpay, true, 0, flux_date_zero());
    flux_book_add_txn(book, "Salário", FLUX_FLOW_IN, 450000,
                      flux_date_make(2026, 12, 18), mercadopago, true, 0,
                      flux_date_zero());
    flux_book_add_txn(book, "Freela", FLUX_FLOW_IN, 90000,
                      flux_date_make(2026, 12, 17), picpay, false, 0, flux_date_zero());
    flux_book_add_txn(book, "Academia", FLUX_FLOW_OUT, 8900,
                      flux_date_make(2026, 12, 16), mercadopago, true, 0,
                      flux_date_zero());
    flux_book_add_txn(book, "Adiantamento", FLUX_FLOW_IN, 65000,
                      flux_date_make(2026, 12, 15), picpay, true, 0, flux_date_zero());
    flux_book_add_txn(book, "Internet", FLUX_FLOW_OUT, 9990,
                      flux_date_make(2026, 12, 12), nubank, true, 0, flux_date_zero());
    flux_book_add_txn(book, "Mercado", FLUX_FLOW_OUT, 5420,
                      flux_date_make(2026, 12, 6), mercadopago, false, 0,
                      flux_date_zero());
    flux_book_add_txn(book, "Energia", FLUX_FLOW_OUT, 18050,
                      flux_date_make(2026, 11, 30), nubank, true, 0, flux_date_zero());
    flux_book_add_txn(book, "Salário", FLUX_FLOW_IN, 450000,
                      flux_date_make(2026, 11, 28), mercadopago, true, 0,
                      flux_date_zero());
    flux_app_data_changed(&app);
}

int main(int argc, char **argv)
{
    snprintf(out_dir, sizeof(out_dir), "%s", argc > 1 ? argv[1] : "/tmp/flux-preview");
    char command[256];
    snprintf(command, sizeof(command), "mkdir -p %s", out_dir);
    if (system(command) != 0) {
        return 1;
    }
    char audit_path[300];
    snprintf(audit_path,sizeof(audit_path),"%s/screen-audit.jsonl",out_dir);
    audit_file=fopen(audit_path,"w");
    if(!audit_file)return 1;
    char data_path[300];
    snprintf(data_path, sizeof(data_path), "%s/flux-demo.tsv", out_dir);
    remove(data_path);
    const flux_io_t io = {demo_read, demo_write, NULL};
    flux_app_init(&app, &io, data_path, flux_date_make(2026, 12, 20), 800, 480, 0);
    seed_demo();
    flux_canvas_setup(&g, frame, 800, 480);
    flux_canvas_setup(&small_g, small_frame, 400, 240);

    render("01-home");
    flux_app_go_registrations(&app);
    render("02-registrations");
    flux_app_go_accounts(&app);
    render("03-accounts");
    flux_app_open_account_form(&app,app.book.accounts[0].id);
    render("03b-account-edit");
    app.confirm=FLUX_CONFIRM_DELETE_ACCOUNT;
    app.modal=FLUX_MODAL_CONFIRM;
    render("03c-confirm-account-delete");
    flux_app_open_account_form(&app, 0);
    render("04-account-form");
    flux_app_go_entries(&app);
    render("05-entries");
    flux_app_open_entry_form(&app,app.book.entries[0].id,FLUX_FLOW_OUT);
    render("05b-entry-edit");
    app.confirm=FLUX_CONFIRM_DELETE_ENTRY;
    app.modal=FLUX_MODAL_CONFIRM;
    render("05c-confirm-entry-delete");
    flux_app_open_entry_form(&app, 0, FLUX_FLOW_OUT);
    render("06-entry-form");
    flux_app_go_rules(&app, FLUX_FLOW_OUT);
    render("07-rules");
    flux_app_open_rule_form(&app,app.book.rules[0].id,FLUX_FLOW_OUT);
    render("07b-rule-edit");
    app.confirm=FLUX_CONFIRM_DELETE_RULE;
    app.modal=FLUX_MODAL_CONFIRM;
    render("07c-confirm-rule-delete");
    flux_app_go_rules(&app,FLUX_FLOW_IN);
    render("07d-rules-in");
    flux_app_open_rule_form(&app, 0, FLUX_FLOW_OUT);
    render("08-rule-form");
    flux_app_go_timeline(&app);
    render("09-timeline");
    app.timeline_page=1;
    render("09b-timeline-page-2");
    app.timeline_page=255;
    render("09c-timeline-last-page");
    flux_app_go_balance(&app);
    render("10-balance");
    flux_app_go_reminders(&app);
    render("11-reminders");
    if (app.reminder_count > 0) {
        flux_app_open_settle(&app, app.reminders[0].rule_id);
        render("12-settle");
    }
    flux_app_go_settings(&app);
    render("13-settings");
    flux_app_open_new_txn(&app);
    render("14-new-entry");
    app.settings.flux_keyboard = true;
    app.txn_form.known = false;
    flux_app_text_edit(&app, FLUX_FIELD_TXN_NAME);
    if (app.modal != FLUX_MODAL_TEXT) return 1;
    render("15-keyboard");
    flux_app_open_account_form(&app, 0);
    flux_str_copy(app.account_form.owner, sizeof(app.account_form.owner),
                  "Maria da Conceição Almeida");
    flux_app_text_edit(&app, FLUX_FIELD_ACCOUNT_OWNER);
    render("15b-keyboard-lower-field");
    app.settings.flux_keyboard = false;
    flux_app_text_edit(&app, FLUX_FIELD_ACCOUNT_OWNER);
    render("15c-solaros-edit-context");
    app.settings.flux_keyboard = true;
    flux_app_open_new_txn(&app);
    flux_app_amount_edit(&app, FLUX_FIELD_TXN_AMOUNT);
    render("16-keypad");
    flux_app_date_edit(&app, FLUX_FIELD_TXN_DATE);
    render("17-date");
    /* August 2026 begins on Saturday and needs six calendar rows. */
    app.date_view=flux_date_make(2026,8,1);
    render("17b-date-six-weeks");
    flux_app_open_account_form(&app,app.book.accounts[0].id);
    flux_app_amount_edit(&app,FLUX_FIELD_ACCOUNT_INITIAL);
    render("16b-keypad-signed");
    flux_app_open_txn_detail(&app, app.book.txns[0].id);
    render("18-txn-detail");
    app.confirm=FLUX_CONFIRM_DELETE_TXN;
    app.modal=FLUX_MODAL_CONFIRM;
    render("19-confirm-delete");
    app.modal=FLUX_MODAL_NONE;
    flux_app_open_new_txn(&app);
    app.picker_kind=FLUX_PICK_ACCOUNT_TXN;
    app.picker_count=app.book.account_count;
    app.picker_page=0;
    for(int i=0;i<app.picker_count;++i){
        app.picker[i].id=app.book.accounts[i].id;
        flux_str_copy(app.picker[i].label,sizeof(app.picker[i].label),app.book.accounts[i].name);
        flux_str_copy(app.picker[i].sub,sizeof(app.picker[i].sub),app.book.accounts[i].bank);
    }
    app.picker_selected=app.picker[0].id;
    app.modal=FLUX_MODAL_PICKER;
    render("20-account-picker");
    app.picker_kind=FLUX_PICK_ENTRY_TXN;
    app.picker_count=app.book.entry_count;
    app.picker_page=0;
    for(int i=0;i<app.picker_count;++i){
        app.picker[i].id=app.book.entries[i].id;
        flux_str_copy(app.picker[i].label,sizeof(app.picker[i].label),app.book.entries[i].name);
        flux_str_copy(app.picker[i].sub,sizeof(app.picker[i].sub),"");
    }
    render("20b-entry-picker");
    app.modal=FLUX_MODAL_NONE;
    app.settings.flux_keyboard=true;
    flux_app_text_edit(&app,FLUX_FIELD_TXN_NAME);
    app.keyboard_page=FLUX_KEYBOARD_DIGITS;
    render("21-keyboard-digits");
    app.keyboard_page=FLUX_KEYBOARD_ACCENTS;
    render("22-keyboard-accents");

    app.settings.lang = FLUX_LANG_PT;
    app.settings.currency = FLUX_CURRENCY_REAL;
    flux_app_go_home(&app);
    render("pt-01-home");
    flux_app_go_registrations(&app);
    render("pt-02-registrations");
    flux_app_open_rule_form(&app, 0, FLUX_FLOW_IN);
    render("pt-03-rule-form");
    flux_app_open_new_txn(&app);
    render("pt-04-new-entry");
    flux_app_go_reminders(&app);
    render("pt-05-reminders");
    flux_app_go_timeline(&app);
    render("pt-06-timeline");
    flux_app_go_balance(&app);
    render("pt-07-balance");
    flux_app_go_settings(&app);
    render("pt-08-settings");
    flux_app_open_account_form(&app,app.book.accounts[0].id);
    render("pt-09-account-edit");
    flux_app_open_entry_form(&app,app.book.entries[0].id,FLUX_FLOW_OUT);
    render("pt-10-entry-edit");
    flux_app_open_new_txn(&app);
    flux_app_amount_edit(&app,FLUX_FIELD_TXN_AMOUNT);
    flux_str_copy(app.edit_text,sizeof(app.edit_text),"999999999,99");
    render("pt-11-keypad-maximum");
    flux_app_date_edit(&app,FLUX_FIELD_TXN_DATE);
    render("pt-12-calendar");
    flux_app_open_txn_detail(&app,app.book.txns[0].id);
    render("pt-13-detail");
    app.modal=FLUX_MODAL_CONFIRM;
    app.confirm=FLUX_CONFIRM_DELETE_TXN;
    render("pt-14-confirm-delete");

    char empty_path[300];
    snprintf(empty_path, sizeof(empty_path), "%s/flux-empty.tsv", out_dir);
    remove(empty_path);
    flux_app_init(&app, &io, empty_path, flux_date_make(2026, 12, 20), 800, 480, 0);
    render("empty-home");
    flux_app_go_accounts(&app);
    render("empty-accounts");
    flux_app_go_balance(&app);
    render("empty-balance");
    flux_app_go_reminders(&app);
    render("empty-reminders");
    flux_app_go_timeline(&app);
    render("empty-timeline");
    flux_app_go_entries(&app);
    render("empty-entries");
    flux_app_go_rules(&app,FLUX_FLOW_OUT);
    render("empty-rules-out");
    flux_app_go_rules(&app,FLUX_FLOW_IN);
    render("empty-rules-in");
    app.picker_count=0;
    app.picker_kind=FLUX_PICK_ENTRY_TXN;
    app.modal=FLUX_MODAL_PICKER;
    render("empty-picker");
    if(fclose(audit_file))return 1;
    uint32_t capacity,minimum,peak;
    ui_clay_memory_stats(&capacity,&minimum,&peak);
    if(!minimum||!peak||minimum>capacity||peak>capacity)return 1;
    snprintf(audit_path,sizeof(audit_path),"%s/clay-memory.json",out_dir);
    FILE *memory=fopen(audit_path,"w");
    if(!memory)return 1;
    fprintf(memory,"{\"architecture\":\"host\",\"arenaCapacity\":%u,\"arenaMinimum\":%u,\"arenaPeakOffset\":%u,\"appStructBytes\":%zu}\n",capacity,minimum,peak,sizeof(flux_app_t));
    if(fclose(memory))return 1;
    printf("preview written to %s\n", out_dir);
    return 0;
}

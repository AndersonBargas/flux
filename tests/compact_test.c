#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ui.h"

#include "app.h"
#include "canvas.h"
#include "dates.h"

static uint8_t frame[400 * 240 / 8];

static flux_io_result_t missing_read(void *context, const char *path, char *buffer,
                                     size_t capacity, size_t *length)
{
    (void)context;
    (void)path;
    (void)buffer;
    (void)capacity;
    (void)length;
    return FLUX_IO_MISSING;
}

static bool ignored_write(void *context, const char *path, const char *data,
                          size_t length)
{
    (void)context;
    (void)path;
    (void)data;
    (void)length;
    return false;
}

static void tap(flux_app_t *app, int x, int y)
{
    (void)flux_app_pointer(app, x, y, true);
    (void)flux_app_pointer(app, x, y, false);
}

static void tap_home_action(flux_app_t *app, flux_action_t action)
{
    for (int i = 0; i < app->hit_count; ++i) {
        const flux_hit_t *hit = &app->hits[i];
        if (hit->action == action) {
            int x = (hit->rect.x + hit->rect.w / 2) / 2;
            int y = (hit->rect.y + hit->rect.h / 2) / 2;
            assert(x >= 0 && x < 400 && y >= 0 && y < 240);
            tap(app, x, y);
            return;
        }
    }
    assert(!"Missing home action");
}

/* Inspect actual pixels, not only the presence of Clay boxes. */
static void ink_y_bounds(const uint8_t *pixels,int width,int scale,ui_rect_t rect,
                          int *lo,int *hi)
{
    *lo=10000;*hi=-1;
    const int stride=flux_canvas_stride(width);
    for(int y=rect.y/scale;y<(rect.y+rect.h)/scale;++y)
        for(int x=rect.x/scale;x<(rect.x+rect.w)/scale;++x)
            if(pixels[y*stride+x/8] & (1U<<(x%8))){
                if(y<*lo)*lo=y;
                if(y>*hi)*hi=y;
            }
    assert(*hi>=*lo);
}

static void test_header_geometry(void)
{
    static uint8_t pixels[800*480/8];
    const int sizes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(sizes)/sizeof(sizes[0]);++i){
        const int w=sizes[i][0],h=sizes[i][1],scale=sizes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_EN,FLUX_CURRENCY_DOLLAR);
        ui_set_scale(&ui,scale);
        for(int action=0;action<2;++action){
            ui_clear(&ui);
            ui_header(&ui,"Accounts",true,action!=0);
            assert(ui.clay_fallbacks==0);
            const ui_rect_t back=ui.header_back,title=ui.header_title,rule=ui.header_divider;
            assert(back.y*2+back.h==title.y*2+title.h);
            assert(title.x-back.x-back.w==UI_GAP);
            assert(rule.y==title.y+title.h);
            if(action){
                assert(ui.header_action.y*2+ui.header_action.h==title.y*2+title.h);
                assert(ui.header_action.x-title.x-title.w==UI_GAP);
            }
            int a,b,c,d;
            ink_y_bounds(pixels,w,scale,back,&a,&b);
            ink_y_bounds(pixels,w,scale,title,&c,&d);
            const int delta=(a+b)-(c+d);
            /* A maximum 1.5 physical pixel center deviation. */
            assert(delta>=-3 && delta<=3);
            assert(rule.y/scale-b>=3 && rule.y/scale-d>=3);
        }
    }
}

/* Foundation contract: geometry and typography use identical units for
 * measurement and drawing, regardless of the canvas orientation. */
static void test_graphic_foundation(void)
{
    static uint8_t pixels[800*480/8];
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);++i){
        const int w=modes[i][0],h=modes[i][1],scale=modes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
        ui_set_scale(&ui,scale);
        for(int x=-3;x<17;++x){
            for(int width=1;width<13;++width){
                const ui_rect_t a=ui_raster_rect(&ui,ui_rect(x,13,width,17));
                const ui_rect_t b=ui_raster_rect(&ui,ui_rect(x+width,13,11,17));
                const ui_rect_t c=ui_raster_rect(&ui,ui_rect(x,13,width+11,17));
                assert(a.x+a.w==b.x);
                assert(a.w+b.w==c.w);
                assert(a.h==b.h && a.y==b.y);
            }
        }
        for(int f=0;f<UI_FONT_COUNT;++f){
            for(int weight=UI_REGULAR;weight<=UI_BOLD;++weight){
                const ui_font_t font=(ui_font_t)f;
                const ui_weight_t wt=(ui_weight_t)weight;
                const ui_font_metrics_t m=ui_font_metrics(&ui,font,wt);
                assert(m.ascent>0 && m.descent>=0 && m.cap_height>0);
                assert(m.height==m.ascent+m.descent && m.line_height==m.height+UI_LINE_GAP);
                assert(m.height==ui_font_height(&ui,font,wt));
                assert(m.ascent==ui_font_ascent(&ui,font,wt));
                const ui_rect_t slot=ui_rect(20,20,200,100);
                const int baseline=ui_baseline(&ui,slot,font,wt,UI_ALIGN_FONT_BOX);
                const int cap=ui_baseline(&ui,slot,font,wt,UI_ALIGN_CAP_AXIS);
                assert(baseline>=slot.y && baseline<=slot.y+slot.h);
                assert(cap>=slot.y && cap<=slot.y+slot.h);
                assert(2*baseline-2*m.ascent+m.height>=2*slot.y+slot.h-1);
                assert(2*baseline-2*m.ascent+m.height<=2*slot.y+slot.h);
                assert(2*cap-m.cap_height>=2*slot.y+slot.h-1);
                assert(2*cap-m.cap_height<=2*slot.y+slot.h);
                assert(ui_text_width(&ui,"Ação 1.234,56",font,wt)>0);
                ui_clear(&ui);
                ui_text_centered(&ui,slot,"Ação",font,wt);
                int lo,hi;
                ink_y_bounds(pixels,w,scale,slot,&lo,&hi);
            }
        }
        /* A rule is precisely two logical pixels, not an accidental
         * extra raster row. Adjacent odd-width fills leave no seam. */
        ui_clear(&ui);
        ui_divider(&ui,24,80,160);
        int lo,hi;
        ink_y_bounds(pixels,w,scale,ui_rect(24,70,160,30),&lo,&hi);
        assert(lo==80/scale && hi-lo+1==UI_RULE/scale);
        ui_clear(&ui);
        ui_fill(&ui,ui_rect(21,20,17,20));
        ui_fill(&ui,ui_rect(38,20,19,20));
        const ui_rect_t joined=ui_raster_rect(&ui,ui_rect(21,20,36,20));
        const int stride=flux_canvas_stride(w);
        for(int y=joined.y;y<joined.y+joined.h;++y)
            for(int x=joined.x;x<joined.x+joined.w;++x)
                assert(pixels[y*stride+x/8] & (1U<<(x%8)));
        /* Degenerate geometry is a no-op, not an unsigned underflow. */
        ui_clear(&ui);
        ui_fill(&ui,ui_rect(20,20,0,20));
        ui_frame(&ui,ui_rect(20,20,-2,20),UI_RULE);
        ui_frame_round(&ui,ui_rect(20,20,20,0),UI_RADIUS,UI_RULE);
        ui_line(&ui,20,20,60,60,0);
        for(int j=0;j<stride*h;++j)assert(pixels[j]==0);
    }
}

/* A Clay separator must survive scale quantization, including the Home
 * header where the previous one-logical-pixel rule could vanish. */
static void test_home_rule(void)
{
    static uint8_t pixels[800*480/8];
    static flux_app_t app;
    u8g2_t g;
    const flux_io_t io={missing_read,ignored_write,NULL};
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    for(unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);++i){
        const int w=modes[i][0],h=modes[i][1],scale=modes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        flux_app_init(&app,&io,"/tmp/flux-foundation-test.tsv",
                      flux_date_make(2026,12,20),w*scale,h*scale,0);
        flux_app_set_ui_scale(&app,scale);
        flux_app_render(&app,&g);
        assert(app.ui.clay_fallbacks==0);
        const int stride=flux_canvas_stride(w);
        bool found=false;
        for(int y=48/scale;y<80/scale;++y){
            bool full=true;
            for(int x=UI_HOME_MARGIN/scale;x<w-UI_HOME_MARGIN/scale;++x)
                if(!(pixels[y*stride+x/8]&(1U<<(x%8)))){full=false;break;}
            if(full){found=true;break;}
        }
        assert(found);
    }
}

static bool encloses(ui_rect_t p,ui_rect_t c)
{
    return c.w>0&&c.h>0&&c.x>=p.x&&c.y>=p.y&&
           c.x+c.w<=p.x+p.w&&c.y+c.h<=p.y+p.h;
}

static void test_component_contracts(void)
{
    static uint8_t pixels[800*480/8];
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);++i){
        const int w=modes[i][0],h=modes[i][1],scale=modes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
        ui_set_scale(&ui,scale);
        const ui_rect_t area=ui_rect(UI_MARGIN,80,ui.width-2*UI_MARGIN,88);
        for(int state=0;state<4;++state){
            ui_field_geometry_t f;
            assert(ui_layout_field(&ui,area,"Titular","Maria da Conceição",
                                   (state&1)!=0,(state&2)!=0,&f));
            assert(encloses(area,f.label)&&encloses(area,f.value)&&encloses(area,f.rule));
            assert(f.label.y+f.label.h<f.value.y);
            assert(f.value.y+f.value.h<f.rule.y);
            assert(f.rule.h==((state&2)?UI_RULE_STRONG:UI_RULE));
            assert(f.rule.y+f.rule.h==area.y+area.h);
            ui_clear(&ui);
            ui_field(&ui,area,"Titular","Maria da Conceição",(state&1)!=0,(state&2)!=0,false);
            int lo,hi;
            ink_y_bounds(pixels,w,scale,f.label,&lo,&hi);
            ink_y_bounds(pixels,w,scale,f.value,&lo,&hi);
            assert(hi<f.rule.y/scale);
        }
        ui_segment_geometry_t s=ui_segment(&ui,area,"Receita","Despesa",0);
        assert(encloses(area,s.hit[0])&&encloses(area,s.hit[1]));
        assert(s.hit[0].x+s.hit[0].w==s.hit[1].x);
        assert(s.hit[0].w+s.hit[1].w==area.w);
        assert(s.label[0].y==s.label[1].y && s.label[0].h==s.label[1].h);
        for(int j=0;j<2;++j)assert(encloses(s.hit[j],s.face[j])&&encloses(s.face[j],s.label[j]));
        ui_segment_geometry_t selected=ui_segment(&ui,area,"Receita","Despesa",1);
        assert(selected.hit[0].x==s.hit[0].x&&selected.hit[1].x==s.hit[1].x);
        ui_button_geometry_t b;
        assert(ui_layout_button(&ui,area,"Salvar lançamento",UI_TYPE_BODY_STRONG,UI_BOLD,false,&b));
        assert(encloses(b.hit,b.label));
        assert(2*b.label.x+b.label.w>=2*b.hit.x+b.hit.w-1);
        assert(2*b.label.x+b.label.w<=2*b.hit.x+b.hit.w+1);
        assert(ui_layout_button(&ui,area,NULL,UI_TYPE_BODY,UI_REGULAR,true,&b));
        assert(b.glyph.w==b.glyph.h&&encloses(b.hit,b.glyph));
        ui_checkbox_geometry_t c;
        assert(ui_layout_checkbox(&ui,area,&c));
        assert(encloses(c.hit,c.content)&&encloses(c.content,c.mark)&&encloses(c.hit,c.label));
        assert(c.content.x+c.content.w+UI_GAP==c.label.x);
        assert(2*c.content.y+c.content.h==2*c.label.y+c.label.h);
        ui_rect_t rows[5];
        assert(ui_layout_row(&ui,area,1,rows));
        assert(rows[0].y+rows[0].h<rows[1].y);
        assert(rows[1].y+rows[1].h<rows[2].y);
        assert(rows[2].h==UI_RULE);
        const ui_pagination_geometry_t page=ui_page_footer(&ui,1,3,12,4);
        assert(page.prev.x+page.prev.w<page.page.x);
        assert(page.page.x+page.page.w<page.next.x);
        assert(page.page.y+page.page.h<page.range.y);
        assert(page.prev.y==page.next.y&&page.prev.h==page.next.h);
        ui_editor_geometry_t editor;
        const ui_rect_t edit=ui_rect(UI_MARGIN,0,ui.width-2*UI_MARGIN,82);
        for(int action=0;action<2;++action){
            assert(ui_layout_editor(&ui,edit,action!=0,&editor));
            assert(encloses(edit,editor.label)&&encloses(edit,editor.value));
            assert(editor.label.y+editor.label.h<editor.value.y);
            assert(editor.value.y+editor.value.h<editor.rule.y);
            if(action)assert(editor.value.x+editor.value.w<editor.action.x);
        }
        ui_stepper_geometry_t step;
        assert(ui_layout_stepper(&ui,ui_rect(UI_MARGIN,90,ui.width-2*UI_MARGIN,UI_CONTROL_H),&step));
        assert(step.minus.x+step.minus.w+UI_GAP==step.value.x);
        assert(step.value.x+step.value.w+UI_GAP==step.plus.x);
        assert(step.value.y+step.value.h<step.rule.y);
        ui_dialog_geometry_t dialog;
        const ui_rect_t card=ui_dialog_rect(&ui,560,264);
        assert(ui_layout_confirmation(&ui,card,"Excluir lançamento?",&dialog));
        assert(encloses(card,dialog.title)&&encloses(card,dialog.message));
        assert(dialog.title.y+dialog.title.h<dialog.message.y);
        assert(dialog.message.y+dialog.message.h<dialog.cancel.y);
        assert(dialog.cancel.x+dialog.cancel.w+UI_GAP==dialog.confirm.x);
        assert(dialog.cancel.y==dialog.confirm.y&&dialog.cancel.h==dialog.confirm.h);
        assert(ui.clay_fallbacks==0);
    }
}

/* Optical ascent is centered while descenders keep their own safe space.
 * Measure actual ink, not just the outer button or its dark background. */
static void test_optical_controls(void)
{
    static uint8_t pixels[800*480/8];
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);++i){
        const int w=modes[i][0],h=modes[i][1],scale=modes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
        ui_set_scale(&ui,scale);
        const ui_rect_t area=ui_rect(24,80,ui.width-48,80);
        for(int f=0;f<UI_FONT_COUNT;++f){
            for(int weight=UI_REGULAR;weight<=UI_BOLD;++weight){
                const ui_font_t font=(ui_font_t)f;
                const ui_weight_t wt=(ui_weight_t)weight;
                const ui_font_metrics_t m=ui_font_metrics(&ui,font,wt);
                const int optical=ui_baseline(&ui,area,font,wt,UI_ALIGN_ASCENT_AXIS);
                const int full=ui_baseline(&ui,area,font,wt,UI_ALIGN_FONT_BOX);
                assert(optical>=full);
                assert(optical-m.ascent>=area.y);
                assert(optical+m.descent<=area.y+area.h);
                const ui_rect_t tight=ui_rect(area.x,area.y,area.w,m.height);
                assert(ui_baseline(&ui,tight,font,wt,UI_ALIGN_ASCENT_AXIS)==tight.y+m.ascent);
            }
        }
        const char *labels[]={"MENU","1234","Salvar","Ação","Pago","gjpqy"};
        for(unsigned j=0;j<sizeof(labels)/sizeof(labels[0]);++j){
            const char *label=labels[j];
            const ui_font_t font=UI_TYPE_BODY_STRONG;
            const ui_font_metrics_t m=ui_font_metrics(&ui,font,UI_REGULAR);
            ui_clear(&ui);
            ui_text_centered(&ui,area,label,font,UI_REGULAR);
            int lo,hi;
            ink_y_bounds(pixels,w,scale,area,&lo,&hi);
            const int optical=ui_baseline(&ui,area,font,UI_REGULAR,UI_ALIGN_ASCENT_AXIS)/scale;
            assert(lo>=optical-m.ascent/scale-1);
            assert(hi<=optical+m.descent/scale);
            /* Caps/digits may differ from ascent by the accented top margin.
             * Require the center within two physical pixels of the axis,
             * allowing the difference between cap and ascent. */
            if(j<2){
                const int delta=lo+hi-(2*area.y+area.h)/scale+1;
                const int tolerance=4+(m.ascent-m.cap_height)/scale;
                assert(delta>=-tolerance&&delta<=tolerance);
            }
            ui_clear(&ui);
            ui_button(&ui,area,label,UI_BTN_GHOST);
            ink_y_bounds(pixels,w,scale,area,&lo,&hi);
            assert(lo>area.y/scale&&hi<(area.y+area.h)/scale-1);
        }
        assert(ui.clay_fallbacks==0);
    }
}

/* Long localized titles and multi-track recurrence rows must fit in the
 * real compact orientation, not merely produce a valid outer rectangle. */
static void test_screen_composition(void)
{
    static uint8_t pixels[800*480/8];
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    u8g2_t g;
    for(unsigned i=0;i<sizeof(modes)/sizeof(modes[0]);++i){
        const int w=modes[i][0],h=modes[i][1],scale=modes[i][2];
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
        ui_set_scale(&ui,scale);
        ui_clear(&ui);
        const char *title="Nova entrada recorrente";
        ui_header(&ui,title,true,false);
        const ui_control_text_t title_fit=ui_measure_control_text(&ui,ui.header_title,title,UI_TYPE_TITLE,UI_BOLD);
        assert(title_fit.complete);
        int lo,hi;
        ink_y_bounds(pixels,w,scale,ui.header_title,&lo,&hi);
        assert(lo>=ui.header_title.y/scale&&hi<(ui.header_title.y+ui.header_title.h)/scale);
        const bool portrait=ui.height>ui.width;
        const ui_rect_t row=ui_rect(UI_MARGIN,82,ui.width-2*UI_MARGIN,
                                    UI_RULES_STRIDE(ui.width,ui.height)-UI_SPACE_6);
        const int metadata=portrait?4:2;
        ui_rect_t slots[6];
        assert(ui_layout_row(&ui,row,metadata,slots));
        assert(slots[0].h>=ui_font_height(&ui,UI_TYPE_CAPTION,UI_BOLD));
        for(int j=0;j<metadata;++j){
            assert(slots[j].y+slots[j].h<slots[j+1].y);
            assert(slots[j+1].h>=ui_font_height(&ui,UI_TYPE_CAPTION,UI_REGULAR));
        }
        assert(slots[metadata+1].h==UI_RULE);
        assert(ui.clay_fallbacks==0);
    }
}

/* A long translated action cannot be forced into a 44-logical-pixel
 * control at portrait S2 without cutting the label or violating the
 * font floor. Verify the supported two-line size explicitly. */
static void test_long_action_contract(void)
{
    static uint8_t pixels[240*400/8];
    u8g2_t g;
    flux_canvas_setup(&g,pixels,240,400);
    ui_t ui;
    ui_init(&ui,&g,480,800,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
    ui_set_scale(&ui,2);
    const char *label="Salvar lançamento recorrente";
    ui_button_geometry_t tight,comfortable;
    assert(ui_layout_button(&ui,ui_rect(24,100,432,44),label,UI_TYPE_BODY,UI_BOLD,false,&tight));
    assert(!ui_measure_control_text(&ui,tight.label,label,UI_TYPE_BODY,UI_BOLD).complete);
    assert(ui_layout_button(&ui,ui_rect(24,100,432,80),label,UI_TYPE_BODY_STRONG,UI_BOLD,false,&comfortable));
    assert(ui_measure_control_text(&ui,comfortable.label,label,UI_TYPE_BODY_STRONG,UI_BOLD).complete);
    assert(ui.clay_fallbacks==0);
}

/* Registration names are navigation labels, not optional descriptions:
 * the complete Portuguese text must fit at the actual card width. */
static void test_registration_title_contract(void)
{
    static uint8_t pixels[400*240/8];
    u8g2_t g;
    flux_canvas_setup(&g,pixels,400,240);
    ui_t ui;
    ui_init(&ui,&g,800,480,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
    ui_set_scale(&ui,2);
    const int card_w=(ui.width-2*UI_MARGIN-UI_SPACE_16)/2;
    const int text_w=card_w-40-24-2*UI_SPACE_12;
    const char *titles[]={"Saídas recorrentes","Entradas recorrentes"};
    for(unsigned i=0;i<sizeof(titles)/sizeof(titles[0]);++i){
        const ui_rect_t available=ui_rect(0,0,text_w,80);
        const ui_control_text_t fit=ui_measure_control_text(&ui,available,titles[i],UI_TYPE_BODY_STRONG,UI_BOLD);
        assert(fit.complete);
        assert(ui_measure_control_text(&ui,ui_rect(0,0,text_w,fit.height),titles[i],fit.font,UI_BOLD).complete);
    }
}

/* Deliberately unsupported normal Home width: recovery must remain
 * independent of Clay and expose all navigation destinations. */
static void test_home_recovery(void)
{
    static flux_app_t app;
    static uint8_t pixels[320*480/8];
    u8g2_t g;
    const flux_io_t io={missing_read,ignored_write,NULL};
    flux_app_init(&app,&io,"/tmp/flux-recovery-test.tsv",flux_date_make(2026,12,20),320,480,0);
    flux_canvas_setup(&g,pixels,320,480);
    const flux_action_t actions[]={FLUX_ACT_HOME_NEW,FLUX_ACT_HOME_TIMELINE,FLUX_ACT_HOME_BALANCE,
        FLUX_ACT_HOME_REMINDERS,FLUX_ACT_HOME_REGISTRATIONS,FLUX_ACT_HOME_SETTINGS};
    for(int i=0;i<6;++i){
        flux_app_go_home(&app);
        flux_app_render(&app,&g);
        assert(app.ui.clay_fallbacks==1&&app.ui.clay_layouts==0);
        assert(app.hit_count==6);
        int found=-1;
        for(int j=0;j<app.hit_count;++j){
            const ui_rect_t r=app.hits[j].rect;
            assert(r.x>=0&&r.y>=0&&r.w>0&&r.h>0&&r.x+r.w<=320&&r.y+r.h<=480);
            if(app.hits[j].action==actions[i])found=j;
            for(int k=0;k<j;++k){
                const ui_rect_t q=app.hits[k].rect;
                assert(!(r.x<q.x+q.w&&q.x<r.x+r.w&&r.y<q.y+q.h&&q.y<r.y+r.h));
            }
        }
        assert(found>=0);
        const ui_rect_t r=app.hits[found].rect;
        tap(&app,r.x+r.w/2,r.y+r.h/2);
        assert(app.screen!=FLUX_SCREEN_HOME);
    }
}

static void test_failed_screen_recovery(void)
{
    static flux_app_t app;
    static uint8_t pixels[240*240/8];
    u8g2_t g;
    const flux_io_t io={missing_read,ignored_write,NULL};
    flux_app_init(&app,&io,"/tmp/flux-screen-recovery.tsv",flux_date_make(2026,12,20),240,240,0);
    flux_canvas_setup(&g,pixels,240,240);
    flux_app_go_settings(&app);
    flux_app_render(&app,&g);
    assert(app.ui.clay_fallbacks>0);
    assert(app.hit_count==1&&app.hits[0].action==FLUX_ACT_BACK&&!app.hit_error);
    const ui_rect_t r=app.hits[0].rect;
    tap(&app,r.x+r.w/2,r.y+r.h/2);
    assert(app.screen==FLUX_SCREEN_HOME);
}

static void test_mono_frame_guards(void)
{
    static uint8_t guarded[800*480/8+64];
    uint8_t *pixels=guarded+32;
    u8g2_t g;
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    for(unsigned m=0;m<sizeof(modes)/sizeof(modes[0]);++m){
        const int w=modes[m][0],h=modes[m][1],scale=modes[m][2];
        const int stride=flux_canvas_stride(w),bytes=flux_canvas_bytes(w,h);
        for(int i=0;i<32;++i){guarded[i]=0xa5;pixels[bytes+i]=0x5a;}
        flux_canvas_setup(&g,pixels,w,h);
        ui_t ui;
        ui_init(&ui,&g,w*scale,h*scale,FLUX_LANG_PT,FLUX_CURRENCY_REAL);
        ui_set_scale(&ui,scale);
        ui_clear(&ui);
        ui_fill(&ui,ui_rect(0,0,scale,scale));
        ui_fill(&ui,ui_rect((w-1)*scale,(h-1)*scale,scale,scale));
        assert(pixels[0]==1U);
        assert(pixels[(h-1)*stride+(w-1)/8]==(1U<<((w-1)&7)));
        ui_fill_white(&ui,ui_rect(0,0,scale,scale));
        assert(pixels[0]==0);
        ui_fill_round(&ui,ui_rect(-8,-8,24,24),1000);
        ui_frame_round(&ui,ui_rect(w*scale-8,h*scale-8,32,32),1000,1000);
        ui_text_wrap(&ui,ui_rect(0,24,48,120),"ÁÉÍÓÚçãõáéíóúçãõ",UI_TYPE_CAPTION,UI_BOLD,false);
        for(int i=0;i<32;++i){assert(guarded[i]==0xa5);assert(pixels[bytes+i]==0x5a);}
    }
}

int main(void)
{
    test_graphic_foundation();
    test_optical_controls();
    test_home_recovery();
    test_failed_screen_recovery();
    test_mono_frame_guards();
    test_long_action_contract();
    test_registration_title_contract();
    test_screen_composition();
    test_component_contracts();
    test_header_geometry();
    test_home_rule();
    flux_app_t app;
    u8g2_t canvas;
    const flux_io_t io = {missing_read, ignored_write, NULL};
    flux_app_init(&app, &io, "/tmp/flux-compact-test.tsv",
                  flux_date_make(2026, 12, 20), 800, 480, 0);
    flux_app_set_ui_scale(&app, 2);
    flux_canvas_setup(&canvas, frame, 400, 240);

    /* Long UTF-8 labels must render rather than silently disappear. */
    ui_t ui;
    ui_init(&ui, &canvas, 800, 480, app.settings.lang, app.settings.currency);
    ui_set_scale(&ui, 2);
    /* Compact typography must retain distinct semantic tiers. */
    for (int weight = UI_REGULAR; weight <= UI_BOLD; ++weight) {
        const ui_weight_t w = (ui_weight_t)weight;
        assert(ui_font_height(&ui, UI_FONT_12, w) <
               ui_font_height(&ui, UI_FONT_20, w));
        assert(ui_font_height(&ui, UI_FONT_20, w) <
               ui_font_height(&ui, UI_FONT_28, w));
        assert(ui_font_height(&ui, UI_FONT_28, w) <
               ui_font_height(&ui, UI_FONT_40, w));
    }
    char long_label[401];
    for (size_t i = 0; i < sizeof(long_label) - 1; i += 2) {
        long_label[i] = (char)0xc3;
        long_label[i + 1] = (char)0xa7;
    }
    long_label[400] = '\0';
    ui_clear(&ui);
    ui_text_fit(&ui, 20, 60, 140, long_label, UI_FONT_20, UI_REGULAR);
    bool ink = false;
    for (size_t i = 0; i < sizeof(frame); ++i) ink |= frame[i] != 0;
    assert(ink);

    /* Convert the computed virtual hit center to physical coordinates. */
    flux_app_render(&app, &canvas);
    assert(app.screen == FLUX_SCREEN_HOME);
    tap_home_action(&app, FLUX_ACT_HOME_REGISTRATIONS);
    assert(app.screen == FLUX_SCREEN_REGISTRATIONS);

    /* Verify the primary action through the same physical touch path. */
    flux_app_go_home(&app);
    flux_app_render(&app, &canvas);
    tap_home_action(&app, FLUX_ACT_HOME_NEW);
    assert(app.screen == FLUX_SCREEN_NEW_TXN);

    return 0;
}

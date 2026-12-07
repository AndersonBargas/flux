/* Host-only Component Gallery. Every pixel is drawn by production Flux UI
 * primitives; no HTML/CSS reconstruction of the device interface. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <sys/stat.h>
#include "ui.h"
#include "canvas.h"

static uint8_t pixels[800*480/8];
static u8g2_t canvas;
static ui_t ui;
static FILE *manifest;
static const char *directory;
static int specimens, small_targets, min_target, incomplete_controls;
static const char *tr(const char *en,const char *pt){return ui.lang==FLUX_LANG_PT?pt:en;}
static int min(int a,int b){return a<b?a:b;}
static bool inside(ui_rect_t a,ui_rect_t b){
    return b.w>0&&b.h>0&&b.x>=a.x&&b.y>=a.y&&b.x+b.w<=a.x+a.w&&b.y+b.h<=a.y+a.h;
}
static void fail(const char *why){fprintf(stderr,"Gallery: %s\n",why);exit(1);}
static int ink(ui_rect_t r){
    r=ui_raster_rect(&ui,r);
    int n=0,stride=flux_canvas_stride(ui.width/ui.scale);
    for(int y=r.y;y<r.y+r.h;++y)
        for(int x=r.x;x<r.x+r.w;++x)
            n+=(pixels[y*stride+x/8]>>(x%8))&1;
    return n;
}
/* Rects are logical; report physical target size separately. */
static void inspect(const char *name,ui_rect_t r,bool target,bool visible){
    if(!inside(ui_rect(0,0,ui.width,ui.height),r))fail(name);
    if(visible&&ink(r)==0)fail(name);
    if(target){
        const int side=min(r.w,r.h);
        if(side<min_target)min_target=side;
        if(side<UI_TOUCH_PREFERRED)++small_targets;
    }
    fprintf(manifest,"%s{\"name\":\"%s\",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"target\":%s,\"ink\":%d}",
            specimens++?",":"",name,r.x,r.y,r.w,r.h,target?"true":"false",ink(r));
}
static ui_rect_t body(void){
    return ui_rect(UI_MARGIN,UI_HEADER_H+UI_SPACE_12,ui.width-2*UI_MARGIN,
                   ui.height-UI_HEADER_H-UI_SPACE_12-UI_MARGIN);
}
static void stack(ui_rect_t area,int count,const int *heights,ui_rect_t *out){
    if(!flux_clay_tracks(&ui,area,true,0,UI_SPACE_8,count,heights,out))fail("stack");
}
static void columns(ui_rect_t area,int count,const int *widths,ui_rect_t *out){
    if(!flux_clay_tracks(&ui,area,false,0,UI_GAP,count,widths,out))fail("columns");
}
static void specimen_rows(int count,int height,ui_rect_t *out){
    ui_rect_t a=body();
    const int h=count*height+(count-1)*UI_SPACE_8;
    if(h>a.h)fail("specimen height");
    const int widths[]={0};
    ui_rect_t centered;
    /* Root owns centering of the entire specimen group. */
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.center_x=true,.center_y=true},
        {.parent=0,.width=min(a.w,680),.height=h}
    };
    ui_rect_t b[2];
    if(!ui_component_layout(&ui,a,nodes,2,b))fail("specimen group");
    centered=b[1];(void)widths;
    int sizes[8];for(int i=0;i<count;++i)sizes[i]=height;
    stack(centered,count,sizes,out);
}
static void control_text(ui_rect_t r,const char *text,ui_font_t font,ui_weight_t weight){
    if(!ui_measure_control_text(&ui,r,text,font,weight).complete)++incomplete_controls;
}
static void button(ui_rect_t r,const char *name,const char *text,ui_button_style_t style){
    const ui_font_t font=r.h>=UI_CONTROL_H?UI_TYPE_BODY_STRONG:UI_TYPE_BODY;
    const ui_weight_t weight=style==UI_BTN_GHOST?UI_REGULAR:UI_BOLD;
    ui_button_geometry_t g;
    if(!ui_layout_button(&ui,r,text,font,weight,false,&g))fail("button geometry");
    ui_button(&ui,r,text,style);inspect(name,g.hit,true,true);
    inspect("button label",g.label,false,true);
    control_text(g.label,text,font,weight);
}
static void field(ui_rect_t r,const char *name,const char *label,const char *value,
                  bool placeholder,bool focus,bool error){
    ui_field_geometry_t f;
    if(!ui_layout_field(&ui,r,label,value,placeholder,focus||error,&f))fail(name);
    ui_field(&ui,r,label,value,placeholder,focus,error);
    inspect(name,f.hit,true,true);
    if(label&&*label)inspect("label",f.label,false,true);
    if(value&&*value)inspect("value",f.value,false,true);
    inspect("rule",f.rule,false,true);
    if(f.value.y+f.value.h>=f.rule.y)fail("field breathing room");
}
static void segment(ui_rect_t r,const char *a,const char *b,int selected){
    ui_segment_geometry_t g=ui_segment(&ui,r,a,b,selected);
    if(g.hit[0].x+g.hit[0].w!=g.hit[1].x||g.hit[0].w+g.hit[1].w!=r.w)
        fail("segment hit continuity");
    const char *labels[]={a,b};
    ui_font_t font=r.h>=52?UI_TYPE_BODY_STRONG:UI_TYPE_BODY;
    for(int i=0;i<2;++i){
        const ui_control_text_t m=ui_measure_control_text(&ui,g.label[i],labels[i],font,UI_BOLD);
        if(m.font<font)font=m.font;
    }
    for(int i=0;i<2;++i){
        inspect(i?"right option":"left option",g.hit[i],true,true);
        inspect("option face",g.face[i],false,true);
        inspect("option label",g.label[i],false,true);
        control_text(g.label[i],labels[i],font,UI_BOLD);
    }
}
static void gallery_header(int state){
    ui_header(&ui,state==2?tr("Recurring transactions","Lançamentos recorrentes"):tr("Accounts","Contas"),
              state!=0,state==1);
    if(state==1){ui_icon_button(&ui,ui.header_action,UI_ICON_PLUS,true);inspect("add",ui.header_action,true,true);}
    if(state!=0)inspect("back",ui.header_back,true,true);
    inspect("title",ui.header_title,false,true);
    inspect("header divider",ui.header_divider,false,true);
}
static void typography(void){
    ui_rect_t r[6];const int sizes[]={34,38,44,48,54,68};
    stack(body(),6,sizes,r);
    const char *samples[]={
        tr("Caption · 20 December","Legenda · 20 de dezembro"),
        tr("Body · Account owner","Corpo · Titular da conta"),
        tr("Strong · Main account","Destaque · Conta principal"),
        tr("Title · Transactions","Título · Lançamentos"),
        tr("Headline · Balance","Manchete · Saldo"),
        tr("$ 15,019.05","R$ 15.019,05")};
    for(int i=0;i<6;++i){
        ui_label_box(&ui,r[i],samples[i],(ui_font_t)i,i<2?UI_REGULAR:UI_BOLD,false,false,false);
        inspect("type specimen",r[i],false,true);
    }
}
static void buttons(int stress){
    ui_rect_t r[4];specimen_rows(4,stress==2?44:64,r);
    button(r[0],"primary",stress?tr("Save recurring transaction","Salvar lançamento recorrente"):tr("Save","Salvar"),UI_BTN_PRIMARY);
    button(r[1],"secondary",tr("Cancel","Cancelar"),UI_BTN_SECONDARY);
    button(r[2],"ghost",tr("Clear selection","Limpar seleção"),UI_BTN_GHOST);
    ui_rect_t icons[4];const int widths[]={0,0,0,0};
    columns(r[3],4,widths,icons);
    for(int i=0;i<4;++i){
        ui_icon_button(&ui,icons[i],(ui_icon_t[]){UI_ICON_BACK,UI_ICON_PLUS,UI_ICON_TRASH,UI_ICON_CHECK}[i],i==1||i==3);
        inspect("icon action",icons[i],true,true);
    }
}
static void fields(int state){
    ui_rect_t r[3];specimen_rows(3,state==3?64:88,r);
    if(state==0||state==3){
        field(r[0],"placeholder",tr("Nickname","Apelido"),tr("Tap to type","Toque para digitar"),true,false,false);
        field(r[1],"filled",tr("Bank","Banco"),"Banco Aurora",false,false,false);
        field(r[2],"focused",tr("Owner","Titular"),"Maria da Conceição",false,true,false);
    }else if(state==1){
        field(r[0],"invalid",tr("Nickname","Apelido"),tr("Tap to type","Toque para digitar"),true,false,true);
        field(r[1],"long UTF-8",tr("Owner","Titular"),"João da Conceição Gonçalves Albuquerque",false,false,false);
        field(r[2],"unlabeled","","Ação · Ç · ã · ó",false,false,false);
    }else{
        field(r[0],"zero amount",tr("Amount","Valor"),tr("$ 0.00","R$ 0,00"),false,false,false);
        field(r[1],"negative amount",tr("Balance","Saldo"),tr("-$ 12,345.67","-R$ 12.345,67"),false,false,false);
        field(r[2],"maximum amount",tr("Amount","Valor"),tr("$ 999,999,999.99","R$ 999.999.999,99"),false,true,false);
    }
}
static void checkboxes(bool compact){
    ui_rect_t r[3];specimen_rows(3,compact?56:88,r);
    ui_checkbox(&ui,r[0],tr("Already paid","Já pago"),false);inspect("unchecked",r[0],true,true);
    ui_checkbox(&ui,r[1],tr("Already received","Já recebido"),true);inspect("checked",r[1],true,true);
    ui_checkbox(&ui,r[2],tr("Move to the previous business day","Antecipar para o dia útil anterior"),true);
    inspect("long label",r[2],true,true);
}
static void segments(int stress){
    ui_rect_t r[3];specimen_rows(3,stress==2?56:72,r);
    const char *a=tr("Income","Receita"),*b=tr("Expense","Despesa");
    if(stress==1){a=tr("Known transaction","Lançamento cadastrado");b=tr("One-off","Avulso");}else if(stress==2){a=tr("Known","Conhecido");b=tr("One-off","Pontual");}
    segment(r[0],a,b,0);segment(r[1],a,b,1);
    ui_rect_t narrow[2];const int widths[]={0,0};columns(r[2],2,widths,narrow);
    segment(narrow[0],"EN","PT",1);segment(narrow[1],"$","R$",0);
}
static void row_case(int stress){
    ui_rect_t r[3];specimen_rows(3,stress==2?64:96,r);
    for(int i=0;i<3;++i){
        ui_rect_t b[5],c[2];if(!ui_layout_row(&ui,r[i],1,b))fail("row");
        const int widths[]={0,min(b[0].w/2,ui_text_width(&ui,tr("$ 12,345.67","R$ 12.345,67"),UI_TYPE_BODY_STRONG,UI_BOLD))};
        columns(b[0],2,widths,c);
        ui_label_box(&ui,c[0],stress==1?"Maria da Conceição Gonçalves Albuquerque":tr("Main account","Conta principal"),UI_TYPE_BODY_STRONG,UI_BOLD,false,false,false);
        ui_label_box(&ui,c[1],i==0?tr("$ 12,345.67","R$ 12.345,67"):tr("-$ 125.00","-R$ 125,00"),UI_TYPE_BODY_STRONG,UI_BOLD,true,false,false);
        ui_label_box(&ui,b[1],tr("Bank · Owner","Banco · Titular"),UI_TYPE_CAPTION,UI_REGULAR,false,false,false);
        ui_fill(&ui,b[2]);inspect("row",r[i],true,true);inspect("row title",c[0],false,true);inspect("row amount",c[1],false,true);inspect("row metadata",b[1],false,true);inspect("row separator",b[2],false,true);
    }
}
static void pagination(int state){
    ui_pagination_geometry_t p=ui_page_footer(&ui,state,3,11,4);
    if(state>0)inspect("previous",p.prev,true,true);
    if(state<2)inspect("next",p.next,true,true);
    inspect("page number",p.page,false,true);inspect("item range",p.range,false,true);
}
static void empty(bool action){
    ui_rect_t r=ui_empty_state(&ui,body(),UI_ICON_WALLET,tr("No accounts yet","Nenhuma conta"),
                  tr("Add your first account to start tracking your balance.","Adicione sua primeira conta para acompanhar seu saldo."),
                  action?tr("Add account","Adicionar conta"):NULL);
    if(action)inspect("empty-state action",r,true,true);
    inspect("empty state",body(),false,true);
}
static void stepper(void){
    ui_rect_t r[3];specimen_rows(3,64,r);
    for(int i=0;i<3;++i){
        ui_stepper_geometry_t g;if(!ui_layout_stepper(&ui,r[i],&g))fail("stepper");
        button(g.minus,"minus","-",UI_BTN_SECONDARY);button(g.plus,"plus","+",UI_BTN_SECONDARY);
        ui_label_box(&ui,g.value,(const char*[]){"1","15","31"}[i],UI_TYPE_HEADLINE,UI_BOLD,false,true,false);
        ui_fill(&ui,g.rule);inspect("day",g.value,false,true);inspect("stepper rule",g.rule,false,true);
    }
}
static void editor(bool action){
    ui_rect_t r[2];specimen_rows(2,88,r);
    for(int i=0;i<2;++i){
        ui_editor_geometry_t g;if(!ui_layout_editor(&ui,r[i],action,&g))fail("editor");
        ui_label_box(&ui,g.label,tr("Account owner","Titular da conta"),UI_TYPE_CAPTION,UI_BOLD,false,false,false);
        const char *text=i?"João da Conceição Gonçalves Albuquerque":"Maria";
        ui_editor_value(&ui,g.value,text);
        if(action)button(g.action,"done",tr("Done","Concluir"),UI_BTN_PRIMARY);
        ui_fill(&ui,g.rule);inspect("editor label",g.label,false,true);inspect("editor value",g.value,false,true);
    }
}
static void confirmation(bool stress){
    const char *title=stress?tr("Delete recurring transaction?","Excluir lançamento recorrente?"):tr("Delete account?","Excluir conta?");
    const ui_rect_t card=ui_dialog_rect(&ui,560,ui.height>ui.width?300:264);
    ui_dialog_geometry_t g;if(!ui_layout_confirmation(&ui,card,title,&g))fail("confirmation");
    ui_frame_round(&ui,card,UI_RADIUS,UI_RULE);
    ui_control_label(&ui,g.title,title,g.title_font,UI_BOLD,false);
    ui_text_wrap(&ui,g.message,tr("This action cannot be undone. Existing transactions are preserved.","Esta ação não pode ser desfeita. Os lançamentos existentes são preservados."),UI_TYPE_BODY,UI_REGULAR,true);
    button(g.cancel,"cancel",tr("Cancel","Cancelar"),UI_BTN_SECONDARY);
    button(g.confirm,"delete",tr("Delete","Excluir"),UI_BTN_PRIMARY);
    inspect("dialog title",g.title,false,true);inspect("dialog message",g.message,false,true);
    control_text(g.title,title,g.title_font,UI_BOLD);
}
static void settings(void){
    ui_rect_t r[2];specimen_rows(2,150,r);
    for(int i=0;i<2;++i){
        ui_segment_geometry_t g=ui_settings_section(&ui,r[i],i?tr("Keyboard","Teclado"):tr("Language","Idioma"),
          i?tr("Use the Flux keyboard instead of the SolarOS keyboard.","Use o teclado do Flux em vez do teclado do SolarOS."):tr("Choose the application language.","Escolha o idioma do aplicativo."),
          i?tr("Off","Desligado"):"EN-US",i?tr("On","Ligado"):"PT-BR",i);
        inspect("setting option A",g.hit[0],true,true);inspect("setting option B",g.hit[1],true,true);
    }
}
static void icons(void){
    ui_rect_t a=body();const int heights[]={64,64,64,64};
    ui_rect_t rows[4];stack(a,4,heights,rows);
    for(int i=0;i<19;++i){
        ui_rect_t c[5];const int widths[]={0,0,0,0,0};
        columns(rows[i/5],5,widths,c);
        ui_icon_button(&ui,c[i%5],(ui_icon_t)i,i%2==1);inspect("icon",c[i%5],true,true);
    }
}
static void badges(void){
    ui_rect_t r[3];specimen_rows(3,64,r);
    for(int i=0;i<3;++i){
        ui_rect_t c[2];const int widths[]={0,0};columns(r[i],2,widths,c);
        ui_pill(&ui,c[0],tr("Pending","Pendente"),false,UI_TYPE_BODY);
        ui_pill(&ui,c[1],tr("Paid","Pago"),true,UI_TYPE_BODY);
        inspect("outlined pill",c[0],false,true);inspect("filled pill",c[1],false,true);
    }
}
typedef struct{const char *id,*family,*en,*pt;int kind,state;} Story;
static const Story stories[]={
 {"header-default","Header","Header","Cabeçalho",0,0},
 {"header-action","Header","Header with action","Cabeçalho com ação",0,1},
 {"header-long","Header","Long title","Título longo",0,2},
 {"typography","Foundation","Typography","Tipografia",1,0},
 {"buttons","Button","Buttons","Botões",2,0},
 {"buttons-long","Button","Long actions","Ações longas",2,1},
 {"buttons-compact","Button","Compact action heights","Ações compactas",2,2},
 {"fields","Field","Field states","Estados de campo",3,0},
 {"fields-stress","Field","Field stress cases","Casos extremos de campo",3,1},
 {"fields-money","Field","Money values","Valores monetários",3,2},
 {"fields-compact","Field","Compact field heights","Campos compactos",3,3},
 {"checkbox","Checkbox","Checkbox states","Estados de checkbox",4,0},
 {"checkbox-compact","Checkbox","Compact checkbox","Checkbox compacto",4,1},
 {"segments","Segment","Segmented control","Seletor segmentado",5,0},
 {"segments-long","Segment","Long segment labels","Opções longas",5,1},
 {"segments-compact","Segment","Compact transaction options","Opções compactas",5,2},
 {"rows","List row","List rows","Linhas de lista",6,0},
 {"rows-long","List row","Long list rows","Linhas longas",6,1},
 {"rows-compact","List row","Compact list rows","Linhas compactas",6,2},
 {"pagination-first","Pagination","First page","Primeira página",7,0},
 {"pagination-middle","Pagination","Middle page","Página intermediária",7,1},
 {"pagination-last","Pagination","Last page","Última página",7,2},
 {"empty-action","Empty state","Empty with action","Vazio com ação",8,1},
 {"empty-no-action","Empty state","Empty without action","Vazio sem ação",8,0},
 {"stepper","Stepper","Day stepper","Seletor de dias",9,0},
 {"editor-native","Editor","SolarOS editor","Editor SolarOS",10,0},
 {"editor-flux","Editor","Flux editor","Editor Flux",10,1},
 {"confirm","Confirmation","Confirmation","Confirmação",11,0},
 {"confirm-long","Confirmation","Long confirmation","Confirmação longa",11,1},
 {"settings","Settings","Settings section","Seção de configurações",12,0},
 {"icons","Icon","Icon set","Ícones",13,0},
 {"badges","Badge","Status pills","Indicadores",14,0}
};
static void write_pbm(const char *filename,int w,int h){
    char path[512];snprintf(path,sizeof(path),"%s/%s.pbm",directory,filename);
    FILE *f=fopen(path,"wb");if(!f)fail("open bitmap");
    fprintf(f,"P4\n%d %d\n",w,h);
    for(int i=0;i<flux_canvas_stride(w)*h;++i){
        uint8_t v=pixels[i],b=0;
        for(int j=0;j<8;++j)b|=((v>>j)&1)<<(7-j);
        fputc(b,f);
    }
    if(fclose(f))fail("write bitmap");
}
int main(int argc,char **argv){
    directory=argc>1?argv[1]:"build-host/gallery";
    mkdir(directory,0755);
    char path[512];snprintf(path,sizeof(path),"%s/manifest.jsonl",directory);
    manifest=fopen(path,"w");if(!manifest)fail("manifest");
    const int modes[][3]={{800,480,1},{400,240,2},{480,800,1},{240,400,2}};
    const char *names[]={"landscape-s1","landscape-s2","portrait-s1","portrait-s2"};
    for(unsigned i=0;i<sizeof(stories)/sizeof(stories[0]);++i)
      for(int lang=0;lang<2;++lang)
        for(int m=0;m<4;++m){
          const Story s=stories[i];const int w=modes[m][0],h=modes[m][1],scale=modes[m][2];
          const char *language=lang?"pt":"en";
          char file[128];snprintf(file,sizeof(file),"%s-%s-%s",s.id,language,names[m]);
          fprintf(stderr,"Gallery %s\n",file);
          flux_canvas_setup(&canvas,pixels,w,h);
          ui_init(&ui,&canvas,w*scale,h*scale,lang?FLUX_LANG_PT:FLUX_LANG_EN,lang?FLUX_CURRENCY_REAL:FLUX_CURRENCY_DOLLAR);
          ui_set_scale(&ui,scale);ui_clear(&ui);
          specimens=small_targets=incomplete_controls=0;min_target=10000;
          fprintf(manifest,"{\"id\":\"%s\",\"family\":\"%s\",\"title\":\"%s\",\"language\":\"%s\",\"mode\":\"%s\",\"width\":%d,\"height\":%d,\"scale\":%d,\"file\":\"%s.png\",\"boxes\":[",s.id,s.family,lang?s.pt:s.en,language,names[m],w,h,scale,file);
          if(s.kind!=0)ui_header(&ui,lang?s.pt:s.en,false,false);
          switch(s.kind){
          case 0:gallery_header(s.state);break;
          case 1:typography();break;
          case 2:buttons(s.state);break;
          case 3:fields(s.state);break;
          case 4:checkboxes(s.state);break;
          case 5:segments(s.state);break;
          case 6:row_case(s.state);break;
          case 7:pagination(s.state);break;
          case 8:empty(s.state);break;
          case 9:stepper();break;
          case 10:editor(s.state);break;
          case 11:confirmation(s.state);break;
          case 12:settings();break;
          case 13:icons();break;
          case 14:badges();break;
          default:fail("unknown story");
          }
          if(!ui.clay_layouts||ui.clay_fallbacks)fail("Clay layout failed");
          fprintf(manifest,"],\"clayLayouts\":%u,\"fallbacks\":%u,\"smallTargets\":%d,\"minTarget\":%d,\"incompleteControls\":%d}\n",
                  ui.clay_layouts,ui.clay_fallbacks,small_targets,min_target==10000?0:min_target,incomplete_controls);
          write_pbm(file,w,h);
        }
    if(fclose(manifest))fail("manifest close");
    printf("Gallery: %zu stories, %zu frames\n",sizeof(stories)/sizeof(stories[0]),8*sizeof(stories)/sizeof(stories[0]));
    return 0;
}

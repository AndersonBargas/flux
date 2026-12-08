#include "ui.h"

/* Component geometry is independent of app state. These trees are the single
 * source of child bounds; callers use the returned hit boxes, not a second
 * coordinate calculation. */
#define N(a) ((int)(sizeof(a)/sizeof((a)[0])))

static int minimum(int a,int b){return a<b?a:b;}

ui_font_t ui_fit_font(ui_t *ui,ui_rect_t rect,const char *text,
                      ui_font_t font,ui_weight_t weight)
{
    while(font>UI_TYPE_CAPTION &&
          (ui_font_height(ui,font,weight)>rect.h ||
           ui_text_width(ui,text,font,weight)>rect.w))
        font=(ui_font_t)(font-1);
    return font;
}

/* Try complete single-line or two-line labels at each face. Never split a
 * word or UTF-8 character; the fallback is explicitly marked incomplete. */
ui_control_text_t ui_measure_control_text(ui_t *ui,ui_rect_t area,const char *text,
                                         ui_font_t preferred,ui_weight_t weight)
{
    if(!text)text="";
    ui_control_text_t result={UI_TYPE_CAPTION,0,0,0,false};
    for(int f=preferred;f>=UI_TYPE_CAPTION;--f){
        const ui_font_t font=(ui_font_t)f;
        const int h=ui_font_height(ui,font,weight),w=ui_text_width(ui,text,font,weight);
        if(h>area.h)continue;
        result=(ui_control_text_t){font,minimum(w,area.w),h,0,w<=area.w};
        if(result.complete)return result;
        if(2*h+UI_LINE_GAP>area.h)continue;
        const int len=(int)flux_str_len(text);
        char line[192];int best=0,best_width=0,best_balance=100000;
        for(int i=1;i<len&&i<(int)sizeof(line);++i){
            if(text[i]!=' '||text[i+1]==0)continue;
            for(int j=0;j<i;++j)line[j]=text[j];line[i]=0;
            const int left=ui_text_width(ui,line,font,weight);
            const int right=ui_text_width(ui,text+i+1,font,weight);
            if(left>area.w||right>area.w)continue;
            const int balance=left>right?left-right:right-left;
            if(balance<best_balance){best=i;best_balance=balance;best_width=left>right?left:right;}
        }
        if(best)return (ui_control_text_t){font,best_width,2*h+UI_LINE_GAP,best,true};
    }
    return result;
}

bool ui_layout_button(ui_t *ui,ui_rect_t rect,const char *label,
                      ui_font_t font,ui_weight_t weight,bool icon,
                      ui_button_geometry_t *out)
{
    *out=(ui_button_geometry_t){0};
    const int side=minimum(rect.w,rect.h);
    const int pad=minimum(UI_SPACE_6,(side-1)/2);
    const int glyph=side-2*(side/5);
    const int py=minimum(UI_SPACE_2,pad);
    const ui_rect_t available=ui_rect(0,0,rect.w-2*pad,rect.h-2*py);
    /* Use the whole label leaf. A second measurement in an artificially
     * narrowed box can select a different wrap from the original. */
    (void)available; (void)label; (void)font; (void)weight;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.pad_x=icon?0:pad,.pad_y=icon?0:py,
         .center_x=true,.center_y=true},
        {.parent=0,.width=icon?glyph:0,
                   .height=icon?glyph:0}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,rect,nodes,N(nodes),b))return false;
    out->hit=b[0];
    if(icon)out->glyph=b[1];else out->label=b[1];
    return true;
}

bool ui_layout_field(ui_t *ui,ui_rect_t rect,const char *label,
                     const char *value,bool placeholder,bool active,
                     ui_field_geometry_t *out)
{
    *out=(ui_field_geometry_t){0};
    const bool has_label=label&&label[0];
    const ui_weight_t weight=placeholder?UI_REGULAR:UI_BOLD;
    const int rule=active?UI_RULE_STRONG:UI_RULE;
    const int label_h=has_label?ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR):0;
    int gap=has_label?UI_SPACE_6:0,rule_gap=UI_SPACE_8;
    const int pad=UI_SPACE_4;
    /* Preserve the value's type hierarchy before spending spare height on
     * whitespace. Reduce gaps first; only then reduce the face. */
    const int min_gap=has_label?UI_SPACE_2:0;
    ui_font_t font=ui_fit_font(ui,ui_rect(0,0,rect.w-2*pad,
                  rect.h-label_h-rule-min_gap-UI_SPACE_2),value,
                  placeholder?UI_TYPE_BODY:UI_TYPE_BODY_STRONG,weight);
    const int value_h=ui_font_height(ui,font,weight);
    if(rect.h<label_h+value_h+rule+gap+rule_gap){
        gap=min_gap;rule_gap=UI_SPACE_2;
    }
    const int group_h=label_h+value_h+gap;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=rule_gap},
        {.parent=0,.vertical=true,.pad_x=pad,.center_y=true},
        {.parent=1,.height=group_h,.vertical=true,.gap=gap},
        {.parent=2,.height=has_label?label_h:value_h},
        {.parent=0,.height=rule},
        {.parent=2,.height=value_h}
    };
    /* Keep the no-label variant a true single text leaf. */
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,rect,nodes,has_label?N(nodes):N(nodes)-1,b))return false;
    out->hit=b[0];out->rule=b[4];out->value_font=font;
    if(has_label){out->label=b[3];out->value=b[5];}else out->value=b[3];
    return true;
}

bool ui_layout_checkbox(ui_t *ui,ui_rect_t rect,ui_checkbox_geometry_t *out)
{
    *out=(ui_checkbox_geometry_t){0};
    const int side=minimum(30,rect.h);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.gap=UI_GAP,.center_y=true},
        {.parent=0,.width=side,.height=side,.pad_x=UI_SPACE_4,.pad_y=UI_SPACE_4},
        {.parent=1},
        {.parent=0}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,rect,nodes,N(nodes),b))return false;
    *out=(ui_checkbox_geometry_t){b[0],b[1],b[2],b[3]};
    return true;
}

bool ui_layout_segment(ui_t *ui,ui_rect_t rect,ui_segment_geometry_t *out)
{
    *out=(ui_segment_geometry_t){0};
    const ui_layout_node_t nodes[]={
        {.parent=-1},
        {.parent=0,.pad_x=UI_RULE,.pad_y=UI_RULE},
        {.parent=1,.pad_x=UI_SPACE_4,.pad_y=UI_SPACE_2},
        {.parent=2},
        {.parent=0,.pad_x=UI_RULE,.pad_y=UI_RULE},
        {.parent=4,.pad_x=UI_SPACE_4,.pad_y=UI_SPACE_2},
        {.parent=5}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,rect,nodes,N(nodes),b))return false;
    *out=(ui_segment_geometry_t){{b[1],b[4]},{b[2],b[5]},{b[3],b[6]}};
    return true;
}

bool ui_layout_pagination(ui_t *ui,ui_pagination_geometry_t *out)
{
    *out=(ui_pagination_geometry_t){0};
    const ui_rect_t area=ui_rect(UI_MARGIN,ui->height-UI_PAGE_FOOTER_H,
                                  ui->width-2*UI_MARGIN,UI_PAGE_FOOTER_H);
    const int button_w=area.w/4;
    const int page_h=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int range_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.gap=UI_SPACE_8,.center_y=true},
        {.parent=0,.width=button_w,.height=UI_TOUCH_PREFERRED},
        {.parent=0,.height=page_h+range_h+UI_SPACE_4,.vertical=true,.gap=UI_SPACE_4},
        {.parent=2,.height=page_h},
        {.parent=2,.height=range_h},
        {.parent=0,.width=button_w,.height=UI_TOUCH_PREFERRED}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,area,nodes,N(nodes),b))return false;
    *out=(ui_pagination_geometry_t){b[1],b[5],b[3],b[4]};
    return true;
}

bool ui_layout_row(ui_t *ui,ui_rect_t row,int metadata_rows,ui_rect_t *slots)
{
    if(metadata_rows<0||metadata_rows>4)return false;
    const int meta=ui_font_height(ui,UI_TYPE_CAPTION,UI_REGULAR);
    const int min_head=ui_font_height(ui,UI_TYPE_CAPTION,UI_BOLD);
    int gap=row.h>=meta*metadata_rows+48?UI_SPACE_6:UI_SPACE_4;
    while(gap>UI_SPACE_2 && row.h<min_head+meta*metadata_rows+UI_RULE+(metadata_rows+1)*gap)
        gap-=UI_SPACE_2;
    if(row.h<min_head+meta*metadata_rows+UI_RULE+(metadata_rows+1)*gap){
        ++ui->clay_fallbacks;
        return false;
    }
    ui_layout_node_t nodes[8]={
        {.parent=-1,.vertical=true,.gap=gap},
        {.parent=0,.vertical=true,.pad_x=UI_SPACE_12,.gap=gap},
        {.parent=0,.height=UI_RULE},
        {.parent=1}
    };
    for(int i=0;i<metadata_rows;++i)
        nodes[4+i]=(ui_layout_node_t){.parent=1,.height=meta};
    ui_rect_t b[8];
    if(!ui_component_layout(ui,row,nodes,4+metadata_rows,b))return false;
    for(int i=0;i<=metadata_rows;++i)slots[i]=b[3+i];
    slots[metadata_rows+1]=b[2];
    return true;
}

ui_rect_t ui_empty_state(ui_t *ui,ui_rect_t area,ui_icon_t icon,
                         const char *title,const char *hint,const char *cta)
{
    const bool action=cta&&cta[0];
    const int w=minimum(area.w,440);
    const ui_control_text_t title_fit=ui_measure_control_text(ui,ui_rect(0,0,w,72),title,UI_TYPE_TITLE,UI_BOLD);
    const int title_h=title_fit.height;
    const int pitch=ui_font_metrics(ui,UI_TYPE_CAPTION,UI_REGULAR).line_height;
    const ui_control_text_t hint_fit=ui_measure_control_text(ui,ui_rect(0,0,w,2*pitch),hint,UI_TYPE_CAPTION,UI_REGULAR);
    const int hint_h=(hint_fit.complete?(hint_fit.split?2:1):3)*pitch;
    const int action_h=ui->height>ui->width?UI_TOUCH_PREFERRED:UI_CONTROL_H;
    const int group_h=68+title_h+hint_h+2*UI_SPACE_12+
                     (action?UI_SPACE_12+action_h:0);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.center_x=true,.center_y=true},
        {.parent=0,.width=w,.height=group_h,.vertical=true,.gap=UI_SPACE_12,.center_x=true},
        {.parent=1,.width=68,.height=68},
        {.parent=1,.height=title_h},
        {.parent=1,.height=hint_h},
        {.parent=1,.width=minimum(w,320),.height=action_h}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,area,nodes,action?N(nodes):N(nodes)-1,b))
        return ui_rect(0,0,0,0);
    ui_icon_tile(ui,b[2],icon,false);
    ui_control_label(ui,b[3],title,title_fit.font,UI_BOLD,false);
    ui_text_wrap(ui,b[4],hint,UI_TYPE_CAPTION,UI_REGULAR,true);
    if(action){ui_button(ui,b[5],cta,UI_BTN_PRIMARY);return b[5];}
    return ui_rect(0,0,0,0);
}

bool ui_layout_header(ui_t *ui,bool back,bool action,ui_header_geometry_t *out)
{
    *out=(ui_header_geometry_t){0};
    ui_layout_node_t nodes[7]={
        {.parent=-1,.vertical=true,.pad_x=UI_MARGIN},
        {.parent=0,.gap=UI_GAP,.center_y=true},
        {.parent=0,.height=UI_RULE}
    };
    int count=3,bi=-1,gi=-1,ai=-1;
    if(back){
        bi=count++;
        nodes[bi]=(ui_layout_node_t){.parent=1,.width=UI_HEADER_BACK_W,
            .height=UI_HEADER_ACTION_SIZE,.center_x=true,.center_y=true};
        gi=count++;
        nodes[gi]=(ui_layout_node_t){.parent=bi,.width=UI_HEADER_GLYPH,.height=UI_HEADER_GLYPH};
    }
    const int ti=count++;
    nodes[ti]=(ui_layout_node_t){.parent=1};
    if(action){
        ai=count++;
        nodes[ai]=(ui_layout_node_t){.parent=1,.width=UI_HEADER_ACTION_SIZE,.height=UI_HEADER_ACTION_SIZE};
    }
    ui_rect_t b[7];
    if(!ui_component_layout(ui,ui_rect(0,0,ui->width,UI_HEADER_H),nodes,count,b))return false;
    if(back){out->back=b[bi];out->glyph=b[gi];}
    if(action)out->action=b[ai];
    out->title=b[ti];out->rule=b[2];
    return true;
}

bool ui_layout_stepper(ui_t *ui,ui_rect_t area,ui_stepper_geometry_t *out)
{
    *out=(ui_stepper_geometry_t){0};
    const ui_layout_node_t nodes[]={
        {.parent=-1,.gap=UI_GAP},
        {.parent=0,.width=UI_TOUCH_PREFERRED},
        {.parent=0,.vertical=true,.gap=UI_SPACE_6},
        {.parent=2},
        {.parent=2,.height=UI_RULE},
        {.parent=0,.width=UI_TOUCH_PREFERRED}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,area,nodes,N(nodes),b))return false;
    *out=(ui_stepper_geometry_t){b[1],b[5],b[3],b[4]};
    return true;
}

bool ui_layout_editor(ui_t *ui,ui_rect_t area,bool action,ui_editor_geometry_t *out)
{
    *out=(ui_editor_geometry_t){0};
    const int label_h=ui_font_height(ui,UI_TYPE_CAPTION,UI_BOLD);
    const int value_h=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int group_h=label_h+value_h+UI_SPACE_4;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_4},
        {.parent=0,.gap=UI_GAP,.center_y=true},
        {.parent=1,.height=group_h,.vertical=true,.gap=UI_SPACE_4},
        {.parent=2,.height=label_h},
        {.parent=2,.height=value_h},
        {.parent=0,.height=UI_RULE},
        {.parent=1,.width=140,.height=UI_HEADER_ACTION_SIZE}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,area,nodes,action?N(nodes):N(nodes)-1,b))return false;
    out->label=b[3];out->value=b[4];out->rule=b[5];
    if(action)out->action=b[6];
    return true;
}

bool ui_layout_confirmation(ui_t *ui,ui_rect_t card,const char *title,ui_dialog_geometry_t *out)
{
    *out=(ui_dialog_geometry_t){0};
    const ui_control_text_t measured=ui_measure_control_text(ui,ui_rect(0,0,card.w-2*UI_MARGIN,72),
                                                            title,UI_TYPE_TITLE,UI_BOLD);
    const ui_font_t font=measured.font;
    const int title_h=minimum(72,measured.height+ui_font_metrics(ui,font,UI_BOLD).descent);
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.pad_x=UI_MARGIN,.pad_y=UI_SPACE_16,.gap=UI_GAP},
        {.parent=0,.height=title_h},
        {.parent=0},
        {.parent=0,.height=ui->height>ui->width?72:64,.gap=UI_GAP},
        {.parent=3},
        {.parent=3}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,card,nodes,N(nodes),b))return false;
    *out=(ui_dialog_geometry_t){b[1],b[2],b[4],b[5],font};
    return true;
}

ui_segment_geometry_t ui_settings_section(ui_t *ui,ui_rect_t area,const char *title,
                                         const char *hint,const char *left,const char *right,int selected)
{
    const int title_h=ui_font_height(ui,UI_TYPE_BODY_STRONG,UI_BOLD);
    const int control_h=area.h>=152?UI_TOUCH_PREFERRED:area.h>140?UI_CONTROL_H:44;
    const ui_layout_node_t nodes[]={
        {.parent=-1,.vertical=true,.gap=UI_SPACE_4},
        {.parent=0,.height=title_h},
        {.parent=0},
        {.parent=0,.height=control_h},
        {.parent=0,.height=UI_RULE}
    };
    ui_rect_t b[N(nodes)];
    if(!ui_component_layout(ui,area,nodes,N(nodes),b))return (ui_segment_geometry_t){0};
    ui_label_box(ui,b[1],title,UI_TYPE_BODY_STRONG,UI_BOLD,false,false,false);
    ui_text_wrap(ui,b[2],hint,UI_TYPE_CAPTION,UI_REGULAR,false);
    const ui_segment_geometry_t g=ui_segment(ui,b[3],left,right,selected);
    ui_fill(ui,b[4]);
    return g;
}

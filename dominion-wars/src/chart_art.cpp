#include "chart.hpp"
#include <cairo.h>
#include <initializer_list>

namespace hud::chart {
namespace {
// Positions are in the original 800 x 600 chart. Put each path directly
// on the 9:5 display grid, including the fine half-pixel guides.
struct Point {double x,y;};
struct Stop {double t;unsigned ink;};
void ink(cairo_t *cr,unsigned c,double a=1){
    cairo_set_source_rgba(cr,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.,a);
}
void shade(cairo_t *cr,cairo_pattern_t *p,std::initializer_list<Stop> stops){
    for(auto [t,c]:stops)
        cairo_pattern_add_color_stop_rgb(p,t,(c>>16)/255.,((c>>8)&255)/255.,(c&255)/255.);
    cairo_set_source(cr,p);
    cairo_pattern_destroy(p);
}
void gradient(cairo_t *cr,Point a,Point b,std::initializer_list<Stop> stops){
    shade(cr,cairo_pattern_create_linear(a.x,a.y,b.x,b.y),stops);
}
void path(cairo_t *cr,std::initializer_list<Point> points){
    cairo_new_sub_path(cr);
    for(auto p:points)cairo_line_to(cr,p.x,p.y);
}
void polygon(cairo_t *cr,unsigned color,std::initializer_list<Point> points){
    ink(cr,color);path(cr,points);cairo_close_path(cr);cairo_fill(cr);
}
void dot(cairo_t *cr,double x,double y,double r,unsigned c){
    ink(cr,c);cairo_arc(cr,x,y,r,0,6.28318531);cairo_fill(cr);
}
void federation(cairo_t *cr){
    // The gold band passes behind both legs, with a slot on each side.
    gradient(cr,{0,527},{0,539},{{0,0xba601a},{.12,0xd3a84c},{.87,0xcda14a},{1,0x9d551c}});
    for(int i:{-1,1}){
        cairo_save(cr);
        cairo_translate(cr,161,527);cairo_scale(cr,i,1);
        cairo_move_to(cr,7.3,0);cairo_line_to(cr,13.1,0);
        cairo_curve_to(cr,16.6,0,18,6.6,18,9);
        cairo_curve_to(cr,18,11.2,16.2,12,14.4,12);
        cairo_line_to(cr,9.5,12);cairo_line_to(cr,8.9,7.6);
        cairo_line_to(cr,13.6,7.6);cairo_line_to(cr,13.1,5.2);
        cairo_line_to(cr,8.3,5.2);cairo_close_path(cr);
        cairo_restore(cr);
    }
    cairo_fill(cr);
    gradient(cr,{158,517},{166,546},{{0,0x797a79},{.17,0xbdb2bd},{.29,0xfffaff},
             {.44,0xe9e6f5},{.57,0xccc8e3},{.72,0xbdb2bd},{.88,0x9c999c},{1,0x84838a}});
    cairo_move_to(cr,148.3,552);
    cairo_curve_to(cr,150,539,154.5,525.5,160.8,516.6);
    cairo_curve_to(cr,166.2,523,169.7,538.1,170.6,550.8);
    cairo_curve_to(cr,168.4,547.8,164.7,542,162.1,542);
    cairo_curve_to(cr,159.4,542,152.5,549,148.3,552);
    cairo_fill(cr);
}
void cardassia(cairo_t *cr){
    ink(cr,0x418152);
    cairo_move_to(cr,108,459.6);
    cairo_curve_to(cr,109.7,453.9,114,451,117,449.9);
    cairo_curve_to(cr,117.5,442.8,126,442.8,126.4,449.9);
    cairo_curve_to(cr,131,451,134.5,455.5,135.3,459.6);
    cairo_curve_to(cr,131,462,127.6,464.6,125,468.7);
    cairo_line_to(cr,118.4,468.7);
    cairo_curve_to(cr,116.4,464.7,112.7,462.6,108,459.6);
    cairo_fill(cr);
    polygon(cr,0xd5d200,{{125,468.7},{127.3,461.3},{135.3,459.1},{135,460.1},{130,463.3},{125,469.5}});
    dot(cr,113.5,460.5,1.55,0xa5a477);dot(cr,113.5,460.5,.78,0x151722);
    for(double x:{119.4,123.8})dot(cr,x,449.6,.55,0x1d382c);
    polygon(cr,0x182326,{{120.1,450.6},{123.2,450.6},{122,451.9},{122.2,456},{121,456},{121.2,451.9}});
    gradient(cr,{116,0},{127,0},{{0,0x762d24},{.22,0xad3935},{.5,0x963126},{.78,0xac3431},{1,0x742c27}});
    cairo_move_to(cr,116,455.9);
    cairo_curve_to(cr,116,452.6,119.9,453.6,121.5,454.5);
    cairo_curve_to(cr,123.8,453.2,126.3,453.2,126.6,456.5);
    cairo_curve_to(cr,126.7,461,124.2,466.8,124,470);
    for(auto p:{Point{124,481.8},Point{125.6,482.7},Point{123.6,491.3},Point{122.1,483.6},
             Point{121.3,483.6},Point{119.6,491.2},Point{117.8,482.5},Point{119.5,481.9},Point{119.1,470}})cairo_line_to(cr,p.x,p.y);
    cairo_line_to(cr,116.3,460);cairo_line_to(cr,116,455.9);cairo_fill(cr);
    dot(cr,121.6,457.4,1.7,0x260e19);
    polygon(cr,0x541420,{{121,468},{122.6,468},{121.8,470.8}});
    polygon(cr,0x9e4954,{{121,472},{122.5,472},{121.8,477}});
}
void klingon(cairo_t *cr){
    dot(cr,693,453.6,12.45,0xd5d200);
    ink(cr,0x206573);cairo_move_to(cr,677,466.9);
    cairo_curve_to(cr,676,459.1,680.2,455,686.8,452.4);
    cairo_line_to(cr,692.3,461.2);cairo_curve_to(cr,686,460.3,681.3,461.8,677,466.9);
    cairo_fill(cr);
    ink(cr,0x203031);cairo_move_to(cr,693.4,461.4);cairo_line_to(cr,699.1,452.1);
    cairo_curve_to(cr,702.3,456.7,706,457.5,711.6,458.4);
    cairo_curve_to(cr,707.4,462.4,699.3,463.3,693.4,461.4);cairo_fill(cr);
    polygon(cr,0xff0008,{{692.7,422},{698.4,451.1},{693,459.8},{687.3,451.3}});
}
void dominion(cairo_t *cr){
    // The two tapered silver strokes cross behind the purple crescents.
    gradient(cr,{70,182},{122,215},{{0,0x252135},{.27,0x909199},{.46,0xc7c2cb},
              {.65,0xaaa8b8},{1,0x231e32}});
    path(cr,{{70,182.8},{101.7,195},{106.5,201},{95,196.7}});cairo_fill(cr);
    path(cr,{{86.6,202.3},{94.8,202.4},{121.5,215.2},{88.2,204.6}});cairo_fill(cr);
    path(cr,{{71,223.7},{96,195.8},{123,175.9},{99,198.2}});cairo_fill(cr);
    for(int i:{1,-1}){
        cairo_save(cr);cairo_translate(cr,97.4,199.1);cairo_scale(cr,i,i);
        shade(cr,cairo_pattern_create_radial(2,-5,2,2,-5,16),
            {{0,0xbdbce8},{.34,0xafa2ea},{.56,0x9364dc},{.8,0x7143c3},{1,0x52109c}});
        cairo_move_to(cr,-2.6,-13.2);
        cairo_curve_to(cr,13.3,-13.2,22,-5.8,15.2,4.4);
        cairo_line_to(cr,6.8,5.2);
        cairo_curve_to(cr,13.8,-4.6,6.9,-10.4,-2.6,-13.2);
        cairo_fill(cr);cairo_restore(cr);
    }
}
void crest(cairo_t *cr){
    // Retain the outer corona. The globe, highlights and spire are separate.
    dot(cr,69.7,71.1,34.1,0xf4f3ff);
    dot(cr,69.7,71.1,32.95,0x010105);
    cairo_save(cr);
    cairo_arc(cr,69.7,71.1,32.8,0,6.28318531);cairo_clip(cr);
    for(int side:{-1,1}){
        cairo_save(cr);cairo_translate(cr,69.7,71.1);cairo_scale(cr,29,side*13.);
        shade(cr,cairo_pattern_create_radial(0,2.3,0,0,2.3,1.42),
              {{0,0x7970a4},{.41,0x463d66},{.8,0x171425},{1,0x010105}});
        cairo_rectangle(cr,-2,0,4,3);cairo_fill(cr);cairo_restore(cr);
    }
    cairo_restore(cr);
    for(int i:{-1,1}){
        cairo_save(cr);cairo_translate(cr,69.8,51);cairo_scale(cr,i,1);
        gradient(cr,{4,0},{41,13},{{0,0x494361},{.27,0x211d37},{1,0x090914}});
        cairo_move_to(cr,4.7,.7);cairo_curve_to(cr,11,5,19,10.9,42,13.7);
        cairo_line_to(cr,8.5,13.7);cairo_curve_to(cr,12,9,12,8.4,4.7,3);
        cairo_close_path(cr);cairo_fill(cr);cairo_restore(cr);
    }
    shade(cr,cairo_pattern_create_radial(70,59,0,70,59,12),
          {{0,0xcac6ec},{.35,0x766da4},{.72,0x342f4e},{1,0x171529}});
    cairo_move_to(cr,69.6,50);cairo_line_to(cr,79,74.3);
    cairo_curve_to(cr,71,66.3,69,65.7,62,74);cairo_close_path(cr);cairo_fill(cr);
    gradient(cr,{67,0},{73,0},{{0,0x0a0911},{.45,0x39324e},{.75,0x211e33},{1,0x080710}});
    path(cr,{{66.8,73.1},{69.9,69.9},{73,73.1},{70.2,116.5}});cairo_fill(cr);
}
// The regional boundaries are translucent on the printed chart. Leave
// the stars and the original tint inside each region intact.
void regions(cairo_t *cr){
    cairo_set_line_width(cr,.86);
    ink(cr,0xa7bde0,.60);
    cairo_move_to(cr,301,191);
    cairo_curve_to(cr,310,181.8,321,196,327.7,209);
    cairo_curve_to(cr,342.7,239,346.7,262,321,285);
    cairo_curve_to(cr,291,311,295,272,304,249);
    cairo_curve_to(cr,312,226,290,201,301,191);
    cairo_close_path(cr);
    cairo_move_to(cr,568.6,236);
    cairo_curve_to(cr,569,226,602,204,613,209.5);
    cairo_curve_to(cr,636,217,629,251,601,252.3);
    cairo_curve_to(cr,580,254,567,249,568.6,236);
    cairo_close_path(cr);
    cairo_move_to(cr,442,402);
    cairo_curve_to(cr,443,390,458,389,466,397);
    cairo_curve_to(cr,483,412,473,427,459,425);
    cairo_curve_to(cr,450,424,440,413,442,402);
    cairo_close_path(cr);
    cairo_move_to(cr,417,456);
    cairo_curve_to(cr,419,438,450,433.5,454,451);
    cairo_curve_to(cr,460,467,414,474,417,456);
    cairo_close_path(cr);
    cairo_stroke(cr);
    ink(cr,0x8fa3c1,.59);
    cairo_move_to(cr,321,429);
    cairo_curve_to(cr,324,417,343,432,345,447);
    cairo_curve_to(cr,349,470,331,481,310,477);
    cairo_curve_to(cr,295,475,298,454,311,451);
    cairo_curve_to(cr,320,448,318,438,321,429);
    cairo_close_path(cr);
    cairo_move_to(cr,353,484);
    cairo_curve_to(cr,360,477,374,453,382,462);
    cairo_curve_to(cr,394,473,382,511,367,504);
    cairo_curve_to(cr,360,501,349,490,353,484);
    cairo_close_path(cr);cairo_stroke(cr);
}
void network(cairo_t *cr){
    cairo_set_line_join(cr,CAIRO_LINE_JOIN_ROUND);
    // Spokes fade into the galactic center, offset from the chart axis.
    auto radial=cairo_pattern_create_radial(435.5,325,0,435.5,325,162);
    for(auto [r,a]:{Point{0,0},Point{.13,.015},Point{.39,.38},Point{1,.54}})
        cairo_pattern_add_color_stop_rgba(radial,r,.30,.395,.47,a);
    cairo_set_source(cr,radial);cairo_pattern_destroy(radial);
    cairo_set_line_width(cr,.89);
    // The guides do not converge on one point. Keep the small offsets
    // where they disappear into the bright central cloud.
    struct Spoke {double elbow,y,tip;};
    constexpr Spoke guides[]={
        {389.5,179.5,416.5},{384.5,242.5,417.5},{379.5,289.5,418.5},
        {359.5,368.5,415.5},{387.5,407.5,412.5},{393.5,497.5,413.5},
        {462.5,179.5,409.5},{446.5,242.5,416.5},{456,289.5,411},
        {472.5,368.5,417.5},{444.5,407.5,421.5},{439.5,497.5,420.5},{436.5,576.5,418.5}
    };
    for(auto [elbow,y,tip]:guides)
        path(cr,{{elbow<418?55.:750.,y},{elbow,y},{tip,328.5}});
    path(cr,{{418.5,179},{418.5,573}});
    path(cr,{{0,328.5},{800,328.5}});
    cairo_stroke(cr);
    // Each perimeter terminal is a pointed ring with an inset aperture.
    for(int side:{-1,1}){
        for(double y:{179.,242.,289.,368.,407.6,498.,577.}){
            if(side==-1&&y==577)continue;
            double x=side==-1?35.6:y==179?765.6:769.;
            cairo_save(cr);cairo_translate(cr,x,y);cairo_scale(cr,-side,1);
            ink(cr,0x506c7d,.53);cairo_set_line_width(cr,.82);
            path(cr,{{-19.5,0},{-13,-3.6},{13,-3.6},{19.5,0},{13,3.6},{-13,3.6}});
            cairo_close_path(cr);
            path(cr,{{-11,-2.45},{12,-2.45}});path(cr,{{-11,2.45},{12,2.45}});
            cairo_new_sub_path(cr);cairo_scale(cr,1,.60);cairo_arc(cr,-7,0,4.7,0,6.28318531);
            cairo_stroke(cr);cairo_restore(cr);
        }
    }
    for(double y:{254.5,275.5,283.5,293.5,314.5,322.5,334.5,363.5}){
        ink(cr,0x998db9,.68);cairo_rectangle(cr,625.6,y-1.45,9.6,2.9);cairo_fill(cr);
    }
    for(int y:{578,587}){
        ink(cr,0x9383b2,.62);cairo_rectangle(cr,408.6,y,9.7,2.9);cairo_fill(cr);
    }
    ink(cr,0x85829e,.38);cairo_set_line_width(cr,.81);
    for(double x:{641.5,647.5,654.5,660.5,667.5,673.5})path(cr,{{x,273},{x,283}});
    for(double x:{385.5,391.5,399.5,405.5})path(cr,{{x,581},{x,591}});
    cairo_stroke(cr);
    // Two faint rails flank a dashed centerline between the mouths.
    cairo_set_line_width(cr,.65);ink(cr,0x786ba5,.29);
    path(cr,{{158.3,273.4},{318.2,468.4}});path(cr,{{166.6,267.4},{328.4,463}});
    cairo_stroke(cr);
    double dash[]={8,5};cairo_set_dash(cr,dash,2,0);
    ink(cr,0x8572b8,.46);cairo_set_line_width(cr,.88);
    path(cr,{{165,273.6},{320.7,462.8}});
    cairo_stroke(cr);cairo_set_dash(cr,nullptr,0,0);
    for(auto p:{Point{162.1,270.1},Point{323.5,466.6}}){
        cairo_save(cr);cairo_translate(cr,p.x,p.y);cairo_rotate(cr,-.65);
        cairo_scale(cr,p.x<200?5:6.3,p.x<200?3.3:4.6);
        cairo_new_sub_path(cr);cairo_arc(cr,0,0,1,0,6.28318531);cairo_restore(cr);
    }
    ink(cr,0x9c99d2,.65);cairo_set_line_width(cr,.95);cairo_stroke(cr);
}
void callouts(cairo_t *cr){
    cairo_set_line_width(cr,1.17);ink(cr,0x68859e,.72);
    path(cr,{{119,184.6},{229.3,184.6},{229.3,211.6},{120,211.6}});
    path(cr,{{229,199.5},{287,199.5},{315.4,212.6}});
    path(cr,{{139,454.8},{256,454.8},{256,480.5},{129,480.5}});
    path(cr,{{169,522.5},{277.5,522.5},{277.5,547},{175,547}});
    path(cr,{{684,438.5},{514.4,438.5},{514.4,462.6},{673,462.6}});
    path(cr,{{454,432.5},{459.4,432.5},{459.4,469},{454,469}});
    cairo_stroke(cr);
    ink(cr,0x455f76,.79);cairo_set_line_width(cr,1.9);
    path(cr,{{260,232},{306.5,232}});path(cr,{{550,236},{569,236}});
    path(cr,{{256,468},{300,468}});path(cr,{{279,534},{366,534},{366,505}});
    path(cr,{{459,450},{514,450}});cairo_stroke(cr);
    ink(cr,0x8caec9,.79);cairo_set_line_width(cr,1.19);
    path(cr,{{319,347.6},{342,347.6},{342,443.6},{333.3,447.6}});
    path(cr,{{249,432},{325,432},{325,441}});
    path(cr,{{365,440},{355.5,440},{336.2,461.8}});
    path(cr,{{311,509.5},{324.5,509.5},{324.5,470}});
    path(cr,{{319,562},{390.4,562},{390.4,511},{374.3,490.7}});
    path(cr,{{469,484},{454,484},{436.6,458.3}});
    path(cr,{{479,378.5},{469,378.5},{459.4,400}});
    path(cr,{{501,420.5},{487,420.5},{474,415.5}});
    cairo_stroke(cr);
    ink(cr,0xb6d3ec,.68);cairo_set_line_width(cr,1.45);
    path(cr,{{503,308},{467,308},{441,318}});cairo_stroke(cr);
    ink(cr,0x46475b,.75);cairo_set_line_width(cr,.78);
    cairo_rectangle(cr,277.4,554.6,40.2,15.9);cairo_stroke(cr);
    dot(cr,315.4,212.6,3.5,0xbab7bf);dot(cr,459.4,400,3.22,0xc5c2c5);
    dot(cr,436.6,458.3,4.1,0xbdb2bd);dot(cr,374.3,490.7,3.25,0xa19c93);
    dot(cr,336.2,461.8,3.08,0xb6aebb);dot(cr,333.3,447.6,3.14,0xaaa1a9);
    polygon(cr,0xada7a1,{{321,441.8},{325,440},{330.5,437},{329,441.5},{325.7,446},{323,444}});
}
}
catalog::Image decorations(){
    catalog::Image out{1440,1080,std::vector<uint32_t>(1440*1080)};
    auto s=cairo_image_surface_create_for_data(reinterpret_cast<unsigned char*>(out.pixels.data()),
                                                CAIRO_FORMAT_ARGB32,out.w,out.h,4*out.w);
    auto cr=cairo_create(s);cairo_scale(cr,1.8,1.8);
    regions(cr);network(cr);callouts(cr);
    crest(cr);dominion(cr);cardassia(cr);klingon(cr);federation(cr);
    bool ok=cairo_status(cr)==CAIRO_STATUS_SUCCESS;
    cairo_destroy(cr);cairo_surface_destroy(s);catalog::require(ok);
    return out;
}
}

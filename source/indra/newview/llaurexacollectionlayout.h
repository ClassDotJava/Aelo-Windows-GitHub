/** Collection layout coordinates. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <vector>
#include <string>
namespace AurexaCollection {
struct Box { const char* name; const char* parent; int left,top,width,height; unsigned follows; };
inline std::vector<Box> layout(int width,int height,bool form=false,bool bulk=false) {
std::vector<Box> boxes = {
{"sidebar","root",12,38,168,630,13},
{"heading","root",196,42,398,30,7},
{"auto_sort","root",602,42,126,30,6},
{"undo_sort","root",736,42,70,30,6},
{"subtitle","root",196,75,650,18,5},
{"search","root",196,84,428,30,7},
{"refresh_collection","root",634,84,78,30,6},
{"collection_layout","root",722,84,84,30,6},
{"category_filter","root",196,126,184,28,5},
{"sort_label","root",392,132,34,18,5},
{"sort_order","root",430,126,110,28,5},
{"sort_direction","root",548,126,30,28,5},
{"inventory_view","root",590,126,128,28,6},
{"selection_mode","root",728,126,118,28,6},
{"folder_back","root",196,166,32,28,5},
{"folder_up","root",236,166,32,28,5},
{"clear_folder","root",276,166,50,28,5},
{"folder_path","root",336,173,358,18,7},
{"new_folder_toggle","root",706,166,100,28,6},
{"new_folder_form","root",196,204,610,40,7},
{"gallery_scroll","root",196,204,610,408,15},
{"empty","root",220,260,560,64,7},
{"bulk_tools","root",196,550,610,62,11},
{"status","root",196,618,610,18,11},
{"previous","root",196,642,34,26,9},
{"next","root",238,642,34,26,9},
{"page_count","root",282,647,168,18,9},
{"metadata_status","root",462,647,344,18,11},
{"preview_tab","root",824,42,134,30,6},
{"organize_tab","root",966,42,134,30,6},
{"details","root",824,84,276,528,6},
{"brand","sidebar",14,12,140,20,5},
{"brand_sub","sidebar",14,36,140,30,5},
{"nav_inventory","sidebar",10,70,148,28,5},
{"nav_wearing","sidebar",10,100,148,28,5},
{"nav_favorites","sidebar",10,130,148,28,5},
{"nav_sorting","sidebar",10,160,148,28,5},
{"nav_outfits","sidebar",10,190,148,28,5},
{"categories_label","sidebar",14,230,140,20,5},
{"category_clothing","sidebar",10,260,148,24,5},
{"category_jewelry","sidebar",10,286,148,24,5},
{"category_hair","sidebar",10,312,148,24,5},
{"category_shoes","sidebar",10,338,148,24,5},
{"category_accessories","sidebar",10,364,148,24,5},
{"category_huds","sidebar",10,390,148,24,5},
{"category_animations","sidebar",10,416,148,24,5},
{"wear_drop","sidebar",10,452,148,32,5},
{"classic_inventory","sidebar",10,544,148,28,9},
{"theme_settings","sidebar",10,580,72,28,9},
{"nav_settings","sidebar",88,580,70,28,9},
{"reduce_motion","sidebar",10,674,148,24,5},
{"folder_title","new_folder_form",8,5,440,30,7},
{"new_folder","new_folder_form",458,5,104,30,6},
{"cancel_folder","new_folder_form",570,5,32,30,6},
{"selection_count","bulk_tools",10,8,110,18,5},
{"select_page","bulk_tools",128,4,94,24,5},
{"select_all","bulk_tools",230,4,104,24,5},
{"clear_selection","bulk_tools",342,4,68,24,5},
{"bulk_explain","bulk_tools",422,8,218,18,5},
{"bulk_category","bulk_tools",10,32,160,26,5},
{"apply_category","bulk_tools",178,32,62,26,5},
{"accept_suggestions","bulk_tools",248,32,170,26,5},
{"undo","bulk_tools",426,32,214,26,5},
{"detail_empty","details",16,94,244,86,5},
{"detail_content","details",0,0,276,528,5},
{"detail_name","detail_content",16,16,244,40,5},
{"detail_category","detail_content",16,64,244,18,5},
{"detail_label","detail_content",0,0,1,1,5},
{"preview_group","detail_content",0,90,276,430,5},
{"organize_group","detail_content",0,90,276,430,5},
{"detail_placeholder","preview_group",50,0,176,176,5},
{"detail_thumbnail","preview_group",50,0,176,176,5},
{"object_preview","preview_group",32,0,212,176,5},
{"thumbnail_note","preview_group",16,184,244,44,5},
{"edit_preview","preview_group",16,238,244,28,5},
{"inspect_worn","preview_group",16,274,244,28,5},
{"wear","preview_group",16,318,244,32,5},
{"favorite","preview_group",16,358,244,28,5},
{"manage_outfit","preview_group",16,394,244,28,5},
{"detail_symbol","detail_placeholder",52,42,72,72,5},
{"category_label","organize_group",16,0,244,18,5},
{"item_category","organize_group",16,24,244,30,5},
{"category_explain","organize_group",16,64,244,36,5},
{"tags_label","organize_group",16,114,244,18,5},
{"tags","organize_group",16,138,180,28,5},
{"save_tags","organize_group",204,138,56,28,5},
{"location_label","organize_group",16,186,244,18,5},
{"folder_name","organize_group",16,210,244,38,5},
{"show_folder","organize_group",16,258,244,28,5},
{"folder_rule","organize_group",16,300,244,28,5},
{"folder_category_note","organize_group",16,300,244,38,5},
{"properties","organize_group",16,356,116,28,5},
{"find_original","organize_group",144,356,116,28,5},
{"organize_help","organize_group",16,394,244,32,5},
};
for (auto& b:boxes) {
 int dx=0,dy=0;
 if (std::string(b.parent)=="root") {dx=width-1120;dy=height-680;}
 else if (std::string(b.parent)=="sidebar") dy=height-680;
 else if (std::string(b.parent)=="new_folder_form" || std::string(b.parent)=="bulk_tools") dx=width-1120;
 if (b.follows&2) {if(b.follows&1)b.width+=dx;else b.left+=dx;}
 if (b.follows&8) {if(b.follows&4)b.height+=dy;else b.top+=dy;}
}
const int center=width-510, cat=center-406;
auto place=[&](const char* name,int left,int top,int w,int h) {
 for(auto& b:boxes) if(std::string(b.name)==name) {b.left=left;b.top=top;b.width=w;b.height=h;return;}
};
place("category_filter",196,126,cat,28);
place("sort_label",204+cat,132,30,18);
place("sort_order",242+cat,126,94,28);
place("sort_direction",344+cat,126,28,28);
place("inventory_view",380+cat,126,110,28);
place("selection_mode",498+cat,126,104,28);
// Separate search, filters and folder navigation into three clear rows.
for(auto& b:boxes) {
 const std::string name=b.name;
 if(std::string(b.parent)=="root" && b.top>=84 && b.top<=204 && name!="details") b.top+=24;
 if(name=="details") { b.top=108; }
 if(name=="subtitle") { b.top=78; b.width=center; }
 if(std::string(b.parent)=="sidebar" && name.rfind("category_",0)==0 && name!="categories_label") {
  const int row=(b.top-260)/26; b.top=260+row*30; b.height=28;
 }
 if(name=="wear_drop")b.top=484;
 if(name=="reduce_motion")b.top=520;
}
const int top=form?276:228;
place("gallery_scroll",196,top,center,height-top-68-(bulk?70:0));
const int bulkcat=center-416;
place("bulk_category",10,32,bulkcat,26);
place("apply_category",18+bulkcat,32,56,26);
place("accept_suggestions",82+bulkcat,32,144,26);
place("undo",234+bulkcat,32,172,26);
return boxes;
}
}

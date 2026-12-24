/** Pixel Blush: authored integer-pixel chrome and tool sprites. LGPL-2.1-only. */
#pragma once
#include "llaeloicons.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace AeloPixelBlush
{
inline bool active = false;
inline bool animateContent = false;
inline std::uint32_t contentSeed(std::string_view name)
{
    std::uint32_t value=2166136261u;
    for(unsigned char c:name){value^=c;value*=16777619u;}return value;
}
inline int contentHop(double seconds,std::uint32_t seed,bool motion,int amplitude=3)
{
    if(!motion||amplitude<=0)return 0;
    const double phase=std::fmod(std::max(0.,seconds)+double(seed%7u)*.11,3.);
    const double bounce=phase<.46?std::sin(phase/.46*3.141592653589793):
        phase<.80?.48*std::sin((phase-.46)/.34*3.141592653589793):0.;
    return int(std::lround(bounce*double(amplitude)));
}
inline bool hoppingIcon(AeloIcons::Icon id)
{
    using I=AeloIcons::Icon;
    return id!=I::None&&id!=I::Close&&id!=I::Minimize&&id!=I::Restore&&id!=I::Dock&&id!=I::Undock&&id!=I::Help;
}
// Same order as the native premium surface vocabulary. No GPU/texture dependency.
enum class Surface { Button, Hover, Pressed, Selected, Dock, VerticalDock, Compass, Window, Panel, Chat,
    Close, Minimize, Utility, UtilityHover, UtilityPressed, UtilitySelected, Field, FieldFocused, TopBar };
using Color = std::uint32_t;
inline constexpr Color ink=0x54223D, edge=0x9B5174, pink=0xF7B3CB, shade=0xD77FA6,
    cream=0xFFF6EF, white=0xFFFDF8, lavender=0xCCB7EA, cherry=0xA92D63, leaf=0x587C66, screen=0xE1E9C9;
struct Rect { int x,y,w,h; Color color; };

// A small indexed drawing board, authored independently of the normal vector icons.
struct Sprite
{
    static constexpr int side=20;
    std::array<Color,side*side> pixels{};
    void dot(int x,int y,Color c=ink) { if(x>=0&&x<side&&y>=0&&y<side)pixels[std::size_t(y*side+x)]=c; }
    void box(int x,int y,int w,int h,Color c=ink)
    { for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)dot(xx,yy,c); }
    void line(int x,int y,int xx,int yy,Color c=ink)
    {
        const int dx=std::abs(xx-x),sx=x<xx?1:-1,dy=-std::abs(yy-y),sy=y<yy?1:-1;
        int error=dx+dy;
        for(;;){dot(x,y,c);if(x==xx&&y==yy)break;const int twice=2*error;
            if(twice>=dy){error+=dy;x+=sx;}if(twice<=dx){error+=dx;y+=sy;}}
    }
    void frame(int x,int y,int w,int h,Color c=ink)
    {box(x+1,y,w-2,1,c);box(x+1,y+h-1,w-2,1,c);box(x,y+1,1,h-2,c);box(x+w-1,y+1,1,h-2,c);}
    void circle(int x,int y,int r,Color c=ink)
    {for(int yy=-r;yy<=r;++yy)for(int xx=-r;xx<=r;++xx)if(xx*xx+yy*yy<=r*r)dot(x+xx,y+yy,c);}
    void heart(int x,int y,Color c=cherry)
    {box(x+1,y,2,1,c);box(x+4,y,2,1,c);box(x,y+1,7,2,c);box(x+1,y+3,5,1,c);box(x+2,y+4,3,1,c);dot(x+3,y+5,c);}
};
inline Sprite icon(AeloIcons::Icon id)
{
    Sprite p;
    using I=AeloIcons::Icon;
    const auto person=[&](int x,int y){p.box(x+2,y,3,3);p.box(x+1,y+3,5,1);p.box(x,y+5,7,5);p.box(x+1,y+6,5,3,pink);};
    const auto camera=[&]{p.box(7,4,6,2);p.frame(2,6,16,11);p.box(3,7,14,9,pink);p.circle(10,11,4);p.circle(10,11,2,cream);p.dot(15,8,white);};
    const auto page=[&]{p.box(5,2,10,16);p.box(6,3,8,14,cream);p.box(7,6,6,1,shade);p.box(7,9,5,1,shade);p.box(7,12,6,1,shade);};
    const auto folder=[&](bool open){p.box(2,5,7,3);p.box(3,6,5,1,pink);p.box(2,8,16,9);p.box(3,9,14,7,cream);
        if(open){p.box(4,10,15,5,pink);p.box(3,15,15,2,pink);}else{p.box(3,10,14,1,pink);p.heart(7,11,shade);}};
    const auto monitor=[&]{p.frame(2,3,16,12);p.box(3,4,14,10,lavender);p.box(9,15,2,2);p.box(6,17,8,1);};
    const auto arrow=[&](int dx,int dy){p.line(10-dx*6,10-dy*6,10+dx*6,10+dy*6);p.line(10+dx*6,10+dy*6,10+dx*2-dy*4,10+dy*2+dx*4);p.line(10+dx*6,10+dy*6,10+dx*2+dy*4,10+dy*2-dx*4);};
    switch(id)
    {
    case I::None: case I::Count: break;
    case I::Search:p.circle(8,8,6);p.circle(8,8,4,cream);p.box(12,12,2,2,shade);p.line(14,14,17,17);p.line(15,14,18,17);break;
    case I::Folder:folder(false);break;
    case I::FolderOpen:folder(true);break;
    case I::People:person(3,3);person(11,5);break;
    case I::Groups:person(1,6);person(12,6);person(7,1);break;
    case I::FriendsOnly:person(2,4);p.heart(11,11);break;
    case I::BlockList:person(2,4);p.circle(14,13,5,cherry);p.circle(14,13,3,cream);p.line(12,11,16,15,cherry);p.line(12,12,15,15,cherry);break;
    case I::Map:p.line(2,5,7,2);p.line(7,2,12,5);p.line(12,5,17,2);p.line(2,5,2,17);p.line(7,2,7,14);p.line(12,5,12,17);p.line(17,2,17,14);p.line(2,17,7,14);p.line(7,14,12,17);p.line(12,17,17,14);break;
    case I::Minimap:p.circle(10,10,8);p.circle(10,10,6,screen);p.line(10,4,6,14,cherry);p.line(6,14,14,10,cherry);p.line(14,10,10,4,cherry);break;
    case I::Apps:for(int y:{3,11})for(int x:{3,11}){p.frame(x,y,6,6);p.box(x+1,y+1,4,4,(x==y)?pink:lavender);}break;
    case I::Photo:camera();break;
    case I::Panorama:camera();p.box(1,9,2,5,lavender);p.box(17,9,2,5,lavender);p.line(0,10,0,13);p.line(19,10,19,13);break;
    case I::Outfit:p.line(7,3,2,6);p.line(2,6,4,10);p.line(4,10,6,9);p.line(6,9,6,17);p.line(6,17,14,17);p.line(14,17,14,9);p.line(14,9,16,10);p.line(16,10,18,6);p.line(18,6,13,3);p.line(7,3,9,5);p.line(9,5,11,5);p.line(11,5,13,3);p.heart(7,8,shade);break;
    case I::Sky:p.circle(10,10,4,cherry);p.circle(10,10,2,pink);for(int d:{-1,1}){p.box(9,10+d*7,2,2);p.box(10+d*7,9,2,2);p.line(10+d*5,4,10+d*4,5);p.line(10+d*5,16,10+d*4,15);}break;
    case I::Weather:p.circle(8,7,4,lavender);p.circle(12,8,4,lavender);p.box(3,8,14,4,lavender);p.line(5,14,4,16,cherry);p.line(10,14,9,17,cherry);p.line(15,14,14,16,cherry);break;
    case I::Chat:p.frame(2,3,16,12);p.box(3,4,14,10,cream);p.line(5,14,5,18);p.line(5,18,9,14);p.heart(6,6);break;
    case I::Voice:p.frame(7,2,6,11);p.box(8,3,4,9,pink);p.line(4,8,4,12);p.line(4,12,7,15);p.line(7,15,13,15);p.line(13,15,16,12);p.line(16,12,16,8);p.box(9,15,2,3);p.box(6,18,8,1);break;
    case I::Palette:p.circle(10,10,8);p.circle(10,10,6,cream);p.circle(6,7,2,pink);p.circle(12,5,2,lavender);p.circle(14,10,2,leaf);p.circle(8,14,2,cherry);p.box(13,13,6,6,0);break;
    case I::Animation:case I::Play:p.line(6,3,16,10);p.line(16,10,6,17);p.line(6,17,6,3);p.line(8,6,8,14,shade);break;
    case I::Pose:case I::Skeleton:case I::BodyMotion:p.circle(10,3,2);p.line(10,6,10,12);p.line(10,8,3,6);p.line(10,8,17,id==I::Pose?3:6);p.line(10,12,5,18);p.line(10,12,15,18);if(id==I::Skeleton){p.box(7,9,7,1,shade);p.box(8,11,5,1,shade);}if(id==I::BodyMotion){p.line(2,12,2,15,cherry);p.line(17,11,18,14,cherry);}break;
    case I::Flycam:case I::CameraMotion:case I::SmartCamera:camera();p.box(0,0,20,3,0);p.line(4,2,15,2,cherry);p.line(15,2,13,0,cherry);if(id==I::SmartCamera)p.heart(6,9);if(id==I::Flycam)p.box(1,17,18,1,shade);break;
    case I::Build:p.line(3,7,10,3);p.line(10,3,17,7);p.line(17,7,10,11);p.line(10,11,3,7);p.line(3,7,3,14);p.line(17,7,17,14);p.line(3,14,10,18);p.line(10,18,17,14);p.line(10,11,10,18);break;
    case I::Move:arrow(1,0);arrow(0,1);break;
    case I::View:p.line(1,10,6,5);p.line(6,5,13,5);p.line(13,5,18,10);p.line(18,10,13,15);p.line(13,15,6,15);p.line(6,15,1,10);p.circle(10,10,3,cherry);p.dot(9,9,white);break;
    case I::Sliders:case I::Settings:for(int x:{4,10,16})p.line(x,3,x,17);p.box(2,5,5,3,pink);p.box(8,12,5,3,lavender);p.box(14,7,5,3,cherry);if(id==I::Settings){p.frame(1,1,18,18);}break;
    case I::Roleplay:p.frame(3,3,14,14);p.box(4,4,12,12,pink);p.circle(7,7,1);p.circle(12,12,1);p.circle(12,7,1);p.circle(7,12,1);break;
    case I::Speaker:case I::Muted:p.box(3,8,4,5);p.line(7,8,12,3);p.line(12,3,12,17);p.line(12,17,7,12);if(id==I::Muted){p.line(15,7,19,12,cherry);p.line(19,7,15,12,cherry);}else{p.line(15,6,17,8,shade);p.line(17,8,17,12,shade);p.line(17,12,15,14,shade);}break;
    case I::Bell:p.circle(10,6,5);p.box(5,6,11,8,pink);p.line(5,6,5,13);p.line(15,6,15,13);p.box(3,14,14,2);p.box(9,17,3,1,cherry);break;
    case I::Performance:case I::Activity:case I::Flow:p.line(1,11,5,11);p.line(5,11,8,4);p.line(8,4,11,16);p.line(11,16,14,8);p.line(14,8,16,11);p.line(16,11,19,11);if(id==I::Flow)p.dot(18,6,cherry);if(id==I::Performance)p.box(3,18,14,1,shade);break;
    case I::Clock:p.circle(10,10,8);p.circle(10,10,6,cream);p.line(10,5,10,10);p.line(10,10,14,12,cherry);break;
    case I::Moon:p.circle(10,10,8,lavender);p.circle(14,7,7,0);p.dot(5,8,white);p.box(3,11,2,2,white);break;
    case I::Profile:person(6,3);p.frame(1,1,18,18,shade);break;
    case I::Home:p.line(2,9,10,2);p.line(10,2,18,9);p.frame(4,9,12,9);p.box(8,12,4,6,pink);break;
    case I::Back:arrow(-1,0);break;
    case I::Forward:arrow(1,0);break;
    case I::Menu:for(int y:{4,9,14}){p.box(3,y,14,2);p.dot(3,y,pink);}break;
    case I::Close:p.line(5,5,15,15);p.line(15,5,5,15);break;
    case I::Minimize:p.box(4,14,12,2);break;
    case I::Restore:p.frame(6,3,11,11,shade);p.box(6,12,3,3,0);p.frame(3,7,11,11);break;
    case I::Dock:case I::Undock:p.frame(2,3,16,14);p.box(3,12,14,4,lavender);p.line(10,4,10,11,cherry);p.line(7,id==I::Dock?8:7,10,id==I::Dock?11:4,cherry);p.line(13,id==I::Dock?8:7,10,id==I::Dock?11:4,cherry);break;
    case I::Help:p.circle(10,10,8,lavender);p.box(7,5,6,1);p.dot(6,6);p.line(13,6,13,8);p.line(13,8,10,10);p.dot(10,11);p.dot(10,14);break;
    case I::Pin:p.box(7,2,7,2,cherry);p.line(8,4,7,9);p.line(13,4,14,9);p.box(5,10,12,2);p.line(10,12,10,18);break;
    case I::Star:case I::Sparkles:p.line(10,2,12,7);p.line(12,7,18,8);p.line(18,8,14,12);p.line(14,12,15,18);p.line(15,18,10,15);p.line(10,15,5,18);p.line(5,18,6,12);p.line(6,12,2,8);p.line(2,8,8,7);p.line(8,7,10,2);if(id==I::Sparkles){p.box(1,1,3,1,cherry);p.box(2,0,1,3,cherry);}break;
    case I::Upload:case I::Download:case I::BulkUpload:arrow(0,id==I::Download?1:-1);p.box(3,17,14,1,shade);if(id==I::BulkUpload){p.line(3,4,3,12,shade);p.line(16,4,16,12,shade);}break;
    case I::Image:case I::Background:p.frame(2,3,16,14);p.box(3,4,14,12,lavender);p.circle(6,7,2,cream);p.line(3,15,9,9);p.line(9,9,15,15);p.line(12,12,15,9);p.line(15,9,17,11);if(id==I::Background)p.dot(15,5,white);break;
    case I::Document:page();break;
    case I::Script:page();p.box(6,4,8,12,cream);p.line(8,7,6,10,cherry);p.line(6,10,8,13,cherry);p.line(12,7,14,10,cherry);p.line(14,10,12,13,cherry);break;
    case I::Mesh:p.line(2,10,10,2);p.line(10,2,18,10);p.line(18,10,10,18);p.line(10,18,2,10);p.line(2,10,18,10,shade);p.line(10,2,6,10,shade);p.line(6,10,10,18,shade);p.line(10,2,14,10,shade);p.line(14,10,10,18,shade);break;
    case I::Material:p.frame(2,2,16,16);for(int y=3;y<17;y+=4)for(int x=3;x<17;x+=4)p.box(x,y,3,3,((x+y)/4)%2?pink:lavender);break;
    case I::Music:p.line(7,4,7,14);p.line(7,4,15,2);p.line(15,2,15,12);p.circle(5,15,3,cherry);p.circle(13,13,3,cherry);break;
    case I::Pause:p.box(5,3,4,14);p.box(12,3,4,14);p.box(6,4,1,12,pink);p.box(13,4,1,12,pink);break;
    case I::Shop:case I::Store:p.frame(3,8,14,10);p.box(2,4,16,4,cherry);for(int x=3;x<18;x+=4)p.box(x,4,2,4,cream);p.box(6,11,4,7,pink);p.box(12,11,3,3,lavender);if(id==I::Store)p.heart(7,0);break;
    case I::Package:p.frame(3,6,14,12);p.box(4,7,12,10,pink);p.box(9,6,2,12,cherry);p.line(3,6,8,2);p.line(8,2,16,4);p.line(16,4,16,6);p.box(5,11,3,2,cream);break;
    case I::Sort:p.line(5,3,5,17);p.line(2,14,5,17);p.line(8,14,5,17);p.box(11,4,7,1);p.box(11,9,5,1);p.box(11,14,3,1);break;
    case I::Shoe:p.line(3,3,8,3);p.line(8,3,8,10);p.line(8,10,16,12);p.line(16,12,18,16);p.line(18,16,2,16);p.line(2,16,3,3);p.box(3,14,13,1,pink);p.dot(10,11,cherry);break;
    case I::Shield:p.line(3,3,10,1);p.line(10,1,17,3);p.line(17,3,16,12);p.line(16,12,10,18);p.line(10,18,4,12);p.line(4,12,3,3);p.heart(7,6);break;
    case I::Land:p.line(2,16,7,4);p.line(7,4,12,12);p.line(12,12,15,7);p.line(15,7,18,16);p.line(18,16,2,16);p.line(5,8,9,8,shade);break;
    case I::Discover:p.circle(10,10,8);p.circle(10,10,6,cream);p.line(13,5,6,13,cherry);p.line(6,13,11,11,cherry);p.line(11,11,13,5,cherry);break;
    case I::Nearby:p.circle(10,7,5,cherry);p.circle(10,7,2,cream);p.line(6,11,10,18);p.line(10,18,14,11);break;
    case I::Cinema:p.frame(2,4,16,13);for(int x:{4,9,14}){p.box(x,5,2,2,pink);p.box(x,14,2,2,pink);}p.line(8,8,12,10);p.line(12,10,8,12);p.line(8,12,8,8);break;
    case I::Labels:p.line(2,8,8,2);p.line(8,2,17,11);p.line(17,11,11,17);p.line(11,17,2,8);p.dot(7,6,cherry);p.dot(7,7,cherry);break;
    case I::Layout:case I::Spaces:p.frame(2,2,16,16);p.line(2,7,17,7);p.line(8,8,8,17);p.box(3,3,14,3,pink);if(id==I::Spaces){p.box(10,10,6,6,lavender);p.box(11,11,6,6,cream);}break;
    case I::SwitchAccount:person(1,3);p.line(12,4,18,4,cherry);p.line(18,4,16,2,cherry);p.line(18,4,16,6,cherry);p.line(18,14,12,14,cherry);p.line(12,14,14,12,cherry);p.line(12,14,14,16,cherry);break;
    case I::Shape:p.circle(10,3,2);p.line(8,6,6,9);p.line(6,9,8,12);p.line(8,12,6,18);p.line(12,6,14,9);p.line(14,9,12,12);p.line(12,12,14,18);p.line(6,18,14,18);p.box(8,9,4,1,shade);break;
    case I::Creator:p.line(3,15,14,3);p.line(14,3,17,6);p.line(17,6,6,17);p.line(6,17,2,18);p.line(2,18,3,15);p.line(5,13,8,16,shade);break;
    case I::LivePreview:monitor();p.circle(10,9,4);p.circle(10,9,2,pink);p.dot(17,2,cherry);break;
    case I::Placement:p.frame(2,13,16,5,shade);p.line(10,2,10,12);p.line(6,8,10,12);p.line(14,8,10,12);p.dot(4,15,cherry);p.dot(15,15,cherry);break;
    case I::Lookbook:page();p.box(6,4,8,12,pink);p.heart(6,7);p.line(16,4,17,17,shade);break;
    case I::Stickers:p.frame(3,2,14,16);p.box(4,3,12,14,pink);p.heart(6,6);p.box(13,14,4,4,cream);p.line(13,14,16,14);p.line(13,14,13,17);break;
    case I::Calendar:p.frame(2,4,16,14);p.box(3,5,14,4,pink);p.box(5,2,2,4);p.box(13,2,2,4);for(int y:{11,14})for(int x:{5,9,13})p.box(x,y,2,2,cherry);break;
    case I::ColorLab:p.frame(3,3,6,13);p.box(4,4,4,11,pink);p.frame(11,5,6,11);p.box(12,6,4,9,lavender);p.box(4,1,4,2);p.box(12,3,4,2);break;
    case I::PhotoSession:camera();p.circle(16,3,2,cherry);p.circle(3,3,2,cherry);break;
    case I::Gesture:p.line(7,17,3,10);p.line(3,10,5,9);p.line(5,9,7,12);p.line(7,12,7,3);p.line(7,3,9,3);p.line(9,3,9,9);p.line(9,9,11,4);p.line(11,4,13,5);p.line(13,5,12,11);p.line(12,11,16,8);p.line(16,8,17,10);p.line(17,10,14,17);p.line(14,17,7,17);break;
    case I::Web:p.circle(10,10,8);p.line(2,10,18,10);p.line(4,5,16,5,shade);p.line(4,15,16,15,shade);p.line(9,2,6,10);p.line(6,10,9,18);p.line(11,2,14,10);p.line(14,10,11,18);break;
    case I::Report:p.line(10,2,1,17,cherry);p.line(1,17,19,17,cherry);p.line(19,17,10,2,cherry);p.box(9,7,2,5);p.box(9,14,2,1);break;
    case I::Necklace:p.line(3,2,4,6);p.line(4,6,7,10);p.line(7,10,10,11);p.line(10,11,13,10);p.line(13,10,15,6);p.line(15,6,16,2);p.dot(4,4,shade);p.dot(5,8,shade);p.dot(14,8,shade);p.dot(15,4,shade);p.heart(7,12);p.dot(8,13,pink);break;
    case I::Renderer:monitor();p.line(7,7,10,5);p.line(10,5,13,7);p.line(13,7,10,12);p.line(10,12,7,7);break;
    }
    return p;
}
inline const Sprite& tool(AeloIcons::Icon id)
{
    static const auto atlas=[] {std::array<Sprite,static_cast<std::size_t>(AeloIcons::Icon::Count)> sprites{};
        for(std::size_t i=1;i<sprites.size();++i)sprites[i]=icon(static_cast<AeloIcons::Icon>(i));return sprites;}();
    const auto index=static_cast<std::size_t>(id);return atlas[index<atlas.size()?index:0];
}
template<class Emit> void sprite(const Sprite& p,int x,int y,int scale,Emit emit)
{
    for(int yy=0;yy<Sprite::side;++yy)for(int xx=0;xx<Sprite::side;){const auto c=p.pixels[std::size_t(yy*Sprite::side+xx)];
        int end=xx+1;while(end<Sprite::side&&p.pixels[std::size_t(yy*Sprite::side+end)]==c)++end;
        if(c)emit(Rect{x+xx*scale,y+yy*scale,(end-xx)*scale,scale,c});xx=end;}
}
inline Sprite bow()
{
    Sprite p;p.line(2,5,9,9,edge);p.line(9,9,2,13,edge);p.line(2,13,2,5,edge);
    p.line(17,5,10,9,edge);p.line(10,9,17,13,edge);p.line(17,13,17,5,edge);
    for(int y=7;y<12;++y){p.box(3,y,3,1,pink);p.box(14,y,3,1,pink);}
    p.box(8,8,4,4,cherry);p.box(9,8,2,2,pink);p.line(8,12,5,17,shade);p.line(11,12,14,17,shade);return p;
}
inline Sprite berry()
{
    Sprite p;p.box(5,6,10,7,cherry);p.box(6,13,8,2,cherry);p.box(7,15,6,1,cherry);p.box(8,16,4,1,cherry);
    p.line(5,4,10,7,leaf);p.line(10,7,15,4,leaf);p.box(9,2,2,5,leaf);
    for(int y:{8,11,14})for(int x:{7,11})p.dot(x+(y==11?1:0),y,cream);p.box(5,7,1,4,pink);return p;
}
inline Sprite bunny(bool blink)
{
    Sprite p;p.box(4,2,3,8,edge);p.box(12,1,3,9,edge);p.box(5,3,1,6,pink);p.box(13,2,1,7,pink);
    p.frame(2,8,16,11,edge);p.box(3,9,14,9,cream);p.box(5,7,9,3,cream);p.box(4,15,3,2,pink);p.box(13,15,3,2,pink);
    p.box(6,12,blink?3:1,1,ink);p.box(12,12,blink?3:1,1,ink);if(!blink){p.dot(6,13);p.dot(12,13);}p.dot(10,15,shade);p.box(8,17,4,1,edge);return p;
}
inline Sprite device(int frame)
{
    Sprite p;p.frame(1,1,18,18,edge);p.box(2,2,16,16,pink);p.frame(3,3,14,10,edge);p.box(4,4,12,8,screen);
    p.box(6,6,2,2,leaf);p.box(12,6,2,2,leaf);p.line(8,10,11,10,leaf);
    if(frame==1){p.box(6,6,2,2,screen);p.box(6,7,3,1,leaf);}if(frame==2){p.heart(6,5,shade);}
    p.box(5,14,2,4,edge);p.box(4,15,4,2,edge);p.dot(13,15,cherry);p.dot(16,14,cherry);return p;
}
template<class Emit> void stepped(int x,int y,int w,int h,Color color,Emit emit,int cut=3)
{
    if(w<=0||h<=0)return;cut=std::min({cut,w/4,h/4});
    emit(Rect{x+cut,y,w-cut*2,h,color});emit(Rect{x,y+cut,w,h-cut*2,color});
    if(cut>1){emit(Rect{x+1,y+1,w-2,h-2,color});}
}
// Emits integer rectangles only; repeating lace is bounded by the actual rim length.
template<class Emit> void surface(Surface role,int w,int h,double seconds,bool motion,Emit emit)
{
    if(w<2||h<2)return;
    const bool dock=role==Surface::Dock,rail=role==Surface::VerticalDock,header=role==Surface::TopBar;
    const bool window=role==Surface::Window||role==Surface::Chat;
    const bool panel=role==Surface::Panel;
    const bool focused=role==Surface::Selected||role==Surface::UtilitySelected||role==Surface::FieldFocused;
    const bool pressed=role==Surface::Pressed||role==Surface::UtilityPressed;
    const bool hover=role==Surface::Hover||role==Surface::UtilityHover;
    const int tick=motion?int(std::fmod(std::max(0.,seconds),12.)*8.):0;
    const auto stamp=[&](const Sprite& art,int x,int y,int s){sprite(art,x,y,s,emit);};
    const auto lace=[&](int x,int y,int length,bool vertical){for(int i=3;i<length-3;i+=8){
        emit(Rect{x+(vertical?0:i),y+(vertical?i:0),3,3,cream});
        emit(Rect{x+(vertical?1:i+1),y+(vertical?i+1:1),1,1,pink});}};
    if(role==Surface::Compass)
    {
        // Open ribbon silhouette with side subjects and an unobstructed reading lane.
        stepped(12,4,w-24,h-8,pink,emit,4);stepped(15,7,w-30,h-14,cream,emit,3);
        lace(16,3,w-32,false);lace(16,h-6,w-32,false);
        const int s=std::max(1,std::min(2,h/26));stamp(bow(),0,(h-20*s)/2,s);
        stamp(berry(),w-20*s,(h-20*s)/2+(motion&&tick%24>17?1:0),s);return;
    }
    const int out=window?5:header?4:0;
    if(!panel)stepped(-out,2-out,w+out*2,h+out*2,shade,emit,5);
    stepped(-out,-out,w+out*2,h+out*2,edge,emit,5);
    stepped(1-out,1-out,w-2+out*2,h-2+out*2,white,emit,4);
    const Color face=window||panel||role==Surface::Field||role==Surface::FieldFocused?cream:
        pressed?0xEBA0C0:focused?0xF7B3CB:hover?0xFFE0ED:cream;
    stepped(3-out,3-out,w-6+out*2,h-6+out*2,face,emit,3);
    if(!window&&!panel&&!dock&&!rail&&!header&&w>12&&h>12)
    {
        // Reference keycaps: a cream face in a raised, layered pink bezel.
        stepped(2,2,w-4,h-4,pink,emit,4);
        stepped(4,4,w-8,h-8,face,emit,3);
        emit(Rect{6,3,w-12,1,white});emit(Rect{w-4,6,1,h-12,shade});
    }
    if(panel)return;
    // One quiet lower bevel, never a texture or a moving label.
    if(w>8&&h>9)emit(Rect{5,h-4,w-10,1,pressed?edge:shade});
    if(window)
    {
        lace(0,-3,w,false);lace(0,h,w,false);
        // The rim stays outside content, including bottom-row action buttons.
        if(motion&&tick%16<3)emit(Rect{w-22,-4,3,1,white});return;
    }
    if(header)
    {
        lace(0,-3,w,false);lace(0,h,w,false);
        // Ornaments live on the outer rim, clear of location/search/balance controls.
        if(w>300){stamp(bow(),12,-18,2);stamp(berry(),w-48,h-18,2);}
    }
    if(dock||rail)
    {
        const int s=std::max(1,std::min(3,(dock?h:w)/24));
        if(dock){lace(5,2,w-10,false);lace(5,h-5,w-10,false);
            if(w>=40*s+20){stamp(device(tick/16%3),5,(h-20*s)/2,s);stamp(bunny(tick%40>=37),w-20*s-5,(h-20*s)/2,s);}}
        else{lace(2,5,h-10,true);lace(w-5,5,h-10,true);
            // Use the cap space reserved by the native rail layout, just as on the dock.
            if(h>=40*s+20){stamp(device(tick/16%3),(w-20*s)/2,5,s);
                stamp(bunny(tick%40>=37),(w-20*s)/2,h-20*s-5,s);}}
    }
    if(focused&&w>12&&h>12){emit(Rect{6,5,w-12,1,cherry});emit(Rect{6,h-6,w-12,1,cherry});
        emit(Rect{5,6,1,h-12,cherry});emit(Rect{w-6,6,1,h-12,cherry});}
    if((dock||rail||header)&&motion&&tick%16<3){const int x=std::clamp(12+(tick/16*29)%std::max(1,w-24),3,w-5);
        emit(Rect{x,1,3,1,white});emit(Rect{x+1,0,1,3,white});}
}
}

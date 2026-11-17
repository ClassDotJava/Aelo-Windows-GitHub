/** Contact Sheet premium theme. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llui.h"
#include "llrender2dutils.h"
#include <cmath>

namespace AeloContactSheet
{
inline LLColor4 ink() { return LLColor4(.09f,.08f,.08f,1.f); }
inline LLColor4 accent() { return LLColor4(.68f,.10f,.13f,1.f); }
inline LLColor4 surface(bool raised=false)
{
    return raised ? LLColor4(.94f,.91f,.86f,1.f) : LLColor4(.98f,.96f,.92f,1.f);
}

inline void frame(const LLRect& box,F32 alpha)
{
    gl_rect_2d(box,ink()%(alpha*.28f),false);
    const S32 mark=llmin(11,llmin(box.getWidth(),box.getHeight())/4);
    if(mark<3) return;
    const auto red=accent()%alpha;
    const S32 left=box.mLeft+2,right=box.mRight-2,top=box.mTop-2,bottom=box.mBottom+2;
    gl_line_2d(left,top,left+mark,top,red);
    gl_line_2d(left,top,left,top-mark,red);
    gl_line_2d(right,bottom,right-mark,bottom,red);
    gl_line_2d(right,bottom,right,bottom+mark,red);
}

inline void pane(const LLRect& box,F32 alpha,bool card)
{
    gl_rect_2d(box,surface(card)%alpha);
    frame(box,alpha);
    if(!card&&box.getWidth()>160&&box.getHeight()>56)
        gl_line_2d(box.mLeft+16,box.mTop-7,box.mRight-16,box.mTop-7,ink()%(alpha*.16f));
}

inline void button(const LLRect& box,F32 alpha,bool selected,bool pressed,F32 hover,bool dock)
{
    LLRect tile=box;
    tile.stretch(-2);
    if(tile.getWidth()<4||tile.getHeight()<4) return;
    const auto paper=pressed ? LLColor4(.86f,.81f,.74f,1.f) : surface(dock||selected||hover>.15f);
    gl_rect_2d(tile,paper%alpha);
    gl_rect_2d(tile,ink()%(alpha*.52f),false);
    if(!selected&&!pressed) return;
    const auto red=accent()%alpha;
    if(!dock)
    {
        gl_line_2d(tile.mLeft+3,tile.mBottom+2,tile.mRight-3,tile.mBottom+2,red);
        return;
    }
    const F32 x=.5f*F32(tile.mLeft+tile.mRight),y=.5f*F32(tile.mTop+tile.mBottom);
    const F32 radius=.46f*F32(llmin(tile.getWidth(),tile.getHeight()));
    for(S32 i=0;i<24;++i)
    {
        const F32 a=.12f+F32(i)*.25f,b=a+.25f;
        gl_line_2d(ll_round(x+radius*std::cos(a)),ll_round(y+radius*std::sin(a)),
                   ll_round(x+radius*std::cos(b)),ll_round(y+radius*std::sin(b)),red);
    }
}

inline void component(const std::string& part,const LLRect& box,F32 alpha)
{
    if(part=="Frame") { frame(box,alpha); return; }
    if(part!="Cradle") { button(box,alpha,false,false,0.f,part=="Tile"); return; }
    gl_rect_2d(box,ink()%alpha);
    const auto holes=surface()%(alpha*.72f);
    if(box.getWidth()>=box.getHeight())
    {
        for(S32 x=box.mLeft+5;x+4<box.mRight;x+=10)
        {
            gl_rect_2d(x,box.mTop-1,x+4,box.mTop-3,holes);
            gl_rect_2d(x,box.mBottom+3,x+4,box.mBottom+1,holes);
        }
    }
    else
    {
        for(S32 y=box.mBottom+5;y+4<box.mTop;y+=10)
        {
            gl_rect_2d(box.mLeft+1,y+4,box.mLeft+3,y,holes);
            gl_rect_2d(box.mRight-3,y+4,box.mRight-1,y,holes);
        }
    }
}

inline void proofMark(const LLRect& box,F32 age,bool motion,F32 alpha)
{
    const S32 span=llmin(38,box.getWidth()-16);
    if(span<5||box.getHeight()<16) return;
    const F32 progress=motion?llclamp(age*3.f,0.f,1.f):1.f;
    const S32 left=box.mLeft+8,y=box.mBottom+3;
    gl_line_2d(left,y,left+ll_round(F32(span)*progress),y,accent()%alpha);
}
}

// SPDX-License-Identifier: LGPL-2.1-only
// Everything the resident draws: strokes on a canvas of 264 by 132, the three
// spray shortcuts, the ready-made words and signs, and how they are printed.
namespace Graffiti
{
// Pens keep the order they were saved in: Lime, Pink, Cyan, Orange, Lilac, Ivory.
const LLColor4 colors[]={rgb(0xc8ff1a),rgb(0xff2e93),rgb(0x19d3ea),rgb(0xff7a1a),rgb(0xa86bff),rgb(0xfff3d6)};
// The marker's six: what it writes with, and the colour beside it.
constexpr S32 palette[][2]={{0,1},{2,4},{3,1},{1,2},{4,0},{5,3}};
struct Point { S32 x,y; };
struct Stroke { S32 pen;std::vector<Point> points; };
using Sketch=std::vector<Stroke>;
constexpr S32 limit=480;

// The cards and the drawing lesson use exactly the same stencil paths.
inline const Sketch& stencil(S32 shape)
{
    static const Sketch signs[]={
        {{0,{{129,12},{165,15},{190,33},{204,61},{198,88},{175,109},{137,120},
            {98,116},{69,99},{58,71},{64,46},{86,25},{118,12},{148,14}}}},
        {{1,{{46,30},{203,16},{75,73},{212,60},{98,118}}}},
        {{2,{{42,65},{81,104},{106,117},{124,87},{158,55},{218,14}}}}
    };
    return signs[shape];
}

// Chisel-tip letter paths. Stamps and hand-drawn strokes use one editable
// format, so a word can be combined with freehand marks and undone in pieces.
inline const Sketch& wordmark(S32 index)
{
    static const Sketch words[]={
        {{0,{{20,40},{48,28},{25,96},{81,80}}}, // L
         {1,{{101,32},{80,43},{67,76},{75,91},{95,83},{118,47},{115,31},{97,36}}},
         {2,{{126,37},{140,82},{186,19}}},
         {0,{{242,16},{197,26},{176,77},{223,61}}},
         {1,{{181,53},{221,39}}},
         {2,{{15,116},{118,94},{95,109},{230,81},{216,97},{250,73}}}},
        {{2,{{22,101},{87,25},{74,96}}},
         {0,{{19,80},{105,56}}},
         {1,{{94,89},{129,23},{172,16},{156,42},{117,53},{155,84}}},
         {2,{{169,35},{246,14},{233,27}}},
         {0,{{214,21},{179,77}}},
         {1,{{39,113},{206,78},{190,95},{241,70}}}},
        {{1,{{40,31},{80,63},{132,16},{80,63},{56,106}}},
         {2,{{168,31},{131,42},{114,72},{123,87},{163,76},{191,39},{183,23},{158,32}}},
         {0,{{213,57},{243,14},{219,28}}},{0,{{201,76}}},
         {1,{{103,110},{228,84},{214,100}}}}
    };
    return words[index];
}
// Crown, bolt and heart.
inline const Stroke& stamp(S32 index)
{
    static const Sketch signs={
        {0,{{54,100},{36,30},{93,70},{132,17},{167,70},{226,32},{205,99},{54,100},{67,113},{192,111}}},
        {0,{{142,13},{72,73},{120,71},{92,117},{192,55},{139,58},{172,15},{142,13}}},
        {0,{{131,114},{94,91},{65,63},{61,39},{75,23},{100,20},{130,43},{158,18},{189,24},{199,47},{190,65},{155,98},{131,114}}}
    };
    return signs[index];
}

// Every path in four coats: white edge, black line, colour, and a wet shine.
// progress reveals it by distance, not by sample: a long straight line made
// with one movement takes as long as many small ones. nozzle gets the place
// the can has reached.
inline void printInk(F32 cx,F32 cy,F32 wide,const Sketch& strokes,F32 progress=1.f,LLVector2* nozzle=nullptr,F32 alpha=1.f)
{
    if(wide<4.f || strokes.empty() || progress<=0.f)return;
    const F32 scale=wide/264.f,x0=cx-132.f*scale,y0=cy+66.f*scale;
    const bool reveal=progress<1.f;
    F32 total=0.f;
    if(reveal)for(const auto& path:strokes)
    {
        total+=7.f;
        for(size_t j=1;j<path.points.size();++j)
            total+=std::hypot(F32(path.points[j].x-path.points[j-1].x),F32(path.points[j].y-path.points[j-1].y));
    }
    const Wet wet;
    for(S32 pass=0;pass<4;++pass)
    {
        if(pass==3 && scale<.4f)break;
        F32 left=total*progress*scale;
        const F32 size=scale*(pass==0?10.5f:pass==1?8.f:pass==2?5.2f:1.2f),rise=pass==3?1.9f*scale:0.f;
        for(const auto& path:strokes)
        {
            const auto color=(pass==0?milk:pass==1?black:pass==2?colors[path.pen]:mix(colors[path.pen],milk,.7f))%alpha;
            F32 ax=0.f,ay=0.f;
            bool first=true;
            for(const auto& p:path.points)
            {
                if(reveal && left<=0.f)break;
                F32 bx=x0+p.x*scale-rise,by=y0-p.y*scale+rise;
                if(reveal)
                {
                    const F32 dist=first?7.f*scale:std::hypot(bx-ax,by-ay);
                    if(!first && left<dist){bx=ax+(bx-ax)*left/dist;by=ay+(by-ay)*left/dist;}
                    left-=dist;
                }
                wet.stretch(first?bx:ax,first?by:ay,bx,by,size,color);
                ax=bx;ay=by;first=false;
            }
            if(nozzle && pass==2 && !first)nozzle->set(ax,ay);
            if(reveal && left<=0.f)break;
        }
    }
}
inline void printInk(const LLRect& r,const Sketch& strokes,F32 progress=1.f,LLVector2* nozzle=nullptr,F32 alpha=1.f)
{
    printInk(.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop),llmin(F32(r.getWidth()),2.f*r.getHeight()),strokes,progress,nozzle,alpha);
}
}

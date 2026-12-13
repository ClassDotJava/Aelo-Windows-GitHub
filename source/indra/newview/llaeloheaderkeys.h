/** Live Halo controls fitted to the painted Place card. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloreferenceheader.h"
#include "llrptopbarpolicy.h"

namespace AeloHeaderKeys
{
using AeloReferenceHeader::Rect;
using AeloReferenceHeader::Theme;
using AeloReferenceHeader::Role;

struct Layout
{
    std::array<Rect,3> cards{};
    RPTopBarPolicy::KeyStrip keys{};
    Rect controls{}, mount{}, search{}, location{};
    bool inlaid = false;
};

// Measurements in the original, unscaled card. The older paper and metal
// headers have raised rims well inside the nominal search controls.
inline void prepareArtwork(Theme& design)
{
    const std::string_view id=design.id;
    auto& account=design.cards[0];
    auto& place=design.cards[1];
    auto& field=place.wells.search;
    if (id=="pixel_blush")
    {
        account.wells.primary.right=201; // stop before the printed heart
        account.cutLeft=130;
        account.cutRight=428;
        account.fixed={{{205,343}}};
        account.trimPeriod=42;
        // One scallop on either side of the bow, with the marker underneath.
        place.cutLeft=184;
        place.cutRight=388;
        place.fixed={{{223,346}}};
        place.trimPeriod=42;
        place.wells.primary={189,49,433,90};
        place.wells.compass={98,90,462,132};
    }
    else if (id=="contact_sheet")
    {
        field.top=73; field.bottom=107;
        place.cutLeft=415; place.cutRight=517;
        place.trimPeriod=20;
    }
    else if (id=="sample_room")
    {
        field.top=68; field.bottom=104;
    }
    else if (id=="night_service")
    {
        field.top=73; field.bottom=109;
        place.cutLeft=402; place.cutRight=544; // left of the second brass lamp
        place.trimPeriod=36;
        account.cutLeft=276; // the matching lamp over the name
        design.cards[2].cutLeft=221;
    }
    else if (id=="velvet_hour")
    {
        place.cutLeft=398; place.cutRight=561;
        place.trimPeriod=23;
        account.fixed={{{319,387}}}; // wallet and divider
    }
    else if (id=="gothic_eclipse")
    {
        account.crest={55,78,121,8};
        place.crest={362,399,435,4};
    }
    else if (id=="velvet_senpai") place.crest={355,423,485,5};
    else if (id=="glasshouse") place.crest={360,390,418,4};
    else if (id=="sakura_daydream") place.crest={718,754,779,4};
}

// Work on a private copy of the atlas measurements. Neither the original
// artwork nor the layout used by Orbit, the theme picker or other HUDs changes.
inline Layout fit(Theme& design, int width, int height, int percent, bool roleplay)
{
    using namespace AeloReferenceHeader;
    Layout out;
    prepareArtwork(design);
    const std::string_view id=design.id;
    auto& cards=out.cards;
    cards=haloCards(design,width,height,float(percent)/100.f);
    auto& middle=cards[1];
    // A branch joins Sakura's fan to the bell. Static Hearts joins both
    // neighbours with chains. Seat those painted edges against one another
    // after all width changes, keeping the outside of the group stationary.
    const auto finish=[&]() {
        const auto target=haloFootprint(width,height,float(percent)/100.f);
        const auto place=paintedBounds(design,1,middle);
        for (int pass=0;pass<3;++pass)
        {
            const auto account=paintedBounds(design,0,cards[0]);
            const auto alerts=paintedBounds(design,2,cards[2]);
            cards[0].left+=target.left-account.left;
            cards[2].right+=target.right-alerts.right;
            if (id=="static_hearts") cards[0].right+=place.left-account.right;
            if (id=="sakura_daydream" || id=="static_hearts") cards[2].left+=place.right-alerts.left;
        }
        return out;
    };
    const int center=(middle.left+middle.right)/2;
    const int key=std::clamp(int(std::lround(.28*percent)),28,36);
    const auto row=RPTopBarPolicy::keyStrip(center,(cards[0].left+cards[0].right)/2,
        (cards[2].left+cards[2].right)/2,key,roleplay);

    const auto inlay=[&](int x,int y,const RPTopBarPolicy::KeyStrip& keys) {
        out.keys=keys;
        out.keys.moveTo(x);
        out.controls={x,y,x+keys.width,y+key};
        out.mount=out.controls;
        out.inlaid=true;
    };
    const auto absolute=[&](Rect r) {
        return Rect{middle.left+r.left,middle.top+r.top,middle.left+r.right,middle.top+r.bottom};
    };
    if (id=="ink_mischief" && !roleplay)
    {
        // The postcard has a clear band of sky between the title and the
        // waterline. Never run across the sun, the compass or the printed lens.
        const auto wells=layout(design,Role::Place,middle.width(),middle.height());
        const auto sky=absolute(wells.primary);
        const int horizon=middle.top+middle.height()*75/100;
        const int top=sky.top-4;
        const int bottom=horizon-key;
        const bool compact=sky.width()<row.width+8;
        const auto tools=RPTopBarPolicy::keyStrip(center,0,width,key,false,compact);
        if (bottom-top>=17 && tools.width+8<=sky.width())
        {
            out.search=absolute(wells.search);
            out.location={sky.left,top,sky.right,bottom};
            inlay((sky.left+sky.right-tools.width)/2,bottom,tools);
            return finish();
        }
    }
    if (id=="pixel_blush" && !roleplay)
    {
        // Share the handheld's upper line with the place name. The strawberry
        // ends, pin, bow, lower compass and printed alert keys remain rigid.
        const auto tools=RPTopBarPolicy::keyStrip(center,0,width,key,false,true);
        const int available=layout(design,Role::Place,middle.width(),middle.height()).primary.width();
        // Use spare space between the five printed icons first. Preserve the
        // portrait's name line whenever the place and controls already fit.
        const int extra=std::max(0,tools.width+122-available);
        const int right=std::min(extra,cards[2].width()/6);
        const int left=std::min(extra-right,cards[0].width()/6);
        const auto field=layout(design,Role::Place,middle.width()+left+right,middle.height()).primary;
        if (field.width()>=tools.width+90 && field.height()>=key-6)
        {
            cards[0].right-=left;
            middle.left-=left;
            middle.right+=right;
            cards[2].left+=right;
            out.location=absolute(field);
            out.location.right-=tools.width+6;
            inlay(out.location.right+6,out.location.bottom-key,tools);
            return finish();
        }
    }

    // Keep the magnifier as the search button and expand only the unprinted
    // middle of the inlay. Use a shorter clock and a signal icon before
    // allowing any significant distortion of the compass or the end caps.
    auto plate=design.cards[1];
    const auto field=plate.wells.search;
    const int line=int(std::lround(double(field.height())*middle.height()/plate.atlas.height()));
    // The postcard has a printed lens, and the handheld has a compass in
    // place of a search field. Never stretch those into a text box.
    if (field.width()>=160 && line>=17 && !roleplay)
    {
        plate.cutLeft=std::max(plate.cutLeft,field.left+24);
        plate.cutRight=std::min(plate.cutRight,field.right-24);
        // Preserve the crown and its animated glint above Crimson Court.
        if (id=="crimson_court") plate.cutLeft=plate.gleamX+2*plate.gleamRadius;
        const double sides=double(plate.atlas.width()-field.width())*middle.height()/plate.atlas.height();
        for (const bool compact:{false,true})
        {
            const auto full=RPTopBarPolicy::keyStrip(center,0,width,key,false,compact);
            const int fromLeft=cards[0].width()*(compact?24:20)/100;
            const int fromRight=cards[2].width()*(compact?23:20)/100;
            const int inset=compact?4:6;
            // Preserve the painted search caption on larger Koi Garden cards,
            // only spending excess width from the blank areas of the end cards.
            const int minimum=full.width+key+4+2*inset;
            const bool caption=id==koiGarden && minimum+52+sides<=middle.width()+fromLeft+fromRight;
            const int required=minimum+(caption?52:0);
            if (plate.cutRight<=plate.cutLeft || required+.92*sides>middle.width()+fromLeft+fromRight) continue;
            plate.fieldSpan=required;
            const int extra=std::clamp(required+int(std::ceil(sides))-middle.width(),0,fromLeft+fromRight);
            const int left=std::clamp(extra/2,std::max(0,extra-fromRight),std::min(extra,fromLeft));
            const int right=extra-left;
            const auto mapping=axis(plate,middle.width()+extra,middle.height());
            const int x=middle.left-left+int(std::lround(mapping.position(float(field.left))));
            const int end=middle.left-left+int(std::lround(mapping.position(float(field.right))));
            if (end-x>=required)
            {
                design.cards[1]=plate;
                cards[0].right-=left;
                middle.left-=left;
                middle.right+=right;
                cards[2].left+=right;
                const auto wells=layout(design,Role::Place,middle.width(),middle.height());
                out.location=absolute(wells.primary);
                const auto well=wells.search;
                const int cy=middle.top+(well.top+well.bottom)/2;
                const int split=end-full.width-inset;
                out.search={x+inset,middle.top+well.top,split-4,middle.top+well.bottom};
                inlay(split,cy-key/2,full);
                return finish();
            }
        }
    }
    // In narrow layouts and Roleplay, tuck a second row beneath the painted
    // edge. Keep the hit targets clear of the art, including its moving tips.
    out.keys=row;
    const int l=row.left-10,r=row.left+row.width+10;
    const auto place=paintedBounds(design,1,middle);
    int bottom=place.bottom;
    for (std::size_t i:{0u,2u})
    {
        const auto bounds=paintedBounds(design,i,cards[i]);
        if (l<bounds.right && r>bounds.left) bottom=std::max(bottom,bounds.bottom);
    }
    out.controls={row.left,bottom,row.left+row.width,bottom+key};
    out.mount={l,place.top+place.height()/2,r,bottom+key+7};
    return finish();
}
}

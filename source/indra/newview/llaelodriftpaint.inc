// SPDX-License-Identifier: LGPL-2.1-only
// Included inside Drift::Hud. Draw at the same design size as the reference
// and map the native controls through the very same transform in screen().
private:
    const LLColor4 ink=rgb(0x101014), grey=rgb(0x646573), mist=rgb(0xa0a1a9),
        paper=rgb(0xffffff), blue=rgb(0x285eff), rule=rgb(0xe6e8ef);
    enum class Face { Text, Bold, Mono };
    struct Typeface
    {
        const LLFontGL* font;
        F32 scale;
        F32 width(const std::string& s) const {return font->getWidthF32(s)*scale;}
    };
    static Typeface face(Face style,F32 px)
    {
        // A bounded set of raster sizes covers the 110% studio and the
        // lifted cards without creating new font atlases as they animate.
        struct Size {const char* name; F32 pixels;};
        static constexpr Size sizes[]={
            {"AeloDrift16",16.f},{"AeloDrift20",20.f},{"AeloDrift24",24.f},
            {"AeloDrift36",36.f},{"AeloDrift64",64.f},{"AeloDrift88",88.f}
        };
        const Size* size=&sizes[0];
        const F32 dpi=llmax(LLFontGL::sHorizDPI,LLFontGL::sVertDPI);
        for(const auto& candidate:sizes)
        {
            // Keep room for wide glyphs in the viewer's 512px atlas pages.
            if(candidate.pixels*dpi>256.f*96.f)break;
            size=&candidate;
            if(size->pixels>=px*1.10f)break;
        }
        const U8 flags=U8(LLFontGL::FILTER_GLYPHS | (style==Face::Bold?LLFontGL::BOLD:LLFontGL::NORMAL));
        const LLFontDescriptor desc(style==Face::Mono?"Monospace":"SansSerif",size->name,flags);
        if(const auto* font=LLFontGL::getFont(desc))return {font,px/size->pixels};
        // Older skins can lack the Drift sizes.
        const auto* base=style==Face::Mono?LLFontGL::getFontMonospace():
            style==Face::Bold?LLFontGL::getFontSansSerifBold():LLFontGL::getFontSansSerifMedium();
        const F32 available=llmin(size->pixels,64.f);
        return {LLFontGL::scaledWindowFont(base,available/(style==Face::Mono?10.67f:13.33f)),px/available};
    }
    static void text(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& c,F32 px=13.f,
                     Face style=Face::Text,LLFontGL::HAlign align=LLFontGL::LEFT,bool fit=false)
    {
        if(span<=0 || c.mV[3]<=.001f || s.empty())return;
        const auto type=face(style,px);
        const auto wide=utf8str_to_wstring(s);
        F32 scale=type.scale;
        if(fit)scale=llmin(scale,F32(span)/llmax(1.f,type.font->getWidthF32(wide.c_str())));
        const Placed transform(F32(x),F32(y),0.f,scale,scale);
        print(wide,0,0,c,llceil(span/scale),1.f,align,type.font,true);
    }
    static void label(const std::string& s,const LLRect& r,const LLColor4& c,F32 px=13.f,Face f=Face::Text)
    {
        text(s,r.getCenterX(),r.getCenterY(),r.getWidth()-4,c,px,f,LLFontGL::HCENTER);
    }
    static void mono(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& c)
    {
        text(s,x,y,span,c,11.f,Face::Mono);
    }
    static void headline(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& c,F32 px,Face f=Face::Text)
    {
        text(s,x,y,span,c,px,f,LLFontGL::LEFT,true);
    }
    static void paragraph(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& c)
    {
        const auto type=face(Face::Text,16.f);
        for(std::size_t start=0;start<s.size();y-=22)
        {
            std::size_t end=s.size();
            while(end>start && type.width(s.substr(start,end-start))>span)
            {
                const auto space=s.rfind(' ',end-1);
                if(space==std::string::npos || space<=start)break;
                end=space;
            }
            text(s.substr(start,end-start),x,y,span,c,16.f);
            start=end+1;
        }
    }
    static void fill(const LLRect& r,F32 radius,const LLColor4& c) {rounded(r,radius,c,c);}
    static void shadow(const LLRect& r,F32 radius,F32 strength=1.f)
    {
        for(S32 i=4;i>0;--i)
        {
            LLRect edge=r;edge.stretch(i*2);edge.translate(0,-i*2);
            fill(edge,radius+i*2,rgb(0x263451)%(strength*(.034f-i*.005f)));
        }
    }
    static void glyph(Icon id,const LLRect& r,const LLColor4& c,S32 d=16)
    {
        AeloRPDraw::icon(id,centered(r.getCenterX(),r.getCenterY(),d,d),c);
    }
    void blackButton(S32 id,const LLRect& r,const std::string& s) const
    {
        fill(r,23.f,mix(ink,blue,mHeat[id]));
        label(s,r,paper,13.f);
    }
    void whiteButton(S32 id,const LLRect& r,Icon icon) const
    {
        shadow(r,24.f,.4f);
        fill(r,24.f,mix(paper,ink,mHeat[id]));
        glyph(icon,r,mix(ink,paper,mHeat[id]),15);
    }
    void chrome()
    {
        const auto& tool=catalogue[mSelected];
        mono("MOTION STUDIO  /  001–020",22,875,320,ink);
        mArt.mark(box(628,16,18,18));
        text("aelo",651,875,38,ink,15.f,Face::Bold);
        fill(box(691,16,45,18),10.f,ink);
        label("DRIFT",box(691,16,45,18),paper,10.f,Face::Mono);
        text(region(),745,875,95,mix(blue,ink,mHeat[ReturnWorld]),12.f);
        glyph(Icon::Forward,box(841,16,18,18),blue,13);
        const auto band=box(20,49,840,48);
        shadow(band,24.f,.42f);
        fill(band,24.f,paper);
        blackButton(ViewMode,box(25,54,114,38),mPage==Page::Film?"←  Back":mPage==Page::Grid?"The stack":"The stack  "+number(mSize));
        glyph(Icon::Search,box(145,63,23,20),mInput->hasFocus()?blue:grey,15);
        if(mQuery.empty() && !mInput->hasFocus())text("Search tools…",177,827,430,grey,15.f);
        fill(box(755,63,49,20),6.f,rule);
        label("Ctrl K",box(755,63,49,20),grey,10.f,Face::Mono);
        fill(box(817,54,38,38),20.f,mix(ink,blue,mHeat[Submit]));
        glyph(Icon::Upload,box(817,54,38,38),paper,16);

        const bool running=mReelStep>=0;
        fill(box(23,788,22,22),12.f,mix(ink,blue,mHeat[Reel]));
        glyph(running?Icon::Pause:Icon::Play,box(23,788,22,22),paper,11);
        mono(running?"STOP REEL":"PLAY REEL",52,101,74,ink);
        mono(mPage==Page::Film?"LIVE PREVIEW":mPage==Page::Grid?"SELECT A TOOL":"DRAG TO BROWSE",132,101,265,grey);
        if(mSize>1)
        {
            whiteButton(Previous,box(782,781,36,36),Icon::Back);
            whiteButton(Next,box(822,781,36,36),Icon::Forward);
        }
        shadow(box(20,835,840,48),24.f,.58f);
        fill(box(20,835,840,48),24.f,paper);
        const S32 current=mPage!=Page::Grid && mSize?tool.group:0;
        for(S32 i=0;i<8;++i)
        {
            const auto r=categoryBox(i);
            const bool active=current==i;
            fill(r,19.f,active?ink:mix(paper,rule,mHeat[Tab+i]));
            label(categories[i],r,active?paper:ink,13.f);
        }
        fill(box(768,856,6,6),3.f,blue);
        mono(number(mSize?mIndex+1:0)+" / "+number(mSize),782,41,72,ink);
    }
    void deck()
    {
        const auto& t=catalogue[mSelected];
        const std::string group=categories[t.group];
        const std::string line=std::string(t.words[0])+" "+t.words[1]+" "+t.words[2];
        mono(upper(group)+" /",22,775,78,blue);
        mono(line,103,775,528,grey);
        shadow(box(22,150,66,66),16.f);
        fill(box(22,150,66,66),16.f,paper);
        const F32 tilt=mMoving?3.f*std::sin(mClock*1.4f):0.f;
        {
            const Placed pose(55.f,717.f,tilt);
            mArt.mark(centered(0,0,54,54));
        }
        headline("Aelo Drift",102,718,495,ink,79.f);
        headline("motion studio",20,639,660,mist,76.f);

        for(S32 i=mSize-1;i>=0;--i)
        {
            const auto p=position(i);
            const F32 a=p.alpha*ease((mAge-.018f*llmin(i,8))/.32f);
            if(a<.005f)continue;
            const S32 id=mResults[i];
            const auto& item=catalogue[id];
            const Placed pose(p.x,p.y-26.f*(1.f-a),p.angle,.96f*p.scale,p.scale,115.f,188.f);
            const LLRect card(0,375,230,0);
            shadow(card,18.f,a);
            fill(card,18.f,paper%a);
            const LLRect art(12,363,218,138);
            fill(art,12.f,rule%a);
            if(i==mIndex)mArt.draw(id,art,mClock,a,0.f,0.f,0.f,12.f);
            else mArt.still(id,art,a,12.f);
            fill(LLRect(19,167,78,146),12.f,ink%(.65f*a));
            mono("▶ AELO",26,156,49,paper%a);
            text(item.name,14,114,202,ink%a,19.f,Face::Bold);
            text(std::string("aelo/")+item.slug,14,92,202,grey%a,12.f);
            mono(number(id+1),15,22,34,grey%a);
            fill(LLRect(83,32,139,13),10.f,ink%a);
            mono("AELO",96,22,40,paper%a);
            text(upper(categories[item.group]),216,22,74,grey%a,11.f,Face::Mono,LLFontGL::RIGHT);
        }
        const auto detail=box(585,342,275,341);
        shadow(detail,21.f,1.4f);fill(detail,21.f,paper);
        mono(number(mSelected+1)+" / 20",606,529,79,grey);
        mono("INDEX ↗",782,529,64,mix(grey,blue,mHeat[Index]));
        mono("aelo/"+lower(group),606,485,233,blue);
        headline(t.name,606,456,231,ink,29.f,Face::Bold);
        paragraph(t.copy,606,420,232,grey);
        gl_rect_2d(box(606,562,232,1),rule);
        mono("aelo/studio/",606,319,150,grey);
        mono(t.slug,606,301,180,mix(ink,blue,mHeat[Address]));
        text("Launch ↗",606,276,131,blue,12.f,Face::Bold);
        fill(box(606,633,82,20),10.f,ink);
        label(upper(group),box(606,633,82,20),paper,11.f,Face::Mono);
        blackButton(Preview,box(761,623,84,38),"Open ↗");
    }
    void grid()
    {
        mono(number(mSize)+" TOOLS  /",22,778,98,blue);
        mono(mQuery.empty()?"The complete collection.":"Search results.",119,778,337,grey);
        shadow(box(22,144,39,39),10.f,.65f);
        fill(box(22,144,39,39),10.f,paper);
        mArt.mark(box(26,148,31,31));
        headline("Aelo Drift",70,737,191,ink,46.f);
        headline("motion studio",268,737,307,mist,46.f);
        const S32 animate=mHover>=Tile?mHover-Tile:mSelected;
        for(S32 rank=0;rank<mSize;++rank)
        {
            const S32 id=mResults[rank];
            const auto& item=catalogue[id];
            const auto r=cell(rank);
            const F32 a=ease((mAge-.037f*rank)/.42f);
            if(a<.01f)continue;
            const F32 s=.93f+.07f*a;
            const Placed move(F32(r.getCenterX()),F32(r.getCenterY()),0.f,s,s,F32(r.getCenterX()),F32(r.getCenterY()));
            shadow(r,15.f,.5f*a);
            fill(r,15.f,paper%a);
            const LLRect art(r.mLeft+7,r.mTop-7,r.mRight-7,r.mBottom+44);
            fill(art,10.f,rule%a);
            if(animate==id)mArt.draw(id,art,mClock,a,0.f,0.f,0.f,10.f);
            else mArt.still(id,art,a,10.f);
            const auto arrow=centered(art.mRight-16,art.mTop-16,21,21);
            fill(arrow,12.f,mix(ink,blue,mHeat[Tile+id])%(a*.65f));
            label("↗",arrow,paper%a,12.f);
            text(item.name,r.mLeft+10,r.mBottom+29,142,(id==mSelected?blue:ink)%a,13.f,Face::Bold);
            mono(number(id+1),r.mLeft+10,r.mBottom+14,30,grey%a);
            text(upper(categories[item.group]),r.mRight-10,r.mBottom+14,100,grey%a,11.f,Face::Mono,LLFontGL::RIGHT);
        }
    }

    static LLRect interpolate(const LLRect& from,const LLRect& to,F32 t)
    {
        const auto lerp=[t](S32 a,S32 b){return ll_round(a+(b-a)*t);};
        return LLRect(lerp(from.mLeft,to.mLeft),lerp(from.mTop,to.mTop),
                      lerp(from.mRight,to.mRight),lerp(from.mBottom,to.mBottom));
    }
    void timeline(const Tool& t)
    {
        const auto track=control(Scrub);
        const S32 left=track.mLeft+8, width=track.getWidth()-16;
        const S32 cursor=left+ll_round(width*mTime/6.f);
        const auto segment=[&](S32 row,S32 start,S32 end,const std::string& name,const LLColor4& c)
        {
            const auto r=box(left+start,477+row*17,end-start-3,14);
            fill(r,4.f,c);
            text(name,r.mLeft+5,r.getCenterY(),r.getWidth()-9,row==3?grey:paper,10.f,Face::Mono);
        };
        static constexpr const char* tracks[]={"Scene","Light","Motion","Sound"};
        for(S32 i=0;i<4;++i)mono(tracks[i],32,416-17*i,62,ink);
        segment(0,0,115,t.name,rgb(0x202e58));
        segment(0,115,272,region(),rgb(0x202e58));
        segment(0,272,width,"Close-up",rgb(0x202e58));
        segment(1,0,188,"Daylight",blue);
        segment(1,188,width,"Ambient",blue);
        segment(2,0,340,"Ease in",ink);
        segment(2,340,width,"Drift",ink);
        segment(3,0,156,"Interface cue",rule);
        segment(3,156,width,"Fade",rule);
        gl_rect_2d(box(cursor,473,2,72),rgb(0x6284ff));
        fill(box(cursor-3,473,8,5),1.f,blue);
    }
    void studio()
    {
        const auto& t=catalogue[mSelected];
        const std::string slug=t.slug;
        mono("TOOL "+number(mSelected+1)+" / "+upper(slug),22,774,238,blue);
        fill(box(265,116,108,20),10.f,ink);
        label("AELO/"+upper(categories[t.group]),box(265,116,108,20),paper,11.f,Face::Mono);
        whiteButton(Back,box(827,108,33,33),Icon::Close);
        const auto mat=box(20,155,552,398);
        shadow(mat,19.f,.5f);fill(mat,19.f,paper);
        const S32 frame=1+llclamp(S32(mTime*30.f),0,179);
        mono(llformat("%03d / 180  ·  30 FPS",frame),32,440,224,grey);
        text(slug+".take",559,440,229,grey,11.f,Face::Mono,LLFontGL::RIGHT);
        timeline(t);

        const F32 rise=mFrom.isEmpty()?1.f:ease(mAge/.45f);
        const auto end=box(28,163,536,287);
        const auto filmBox=rise<1.f?interpolate(mFrom,end,rise):end;
        fill(filmBox,13.f,rule);
        mArt.draw(mSelected,filmBox,mTime,1.f,mKnob[0],mKnob[1],mKnob[2],13.f);
        if(rise>.9f)
        {
            fill(box(40,176,167,21),11.f,ink%.60f);
            label("AELO / "+upper(t.name),box(40,176,167,21),paper,11.f,Face::Mono);
            fill(box(508,396,36,36),20.f,mix(ink,blue,mHeat[Playback])%.86f);
            glyph(mPaused || !mMoving?Icon::Play:Icon::Pause,box(508,396,36,36),paper,14);
        }
        for(S32 i=0;i<3;++i)
        {
            const F32 a=ease((mAge-i*.085f)/.43f);
            headline(t.words[i],595,717-51*i-ll_round(24*(1.f-a)),263,(i==2?mist:ink)%a,47.f,Face::Bold);
        }
        paragraph(t.copy,596,566,260,grey);
        for(S32 i=0;i<3;++i)
        {
            const char* name=i==0?"PUSH-IN":i==1?"EXPOSURE":mSelected==1 || mSelected==4?"WIREFRAME":"TONE";
            const auto r=control(Zoom+i);
            const S32 y=r.getCenterY(),x=r.mLeft+8+ll_round(mKnob[i]*(r.getWidth()-16));
            mono(name,r.mLeft,y+21,170,ink);
            text(llformat("%.2f",mKnob[i]),r.mRight,y+21,50,ink,11.f,Face::Mono,LLFontGL::RIGHT);
            gl_rect_2d(LLRect(r.mLeft+8,y+1,r.mRight-8,y-1),rgb(0xd8dae1));
            if(mKnob[i]>0.f)gl_rect_2d(LLRect(r.mLeft+8,y+1,x,y-1),blue);
            fill(centered(x,y,18,18),9.f,mGrab==Zoom+i?blue:rgb(0xc9cbd5));
            fill(centered(x,y,15,15),8.f,paper);
        }

        const auto shell=box(20,567,840,159);
        shadow(shell,16.f);fill(shell,16.f,rgb(0x0c0c10));
        mArt.mark(box(37,586,16,16));
        mono("DRIFT CLI",60,306,82,paper);
        fill(box(137,585,42,18),10.f,blue);
        label("AELO",box(137,585,42,18),paper,10.f,Face::Mono);
        mono("LIVE PREVIEW",742,306,101,rgb(0xb2b7c6));
        // The sample is ASCII. Keep the region name whole when it contains
        // multi-byte characters, and recheck location permissions per draw.
        const std::string sample=std::string("/")+t.sample;
        const S32 typed=llmin(S32(sample.size()),S32(mAge*32.f));
        const std::string command=sample.substr(0,typed)+(typed==S32(sample.size())?" --scene \""+region()+"\"":"");
        const bool caret=mMoving && std::fmod(mAge,1.f)<.58f;
        text("›",38,275,16,rgb(0x8ebfff),16.f,Face::Bold);
        text(command+(caret?"▌":""),56,275,771,paper,14.f,Face::Mono);
        const std::string lines[]={std::string(t.name)+" ready","Motion preview loaded","Open in viewer to use this tool"};
        for(S32 i=0;i<3;++i)
        {
            const F32 a=ease((mAge-sample.size()*.03125f-.21f*i)/.20f);
            if(a<=0.f)break;
            fill(centered(41,249-21*i,6,6),3.f,rgb(0x65ecba)%a);
            mono(lines[i],52,249-21*i,567,paper%a);
        }
        fill(box(723,679,117,37),20.f,mix(paper,blue,mHeat[LaunchTool]));
        label("Launch ↗",box(723,679,117,37),mix(ink,paper,mHeat[LaunchTool]),14.f,Face::Bold);
        static constexpr const char* names[]={"TOOL","DURATION","FRAME","RATE"};
        const std::string values[]={number(mSelected+1),"6.0s",std::to_string(frame),"30 fps"};
        for(S32 i=0;i<4;++i)
        {
            const S32 x=20+i*212;
            fill(box(x,733,204,42),11.f,paper);
            mono(names[i],x+13,155,170,grey);
            text(values[i],x+13,136,174,ink,17.f,Face::Bold);
        }
    }

public:
    void drawAllTools(const LLRect& r,bool over,bool down) override
    {
        if(r.isEmpty())return;
        fill(r,21.f,down?ink:over?rule:paper);
        glyph(Icon::Apps,r,down?paper:ink,down?16:18);
    }
    void drawDirectory(const LLRect& r,const std::string& title) override
    {
        mArt.mark(centered(r.mLeft+26,r.mTop-23,22,22));
        text(title,r.mLeft+45,r.mTop-23,r.getWidth()-89,ink,15.f,Face::Bold);
    }
    void draw() override
    {
        if(mW<=0 || mH<=0)return;
        if(!overlayOpen())world();
        else
        {
            gl_rect_2d(getLocalRect(),rgb(0x090d1e)%.32f);
            shadow(mFrame,24.f,2.f);
            const LLLocalClipRect clip(mFrame);
            {
                const Placed surface(F32(mFrame.mLeft),F32(mFrame.mBottom),0.f,mScale,mScale);
                rounded(box(0,0,880,900),22.f,rgb(0xf7f7fa),rgb(0xeff1fc));
                chrome();
                if(!mSize)
                {
                    mArt.mark(box(406,321,68,68));
                    label("No tools found",box(140,410,600,52),ink,30.f,Face::Bold);
                    label("Try a different name or choose Everything.",box(140,461,600,36),grey,15.f);
                }
                else if(mPage==Page::Deck)deck();
                else if(mPage==Page::Grid)grid();
                else studio();
            }
            if(mInput->hasFocus() || !mQuery.empty())drawChild(mInput);
        }
        if(mNow<mHintUntil)
        {
            const auto r=centered(mW/2,overlayOpen()?mFrame.mBottom+ll_round(102*mScale):edge+barTall+32,llmin(mW-18,358),35);
            fill(r,18.f,ink);label(mHint,r,paper);
        }
    }

// SPDX-License-Identifier: LGPL-2.1-only
void Hud::button(S32 id,const std::string& title,S32 icon,bool primary)
{
    const auto& r=mBox[id];
    if(r.getWidth()<1)return;
    const bool focus=hot(id);
    const auto fill=primary?(focus?ink:mSignal):Style::mix(tab,mSignal,.14f*mHeat[id]);
    const auto color=primary?night:focus?mSignal:ink;
    AeloNativePremium::Isoline::plate(r,8.f,focus?mSignal:primary?mSignal:seam,fill);
    if(title.empty())
    {
        if(icon!=none)mIcons.at(icon,F32(cx(id)),F32(cy(id)),21,color);
        return;
    }
    if(icon==none)textAt(title,cx(id),cy(id),r.getWidth()-12,color,1.f,true,true);
    else
    {
        const bool forward=icon==8;
        const S32 x=forward?r.mRight-23:r.mLeft+22;
        mIcons.at(icon,F32(x),F32(cy(id)),20,color);
        textAt(title,r.mLeft+(forward?17:40),cy(id),r.getWidth()-51,color,primary?1.09f:1.f,true);
    }
}

void Hud::assemblePanel()
{
    const F32 p=assembly();
    if(p>=1.f)return panelPaint();
    const S32 y=Style::scanY(mPanel,p);
    AeloNativePremium::Isoline::plate(mPanel,12.f,mSignal%.48f,editor%.88f);
    {
        const LLLocalClipRect clip(LLRect(mPanel.mLeft-2,mPanel.mTop+2,mPanel.mRight+2,y));
        panelPaint();
    }
    Style::assembly(mPanel,p,1.f);
    const S32 frame=S32(p*12.f);
    mGlyph.batch([&](auto quad)
    {
        for(S32 i=0;i<24;++i)
        {
            const S32 key=i*29+frame*11;
            const F32 x=mPanel.mLeft+(i+.5f)*mPanel.getWidth()/24.f;
            const F32 v=F32(y-5-key%24);
            quad((key+mPage)%56,x,v,12.f,12.f,(i%3?mSignal:ink)%
                (.84f*unit((1.f-p)*5.f)*unit((v-mPanel.mBottom)/12.f)));
        }
    });
}

void Hud::panelPaint()
{
    const auto& r=mPanel;
    const S32 left=r.mLeft,right=r.mRight,top=r.mTop,mid=r.getCenterY();
    const F32 f=mMotion?ease((mTime-mOpen)/.21f):1.f;
    const S32 width=r.getWidth();
    LLRect shadow=r;
    shadow.translate(0,-5);
    AeloNativePremium::Isoline::plate(shadow,12.f,night%.54f,night%.54f);
    AeloNativePremium::Isoline::plate(r,12.f,rgb(0x434b57),editor);
    line(left+13,top-1,left+13+ll_round(f*(width-26)),top-1,mSignal%.64f);
    line(left+1,top-64,right-1,top-64,seam);
    line(left+1,r.mBottom+60,right-1,r.mBottom+60,seam);
    worldIcon(mPage,glyph(mPage),left+35,top-34,mSignal);
    mono("~/",left+58,top-34,24,comment);
    textAt(mPage==Find?"Command palette":names[mPage],left+82,top-34,width-153,ink,1.32f,true);
    const bool running=mPage==Find && paletteQuery().commandsOnly;
    if(mPage==Find)
    {
        const char* help=running?(width<430?"Tab  Complete":"Tab  Complete    Enter  Run"):
            (width<430?"Try open.":"Type open. for commands");
        mono(help,left+23,r.mBottom+31,width-209,comment);
        if(S32(mMatches.size())>resultRows)
        {
            const S32 count=S32(mMatches.size());
            const S32 start=mBox[Item0].mTop,length=start-mBox[Item3].mBottom;
            const S32 first=start-length*mFirstResult/count;
            gl_rect_2d(right-13,start,right-10,start-length,seam);
            gl_rect_2d(right-13,first,right-10,first-length*resultRows/count,mSignal);
            if(width>=425)mono(std::to_string(mResult+1)+" / "+std::to_string(count),right-146,top-34,78,comment);
        }
    }
    else if(width>=436)callPaint(mPage,right-217,top-34,146);
    button(Close,"",12);
    button(More,mPage==Options?"Preferences":running?"Run command":mPage==Find?"Search all":"View all",running?20:8);
    if(mPage==Looks && mIndex>=0 && mIndex<S32(mOutfits.size()))
    {
        const S32 half=width/2,x=left+width/4,start=left+half+8;
        const S32 size=llmin(ll_round(half*1.53f),r.getHeight()-111);
        const F32 sample=20.f-std::abs(std::fmod(mTime,9.f)*40.f/9.f-20.f);
        const S32 frame=(mIndex%3)*21+S32(sample);
        const F32 blend=sample-std::floor(sample);
        const S32 pos=mid-16;
        for(S32 j=0;j<5;++j)dot(F32(x),F32(pos),ll_round((1.f-.17f*j)*half),mSignal%.019f);
        mLooks.batch([&](auto quad)
        {
            const F32 alpha=.62f+.38f*f;
            quad(frame,F32(x),F32(pos),F32(size),F32(size),LLColor4::white%(alpha*(1.f-blend*blend)));
            if(blend>.001f && frame%21<20)quad(frame+1,F32(x),F32(pos),F32(size),F32(size),LLColor4::white%(alpha*blend));
        });
        textAt("LOOK  "+std::to_string(mIndex+1)+"  /  "+std::to_string(mOutfits.size()),
               start,mid+84,half-24,mSignal,.96f,true);
        textAt(mOutfits[mIndex].name,start,mid+55,half-26,ink,width<420?1.22f:1.63f,true);
        textAt("Saved outfit",start,mid+28,half-25,soft);
        button(Previous,"",13);
        button(Next,"",14);
        if(mWorn==mOutfits[mIndex].id)button(Use,"Wearing",19);
        else button(Use,"Wear outfit",none,true);
        return;
    }

    for(S32 i=0;i<5;++i)
    {
        const S32 id=Item0+i;
        const auto& b=mBox[id];
        if(b.getWidth()<1)continue;
        if((mPage==Inventory && i>=S32(std::size(folderLabels))) ||
           (mPage==Chat && i>S32(mChats.size())) ||
           (mPage==People && mIndex+i>=S32(mFriends.size())) ||
           (mPage==Places && mIndex+i>=S32(mPlaces.size())))continue;
        const S32 x=b.mLeft,y=cy(id);
        const S32 index=mPage==Find?mFirstResult+i:i;
        const bool selected=hot(id) || (mPage==Find && mQuery->hasFocus() && index==mResult);
        if(selected)
        {
            const auto fill=Style::mix(tab,mSignal,.11f);
            AurexaProfileDraw::rounded(b,6.f,fill,fill);
            gl_rect_2d(LLRect(x,y+11,x+2,y-11),mSignal);
        }
        else if(i)line(x+4,b.mTop+2,b.mRight-4,b.mTop+2,seam%.72f);
        std::string label,value;
        S32 icon=22;
        if(mPage==Find)
        {
            if(index>=S32(mMatches.size()))continue;
            const auto& match=mMatches[index];
            label=match.label;
            icon=glyph(match.page);
            value=match.index<0?"Run":match.page==People?"Message":"Place";
        }
        else if(mPage==Inventory)label=folderLabels[i];
        else if(mPage==Options)
        {
            constexpr const char* signals[]={"Jade","Ice","Solar"};
            constexpr S32 symbols[]={17,20,23,24,16};
            icon=symbols[i];
            if(i<3)
            {
                label=settingLabels[i];
                const bool enabled=gSavedSettings.getBOOL(settings[i]);
                value=enabled?"On":"Off";
                if(!enabled && i<2)icon=i==0?18:21;
            }
            else if(i==3){label="Signal color";value=signals[Style::signalIndex];}
            else label="Themes";
        }
        else if(mPage==People)
        {
            label=mFriends[mIndex+i].name;
            icon=26;value="Message";
        }
        else if(mPage==Places)
        {
            const auto& entry=mPlaces[mIndex+i];
            label=entry.name;
            icon=3;value=entry.id==mConfirm && mNow<mConfirmUntil?"Confirm":"Visit";
        }
        else if(mPage==Chat)
        {
            label=i?mChats[i-1].name:"Nearby chat";
            icon=i?5:11;
            if(i && LLIMModel::instanceExists() && LLIMModel::instance().findIMSession(mChats[i-1].id))
            {
                const auto count=LLIMModel::instance().getNumUnread(mChats[i-1].id);
                if(count>0)value=std::to_string(count)+" unread";
            }
        }
        const S32 gutter=width>=442?31:0;
        if(gutter)mono((index<9?"0":"")+std::to_string(index+1),x+11,y,24,selected?mSignal:comment);
        const auto tint=selected?mSignal:i%3==0?fieldInk:i%3==1?keyword:literal;
        mIcons.at(icon,F32(x+gutter+24),F32(y),20,tint);
        const bool showCall=mPage==Find && mMatches[index].index==none && width>=430;
        textAt(label,x+gutter+46,y,b.getWidth()-gutter-(showCall?218:value.empty()?90:151),ink,1.04f,true);
        if(showCall)callPaint(mMatches[index].page,b.mRight-154,y,146,1.f,selected?1.f:.82f);
        else if(value.empty())mIcons.at(8,F32(b.mRight-23),F32(y),18,soft);
        else textAt(value,b.mRight-57,y,102,selected?mSignal:comment,1.f,true,true);
    }
    if(mBox[Item0].getWidth()==0)
    {
        const char* empty=mPage==Find?"No quick matches":mPage==Looks?"No saved outfits":
            mPage==People?"No friends online":"No saved landmarks";
        mIcons.at(mPage,F32(r.getCenterX()),F32(mid+34),43,mSignal);
        textAt(empty,r.getCenterX(),mid-16,width-42,ink,1.26f,true,true);
        textAt(running?"Try open.map()":mPage==Find?"Search all to look across Aelo":"View all to open the full window",
               r.getCenterX(),mid-43,width-42,soft,1.f,false,true);
    }
    button(Previous,"",13);
    button(Next,"",14);
}

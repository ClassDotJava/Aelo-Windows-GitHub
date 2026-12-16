// SPDX-License-Identifier: LGPL-2.1-only
// Drift film stock. One contact sheet for the entire index, two optional
// full-size clips for the selected tool and its grading/wireframe preview.
// The HUD owns all images. A worker never owns the HUD or a GL resource.
class DriftArt
{
    static constexpr S32 tools = 20;
    static constexpr S32 indexSheet = 20;
    static constexpr S32 logoSheet = 21;
    static constexpr S32 frames = 24;
    struct Sheet
    {
        S32 key = -1;
        bool loading = false;
        F64 retry = 0.;
        LLPointer<LLImageRaw> pixels;
        LLPointer<LLViewerTexture> texture;
    };
    using Slot = std::shared_ptr<Sheet>;
    Slot mIndex, mLogo, mClip, mGrade;
    U32 mUploadFrame = ~U32(0);

    // Keep decoded pixels in top-down order. The upper edge of a tile
    // always uses the lower V value, including on Mac.
    static LLPointer<LLImageRaw> decode(const std::string& path, S32 key)
    {
        llifstream file(path, std::ios::binary | std::ios::ate);
        if (!file) return nullptr;
        const auto size = file.tellg();
        if (size < 24 || size > 6 * 1024 * 1024) return nullptr;
        std::vector<stbi_uc> bytes(static_cast<std::size_t>(size));
        file.seekg(0);
        if (!file.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(bytes.size()))) return nullptr;
        const S32 width = key == logoSheet ? 256 : 2048;
        const S32 height = key == logoSheet ? 256 : key == indexSheet ? 1024 : 2048;
        const S32 components = key == logoSheet ? 4 : 3;
        const int length = static_cast<int>(bytes.size());
        int w = 0, h = 0, channels = 0;
        if (!stbi_info_from_memory(bytes.data(), length, &w, &h, &channels) ||
            w != width || h != height || channels != components) return nullptr;
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> data(
            stbi_load_from_memory(bytes.data(), length, &w, &h, &channels, components), stbi_image_free);
        if (!data || w != width || h != height) return nullptr;
        LLPointer<LLImageRaw> raw = new LLImageRaw(U16(w), U16(h), S8(components));
        if (!raw->getData()) return nullptr;
        auto* dst = raw->getData();
        const auto* src = data.get();
        const S32 count = w * h * components;
        if (key < tools + 2)
        {
            std::copy_n(src, count, dst);
        }
        else
        {
            // Endpoint of the reference's 100-degree hue control. Prepare
            // it only when the slider is used, outside the render thread.
            constexpr F32 angle = 100.f * DEG_TO_RAD;
            const F32 cs = std::cos(angle), sn = std::sin(angle);
            const auto channel = [](F32 x) { return U8(llclamp(x + .5f, 0.f, 255.f)); };
            for (S32 p=0; p<count; p+=3)
            {
                const F32 r = src[p], g = src[p+1], b = src[p+2];
                const F32 y = .213f*r + .715f*g + .072f*b;
                dst[p]   = channel(y + cs*(r-y) + sn*(b-y));
                dst[p+1] = channel(y + cs*(g-y) + sn*(.143f*r + .140f*g - .283f*b));
                dst[p+2] = channel(y + cs*(b-y) + sn*(y-r));
            }
        }
        return raw;
    }

    LLViewerTexture* request(Slot& slot, S32 key)
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (!slot || slot->key != key)
        {
            slot = std::make_shared<Sheet>();
            slot->key = key;
            // While scrubbing through the deck, the matching contact sheet
            // tile is already visible. Decode only when the card settles.
            if (key < tools) slot->retry = now + .065;
        }
        if (slot->texture && slot->texture->hasGLTexture()) return slot->texture.get();
        if (slot->loading || now < slot->retry) return nullptr;
        if (slot->pixels)
        {
            const U32 frame = LLFrameTimer::getFrameCount();
            if (frame == mUploadFrame) return nullptr;
            mUploadFrame = frame;
            slot->texture = LLViewerTextureManager::getLocalTexture(slot->pixels.get(), false);
            slot->pixels = nullptr;
            if (!slot->texture || !slot->texture->hasGLTexture())
            {
                slot->retry = now + 3.;
                return nullptr;
            }
            slot->texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            slot->texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
            return slot->texture.get();
        }

        auto main = LL::WorkQueue::getInstance("mainloop");
        auto worker = LL::WorkQueue::getInstance("General");
        if (!main || !worker) return nullptr;
        const S32 tool = key < tools ? key : key - (tools + 2);
        const std::string name = key == logoSheet ? "mark.png" : key == indexSheet ? "index.jpg" :
                                 std::to_string(tool) + ".jpg";
        const auto path = gDirUtilp->getExpandedFilename(LL_PATH_SKINS, "default", "textures", "aelo_drift/" + name);
        const std::weak_ptr<Sheet> target = slot;
        slot->loading = main->postTo(worker, [path, key, target]() -> LLPointer<LLImageRaw> {
            if (target.expired()) return nullptr;
            return decode(path, key);
        }, [target](LLPointer<LLImageRaw> result) {
            if (auto live = target.lock())
            {
                live->loading = false;
                live->pixels = std::move(result);
                if (!live->pixels) live->retry = F64(LLFrameTimer::getElapsedSeconds()) + 5.;
            }
        });
        if (!slot->loading) slot->retry = now + .35;
        return nullptr;
    }

    // Draw a rounded film aperture in card-local coordinates. No axis-aligned
    // scissor is involved, so the card and its cutout tilt together.
    struct Aperture
    {
        F32 w, h, radius, scaleX, scaleY;
        const LLRect& box;
        Aperture(const LLRect& rect, F32 r, F32 zoom, bool mark=false) :
            w(F32(rect.getWidth())), h(F32(rect.getHeight())),
            radius(llclamp(r, 0.f, llmin(w,h)*.5f)), box(rect)
        {
            // Keep the entire globe in frame even on tall cards. Extend
            // only the outermost texels on unusually wide or tall previews.
            const F32 aspect = mark ? 1.f : 512.f / 340.f;
            const F32 fit = llmin(llmax(w/aspect,h), llmin(w,h)/.92f);
            scaleY = fit * (1.f + .45f * llclamp(zoom,0.f,1.f));
            scaleX = scaleY * aspect;
        }
        void tile(F32 u, F32 v, F32 du, F32 dv, F32 alpha) const
        {
            if (alpha < .001f) return;
            gGL.color4f(1.f, 1.f, 1.f, alpha);
            const auto vertex = [&](F32 x, F32 y) {
                const F32 s = llclamp(.5f+(x-w*.5f)/scaleX,0.f,1.f);
                const F32 t = llclamp(.5f+(y-h*.5f)/scaleY,0.f,1.f);
                gGL.texCoord2f(u+du*s,v+dv*t);
                gGL.vertex2f(F32(box.mLeft)+x,F32(box.mTop)-y);
            };
            const auto band = [&](F32 y0,F32 y1,F32 a,F32 b) {
                if (y1 <= y0) return;
                const F32 slack = llmax(0.f,.5f*(w-scaleX));
                const F32 x0 = llmax(a,slack), x1 = llmax(b,slack);
                const auto slice = [&](F32 l0,F32 l1,F32 r0,F32 r1) {
                    vertex(l0,y0);vertex(l1,y1);vertex(r1,y1);
                    vertex(l0,y0);vertex(r1,y1);vertex(r0,y0);
                };
                if (slack > llmin(a,b)) slice(a,b,x0,x1);
                slice(x0,x1,w-x0,w-x1);
                if (slack > llmin(a,b)) slice(w-x0,w-x1,w-a,w-b);
            };
            if (radius > 0.f)
            {
                F32 prevY = 0.f, prevX = radius;
                for (S32 i=1; i<=6; ++i)
                {
                    const F32 angle = F32(i) * (F_PI_BY_TWO/6.f);
                    const F32 y = i == 6 ? radius : radius*(1.f-std::cos(angle));
                    const F32 x = i == 6 ? 0.f : radius*(1.f-std::sin(angle));
                    band(prevY,y,prevX,x);
                    band(h-y,h-prevY,x,prevX);
                    prevX=x;prevY=y;
                }
            }
            const F32 edge = llmax(radius,(h-scaleY)*.5f);
            band(radius,edge,0.f,0.f);
            band(edge,h-edge,0.f,0.f);
            band(h-edge,h-radius,0.f,0.f);
        }
    };

    static void finish()
    {
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    static void sample(LLViewerTexture* sheet, const Aperture& view, F32 position, F32 alpha, bool additive)
    {
        if (alpha < .001f || !sheet || !gGL.getTexUnit(0)->bind(sheet)) return;
        const S32 first = S32(position);
        const F32 mix = position-F32(first);
        const auto frame = [&](S32 i,F32 opacity) {
            // Two-pixel inset on every edge prevents a neighbouring frame
            // leaking through bilinear filtering at fractional UI scales.
            view.tile(F32((i%4)*512+2)/2048.f,F32((i/4)*340+2)/2048.f,
                      508.f/2048.f,336.f/2048.f,opacity);
        };
        gGL.begin(LLRender::TRIANGLES);
        const F32 second = alpha*mix;
        frame(first,alpha*(1.f-mix)/(additive ? 1.f : llmax(.001f,1.f-second)));
        frame((first+1)%frames,second);
        finish();
    }

public:
    void clear()
    {
        mClip.reset(); mGrade.reset(); mLogo.reset(); mIndex.reset();
    }
    // Back in the world only the contact sheet and the mark stay loaded.
    void rest()
    {
        mClip.reset(); mGrade.reset();
    }
    void mark(const LLRect& rect,F32 alpha=1.f)
    {
        if (rect.getWidth()<=0 || rect.getHeight()<=0 || alpha<=0.f) return;
        auto* sheet = request(mLogo,logoSheet);
        if (!sheet || !gGL.getTexUnit(0)->bind(sheet)) return;
        const Aperture view(rect,0.f,0.f,true);
        gGL.begin(LLRender::TRIANGLES);
        view.tile(.5f/256.f,.5f/256.f,255.f/256.f,255.f/256.f,alpha);
        finish();
    }
    void still(S32 tool,const LLRect& rect,F32 alpha=1.f,F32 radius=0.f)
    {
        if (tool<0 || tool>=tools || rect.getWidth()<=0 || rect.getHeight()<=0 || alpha<=0.f) return;
        auto* sheet = request(mIndex,indexSheet);
        if (!sheet || !gGL.getTexUnit(0)->bind(sheet)) return;
        const Aperture view(rect,radius,0.f);
        gGL.begin(LLRender::TRIANGLES);
        view.tile(F32((tool%5)*408+2)/2048.f,F32((tool/5)*256+2)/1024.f,404.f/2048.f,252.f/1024.f,alpha);
        finish();
    }
    void draw(S32 tool,const LLRect& rect,F32 seconds,F32 alpha=1.f,F32 zoom=0.f,
              F32 exposure=0.f,F32 tone=0.f,F32 radius=0.f)
    {
        if (tool<0 || tool>=tools || rect.getWidth()<=0 || rect.getHeight()<=0 || alpha<=0.f) return;
        if (mClip && mClip->key!=tool) mGrade.reset();
        auto* clip = request(mClip,tool);
        if (!clip) { still(tool,rect,alpha,radius); return; }
        const Aperture view(rect,radius,zoom);
        const S32 grade = tool==1 ? 4 : tool==4 ? 1 : tool+tools+2;
        auto* other = tone>.001f ? request(mGrade,grade) : nullptr;
        const F32 t = other ? llclamp(tone,0.f,1.f) : 0.f;
        const F32 period = tool==1 || tool==4 || tool==5 || tool==9 ? 6.f :
                           tool==2 || tool==7 || tool==11 || tool==15 || tool==19 ? 2.f : 3.f;
        const F32 phase = llmax(0.f,seconds)/period;
        const F32 position = (phase-std::floor(phase))*F32(frames);
        const F32 opacity = llclamp(alpha,0.f,1.f);
        sample(clip,view,position,opacity*(1.f-t)/llmax(.001f,1.f-opacity*t),false);
        sample(other,view,position,opacity*t,false);
        if (exposure>.001f)
        {
            const F32 light = .42f*opacity*llclamp(exposure,0.f,1.f);
            gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
            sample(clip,view,position,light*(1.f-t),true);
            sample(other,view,position,light*t,true);
            gGL.setSceneBlendType(LLRender::BT_ALPHA);
        }
    }
};

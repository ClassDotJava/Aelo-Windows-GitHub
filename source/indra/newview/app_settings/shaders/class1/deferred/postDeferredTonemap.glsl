/**
 * @file postDeferredTonemap.glsl
 *
 * $LicenseInfo:firstyear=2024&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2024, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

/*[EXTRA_CODE_HERE]*/

out vec4 frag_color;

uniform sampler2D diffuseRect;

in vec2 vary_fragcoord;

#ifdef GAMMA_CORRECT
uniform float gamma;
#endif

vec3 linear_to_srgb(vec3 cl);
vec3 srgb_to_linear(vec3 cs);
vec3 toneMap(vec3 color);

vec3 clampHDRRange(vec3 color);

// Original Aurexa grade, applied in display space and returned to linear space
// before the existing gamma/CAS path. UI is rendered later and is not graded.
uniform float aelo_photo_scale; // photo pixels per screen pixel (0 or 1 on screen)
uniform vec4 aurexa_fx; // vignette, grain, chromatic displacement, vibrance
uniform vec4 aurexa_levels; // black, white, gamma, lifted blacks
uniform vec2 aurexa_lut_params; // blend, animation seed
uniform sampler2D aurexa_lut;
uniform float aurexa_rp_desaturation;
uniform vec4 aurexa_grade; // strength, contrast, saturation, warmth
uniform int aurexa_cutout; // diffuseRect alpha is photo coverage only in this pass
uniform int aurexa_black_background; // preserve the live isolation backdrop
uniform vec4 aeloTraceView; // coverage, motion clock, signal color, gamma-only pass
uniform sampler2D depthMap;
uniform float exposure;
uniform float tonemap_mix;
uniform sampler2D exposureMap;
uniform vec4 aeloWeather; // rain, snow, haze, ground soak
uniform vec4 aeloWeatherWind; // world X/Y velocity, animation clock, reflections on
uniform vec4 aeloWeatherDrift; // integrated X/Y travel in metres (wrapped particles, continuous haze)
uniform vec4 aeloWeatherState; // snow cover, seconds, floor height, ground animation clock
uniform vec4 aeloWeatherSteps[16]; // footstep xyz (agent frame), age in seconds
uniform vec4 aeloWeatherBodies[16]; // nearby avatars: xy centre, feet height, body height (0: unused)
uniform vec4 aeloWeatherSun; // direction to the light (agent frame), glow
uniform vec3 aeloWeatherFogTint; // sky-lit haze colour, linear
uniform vec4 aeloWeatherMood; // overcast, storm, lightning flash, distant detail on
uniform mat4 aeloWeatherInvProjection;
uniform mat4 aeloWeatherInvView;
uniform mat4 aeloWeatherProjection;
uniform mat4 aeloWeatherView;

vec3 aeloWeatherHash(vec3 p)
{
    return fract(sin(vec3(dot(p,vec3(127.1,311.7,74.7)),dot(p,vec3(269.5,183.3,246.1)),dot(p,vec3(113.5,271.9,124.6))))*43758.5453);
}
float aeloWeatherNoise(vec2 p)
{
    vec2 i=floor(p);
    vec2 f=fract(p);
    f=f*f*(3.0-2.0*f);
    float a=aeloWeatherHash(vec3(i,0.0)).x;
    float b=aeloWeatherHash(vec3(i+vec2(1.0,0.0),0.0)).x;
    float c=aeloWeatherHash(vec3(i+vec2(0.0,1.0),0.0)).x;
    float d=aeloWeatherHash(vec3(i+vec2(1.0,1.0),0.0)).x;
    return mix(mix(a,b,f.x),mix(c,d,f.x),f.y);
}
float aeloWeatherFbm(vec2 p)
{
    float value=0.0;
    float weight=0.5;
    for(int i=0;i<4;++i)
    {
        value+=weight*aeloWeatherNoise(p);
        p=p*2.03+vec2(17.1,9.2);
        weight*=0.5;
    }
    return value;
}
// Raindrop rings: three layers of cells, each drop starting at its own time.
// Returns a slope (x,y) that bends the water surface normal.
vec2 aeloWeatherRipples(vec2 p,float time)
{
    vec2 slope=vec2(0.0);
    for(int layer=0;layer<3;++layer)
    {
        vec2 q=p*(2.3+float(layer)*0.85)+vec2(float(layer)*7.31,float(layer)*3.17);
        vec2 cell=floor(q);
        vec3 h=aeloWeatherHash(vec3(cell,float(layer)*3.7+1.0));
        vec2 delta=fract(q)-(0.25+0.5*h.xy);
        float t=fract(time*(0.9+0.6*h.z)+h.x);
        float r=length(delta);
        float front=r-t*0.48;
        float wave=sin(front*70.0)*exp(-front*front*700.0)*(1.0-t)*(1.0-t);
        slope+=wave*delta/max(r,0.0001);
    }
    return slope*0.45;
}
// Rings where someone stepped into water, and the print a step leaves in snow.
vec2 aeloWeatherStepRipples(vec3 world,out float press)
{
    vec2 slope=vec2(0.0);
    press=0.0;
    for(int i=0;i<16;++i)
    {
        vec4 s=aeloWeatherSteps[i];
        if(s.w>150.0)continue;
        vec2 d=world.xy-s.xy;
        float r=length(d);
        if(r>1.8||abs(world.z-s.z)>0.7)continue;
        if(s.w<3.0)
        {
            for(int ring=0;ring<2;++ring)
            {
                float age=s.w-float(ring)*0.18;
                if(age<0.0)continue;
                float front=r-age*0.62;
                slope+=sin(front*34.0)*exp(-front*front*90.0)*exp(-age*1.4)*d/max(r,0.0001)*0.9;
            }
        }
        // An oval print that fades as new snow covers it.
        vec2 q=vec2(d.x,d.y*1.85);
        press=max(press,(1.0-smoothstep(0.08,0.13,length(q)))*exp(-s.w/120.0));
    }
    return slope;
}
// True inside a nearby avatar: a soft-edged column from just above the feet to
// a little over the head, so ground effects never paint skin or clothes.
float aeloWeatherOnBody(vec3 world)
{
    float body=0.0;
    for(int i=0;i<16;++i)
    {
        vec4 b=aeloWeatherBodies[i];
        if(b.w<=0.0)continue;
        float across=length(world.xy-b.xy);
        float above=world.z-b.z;
        float inside=(1.0-smoothstep(0.45,0.7,across))*smoothstep(0.02,0.1,above)*(1.0-smoothstep(b.w+0.25,b.w+0.45,above));
        body=max(body,inside);
    }
    return body;
}
// Water reflection: march the reflected ray through the depth buffer.
vec3 aeloWeatherReflect(vec3 world,vec3 direction,vec3 normal,vec3 fallback)
{
    vec3 ray=reflect(direction,normal);
    vec3 p=world+normal*0.04;
    float stride=0.1;
    for(int i=0;i<28;++i)
    {
        p+=ray*stride;
        stride*=1.18;
        vec4 eye=aeloWeatherView*vec4(p,1.0);
        vec4 clip=aeloWeatherProjection*eye;
        if(clip.w<=0.0)break;
        vec2 uv=clip.xy/clip.w*0.5+0.5;
        if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0)break;
        float sceneDepth=texture(depthMap,uv).r;
        vec4 scene=aeloWeatherInvProjection*vec4(uv*2.0-1.0,sceneDepth*2.0-1.0,1.0);
        float sceneZ=scene.z/max(abs(scene.w),0.00001);
        float rayZ=eye.z;
        if(rayZ<sceneZ&&sceneZ-rayZ<stride*2.5+0.25)
        {
            vec3 hit=texture(diffuseRect,uv).rgb;
            vec2 border=min(uv,1.0-uv);
            float fade=smoothstep(0.0,0.1,min(border.x,border.y))*(1.0-float(i)/28.0);
            return mix(fallback,hit,fade);
        }
    }
    return fallback;
}
// Splash crowns: droplets thrown up around a fresh footstep, seen along the view ray.
float aeloWeatherSplash(vec3 origin,vec3 direction,float reach)
{
    float glow=0.0;
    for(int i=0;i<16;++i)
    {
        vec4 s=aeloWeatherSteps[i];
        if(s.w>0.5)continue;
        float t=s.w/0.5;
        for(int k=0;k<8;++k)
        {
            vec3 h=aeloWeatherHash(vec3(s.xy*7.0,float(k)));
            float angle=(float(k)+h.x*0.6)*0.785398;
            float spread=(0.06+0.32*t)*(0.7+0.5*h.y);
            float lift=(0.9+0.6*h.z)*t*(1.0-t)*0.55;
            vec3 drop=vec3(s.xy+vec2(cos(angle),sin(angle))*spread,s.z+0.03+lift);
            vec3 toDrop=drop-origin;
            float along=dot(toDrop,direction);
            if(along<=0.0||along>reach)continue;
            float miss=length(toDrop-direction*along);
            float size=0.011+0.004*h.x;
            glow+=(1.0-smoothstep(size*0.4,size,miss))*(1.0-t);
        }
    }
    return glow;
}

// Keep the hash local even at high altitudes. Each metre-wide column
// has a different vertical offset and descent rate.
vec4 aeloParticleSeed(vec3 cell)
{
    vec4 p=fract(cell.xyzx*vec4(0.1031,0.1030,0.0973,0.1099));
    p+=dot(p,p.wzxy+33.33);
    return fract((p.xxyz+p.yzzw)*p.zywx);
}

// Drops or flakes, one to a cell, in a grid that stays put in the world.
// scale 1 is the weather around you; larger grids carry it into the distance.
// Returns how much of the pixel they cover and how bright the nearest one is.
vec2 aeloPrecipitation(vec3 eye,vec3 ray,float surface,float pixelAngle,float amount,bool snow,float scale)
{
    surface/=scale;
    bool wide=scale>1.5;
    float begin=wide?1.7:snow?0.35:0.8;
    if(amount<=0.0||surface<=begin)return vec2(0.0);
    // With speeds in sixteenths of a cell/sec the vertical addresses
    // repeat exactly after 1024 seconds. Flutter uses whole cycles too.
    float clock=mod(aeloWeatherWind.z,1024.0);
    float period=64.0/scale;
    vec3 start=mod(eye-vec3(aeloWeatherDrift.xy,0.0),64.0)/scale;
    if(snow)start+=vec3(17.2,11.5,3.7);
    float cover=0.0;
    float shine=0.0;
    // Walk to each cell boundary. Sampling only at fixed distances skips
    // drops near the edges and forces them into conspicuous narrow rows.
    vec3 face=step(vec3(0.0),ray);
    vec3 invRay=(2.0*face-1.0)/max(abs(ray),vec3(0.000001));
    float along=begin;
    float limit=min(surface,10.5);
    // Never wider than it is on screen: distant rain is fine, not fat.
    float finest=pixelAngle*0.55;
    for(int i=0;i<24;++i)
    {
        if(along>=limit)break;
        vec3 p=start+ray*along;
        p.x+=fract(mod(floor(p.y),period)*0.618034);
        vec2 column=mod(floor(p.xy),period);
        float lane=fract(dot(column,vec2(0.06711056,0.00583715)));
        float offset=fract(52.982*lane);
        float rate=fract(73.71*lane);
        float speed=snow?(wide?4.0+floor(rate*4.0):(7.0+floor(rate*10.0))*(scale<0.9?2.0:1.0))/16.0
                        :(wide?50.0+floor(rate*25.0):100.0+floor(rate*49.0))/16.0;
        p.z+=offset+mod(clock*speed,64.0);
        vec3 local=fract(p);
        vec3 exitDist=(face-local)*invRay;
        float entry=along;
        along+=min(min(exitDist.x,exitDist.y),exitDist.z)+0.0001;
        vec4 seed=aeloParticleSeed(vec3(column,mod(floor(p.z),64.0)));
        if(seed.w>(snow?0.34+0.66*amount:0.18+0.82*amount))continue;

        vec3 scatter=snow?vec3(0.68,0.68,0.87):vec3(0.86,0.86,0.66);
        vec3 center=0.5+(seed.xyz-0.5)*scatter;
        vec3 delta=center-local;
        float size=fract(seed.z*19.13+seed.x*7.17);
        if(snow)
        {
            // Different phases keep individual flakes wandering in still air.
            vec2 wave=abs(2.0*fract(vec2(size,seed.z)+clock*vec2(193.0,259.0)/1024.0)-1.0);
            delta.xy+=0.20*(smoothstep(vec2(0.0),vec2(1.0),wave)-0.5);
        }
        float projected=dot(delta,ray);
        vec3 miss=delta-ray*projected;
        float depth=entry+projected;
        if(dot(miss,miss)>(snow?0.0031:0.033))continue;
        float coverage;
        float gleam;
        if(snow)
        {
            // Small flakes are common, big clumps rare. Each is a turning,
            // uneven clump, and one right at the lens goes soft.
            float radius=(wide?0.80:1.0)*mix(0.0052,0.0125,size*size);
            float blur=max(depth,0.0)*pixelAngle*0.75+(wide?0.0:0.0062/max(depth,0.3));
            vec3 side=normalize(cross(ray,vec3(0.0,0.0,1.0))+vec3(0.0001,0.0,0.0));
            vec2 flat2=vec2(dot(miss,side),dot(miss,cross(side,ray)));
            float turn=seed.x*6.28318+clock*(fract(seed.y*9.7)>0.5?1.0:-1.0)*6.28318*(1.0+floor(seed.z*3.0))*64.0/1024.0*0.25;
            flat2=mat2(cos(turn),-sin(turn),sin(turn),cos(turn))*flat2;
            flat2.y*=1.0+0.5*fract(seed.x*31.7);
            float angle=atan(flat2.y,flat2.x+0.00001);
            float edge=radius*(1.0+0.10*sin(angle*3.0+seed.y*6.28)+0.07*sin(angle*5.0+seed.x*6.28));
            coverage=1.0-smoothstep(0.12*edge,edge+blur,length(flat2));
            coverage*=edge*edge/(edge*edge+0.5*blur*blur);
            gleam=mix(0.82,1.12,seed.y);
        }
        else
        {
            // Project a short exposure of the actual velocity onto the
            // viewing plane. Looking along the fall turns a streak into a dot.
            float fall=wide?speed*0.8:speed;
            vec3 travel=vec3(aeloWeatherWind.xy/scale*(wide?0.8:1.0),-fall)*mix(0.011,0.020,size);
            vec3 axis=travel-ray*dot(travel,ray);
            float t=clamp(-dot(miss,axis)/max(dot(axis,axis),1e-8),-1.0,1.0);
            depth+=t*dot(travel,ray);
            // Two to four millimetres of water, spread over at least a pixel.
            float width=mix(0.0013,0.0030,size*size)*(wide?1.15:1.0);
            float drawn=max(width,max(depth,0.0)*finest);
            float off=length(miss+t*axis)/drawn;
            coverage=exp(-off*off*1.1);
            coverage*=smoothstep(-1.0,-0.2,t)*(1.0-smoothstep(0.35,1.0,t));
            coverage*=mix(0.62,1.0,width/drawn)*min(1.0,sqrt(width/drawn)*1.35);
            // A drop is a tiny lens: bright down one side, dark down the other.
            gleam=mix(0.62,1.25,seed.x)*(0.85+0.3*t);
        }
        float fade=smoothstep(begin,begin+(wide?0.9:snow?0.9:1.1),depth);
        fade*=1.0-smoothstep(7.2,10.5,depth);
        fade*=smoothstep(0.0,0.12/scale,surface-depth);
        coverage*=fade;
        shine+=gleam*coverage*(1.0-cover);
        cover+=coverage*(1.0-cover);
    }
    return vec2(cover,shine/max(cover,0.0001));
}

// Past the last drop you could pick out, rain and snow hang as drifting sheets.
float aeloWeatherVeil(vec3 ray,float reach,float time,float amount,bool snow)
{
    float flat2=max(length(ray.xy),0.02);
    vec2 bearing=ray.xy/flat2;
    // Upward the path leaves the weather through the cloud above it.
    float far0=min(reach,70.0/max(ray.z,0.06));
    vec2 slide=aeloWeatherDrift.zw*0.02;
    float sheet=aeloWeatherNoise(bearing*5.0+slide+ray.z*1.3)*0.6+aeloWeatherNoise(bearing*13.0-slide*1.7+ray.z*2.1)*0.4;
    float fine=aeloWeatherNoise(bearing*(snow?60.0:210.0)+vec2(ray.z/flat2*(snow?18.0:11.0)+time*(snow?0.35:4.1)))*0.6
              +aeloWeatherNoise(bearing.yx*(snow?110.0:90.0)+vec2(ray.z/flat2*(snow?31.0:7.0)+time*(snow?0.5:2.7)))*0.4;
    float thick=amount*amount*(snow?0.0120:0.0062)*(0.45+1.1*sheet)*(0.86+0.28*fine);
    return 1.0-exp(-thick*max(far0-9.0,0.0));
}

// Where drops land: a ring on the surface, a crown above it and a bead thrown
// up from the middle. Crowns are read at a few heights along the view ray.
float aeloWeatherImpacts(vec3 world,vec3 direction,float reach,float time,float amount)
{
    float down=max(-direction.z,0.06);
    float near0=smoothstep(0.7,1.6,reach)*(1.0-smoothstep(9.0,17.0,reach));
    if(near0<=0.0)return 0.0;
    float soft=reach*0.0011;
    float light=0.0;
    for(int level=0;level<4;++level)
    {
        float height=float(level)*0.009;
        vec2 p=(world.xy-direction.xy/down*height)*7.0;
        vec2 cell=floor(p);
        vec4 seed=aeloParticleSeed(vec3(mod(cell,512.0),float(3)));
        // Each spot is struck again and again, never in step with the next.
        float beat=time*(1.5+1.2*seed.z)+seed.w*17.0;
        float turn=floor(beat);
        vec4 hit=aeloParticleSeed(vec3(mod(cell,512.0)+mod(turn,64.0)*7.0,mod(turn,64.0)));
        if(hit.w>0.16+0.80*amount)continue;
        float t=fract(beat)*3.4;
        if(t>1.0)continue;
        vec2 off=(fract(p)-(0.28+0.44*hit.xy))/7.0;
        float r=length(off);
        float crown=4.0*t*(1.0-t)*0.021*(0.5+0.8*hit.z);
        float ring=mix(0.004,0.024,sqrt(t))*(0.6+0.6*hit.z)+height*0.4;
        float wall=1.0-smoothstep(0.0008,0.0034+soft,abs(r-ring));
        float angle=atan(off.y,off.x+0.00001);
        float spikes=level==0?0.5:(0.25+0.75*smoothstep(-0.4,0.9,sin(angle*(7.0+floor(hit.x*6.0))+hit.y*6.28)+0.6*sin(angle*3.0+hit.z*6.28)));
        float bead=level>0?(1.0-smoothstep(0.0015,0.0038+soft,r))*(1.0-smoothstep(0.0,0.009,abs(height-crown*1.5))):0.0;
        light+=(wall*spikes*step(height,crown+0.001)*(1.0-t)+bead*0.9)*(level==0?0.34:0.8);
    }
    return min(light,1.0)*near0;
}

// What is bright on screen keeps its shape but stays under a ceiling, as it
// does when the sun goes in. Dark things are left as they are.
vec3 aeloWeatherUnder(vec3 color,float seen,float ceiling,float share)
{
    float y=max(dot(color,vec3(0.2126,0.7152,0.0722))*seen,0.0001);
    float under=ceiling*(1.0-exp(-y/ceiling))+0.05*y;
    return color*mix(1.0,min(under/y,1.0),share);
}

vec3 aeloWeatherColor(vec3 color)
{
    float snowCover=aeloWeatherState.x;
    if(dot(aeloWeather,vec4(1.0))+snowCover+aeloWeatherMood.x+aeloWeatherMood.z<=0.0)return color;
    float depth=texture(depthMap,vary_fragcoord).r;
    bool isSky=depth>=0.999999;
    vec4 view=aeloWeatherInvProjection*vec4(vary_fragcoord*2.0-1.0,depth*2.0-1.0,1.0);
    vec3 position=view.xyz/max(abs(view.w),0.00001);
    float distanceToSurface=isSky?512.0:min(length(position),512.0);
    vec3 origin=(aeloWeatherInvView*vec4(0.0,0.0,0.0,1.0)).xyz;
    vec3 direction=normalize(mat3(aeloWeatherInvView)*normalize(position));
    vec3 world=(aeloWeatherInvView*vec4(position,1.0)).xyz;
    float time=aeloWeatherState.w;
    float rain=aeloWeather.x;
    float soak=aeloWeather.w;

    // Overcast light: the cloud takes the sun away, so lit and shaded sides
    // draw together, colours quieten and everything cools a little.
    float storm=aeloWeatherMood.y;
    float gloom=max(max(max(rain,aeloWeather.y)*0.6,aeloWeather.z*0.62),aeloWeatherMood.x);
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    // How bright the open sky comes out on screen here, and how bright it may
    // be under this weather. Lands lit for a blazing noon need it most; a night
    // sky is under the ceiling already.
#ifndef NO_POST
    float seen=max(exposure*texture(exposureMap,vec2(0.5,0.5)).r,0.05);
#else
    float seen=1.0;
#endif
    vec3 air=aeloWeatherFogTint;
    float open=dot(air,vec3(0.2126,0.7152,0.0722))*seen;
    float aim=mix(mix(0.95,0.60,gloom),0.36,storm)*(1.0-0.42*aeloWeather.z*aeloWeather.z);
    float daylight=gloom*smoothstep(0.10,0.45,open);
    float dim=mix(1.0,min(1.0,aim/max(open,0.001)),gloom);
    if(!isSky)
    {
        float even=pow(max(lum*seen,0.004)/0.22,-0.20*gloom);
        color=mix(color,vec3(lum),0.22*gloom)*clamp(even,0.62,1.10)*(1.0-0.14*gloom-0.26*storm);
        color*=mix(vec3(1.0),vec3(0.94,0.985,1.05),gloom);
        color=aeloWeatherUnder(color,seen,aim*0.78,daylight);
    }
    else
    {
        color=mix(color,vec3(lum),0.35*gloom)*dim;
        color=aeloWeatherUnder(color,seen,aim*1.25,daylight);
    }
    // The air between here and there darkens with the sky above it.
    air*=dim*(1.0-0.22*gloom-0.40*storm);
    air=mix(air,vec3(dot(air,vec3(0.2126,0.7152,0.0722)))*vec3(0.95,1.0,1.06),0.35*gloom);
    air*=min(1.0,0.92/max(dot(air,vec3(0.2126,0.7152,0.0722))*seen,0.001));

    // Normals come from screen derivatives, so work them out for every pixel
    // before any branch.
    vec3 normal=normalize(cross(dFdx(world),dFdy(world))+vec3(0.000001));
    if(dot(normal,direction)>0.0)normal=-normal;

    float onBody=isSky?0.0:aeloWeatherOnBody(world);
    if(!isSky&&distanceToSurface<220.0)
    {
        // Avatars get the weather as clothes and hair would: a little damp in
        // rain and a light dusting of snow on the top of the head and shoulders,
        // never puddles, ripples or a white coat.
        float flatness=smoothstep(0.82,0.97,normal.z)*(1.0-onBody);
        float upward=smoothstep(0.35,0.85,normal.z);
        float press=0.0;
        vec2 stepSlope=aeloWeatherStepRipples(world,press);
        press*=1.0-onBody;

        if(soak>0.0)
        {
            // Puddles collect in hollows: a slow noise field that grows as the ground soaks.
            float field=aeloWeatherFbm(world.xy*0.33);
            float puddle=smoothstep(0.70-0.30*soak,0.74-0.26*soak,field)*flatness*smoothstep(0.15,0.5,soak);
            float damp=soak*mix(mix(0.25,1.0,upward),0.4,onBody);
            // Wet ground is darker and slightly richer in colour.
            color=mix(color,color*color*1.6,0.12*damp);
            color*=1.0-0.34*damp-0.30*puddle;
            vec2 slope=stepSlope*(0.35+0.65*puddle);
            if(rain>0.0)slope+=aeloWeatherRipples(world.xy,time*1.2)*rain*(0.25+0.75*puddle);
            vec3 surface=normalize(vec3(-slope,1.0));
            vec3 waterNormal=normalize(mix(normal,surface,flatness));
            float facing=max(dot(-direction,waterNormal),0.0);
            float fresnel=0.02+0.98*pow(1.0-facing,5.0);
            float shine=puddle*0.95+damp*flatness*0.35+onBody*damp*upward*0.1;
            if(shine>0.01)
            {
                vec3 skyColor=mix(air*1.15,aeloWeatherUnder(texture(diffuseRect,vec2(vary_fragcoord.x,0.96)).rgb*dim,seen,aim*1.25,daylight),0.5);
                vec3 mirrored=skyColor;
                if(aeloWeatherWind.w>0.5&&distanceToSurface<70.0&&shine>0.08)
                    mirrored=min(aeloWeatherReflect(world,direction,waterNormal,skyColor),max(skyColor*1.15,color));
                float amount=clamp(max(fresnel,0.06*puddle)*shine,0.0,0.92);
                color=mix(color,mirrored,amount);
                // A small highlight where the light catches a ripple.
                vec3 halfway=normalize(normalize(aeloWeatherSun.xyz+vec3(0.0,0.0,0.0001))-direction);
                color+=aeloWeatherFogTint*aeloWeatherSun.w*pow(max(dot(waterNormal,halfway),0.0),180.0)*2.5*shine;
            }
            if(rain>0.0&&flatness>0.05)
                color=mix(color,air*1.55+vec3(0.06/seen),aeloWeatherImpacts(world,direction,distanceToSurface,time,rain)*flatness*0.46);
        }
        if(snowCover>0.0)
        {
            // Snow settles on what faces up, thinner on slopes and patchy at first.
            float drift=aeloWeatherFbm(world.xy*0.9+vec2(3.7,1.3));
            float snowDepth=clamp(snowCover*1.35-(1.0-upward)*1.4-(0.55-drift)*0.7*(1.0-snowCover),0.0,1.0)*upward;
            snowDepth*=1.0-0.7*press;
            // On avatars: only the most level parts, patchy, and never thick.
            float dusting=0.45*smoothstep(0.75,0.95,normal.z)*smoothstep(0.35,0.65,aeloWeatherFbm(world.xy*16.0+world.z*3.0));
            snowDepth=mix(snowDepth,min(snowDepth,dusting),onBody);
            // Snow is a bright layer of its own: it follows the light and shadow
            // around it only gently, so the pattern underneath does not show through.
            float light=clamp(mix(1.0,lum/0.22,0.3),0.35,2.2)*(1.0-0.14*gloom-0.2*storm);
            // Soft drifts: the surface swells, catches light on one side and
            // holds blue shade on the other. Grain shows up close.
            float close0=1.0-smoothstep(14.0,60.0,distanceToSurface);
            vec2 at=world.xy*0.9+vec2(3.7,1.3);
            vec2 swell=vec2(aeloWeatherFbm(at+vec2(0.16,0.0)),aeloWeatherFbm(at+vec2(0.0,0.16)))-drift;
            vec2 grit=(vec2(aeloWeatherNoise(world.xy*34.0),aeloWeatherNoise(world.yx*34.0+9.1))-0.5)*(1.0-smoothstep(3.0,12.0,distanceToSurface));
            vec3 snowNormal=normalize(vec3(-(swell*2.1+grit*0.20)*close0*(1.0-onBody),1.0));
            vec2 lamp=normalize(aeloWeatherSun.xy+vec2(0.0001));
            float lean=clamp(dot(snowNormal.xy,lamp)*1.5,-0.5,0.5);
            light*=1.0+lean*mix(0.55,0.28,gloom);
            vec3 snowColor=(mix(vec3(0.86,0.90,0.98),vec3(0.70,0.80,1.0),clamp(-lean*1.1,0.0,1.0))*light*0.86+air*0.18)*(0.94+0.06*drift);
            float sparkle=step(0.9965,aeloWeatherHash(vec3(floor(world.xy*70.0),floor(time*1.5))).x)*pow(max(dot(-direction,normal),0.0),2.0);
            snowColor=aeloWeatherUnder(snowColor,seen,aim*1.05,max(daylight,0.5));
            color=mix(color,snowColor,snowDepth)+vec3(sparkle*snowDepth*light*0.8);
            // Prints read as soft blue shadows in the snow.
            color=mix(color,color*vec3(0.62,0.7,0.86),press*smoothstep(0.1,0.4,snowCover));
        }
    }

    // Haze: thick near the ground, thinning with height, tinted by the sky and
    // brighter toward the sun. Slow noise lets it drift instead of sitting flat.
    float haze=aeloWeather.z;
    if(haze>0.0)
    {
        float falloff=0.07;
        float height=origin.z-aeloWeatherState.z;
        float rise=direction.z*distanceToSurface;
        float base=exp(-falloff*max(height,-30.0));
        float integral=abs(rise)>0.01?base*(1.0-exp(-falloff*rise))/(falloff*direction.z):base*distanceToSurface;
        float density=haze*haze*0.11+haze*0.02;
        float wander=aeloWeatherFbm((origin.xy+direction.xy*min(distanceToSurface,80.0)*0.6-aeloWeatherDrift.zw)*0.025);
        float mist=1.0-exp(-(density*integral+haze*0.0025*distanceToSurface)*(0.7+0.6*wander));
        mist*=mix(0.22,1.0,smoothstep(1.0,11.0,distanceToSurface));
        vec3 toSun=normalize(aeloWeatherSun.xyz+vec3(0.0,0.0,0.0001));
        float mu=max(dot(direction,toSun),0.0);
        vec3 hazeColor=air*(1.0+aeloWeatherSun.w*(pow(mu,8.0)*1.4+pow(mu,80.0)*3.0));
        // Keep the shape of the clouds overhead; only their feet are in the haze.
        if(isSky)mist*=mix(1.0,1.0-0.72*smoothstep(0.02,0.30,direction.z),aeloWeatherMood.x);
        color=mix(color,hazeColor,clamp(mist,0.0,0.97));
    }
    if(soak>0.0&&!isSky)
        color+=vec3(0.75,0.82,0.9)*aeloWeatherFogTint*min(aeloWeatherSplash(origin,direction,distanceToSurface),1.0)*2.0;

    // Keep the soft edge about one pixel wide across resolutions and zoom.
    float pixelAngle=2.0*abs(aeloWeatherInvProjection[1][1])/float(textureSize(depthMap,0).y);
    vec3 ambient=air*1.5+vec3(0.06/seen);
    bool distant=aeloWeatherMood.w>0.5;
    if(rain>0.0)
    {
        if(distant)
        {
            float veil=aeloWeatherVeil(direction,distanceToSurface,time,rain,false);
            if(isSky)veil*=1.0-0.62*smoothstep(0.03,0.28,direction.z);
            color=mix(color,air*mix(1.0,0.80,storm),veil);
            vec2 wide=aeloPrecipitation(origin,direction,distanceToSurface,pixelAngle,rain,false,2.0);
            float back=smoothstep(0.45,0.95,dot(color,vec3(0.333))/max(dot(ambient,vec3(0.333)),0.001));
            color=mix(color,mix(ambient*wide.y*0.95,color*0.66,back),wide.x*0.44*(0.5+0.5*rain));
        }
        vec2 drops=aeloPrecipitation(origin,direction,distanceToSurface,pixelAngle,rain,false,1.0);
        // Water bends the sky towards you: light on dark things. Against a
        // pale sky the same drop shows the ground and reads as a dark line.
        float behind=dot(color,vec3(0.2126,0.7152,0.0722)),front=dot(ambient,vec3(0.2126,0.7152,0.0722));
        float pale=smoothstep(0.45,0.95,behind/max(front,0.001));
        vec3 streak=mix(ambient*drops.y*1.08,color*mix(0.50,0.82,clamp(drops.y-0.4,0.0,1.0)),pale);
        color=mix(color,streak,drops.x*mix(0.50,0.62,pale)*(0.60+0.40*rain));
    }
    float snow=aeloWeather.y;
    if(snow>0.0)
    {
        float behind=dot(color,vec3(0.2126,0.7152,0.0722))*seen;
        vec3 flake=ambient*1.02+vec3(0.10/seen);
        flake=mix(flake,air*0.74,isSky?0.75*smoothstep(0.25,0.6,behind):0.0);
        flake*=min(1.0,0.90/max(dot(flake,vec3(0.2126,0.7152,0.0722))*seen,0.001));
        if(distant)
        {
            float veil=aeloWeatherVeil(direction,distanceToSurface,time,snow,true);
            if(isSky)veil*=1.0-0.45*smoothstep(0.03,0.35,direction.z);
            color=mix(color,air*1.12,veil);
            vec2 wide=aeloPrecipitation(origin,direction,distanceToSurface,pixelAngle,snow,true,2.0);
            color=mix(color,flake*wide.y,wide.x*0.72);
        }
        if(distant)
        {
            vec2 fine=aeloPrecipitation(origin,direction,distanceToSurface,pixelAngle,snow,true,0.5);
            color=mix(color,flake*fine.y,min(fine.x*0.9,0.9));
        }
        vec2 flakes=aeloPrecipitation(origin,direction,distanceToSurface,pixelAngle,snow,true,1.0);
        color=mix(color,flake*1.06*flakes.y,min(flakes.x*0.94,0.94));
    }
    // Lightning lights the street for a moment, less the further off things are.
    float flash=aeloWeatherMood.z;
    if(flash>0.0&&!isSky)color+=(color*0.80+vec3(0.018,0.022,0.034))*flash*exp(-distanceToSurface*0.004);
    return max(color,vec3(0.0));
}
// ---- Aelo look: realism in the final pass ----------------------------------
uniform vec4 aeloRealism; // sun rays, atmosphere, light bounce, lens flare and dirt
uniform vec4 aeloRealismMode; // AgX on, bounce reach (m), seconds, compare split (0: off)
uniform vec4 aeloRealismExtra; // clarity, soft fill light, reserved

vec3 aeloLookView(vec2 uv,float depth)
{
    vec4 v=aeloWeatherInvProjection*vec4(uv*2.0-1.0,depth*2.0-1.0,1.0);
    return v.xyz/max(abs(v.w),0.00001);
}
// ---- Ray-traced lighting (screen space) ------------------------------------
// Rays are traced through the depth buffer from each pixel: they pick up the
// light of whatever they hit (bounce light and colour bleeding), tell how much
// open sky a point sees (ambient occlusion), and check the path to the sun just
// above the surface (contact shadows under feet, hands and small objects).
uniform sampler2D normalMap;
uniform vec4 aeloRay;    // traced on, rays per pixel, contact shadow strength, noise seed
uniform vec4 aeloRaySun; // direction to the sun or moon in view space, its strength
vec3 aeloRayNormal(vec2 uv)
{
    vec2 fenc=texture(normalMap,uv).xy*4.0-2.0;
    float f=dot(fenc,fenc);
    float g=sqrt(max(1.0-f/4.0,0.0));
    return normalize(vec3(fenc*g,1.0-f/2.0));
}
vec2 aeloRayProject(vec3 p)
{
    vec4 c=aeloWeatherProjection*vec4(p,1.0);
    return c.xy/max(abs(c.w),0.00001)*0.5+0.5;
}
// Interleaved gradient noise: an even spread of ray angles between neighbours.
float aeloRayNoise(vec2 pixel)
{
    pixel+=aeloRay.w*vec2(47.0,17.0);
    return fract(52.9829189*fract(dot(pixel,vec2(0.06711056,0.00583715))));
}
// March a ray through the depth buffer. True on a hit, with where and how far.
bool aeloRayMarch(vec3 origin,vec3 dir,float reach,int steps,float jitter,out vec2 hitUV,out float hitT)
{
    hitUV=vec2(0.0);
    hitT=reach;
    for(int i=0;i<16;++i)
    {
        if(i>=steps)break;
        float f=(float(i)+jitter)/float(steps);
        float t=reach*f*f*0.85+reach*f*0.15; // more steps close by, where detail is
        vec3 p=origin+dir*t;
        if(p.z>-0.05)break; // behind the camera
        vec2 uv=aeloRayProject(p);
        if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0)break;
        float d=texture(depthMap,uv).r;
        if(d>=0.999999)continue;
        float behind=aeloLookView(uv,d).z-p.z;
        if(behind>0.01&&behind<0.18+t*0.35)
        {
            hitUV=uv;
            hitT=t;
            return true;
        }
    }
    return false;
}
vec3 aeloRayBounce(vec3 color)
{
    float strength=aeloRealism.z;
    float depth=texture(depthMap,vary_fragcoord).r;
    if(strength<=0.0||depth>=0.999999)return color;
    vec3 P=aeloLookView(vary_fragcoord,depth);
    vec3 N=aeloRayNormal(vary_fragcoord);
    if(dot(N,-P)<0.0)N=-N;
    float dist=max(-P.z,0.3);
    float reach=max(aeloRealismMode.y,0.6)*1.6;
    vec2 pixel=floor(vary_fragcoord*vec2(textureSize(depthMap,0)));
    float noise=aeloRayNoise(pixel), jitter=aeloRayNoise(pixel.yx+vec2(13.0,71.0));
    vec3 T=normalize(abs(N.z)<0.999?cross(N,vec3(0.0,0.0,1.0)):cross(N,vec3(1.0,0.0,0.0)));
    vec3 B=cross(N,T);
    vec3 origin=P+N*(0.03+dist*0.002);
    int rays=int(aeloRay.y);
    vec3 gathered=vec3(0.0);
    float blocked=0.0;
    for(int r=0;r<8;++r)
    {
        if(r>=rays)break;
        // Cosine-weighted directions over the hemisphere above the surface.
        float u1=fract(noise+float(r)*0.6180340);
        float u2=fract(noise*7.31+float(r)*0.3819660+0.5/float(rays));
        float phi=6.2831853*u1;
        float sinT=sqrt(u2), cosT=sqrt(1.0-u2);
        vec3 dir=normalize(T*cos(phi)*sinT+B*sin(phi)*sinT+N*cosT);
        vec2 hitUV;
        float t;
        if(aeloRayMarch(origin,dir,reach,12,jitter,hitUV,t))
        {
            // Light leaving the surface it hit, if that surface faces back.
            vec3 hitN=aeloRayNormal(hitUV);
            float facing=clamp(dot(hitN,-dir)*1.5+0.25,0.0,1.0);
            float fall=1.0/(1.0+2.0*(t*t)/(reach*reach));
            gathered+=min(texture(diffuseRect,hitUV).rgb,vec3(4.0))*facing*fall;
            blocked+=fall;
        }
    }
    gathered/=float(max(rays,1));
    blocked/=float(max(rays,1));
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    vec3 albedo=clamp(color/(lum+0.25),0.0,2.0)*0.4;
    color*=1.0-strength*0.5*clamp(blocked*1.2,0.0,1.0);
    color+=albedo*gathered*strength*2.4;
    return color;
}
vec3 aeloRayContact(vec3 color)
{
    float amount=aeloRay.z*aeloRaySun.w;
    float depth=texture(depthMap,vary_fragcoord).r;
    if(amount<=0.0||depth>=0.999999)return color;
    vec3 P=aeloLookView(vary_fragcoord,depth);
    float dist=-P.z;
    if(dist>45.0)return color;
    vec3 N=aeloRayNormal(vary_fragcoord);
    vec3 L=normalize(aeloRaySun.xyz);
    float facing=dot(N,L);
    if(facing<=0.02)return color; // turned away: already in its own shadow
    vec2 pixel=floor(vary_fragcoord*vec2(textureSize(depthMap,0)));
    float jitter=aeloRayNoise(pixel+vec2(31.0,7.0));
    float reach=0.3+dist*0.012;
    vec2 hitUV;
    float t;
    if(!aeloRayMarch(P+N*(0.015+dist*0.0015),L,reach,14,jitter,hitUV,t))return color;
    float shadow=1.0-0.5*t/reach; // softer the further the blocker
    float fade=1.0-smoothstep(25.0,45.0,dist);
    return color*(1.0-amount*0.6*shadow*fade*clamp(facing*3.0,0.0,1.0));
}

// Light bounce: lit surfaces nearby in view tint this one, and tight corners
// darken softly. Ten samples on a spiral that turns per pixel.
vec3 aeloLookSurface(vec3 color)
{
    if(aeloRay.x>0.0)return aeloRayContact(aeloRayBounce(color));
    float strength=aeloRealism.z;
    float depth=texture(depthMap,vary_fragcoord).r;
    vec3 P=aeloLookView(vary_fragcoord,depth);
    vec3 N=normalize(cross(dFdx(P),dFdy(P))+vec3(0.000001));
    if(strength<=0.0||depth>=0.999999)return color;
    if(dot(N,P)>0.0)N=-N;
    float dist=max(-P.z,0.3);
    float reach=aeloRealismMode.y;
    vec2 size=vec2(textureSize(depthMap,0));
    float radius=min(reach*aeloWeatherProjection[1][1]/(2.0*dist),0.2);
    float spin=aeloWeatherHash(vec3(floor(vary_fragcoord*size),7.0)).x*6.2831853;
    vec3 gathered=vec3(0.0);
    float occlusion=0.0;
    for(int i=0;i<10;++i)
    {
        float f=(float(i)+0.5)/10.0;
        float a=spin+float(i)*2.3999632;
        vec2 uv=vary_fragcoord+vec2(cos(a),sin(a)*size.x/size.y)*radius*sqrt(f);
        if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0)continue;
        float d=texture(depthMap,uv).r;
        if(d>=0.999999)continue;
        vec3 V=aeloLookView(uv,d)-P;
        float len=length(V);
        if(len<0.02)continue;
        float facing=max(dot(N,V/len),0.0);
        float fall=1.0/(1.0+(len*len)/(reach*reach));
        gathered+=texture(diffuseRect,uv).rgb*facing*fall;
        occlusion+=facing*fall;
    }
    gathered/=10.0;
    occlusion/=10.0;
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    vec3 albedo=clamp(color/(lum+0.25),0.0,2.0)*0.35;
    color*=1.0-strength*0.55*clamp(occlusion*1.5,0.0,1.0);
    color+=albedo*gathered*strength*2.0;
    return color;
}
// Soft fill light: like a studio fill, dark areas come up gently and keep
// their colour; mid-tones and highlights are left as they are.
vec3 aeloLookFill(vec3 color)
{
    float fill=aeloRealismExtra.y;
    if(fill<=0.0)return color;
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    float lift=fill*(1.0-smoothstep(0.0,0.35,lum));
    return color*(1.0+lift*0.9)+vec3(0.006*lift);
}
// Clarity: local contrast. Detail is lifted against a soft local average, in
// proportion to brightness, so edges get crisper without halos or noise.
vec3 aeloLookClarity(vec3 color)
{
    float amount=aeloRealismExtra.x;
    if(amount<=0.0)return color;
    vec2 texel=1.0/vec2(textureSize(diffuseRect,0));
    float lum=dot(color,vec3(0.2126,0.7152,0.0722));
    float average=0.0;
    for(int i=0;i<8;++i)
    {
        float a=float(i)*0.7853982;
        float reach=(i-(i/2)*2)==0?5.0:9.0;
        vec2 offset=vec2(cos(a),sin(a))*texel*reach*max(aelo_photo_scale,1.0);
        average+=dot(texture(diffuseRect,vary_fragcoord+offset).rgb,vec3(0.2126,0.7152,0.0722));
    }
    average/=8.0;
    float detail=clamp((lum-average)/(average+0.05),-0.6,0.6);
    return color*(1.0+detail*amount*0.55);
}
// Atmosphere, sun rays, and lens flare and dirt.
vec3 aeloLookAir(vec3 color)
{
    if(aeloRealism.x+aeloRealism.y+aeloRealism.w<=0.0)return color;
    float depth=texture(depthMap,vary_fragcoord).r;
    bool isSky=depth>=0.999999;
    vec3 P=aeloLookView(vary_fragcoord,depth);
    float dist=isSky?2000.0:length(P);
    vec3 origin=(aeloWeatherInvView*vec4(0.0,0.0,0.0,1.0)).xyz;
    vec3 dir=normalize(mat3(aeloWeatherInvView)*normalize(P));
    vec3 toSun=normalize(aeloWeatherSun.xyz+vec3(0.0,0.0,0.0001));
    float mu=max(dot(dir,toSun),0.0);
    vec2 size=vec2(textureSize(depthMap,0));
    float aspect=size.x/size.y;
    // Far scenery fades into the sky colour; thinner higher up.
    if(aeloRealism.y>0.0&&!isSky)
    {
        float height=max(origin.z-aeloWeatherState.z,0.0);
        float thin=exp(-0.006*max(height+dir.z*dist*0.5,0.0));
        float air=1.0-exp(-dist*aeloRealism.y*0.0022*thin);
        vec3 airColor=aeloWeatherFogTint*(1.05+aeloWeatherSun.w*pow(mu,6.0)*0.8);
        color=mix(color,airColor,clamp(air,0.0,0.85));
    }
    vec4 clip=aeloWeatherProjection*aeloWeatherView*vec4(origin+toSun*800.0,1.0);
    if(clip.w<=0.0||toSun.z<-0.08)return color;
    vec2 sunUV=clip.xy/clip.w*0.5+0.5;
    float above=smoothstep(-0.08,0.06,toSun.z)*aeloWeatherSun.w;
    if(above<=0.0)return color;
    // Light shafts: march toward the sun through the depth buffer; open sky
    // lets light through, anything in the way casts a shaft of shadow.
    if(aeloRealism.x>0.0)
    {
        vec2 stride=(sunUV-vary_fragcoord)/24.0;
        vec2 uv=vary_fragcoord;
        float decay=1.0;
        float light=0.0;
        for(int i=0;i<24;++i)
        {
            uv+=stride;
            if(uv.x<0.0||uv.x>1.0||uv.y<0.0||uv.y>1.0)break;
            light+=step(0.999999,texture(depthMap,uv).r)*decay;
            decay*=0.96;
        }
        vec2 offset=(vary_fragcoord-sunUV)*vec2(aspect,1.0);
        float near=exp(-length(offset)*1.6);
        vec3 sunLight=aeloWeatherFogTint*vec3(1.3,1.12,0.88);
        // Shafts and glow are light scattered by the air between you and a
        // surface: a wall a few metres away has almost none in front of it,
        // so sunlight never seems to shine through it.
        float airBetween=isSky?1.0:1.0-exp(-dist*0.05);
        color+=sunLight*(light/9.0)*near*near*aeloRealism.x*above*1.1*airBetween;
        // The air glows toward the sun only where the way to the sun is open
        // sky, never over a wall or roof that blocks it.
        float open=isSky?1.0:clamp(light/6.0,0.0,1.0)*airBetween;
        color+=sunLight*(pow(mu,28.0)*0.3+pow(mu,240.0)*1.4)*aeloRealism.x*above*open;
    }
    // Lens: ghosts along the line through the centre, a faint halo, and dirt
    // on the glass that only shows against the sun.
    if(aeloRealism.w>0.0&&sunUV.x>-0.2&&sunUV.x<1.2&&sunUV.y>-0.2&&sunUV.y<1.2)
    {
        // How much of the sun's disc is open sky: a few samples, so the
        // flare fades smoothly as the sun slips behind an edge.
        float visible=0.0;
        for(int k=0;k<5;++k)
        {
            vec2 tap=sunUV+vec2(k==1?0.012:k==2?-0.012:0.0,k==3?0.012:k==4?-0.012:0.0);
            if(tap.x>=0.0&&tap.x<=1.0&&tap.y>=0.0&&tap.y<=1.0)visible+=step(0.999999,texture(depthMap,tap).r)*0.2;
        }
        vec2 axis=vec2(0.5)-sunUV;
        vec3 tint=vec3(0.0);
        for(int k=0;k<5;++k)
        {
            vec2 ghost=sunUV+axis*(0.9+0.9*float(k));
            float r=0.02+0.03*float(k-(k/3)*3);
            float g=1.0-smoothstep(r*0.5,r,length((vary_fragcoord-ghost)*vec2(aspect,1.0)));
            vec3 hue=k==0?vec3(1.0,0.7,0.4):k==1?vec3(0.5,0.8,1.0):k==2?vec3(0.8,0.6,1.0):k==3?vec3(0.6,1.0,0.7):vec3(1.0,0.9,0.6);
            tint+=hue*g*0.18;
        }
        vec2 offset=(vary_fragcoord-sunUV)*vec2(aspect,1.0);
        float ring=length(offset)-0.32;
        float halo=exp(-ring*ring*600.0)*0.12;
        float dirt=smoothstep(0.45,0.8,aeloWeatherFbm(vary_fragcoord*vec2(aspect,1.0)*7.0+vec2(4.1,2.7)))*exp(-length(offset)*1.6)*0.55;
        color+=(tint+vec3(halo)+vec3(1.0,0.95,0.85)*dirt)*aeloWeatherFogTint*2.0*visible*aeloRealism.w*above;
    }
    return color;
}
// AgX tone curve (as used by Blender and three.js), with the stock exposure.
vec3 aeloToneMapAgX(vec3 color)
{
    const mat3 inset=mat3(vec3(0.856627153315983,0.137318972929847,0.11189821299995),
        vec3(0.0951212405381588,0.761241990602591,0.0767994186031903),
        vec3(0.0482516061458583,0.101439036467562,0.811302368396859));
    const mat3 outset=mat3(vec3(1.1271005818144368,-0.1413297634984383,-0.14132976349843826),
        vec3(-0.11060664309660323,1.157823702216272,-0.11060664309660294),
        vec3(-0.016493938717834573,-0.016493938717834257,1.2519364065950405));
    float scale=exposure*texture(exposureMap,vec2(0.5,0.5)).r;
    vec3 exposed=color*scale;
    vec3 c=inset*max(exposed,vec3(0.0));
    c=clamp(log2(max(c,vec3(1e-10))),-12.47393,4.026069);
    c=(c+12.47393)/16.49999;
    vec3 c2=c*c;
    vec3 c4=c2*c2;
    c=15.5*c4*c2-40.14*c4*c+31.96*c4-6.868*c2*c+0.4298*c2+0.1191*c-0.00232;
    c=outset*c;
    c=pow(max(c,vec3(0.0)),vec3(2.2));
    return clamp(mix(exposed,c,tonemap_mix),0.0,1.0);
}
vec3 aurexaColorGrade(vec3 color)
{
    if (aurexa_grade.x <= 0.0) return color;
    vec3 c = linear_to_srgb(clamp(color, vec3(0.0), vec3(1.0)));
    // Gentle S-curve preserves pure black and white instead of hard clipping them.
    c += (aurexa_grade.y - 1.0) * 2.0 * (c - 0.5) * c * (1.0 - c);
    float y = dot(c, vec3(0.2126, 0.7152, 0.0722));
    c = mix(vec3(y), c, aurexa_grade.z);
    c *= vec3(1.0 + 0.10 * aurexa_grade.w, 1.0 + 0.02 * aurexa_grade.w, 1.0 - 0.10 * aurexa_grade.w);
    c = clamp((c-aurexa_levels.x)/max(.05,aurexa_levels.y-aurexa_levels.x),0.0,1.0);
    c = pow(c,vec3(1.0/max(.2,aurexa_levels.z)));
    float maximum=max(c.r,max(c.g,c.b)),minimum=min(c.r,min(c.g,c.b));
    c=mix(vec3(dot(c,vec3(.2126,.7152,.0722))),c,1.0+aurexa_fx.w*(1.0-(maximum-minimum)));
    c=mix(c,vec3(.16),aurexa_levels.w);
    c=clamp(c,0.0,1.0);
    if(aurexa_lut_params.x>0.0){
        float blue=c.b*15.0,lo=floor(blue),hi=min(15.0,lo+1.0);
        vec2 uv0=vec2((lo*16.0+c.r*15.0+.5)/256.0,(c.g*15.0+.5)/16.0);
        vec2 uv1=vec2((hi*16.0+c.r*15.0+.5)/256.0,(c.g*15.0+.5)/16.0);
        c=mix(c,mix(texture(aurexa_lut,uv0).rgb,texture(aurexa_lut,uv1).rgb,fract(blue)),aurexa_lut_params.x);
    }
    if (aurexa_fx.x > 0.0)
    {
        vec2 centered = vary_fragcoord * 2.0 - 1.0;
        c *= 1.0 - aurexa_fx.x * smoothstep(.25, 1.5, dot(centered, centered));
    }
    if (aurexa_fx.y > 0.0)
    {
        // Grain as coarse as on screen, so a large photo keeps it.
        vec2 grainPixel = aelo_photo_scale > 1.0 ? floor(gl_FragCoord.xy / aelo_photo_scale) + 0.5 : gl_FragCoord.xy;
        float noise = fract(sin(dot(grainPixel + vec2(aurexa_lut_params.y), vec2(12.9898, 78.233))) * 43758.5453) - .5;
        c += noise * aurexa_fx.y * .10;
    }
    c = clamp(c, vec3(0.0), vec3(1.0));
    vec3 low = c / 12.92;
    vec3 high = pow((c + 0.055) / 1.055, vec3(2.4));
    vec3 linearColor = mix(low, high, step(vec3(0.04045), c));
    return mix(color, linearColor, aurexa_grade.x);
}

#ifdef GAMMA_CORRECT
vec3 legacyGamma(vec3 color)
{
    vec3 c = 1. - clamp(color, vec3(0.), vec3(1.));
    c = 1. - pow(c, vec3(gamma)); // s/b inverted already CPU-side

    return c;
}
#endif

// TRACE. A 4 by 6 pixel alphabet packed one horizontal row per nibble. No
// additional texture units, scene copies or passes are needed. A transparent
// border separates cells and the four bit samples soften fractional UI sizes.
float aeloTraceBit(int glyph, ivec2 p)
{
    if (p.x < 0 || p.x >= 4 || p.y < 0 || p.y >= 6) return 0.0;
    return float((glyph >> (23 - p.x - 4*p.y)) & 1);
}

float aeloTraceGlyph(int index, vec2 local)
{
    const int letters[32] = int[32](
        0x699996, 0x262227, 0xF12644, 0x124C44, 0x4F9116, 0x0F444F, 0x2F26A2, 0x4F5593,
        0x4F4F42, 0x479126, 0x8F4A24, 0xF1111F, 0x5F5516, 0x408196, 0xF22469, 0x4F5916,
        0x991126, 0x092224, 0xF1F116, 0x44888F, 0x44F448, 0xF0F126, 0xB99A44, 0xF22649,
        0x699696, 0x68E996, 0x26AF22, 0x69124F, 0xE1611E, 0xF8E11E, 0xF12244, 0x699716);
    int glyph = letters[index];
    vec2 at = local * vec2(5.6, 7.6) - 1.3;
    ivec2 p = ivec2(floor(at));
    vec2 f = smoothstep(vec2(0.10), vec2(0.90), fract(at));
    float top = mix(aeloTraceBit(glyph, p), aeloTraceBit(glyph, p+ivec2(1,0)), f.x);
    float bottom = mix(aeloTraceBit(glyph, p+ivec2(0,1)), aeloTraceBit(glyph, p+ivec2(1,1)), f.x);
    return mix(top, bottom, f.y);
}

float aeloTraceHash(float n)
{
    float v = fract(n * 0.1031);
    v *= v + 33.33;
    return fract(v * (v + v));
}

vec3 aeloTraceCode(vec3 scene)
{
    // Match the city preview's top-down rain and staggered, reversible sweep.
    vec2 size = vec2(textureSize(diffuseRect, 0));
    float pitch = max(5.8, size.x / 161.0);
    vec2 grid = ceil(size / (pitch * vec2(1.0, 1.27)));
    vec2 position = vec2(vary_fragcoord.x, 1.0-vary_fragcoord.y) * grid;
    vec2 cell = floor(position);
    float strength = clamp((aeloTraceView.x*1.3 - cell.x/grid.x - aeloTraceHash(cell.x+5.0)*0.16)*8.0, 0.0, 1.0);
    if (strength == 0.0) return scene;
    float clockTime = aeloTraceView.y;
    float fall = mod(clockTime * (8.0 + 15.0*aeloTraceHash(cell.x+33.0)) + cell.x*16.1, grid.y+20.0);
    float wave = fall-cell.y;
    float glow = max(0.0, 1.0-abs(wave-2.0)*0.092);
    float variation = 0.27 + 0.73*aeloTraceHash(cell.x*103.0-cell.y*0.3);
    float brightness = dot(scene, vec3(1.0, 0.8, 0.25)) * (255.0/290.0);
    float alpha = clamp(0.055 + brightness*(0.84+0.85*variation) + glow*glow*0.56, 0.0, 1.0);
    int index = int(mod(dot(cell, vec2(31.0,29.0)) + floor(clockTime*(0.8+variation*2.3)), 32.0));
    float glyph = aeloTraceGlyph(index, fract(position));
    vec3 ink = aeloTraceView.z < 0.5 ? vec3(105.0,255.0,174.0) :
              (aeloTraceView.z < 1.5 ? vec3(126.0,220.0,255.0) : vec3(255.0,178.0,114.0));
    if (abs(wave) < 0.65 || brightness > 0.67) ink = vec3(218.0,255.0,233.0);
    vec3 backdrop = mix(scene, vec3(0.0,9.0,5.0)/255.0, 0.75*strength);
    return mix(backdrop, ink/255.0, glyph*alpha*strength);
}

void main()
{
    //this is the one of the rare spots where diffuseRect contains linear color values (not sRGB)
    vec4 diff = texture(diffuseRect, vary_fragcoord);
#if defined(NO_POST) && defined(GAMMA_CORRECT)
    // The non-HDR renderer uses just this branch, retaining its usual gamma
    // conversion and bypassing all reads from HDR-only render targets.
    if (aeloTraceView.w > 0.5)
    {
        vec3 displayColor = linear_to_srgb(diff.rgb);
#ifdef LEGACY_GAMMA
        displayColor = legacyGamma(displayColor);
#endif
        frag_color = vec4(aeloTraceCode(clamp(displayColor, 0.0, 1.0)), diff.a);
        return;
    }
#endif
    if ((aurexa_cutout != 0 && diff.a <= 0.0) ||
        (aurexa_black_background != 0 && all(lessThanEqual(abs(diff.rgb), vec3(0.000001))))) {
        frag_color = vec4(0.0, 0.0, 0.0, diff.a);
        return;
    }
    if(aurexa_grade.x>0.0 && aurexa_fx.z>0.0){
        vec2 delta=(vary_fragcoord-.5)*aurexa_fx.z*aurexa_grade.x*.006;
        vec4 red=texture(diffuseRect,clamp(vary_fragcoord+delta,0.0,1.0));
        vec4 blue=texture(diffuseRect,clamp(vary_fragcoord-delta,0.0,1.0));
        // Shift color inside opaque subjects, never across the cutout or hair
        // coverage edge. Hidden background RGB must not become a colored rim.
        if(aurexa_cutout == 0 || min(diff.a,min(red.a,blue.a)) >= 0.999){
            diff.r=red.r;
            diff.b=blue.b;
        }
    }

    // Aelo look. While comparing, the left half stays as it was.
    bool lookHere=vary_fragcoord.x>=aeloRealismMode.w;
    vec3 bounced=aeloLookClarity(aeloLookFill(aeloLookSurface(diff.rgb)));
    if(lookHere)diff.rgb=bounced;
    diff.rgb=aeloWeatherColor(diff.rgb);
    if(lookHere)diff.rgb=aeloLookAir(diff.rgb);
#ifndef NO_POST
    diff.rgb = aurexaColorGrade(lookHere&&aeloRealismMode.x>0.5?aeloToneMapAgX(diff.rgb):toneMap(diff.rgb));
#else
    diff.rgb = aurexaColorGrade(clamp(diff.rgb, vec3(0.0), vec3(1.0)));
#endif

#ifdef GAMMA_CORRECT
    diff.rgb = linear_to_srgb(diff.rgb);

#ifdef LEGACY_GAMMA
    diff.rgb = legacyGamma(diff.rgb);
#endif

#endif

    if (aurexa_rp_desaturation > 0.0)
    {
        float gray = dot(diff.rgb, vec3(0.2126, 0.7152, 0.0722));
        diff.rgb = mix(diff.rgb, vec3(gray), aurexa_rp_desaturation);
    }
    diff.rgb = clamp(diff.rgb, vec3(0.0), vec3(1.0)); // We should always be 0-1 past this point
    if (aeloTraceView.x > 0.0 && aurexa_cutout == 0 && aurexa_black_background == 0)
    {
#ifdef GAMMA_CORRECT
        diff.rgb = aeloTraceCode(diff.rgb);
#else
        // CAS runs next in linear color and supplies its own gamma conversion.
        diff.rgb = srgb_to_linear(aeloTraceCode(linear_to_srgb(diff.rgb)));
#endif
    }

    //debugExposure(diff.rgb);
    if(aeloRealismMode.w>0.0&&abs(vary_fragcoord.x-aeloRealismMode.w)*float(textureSize(diffuseRect,0).x)<1.0)
        diff.rgb=vec3(1.0);
    frag_color = diff;
}


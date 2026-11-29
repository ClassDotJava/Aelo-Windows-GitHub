/** Worker-side UI resampling. SPDX-License-Identifier: LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace AeloNativePixels
{
struct Image
{
    int width=0,height=0;
    // Premultiplied RGBA, bottom row first, matching LLImageRaw.
    std::vector<unsigned char> rgba;
};
inline std::array<float,4> bounds(const Image& source)
{
    int left=source.width,right=-1,bottom=source.height,top=-1;
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)
        if(source.rgba[(size_t(y)*size_t(source.width)+size_t(x))*4+3]>=96)
        {left=std::min(left,x);right=std::max(right,x);bottom=std::min(bottom,y);top=std::max(top,y);}
    if(right<left||top<bottom)return {0.f,0.f,1.f,1.f};
    return {float(std::max(0,left-1))/float(source.width),float(std::max(0,bottom-1))/float(source.height),
        float(std::min(source.width,right+2))/float(source.width),float(std::min(source.height,top+2))/float(source.height)};
}
inline std::vector<int> largestComponent(const Image& source)
{
    std::vector<unsigned char> seen(size_t(source.width)*size_t(source.height));
    std::vector<int> largest,queue;
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)
    {
        const int seed=y*source.width+x;
        if(seen[size_t(seed)]||source.rgba[size_t(seed)*4+3]<96)continue;
        queue.clear();queue.push_back(seed);seen[size_t(seed)]=1;
        for(size_t next=0;next<queue.size();++next)
        {
            const int xx=queue[next]%source.width,yy=queue[next]/source.width;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
            {
                const int nx=xx+dx,ny=yy+dy;
                if(nx<0||ny<0||nx>=source.width||ny>=source.height)continue;
                const size_t pixel=size_t(ny)*size_t(source.width)+size_t(nx);
                if(!seen[pixel]&&source.rgba[pixel*4+3]>=96){seen[pixel]=1;queue.push_back(int(pixel));}
            }
        }
        if(queue.size()>largest.size())largest=queue;
    }
    return largest;
}
inline void cleanOrnament(Image& source)
{
    const auto component=largestComponent(source);
    if(component.empty())return;
    int left=source.width,right=0,bottom=source.height,top=0;
    for(const int pixel:component)
    {
        const int x=pixel%source.width,y=pixel/source.width;
        left=std::min(left,x);right=std::max(right,x);bottom=std::min(bottom,y);top=std::max(top,y);
    }
    left=std::max(0,left-2);right=std::min(source.width-1,right+2);
    bottom=std::max(0,bottom-2);top=std::min(source.height-1,top+2);
    for(int y=0;y<source.height;++y)for(int x=0;x<source.width;++x)
        if(x<left||x>right||y<bottom||y>top)
            for(size_t channel=0;channel<4;++channel)source.rgba[(size_t(y)*size_t(source.width)+size_t(x))*4+channel]=0;
}
// A filled outer contour backs the illustrated button, rather than a square
// plate behind circular shells, hearts or cut metal. Ignore disconnected noise.
inline std::vector<std::array<float,2>> outline(const Image& source)
{
    const auto largest=largestComponent(source);
    std::vector<int> left(size_t(source.height),source.width),right(size_t(source.height),-1);
    for(const int pixel:largest)
    {
        const size_t y=size_t(pixel/source.width);const int x=pixel%source.width;
        left[y]=std::min(left[y],x);right[y]=std::max(right[y],x);
    }
    using Point=std::array<int,2>;
    std::vector<Point> points;
    for(int y=0;y<source.height;++y)if(right[size_t(y)]>=0)
    {points.push_back({left[size_t(y)],y});points.push_back({right[size_t(y)],y});}
    std::sort(points.begin(),points.end());points.erase(std::unique(points.begin(),points.end()),points.end());
    if(points.size()<3)return {};
    const auto cross=[](const Point& a,const Point& b,const Point& c){
        return std::int64_t(b[0]-a[0])*(c[1]-a[1])-std::int64_t(b[1]-a[1])*(c[0]-a[0]);};
    std::vector<Point> hull;
    for(const auto& point:points)
    {
        while(hull.size()>1&&cross(hull[hull.size()-2],hull.back(),point)<=0)hull.pop_back();
        hull.push_back(point);
    }
    const size_t lower=hull.size();
    for(size_t next=points.size()-1;next>0;--next)
    {
        const auto& point=points[next-1];
        while(hull.size()>lower&&cross(hull[hull.size()-2],hull.back(),point)<=0)hull.pop_back();
        hull.push_back(point);
    }
    hull.pop_back();
    std::vector<std::array<float,2>> result;result.reserve(hull.size());
    for(const auto& point:hull)result.push_back({(float(point[0])+.5f)/float(source.width),(float(point[1])+.5f)/float(source.height)});
    return result;
}
inline double kernel(double x)
{
    x=std::abs(x);
    if(x<1.e-8)return 1.;
    if(x>=3.)return 0.;
    constexpr double pi=3.14159265358979323846;
    return std::sin(pi*x)*std::sin(pi*x/3.)/(pi*pi*x*x/3.);
}
inline bool valid(const Image& image)
{
    return image.width>0&&image.height>0&&image.width<=4096&&image.height<=4096&&
        image.rgba.size()==size_t(image.width)*size_t(image.height)*4;
}
inline Image resize(const Image& source,int width,int height,bool sharpen=false)
{
    // Controls request 24..256px; authored docks/compasses request up to 2048px.
    // The former 512px limit returned an empty image for every new full dock.
    if(width<=0||height<=0||width>2048||height>2048||!valid(source))return {};
    Image result{width,height,std::vector<unsigned char>(size_t(width)*size_t(height)*4)};
    std::vector<float> horizontal(size_t(width)*size_t(source.height)*4);
    const double sx=double(source.width)/width,sy=double(source.height)/height;
    const double fx=std::max(1.,sx),fy=std::max(1.,sy);
    for(int x=0;x<width;++x)
    {
        const double center=(x+.5)*sx-.5;
        const int start=int(std::ceil(center-3.*fx)),end=int(std::floor(center+3.*fx));
        std::vector<double> weights;double total=0.;
        for(int xx=start;xx<=end;++xx){const double weight=kernel((xx-center)/fx);weights.push_back(weight);total+=weight;}
        for(int y=0;y<source.height;++y)for(int channel=0;channel<4;++channel)
        {
            double value=0.;
            for(int xx=start;xx<=end;++xx)value+=weights[size_t(xx-start)]*source.rgba[(size_t(y)*size_t(source.width)+size_t(std::clamp(xx,0,source.width-1)))*4+size_t(channel)];
            horizontal[(size_t(y)*size_t(width)+size_t(x))*4+size_t(channel)]=float(value/total);
        }
    }
    for(int y=0;y<height;++y)
    {
        const double center=(y+.5)*sy-.5;
        const int start=int(std::ceil(center-3.*fy)),end=int(std::floor(center+3.*fy));
        std::vector<double> weights;double total=0.;
        for(int yy=start;yy<=end;++yy){const double weight=kernel((yy-center)/fy);weights.push_back(weight);total+=weight;}
        for(int x=0;x<width;++x)
        {
            const size_t dst=(size_t(y)*size_t(width)+size_t(x))*4;
            std::array<int,4> value{};
            for(int channel=0;channel<4;++channel)
            {
                double sum=0.;
                for(int yy=start;yy<=end;++yy)sum+=weights[size_t(yy-start)]*horizontal[(size_t(std::clamp(yy,0,source.height-1))*size_t(width)+size_t(x))*4+size_t(channel)];
                value[size_t(channel)]=std::clamp(int(std::lround(sum/total)),0,255);
            }
            for(int channel=0;channel<4;++channel)result.rgba[dst+size_t(channel)]=static_cast<unsigned char>(channel==3?value[3]:std::min(value[size_t(channel)],value[3]));
        }
    }
    if(sharpen&&width>2&&height>2)
    {
        const auto original=result.rgba;
        for(int y=1;y<height-1;++y)for(int x=1;x<width-1;++x)
        {
            const size_t p=(size_t(y)*size_t(width)+size_t(x))*4;
            if(original[p+3]<160)continue; // preserve antialiased silhouettes
            for(size_t channel=0;channel<3;++channel)
            {
                const float center=float(original[p+channel]);
                const float blur=(center*2.f+float(original[p-4+channel])+float(original[p+4+channel])+
                    float(original[p-size_t(width)*4+channel])+float(original[p+size_t(width)*4+channel]))/6.f;
                result.rgba[p+channel]=static_cast<unsigned char>(std::clamp(int(std::lround(center+.6f*(center-blur))),0,int(original[p+3])));
            }
        }
    }
    return result;
}
}

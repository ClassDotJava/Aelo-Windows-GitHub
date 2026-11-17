/** Independent, transparent Windows startup animation. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaurexasplash.h"
#include <gdiplus.h>
#include <thread>
#include <atomic>
#include <mutex>
#include <chrono>
#include <cmath>
#include <memory>
namespace {
class AurexaNativeSplash final {
 AurexaSplash::Config mConfig;
 std::atomic<bool> mStop{false};
 std::mutex mMutex;
 std::wstring mStatus=L"Starting Aelo Viewer";
 std::thread mThread;
 static LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b) {
  if(m==WM_NCHITTEST)return HTTRANSPARENT;
  if(m==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
  return DefWindowProcW(w,m,a,b);
 }
 void loop() {
  // No viewer/OpenGL state is accessed from this thread.
  Gdiplus::GdiplusStartupInput input;ULONG_PTR token=0;
  if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return;
  {
   const HINSTANCE instance=GetModuleHandleW(nullptr);
   const wchar_t* cls=L"AurexaStartupOrbit";
   WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=cls;
   RegisterClassW(&wc);
   POINT mouse{};GetCursorPos(&mouse);MONITORINFO mi{};mi.cbSize=sizeof(mi);
   GetMonitorInfoW(MonitorFromPoint(mouse,MONITOR_DEFAULTTOPRIMARY),&mi);
   const int side=440;
   POINT pos{mi.rcWork.left+(mi.rcWork.right-mi.rcWork.left-side)/2,mi.rcWork.top+(mi.rcWork.bottom-mi.rcWork.top-side)/2};
   HWND win=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls,L"Aelo Viewer",WS_POPUP,pos.x,pos.y,side,side,nullptr,nullptr,instance,nullptr);
   if(win) {
    HDC screen=GetDC(nullptr),dc=CreateCompatibleDC(screen);
    BITMAPINFO bi{};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=side;bi.bmiHeader.biHeight=-side;bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
    void* pixels=nullptr;HBITMAP dib=CreateDIBSection(screen,&bi,DIB_RGB_COLORS,&pixels,nullptr,0);
    if(dc && dib && pixels) {
     HGDIOBJ previous=SelectObject(dc,dib);
     const std::wstring path=ll_convert<std::wstring>(mConfig.logo);
     Gdiplus::Bitmap logo(path.c_str());
     Gdiplus::Bitmap canvas(side,side,side*4,PixelFormat32bppPARGB,static_cast<BYTE*>(pixels));
     const auto begin=std::chrono::steady_clock::now();auto closing=begin;bool finishing=false;
     ShowWindow(win,SW_SHOWNOACTIVATE);
     while(true) {
      const auto now=std::chrono::steady_clock::now();
      if(mStop && !finishing){finishing=true;closing=now;}
      const float elapsed=std::chrono::duration<float>(now-begin).count();
      const float amount=finishing?(mConfig.motion?AurexaSplash::closeScale(std::chrono::duration<float>(now-closing).count()):0.f):1.f;
      if(amount<=0.f)break;
      {
       Gdiplus::Graphics g(&canvas);g.Clear(Gdiplus::Color(0,0,0,0));g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);g.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
       g.TranslateTransform(220.f,210.f);g.ScaleTransform(amount,amount);
       const float angle=mConfig.motion?elapsed*80.f:40.f;
       const auto col=[this](BYTE a){return Gdiplus::Color(a,static_cast<BYTE>(mConfig.red*255.f),static_cast<BYTE>(mConfig.green*255.f),static_cast<BYTE>(mConfig.blue*255.f));};
       // Back orbit, then logo, then foreground arc for an encircling effect.
       Gdiplus::Pen back(col(85),1.2f);g.DrawEllipse(&back,-175.f,-70.f,350.f,140.f);
       if(logo.GetLastStatus()==Gdiplus::Ok)g.DrawImage(&logo,Gdiplus::RectF(-136.f,-152.f,272.f,272.f));
       else {Gdiplus::Font font(L"Segoe UI",120.f);Gdiplus::SolidBrush white(Gdiplus::Color(255,240,240,250));g.DrawString(L"A",-1,&font,Gdiplus::PointF(-60.f,-110.f),&white);}
       for(int i=0;i<32;++i){const float a=angle-static_cast<float>(i)*2.f;Gdiplus::Pen trail(col(static_cast<BYTE>(230-i*6)),2.1f);g.DrawArc(&trail,-175.f,-70.f,350.f,140.f,a,2.3f);}
       const float radians=angle*.01745329252f;Gdiplus::SolidBrush dot(col(255));g.FillEllipse(&dot,175.f*std::cos(radians)-3.f,70.f*std::sin(radians)-3.f,6.f,6.f);
       g.ResetTransform();
       if(!finishing) {
        std::wstring status;{std::lock_guard<std::mutex> guard(mMutex);status=mStatus;}
        Gdiplus::Font font(L"Segoe UI",12.f);Gdiplus::StringFormat format;format.SetAlignment(Gdiplus::StringAlignmentCenter);
        Gdiplus::SolidBrush shadow(Gdiplus::Color(230,0,0,0)),ink(Gdiplus::Color(255,248,248,255));
        const Gdiplus::RectF box(20.f,368.f,400.f,56.f),shadowBox(20.f,369.f,400.f,56.f);
        g.DrawString(status.c_str(),-1,&font,shadowBox,&format,&shadow);g.DrawString(status.c_str(),-1,&font,box,&format,&ink);
       }
      }
      POINT origin{0,0};SIZE size{side,side};BLENDFUNCTION blend{AC_SRC_OVER,0,static_cast<BYTE>(255.f*amount),AC_SRC_ALPHA};
      UpdateLayeredWindow(win,screen,&pos,&size,dc,&origin,0,&blend,ULW_ALPHA);
      MSG msg{};while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
      std::this_thread::sleep_for(std::chrono::milliseconds(mConfig.motion?16:80));
     }
     SelectObject(dc,previous);
    }
    if(dib)DeleteObject(dib);if(dc)DeleteDC(dc);if(screen)ReleaseDC(nullptr,screen);
    DestroyWindow(win);
   }
  }
  Gdiplus::GdiplusShutdown(token);
 }
public:
 AurexaNativeSplash():mConfig(AurexaSplash::config()),mThread([this]{try {loop();} catch(...) {/* Splash failure must not abort the viewer. */}}){}
 ~AurexaNativeSplash(){mStop=true;if(mThread.joinable())mThread.join();}
 void update(const std::string& text){std::lock_guard<std::mutex> guard(mMutex);mStatus=ll_convert<std::wstring>(text);}
};
std::unique_ptr<AurexaNativeSplash> aurexaNativeSplash;
}

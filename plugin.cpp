// Black Metal tube amp, VST 2.4 plugin. Uses a minimal ABI declaration, no Steinberg SDK.
#include <cstdint>
#include <cstring>
#include <cstdio>
#include "dsp.h"
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#define EXPORT extern "C" __declspec(dllexport)
#define CALL __cdecl
#else
#define EXPORT extern "C"
#define CALL
#endif
struct AEffect;
typedef intptr_t (CALL *Callback)(AEffect*,int32_t,int32_t,intptr_t,void*,float);
struct AEffect{
  int32_t magic;
  intptr_t (CALL *dispatcher)(AEffect*,int32_t,int32_t,intptr_t,void*,float);
  void (CALL *process)(AEffect*,float**,float**,int32_t);
  void (CALL *setParameter)(AEffect*,int32_t,float);
  float (CALL *getParameter)(AEffect*,int32_t);
  int32_t numPrograms,numParams,numInputs,numOutputs,flags;
  intptr_t r1,r2; int32_t delay,q1,q2; float ratio;
  void *object,*user; int32_t uniqueID,version;
  void (CALL *processReplacing)(AEffect*,float**,float**,int32_t);
  void *processDouble; char future[56];
};
struct ERect{int16_t top,left,bottom,right;};
static const char*NAMES[NP]={"Bright","Deep","Cln Gain","Cln Bass","Cln Mids","Cln Treble",
 "Rhy Gain","Rhy Bass","Rhy Mids","Rhy Treble","Ld Gain","Ld Bass","Ld Mids","Ld Treble",
 "Presence","Master","Power","Channel","Mix","Boost","Cab Sim"};
struct Plugin{
  AEffect fx{}; Callback host; float p[NP]; Amp amp[2]; double sr=44100; ERect rect{0,0,683,1024};
#ifdef _WIN32
  HWND wnd=nullptr; HBITMAP bmp=nullptr; int drag=-1,lastY=0;
#endif
};
static Plugin* self(AEffect*e){return (Plugin*)e->object;}
static void CALL setP(AEffect*e,int32_t i,float v){if(i>=0&&i<NP)self(e)->p[i]=v<0?0:v>1?1:v;}
static float CALL getP(AEffect*e,int32_t i){return i>=0&&i<NP?self(e)->p[i]:0;}
static void CALL processR(AEffect*e,float**in,float**out,int32_t n){
  Plugin*s=self(e);
  for(int c=0;c<2;c++){
    s->amp[c].update(s->p,s->sr);
    for(int i=0;i<n;i++) out[c][i]=(float)s->amp[c].run(in[c][i],s->p);
  }
}
#ifdef _WIN32
static HINSTANCE dll;
// Positions in the original 1536x1024 artwork; the window is 2/3 scale.
struct Ctl{int id,x,y,r;};
static const Ctl CTL[]={{BRIGHT,175,407,24},{DEEP,234,407,24},
 {CG,319,405,26},{CB,388,405,26},{CM,456,405,26},{CT,526,405,26},
 {RG,609,405,26},{RB,677,405,26},{RM,745,405,26},{RT,815,405,26},
 {LG,899,405,26},{LB,966,405,26},{LM,1033,405,26},{LT,1099,405,26},
 {PRES,1176,405,26},{MASTER,1249,405,26},{POWER,1456,410,32},{MIX,826,875,26},{BOOST,1018,875,26}};
static bool isSwitch(int id){return id==BRIGHT||id==DEEP||id==POWER;}
static int S(int v){return v*2/3;}
static void line(HDC dc,int x1,int y1,int x2,int y2,COLORREF c,int w){
  HPEN pen=CreatePen(PS_SOLID,w,c); HGDIOBJ old=SelectObject(dc,pen);
  MoveToEx(dc,x1,y1,0); LineTo(dc,x2,y2); SelectObject(dc,old); DeleteObject(pen);
}
static void paint(Plugin*s,HWND w){
  PAINTSTRUCT ps; HDC win=BeginPaint(w,&ps), dc=CreateCompatibleDC(win), src=CreateCompatibleDC(win);
  HBITMAP back=CreateCompatibleBitmap(win,1024,683);
  HGDIOBJ o1=SelectObject(dc,back), o2=SelectObject(src,s->bmp);
  BitBlt(dc,0,0,1024,683,src,0,0,SRCCOPY);
  for(const Ctl&c:CTL){
    int x=S(c.x),y=S(c.y); float v=s->p[c.id];
    if(isSwitch(c.id)){ // status lamp above each switch
      HBRUSH b=CreateSolidBrush(v>0.5f?RGB(255,40,20):RGB(60,20,20)); HGDIOBJ o=SelectObject(dc,b);
      int ly=y-(c.id==POWER?48:28), lx=x+(c.id==POWER?-30:16);
      Ellipse(dc,lx-4,ly-4,lx+5,ly+5); SelectObject(dc,o); DeleteObject(b);
    }else{
      HGDIOBJ o=SelectObject(dc,GetStockObject(BLACK_BRUSH));
      Ellipse(dc,x-12,y-12,x+13,y+13); SelectObject(dc,o);
      double a=(v*270-135)*PI/180;
      line(dc,x,y,x+(int)lround(12*sin(a)),y-(int)lround(12*cos(a)),RGB(240,240,240),2);
    }
  }
  static const int TX[3]={423,695,996}; int ch=(int)(s->p[CHAN]*2+0.5f);
  line(dc,S(TX[ch])-30,S(360),S(TX[ch])+30,S(360),RGB(255,30,20),3);
  BitBlt(win,0,0,1024,683,dc,0,0,SRCCOPY);
  SelectObject(dc,o1); SelectObject(src,o2); DeleteObject(back); DeleteDC(dc); DeleteDC(src); EndPaint(w,&ps);
}
static void edit(Plugin*s,int id,float v){setP(&s->fx,id,v); s->host(&s->fx,0,id,0,0,s->p[id]);}
static void gesture(Plugin*s,int op,int id){s->host(&s->fx,op,id,0,0,0);}
static LRESULT CALLBACK wndProc(HWND w,UINT m,WPARAM wp,LPARAM lp){
  Plugin*s=(Plugin*)GetWindowLongPtr(w,GWLP_USERDATA);
  if(!s) return DefWindowProc(w,m,wp,lp);
  int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
  switch(m){
    case WM_PAINT: paint(s,w); return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: InvalidateRect(w,0,FALSE); return 0;
    case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK:{
      if(y>=S(335)&&y<=S(362)){ // click CLEAN / RHYTHM / LEAD to change channel
        int ch=x<S(285)||x>S(1137)?-1:x<S(570)?0:x<S(858)?1:2;
        if(ch>=0){gesture(s,43,CHAN);edit(s,CHAN,ch/2.0f);gesture(s,44,CHAN);}
      }
      for(const Ctl&c:CTL){
        int dx=x-S(c.x),dy=y-S(c.y),r=S(c.r)+4;
        if(dx*dx+dy*dy>r*r) continue;
        gesture(s,43,c.id);
        if(isSwitch(c.id)){edit(s,c.id,s->p[c.id]>0.5f?0.f:1.f);gesture(s,44,c.id);}
        else{s->drag=c.id;s->lastY=y;SetCapture(w);}
      }
      InvalidateRect(w,0,FALSE); return 0;
    }
    case WM_MOUSEMOVE:
      if(s->drag>=0){edit(s,s->drag,s->p[s->drag]+(s->lastY-y)*((wp&MK_SHIFT)?0.001f:0.006f));
        s->lastY=y;InvalidateRect(w,0,FALSE);} return 0;
    case WM_LBUTTONUP:
      if(s->drag>=0){gesture(s,44,s->drag);s->drag=-1;ReleaseCapture();} return 0;
  }
  return DefWindowProc(w,m,wp,lp);
}
static void openEditor(Plugin*s,HWND parent){
  WNDCLASSA wc{}; wc.style=CS_DBLCLKS; wc.lpfnWndProc=wndProc; wc.hInstance=dll;
  wc.lpszClassName="BlackMetalAmpUI"; wc.hCursor=LoadCursor(0,IDC_HAND); RegisterClassA(&wc);
  s->bmp=LoadBitmapA(dll,MAKEINTRESOURCEA(101));
  s->wnd=CreateWindowA(wc.lpszClassName,"",WS_CHILD|WS_VISIBLE,0,0,1024,683,parent,0,dll,0);
  SetWindowLongPtr(s->wnd,GWLP_USERDATA,(LONG_PTR)s); SetTimer(s->wnd,1,50,0);
}
static void closeEditor(Plugin*s){
  if(s->wnd){DestroyWindow(s->wnd);s->wnd=nullptr;}
  if(s->bmp){DeleteObject(s->bmp);s->bmp=nullptr;}
  UnregisterClassA("BlackMetalAmpUI",dll);
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD,LPVOID){dll=h;return TRUE;}
#endif
static intptr_t CALL dispatch(AEffect*e,int32_t op,int32_t i,intptr_t val,void*ptr,float opt){
  Plugin*s=self(e); char*str=(char*)ptr;
  switch(op){
    case 1:
#ifdef _WIN32
      closeEditor(s);
#endif
      delete s; return 1;
    case 6: str[0]=0; return 1;
    case 7: if(i==CHAN){const char*n[]={"Clean","Rhythm","Lead"};strcpy(str,n[(int)(s->p[i]*2+0.5f)]);}
      else snprintf(str,8,"%.1f",s->p[i]*10); return 1;
    case 8: strcpy(str,NAMES[i]); return 1;
    case 10: s->sr=opt; return 1;
    case 12: if(val){for(Amp&a:s->amp)a=Amp();} return 1;
#ifdef _WIN32
    case 13: *(ERect**)ptr=&s->rect; return 1;
    case 14: openEditor(s,(HWND)ptr); return 1;
    case 15: closeEditor(s); return 1;
#endif
    case 35: return 1;
    case 45: case 48: strcpy(str,"Black Metal Amp"); return 1;
    case 47: strcpy(str,"Black Metal"); return 1;
    case 49: return 1000;
    case 58: return 2400;
  }
  return 0;
}
EXPORT AEffect* CALL VSTPluginMain(Callback host){
  Plugin*s=new Plugin(); s->host=host;
  for(int i=0;i<NP;i++) s->p[i]=0.5f;
  s->p[BRIGHT]=s->p[DEEP]=s->p[BOOST]=0; s->p[RM]=s->p[PRES]=0.3f; s->p[POWER]=s->p[MIX]=s->p[CAB]=1;
  AEffect&f=s->fx;
  f.magic=0x56737450; f.dispatcher=dispatch; f.setParameter=setP; f.getParameter=getP;
  f.process=f.processReplacing=processR; f.numPrograms=1; f.numParams=NP; f.numInputs=f.numOutputs=2;
  f.flags=16; f.ratio=1; f.object=s; f.uniqueID=0x426C4D74; f.version=1000;
#ifdef _WIN32
  f.flags|=1;
#endif
  return &f;
}

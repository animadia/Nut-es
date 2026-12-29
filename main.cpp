#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <gdiplus.h>
#include <commctrl.h>
#include <string>
#include <vector>
#include <algorithm>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"gdiplus.lib")

struct State { int panes=1, locked=0; COLORREF fg=RGB(240,240,240), bg=RGB(25,28,36), pen=RGB(255,210,60); LOGFONTW font={}; } S;
HWND win, bar, ed[3]; HFONT font; HBRUSH brush; bool draw=false, down=false;
std::vector<POINT> ink[3]; Gdiplus::Image* img[3]={}; std::wstring dir;

std::wstring P(const wchar_t* n,int i){ return dir+n+std::to_wstring(i); }
void WriteF(const std::wstring& p,const void* d,DWORD n){
  std::wstring t=p+L".tmp"; HANDLE f=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
  if(f==INVALID_HANDLE_VALUE) return; DWORD w; BOOL ok=WriteFile(f,d,n,&w,0); CloseHandle(f);
  if(ok&&w==n) MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING);
}
std::vector<char> ReadF(const std::wstring& p){
  std::vector<char> v; HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(f==INVALID_HANDLE_VALUE) return v; v.resize(GetFileSize(f,0)); DWORD r=0;
  if(!v.empty()) ReadFile(f,v.data(),(DWORD)v.size(),&r,0); CloseHandle(f); v.resize(r); return v;
}
void Save(){
  WriteF(dir+L"state",&S,sizeof S);
  for(int i=0;i<3;i++){
    if(ed[i]){ int n=GetWindowTextLengthW(ed[i]); std::wstring s(n+1,0); GetWindowTextW(ed[i],&s[0],n+1); WriteF(P(L"text",i),s.data(),n*2); }
    WriteF(P(L"ink",i),ink[i].data(),(DWORD)(ink[i].size()*sizeof(POINT)));
  }
}
void Ink(HWND h,int i){
  HDC dc=GetDC(h); HPEN p=CreatePen(PS_SOLID,3,S.pen); HGDIOBJ o=SelectObject(dc,p); bool start=true;
  for(POINT q:ink[i]){ if(q.x==-30000){start=true;continue;} if(start) MoveToEx(dc,q.x,q.y,0); else LineTo(dc,q.x,q.y); start=false; }
  SelectObject(dc,o); DeleteObject(p); ReleaseDC(h,dc);
}
LRESULT CALLBACK EdProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR i){
  if(draw&&(m==WM_LBUTTONDOWN||(m==WM_MOUSEMOVE&&down))){
    if(m==WM_LBUTTONDOWN){down=true;SetCapture(h);}
    ink[i].push_back({(short)LOWORD(l),(short)HIWORD(l)}); Ink(h,(int)i); return 0;
  }
  if(down&&m==WM_LBUTTONUP){down=false;ReleaseCapture();ink[i].push_back({-30000,0});Save();return 0;}
  LRESULT r=DefSubclassProc(h,m,w,l);
  if(m==WM_PAINT) Ink(h,(int)i);
  if(m==WM_KEYDOWN||m==WM_CHAR||m==WM_MOUSEWHEEL||m==WM_VSCROLL) InvalidateRect(h,0,TRUE);
  return r;
}
void Layout(){
  RECT r; GetClientRect(win,&r); int top=S.locked?0:40, wd=r.right/S.panes, ht=r.bottom-top;
  for(int i=0;i<3;i++){
    ShowWindow(ed[i],i<S.panes?SW_SHOW:SW_HIDE);
    MoveWindow(ed[i],i*wd+8,top+8,wd-16,(img[i]?ht*55/100:ht)-16,TRUE);
  }
  InvalidateRect(win,0,TRUE);
}
void Button(HWND p,const wchar_t* t,int id,int x,int wd){ CreateWindowW(L"BUTTON",t,WS_CHILD|WS_VISIBLE,x,4,wd,30,p,(HMENU)(INT_PTR)id,0,0); }
HWND Worker(){
  HWND pm=FindWindowW(L"Progman",0); DWORD_PTR x; SendMessageTimeoutW(pm,0x052C,0xD,1,SMTO_NORMAL,1000,&x);
  HWND wk=FindWindowExW(pm,0,L"WorkerW",0); // Windows 11 24H2
  if(wk) return wk;
  for(HWND t=0;(t=FindWindowExW(0,t,L"WorkerW",0));)
    if(FindWindowExW(t,0,L"SHELLDLL_DefView",0)) return FindWindowExW(0,t,L"WorkerW",0);
  return pm;
}
void Build(){
  if(win){Save();DestroyWindow(win);} if(bar){DestroyWindow(bar);bar=0;}
  RECT a; SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0); int W=a.right-a.left,H=a.bottom-a.top;
  HWND desk=FindWindowW(L"Progman",0);
  if(S.locked){
    HWND wk=Worker(); POINT p={a.left,a.top}; ScreenToClient(wk,&p);
    win=CreateWindowExW(WS_EX_LAYERED,L"WN",L"",WS_POPUP|WS_CLIPCHILDREN,0,0,W,H,0,0,0,0);
    SetWindowLongPtrW(win,GWL_STYLE,WS_CHILD|WS_CLIPCHILDREN); SetParent(win,wk);
    SetLayeredWindowAttributes(win,0,255,LWA_ALPHA);
    SetWindowPos(win,HWND_TOP,p.x,p.y,W,H,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    bar=CreateWindowExW(WS_EX_TOOLWINDOW,L"WN",L"",WS_POPUP|WS_VISIBLE,a.right-100,a.top+4,96,38,desk,0,0,0);
    Button(bar,L"\U0001F512 Buka",1,3,90);
  } else {
    win=CreateWindowExW(WS_EX_TOOLWINDOW,L"WN",L"",WS_POPUP|WS_CLIPCHILDREN,a.left,a.top,W,H,desk,0,0,0);
    const wchar_t* t[]={L"Kunci",L"Ketik/Coret",L"Hapus coretan",L"Gambar",L"Split",L"Font",L"Warna teks",L"Warna latar",L"Warna pena",L"Keluar"};
    for(int i=0;i<10;i++) Button(win,t[i],i+1,W-1045+i*104,100);
  }
  for(int i=0;i<3;i++){
    ed[i]=CreateWindowW(L"EDIT",L"",WS_CHILD|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,0,0,0,0,win,(HMENU)(INT_PTR)(100+i),0,0);
    SendMessageW(ed[i],EM_SETLIMITTEXT,1000000,0); SendMessageW(ed[i],WM_SETFONT,(WPARAM)font,0);
    auto v=ReadF(P(L"text",i)); std::wstring s((wchar_t*)v.data(),v.size()/2); SetWindowTextW(ed[i],s.c_str());
    SetWindowSubclass(ed[i],EdProc,1,i);
  }
  Layout(); if(!S.locked){ ShowWindow(win,SW_SHOW); SetWindowPos(win,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE); }
}
bool Color(COLORREF& c){ static COLORREF cu[16]; CHOOSECOLORW d={sizeof d}; d.hwndOwner=win; d.rgbResult=c; d.lpCustColors=cu; d.Flags=CC_RGBINIT|CC_FULLOPEN; if(!ChooseColorW(&d)) return false; c=d.rgbResult; return true; }
void MakeFont(){ if(font) DeleteObject(font); font=CreateFontIndirectW(&S.font); for(HWND e:ed) if(e) SendMessageW(e,WM_SETFONT,(WPARAM)font,TRUE); }
void Command(int id){
  int i=0; HWND f=GetFocus(); for(int k=0;k<S.panes;k++) if(ed[k]==f) i=k;
  static int last=0; if(id==0){return;}
  if(id==1){S.locked=!S.locked; draw=false; PostThreadMessageW(GetCurrentThreadId(),WM_APP,0,0);}
  if(id==2){draw=!draw; for(HWND e:ed) SendMessageW(e,EM_SETREADONLY,draw,0);}
  if(id==3) for(auto& v:ink) v.clear();
  if(id==4){ wchar_t p[MAX_PATH]=L""; OPENFILENAMEW o={sizeof o}; o.hwndOwner=win; o.lpstrFile=p; o.nMaxFile=MAX_PATH; o.lpstrFilter=L"Gambar\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0"; o.Flags=OFN_FILEMUSTEXIST;
    // Batal = hapus gambar di panel yang terakhir diklik
    delete img[last]; img[last]=0;
    if(GetOpenFileNameW(&o)) CopyFileW(p,P(L"img",last).c_str(),FALSE); else DeleteFileW(P(L"img",last).c_str());
    if(GetFileAttributesW(P(L"img",last).c_str())!=INVALID_FILE_ATTRIBUTES) img[last]=new Gdiplus::Image(P(L"img",last).c_str());
    Layout(); }
  if(id==5){S.panes=S.panes%3+1; Layout();}
  if(id==6){ CHOOSEFONTW c={sizeof c}; c.hwndOwner=win; c.lpLogFont=&S.font; c.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT; if(ChooseFontW(&c)) MakeFont(); }
  if(id==7) Color(S.fg);
  if(id==8&&Color(S.bg)){DeleteObject(brush);brush=CreateSolidBrush(S.bg);}
  if(id==9) Color(S.pen);
  if(id==10){Save();PostQuitMessage(0);return;}
  if(id>=100&&id<103) last=id-100;
  if(id!=1){InvalidateRect(win,0,TRUE); for(HWND e:ed) InvalidateRect(e,0,TRUE); Save();}
}
LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
  static int focus=0;
  switch(m){
  case WM_COMMAND:
    if(LOWORD(w)>=100){ if(HIWORD(w)==EN_SETFOCUS){focus=LOWORD(w); Command(focus);} if(HIWORD(w)==EN_CHANGE&&h==win) SetTimer(h,1,1000,0); }
    else Command(LOWORD(w));
    return 0;
  case WM_TIMER: KillTimer(h,1); Save(); return 0;
  case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC: SetTextColor((HDC)w,S.fg); SetBkColor((HDC)w,S.bg); return (LRESULT)brush;
  case WM_ERASEBKGND:{ RECT r; GetClientRect(h,&r); FillRect((HDC)w,&r,brush);
    if(h==win){ Gdiplus::Graphics g((HDC)w); int top=S.locked?0:40,wd=r.right/S.panes,ht=r.bottom-top;
      for(int i=0;i<S.panes;i++) if(img[i]&&img[i]->GetWidth()){ float k=min((wd-16.f)/img[i]->GetWidth(),ht*.45f/img[i]->GetHeight()); g.DrawImage(img[i],i*wd+8.f,top+ht*.55f,img[i]->GetWidth()*k,img[i]->GetHeight()*k); } }
    return 1; }
  case WM_WINDOWPOSCHANGING: if(h==win&&!S.locked&&IsWindowVisible(h)) ((WINDOWPOS*)l)->flags|=SWP_NOZORDER; break;
  case WM_ENDSESSION: Save(); return 0;
  }
  return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE in,HINSTANCE,PWSTR,int){
  CreateMutexW(0,0,L"WallNotepadOne"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
  SetProcessDPIAware();
  wchar_t a[MAX_PATH]; GetEnvironmentVariableW(L"APPDATA",a,MAX_PATH); dir=std::wstring(a)+L"\\WallNotepad\\"; CreateDirectoryW(dir.c_str(),0);
  ULONG_PTR tok; Gdiplus::GdiplusStartupInput gi; Gdiplus::GdiplusStartup(&tok,&gi,0);
  S.font.lfHeight=-22; lstrcpyW(S.font.lfFaceName,L"Segoe UI");
  auto s=ReadF(dir+L"state"); if(s.size()==sizeof S) memcpy(&S,s.data(),sizeof S);
  for(int i=0;i<3;i++){ auto v=ReadF(P(L"ink",i)); ink[i].assign((POINT*)v.data(),(POINT*)v.data()+v.size()/sizeof(POINT));
    if(GetFileAttributesW(P(L"img",i).c_str())!=INVALID_FILE_ATTRIBUTES) img[i]=new Gdiplus::Image(P(L"img",i).c_str()); }
  brush=CreateSolidBrush(S.bg); MakeFont();
  WNDCLASSW c={}; c.lpfnWndProc=Proc; c.hInstance=in; c.lpszClassName=L"WN"; c.hCursor=LoadCursor(0,IDC_ARROW); RegisterClassW(&c);
  Build(); MSG m;
  while(GetMessageW(&m,0,0,0)>0){ if(!m.hwnd&&m.message==WM_APP){Build();continue;} TranslateMessage(&m); DispatchMessageW(&m); }
  return 0;
}

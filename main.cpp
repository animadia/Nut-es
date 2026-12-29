#define UNICODE
#define _UNICODE
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <commctrl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#pragma comment(lib,"user32.lib")
#pragma comment(lib,"gdi32.lib")
#pragma comment(lib,"comdlg32.lib")
#pragma comment(lib,"comctl32.lib")
#pragma comment(lib,"shell32.lib")
#pragma comment(lib,"gdiplus.lib")
using std::wstring;

struct State { int panes=1, locked=0; COLORREF fg=RGB(240,240,240), bg=RGB(25,28,36), pen=RGB(255,210,60); LOGFONTW font={}; int alpha=255; COLORREF link=RGB(255,255,255); } S;
struct Snap { wstring t[3]; std::vector<POINT> k[3]; } now;
std::vector<Snap> un, re;
HWND win, bar, ed[3], modeBtn; HFONT font, ui; HBRUSH brush, solid;
int mode=0, pane=0; bool down=false, building=false;
std::vector<wstring> urls; std::vector<HWND> links;
Gdiplus::Image* img[3]={}; wstring dir;

wstring P(const wchar_t* n,int i){ return dir+n+std::to_wstring(i); }
bool Exists(const wstring& p){ return GetFileAttributesW(p.c_str())!=INVALID_FILE_ATTRIBUTES; }
void WriteF(const wstring& p,const void* d,DWORD n){
  wstring t=p+L".tmp"; HANDLE f=CreateFileW(t.c_str(),GENERIC_WRITE,0,0,CREATE_ALWAYS,0,0);
  if(f==INVALID_HANDLE_VALUE) return; DWORD w; BOOL ok=WriteFile(f,d,n,&w,0)&&FlushFileBuffers(f); CloseHandle(f);
  if(ok&&w==n) MoveFileExW(t.c_str(),p.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
}
std::vector<char> ReadF(const wstring& p){
  std::vector<char> v; HANDLE f=CreateFileW(p.c_str(),GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);
  if(f==INVALID_HANDLE_VALUE) return v; v.resize(GetFileSize(f,0)); DWORD r=0;
  if(!v.empty()) ReadFile(f,v.data(),(DWORD)v.size(),&r,0); CloseHandle(f); v.resize(r); return v;
}
// Data hanya disimpan dari memori, tidak pernah dibaca ulang dari jendela
void Save(){
  WriteF(dir+L"state",&S,sizeof S);
  for(int i=0;i<3;i++){
    WriteF(P(L"text",i),now.t[i].data(),(DWORD)(now.t[i].size()*2));
    WriteF(P(L"ink",i),now.k[i].data(),(DWORD)(now.k[i].size()*sizeof(POINT)));
  }
}
bool Same(const Snap& a,const Snap& b){
  for(int i=0;i<3;i++){ if(a.t[i]!=b.t[i]||a.k[i].size()!=b.k[i].size()) return false; }
  return true;
}
Snap last;
void Commit(){
  if(!Same(last,now)){ un.push_back(last); if(un.size()>50) un.erase(un.begin()); re.clear(); last=now; }
  Save();
}
void Ink(HDC dc,int i,int dx,int dy){
  HPEN p=CreatePen(PS_SOLID,3,S.pen); HGDIOBJ o=SelectObject(dc,p); bool start=true;
  for(POINT q:now.k[i]){ if(q.x==-30000){start=true;continue;} if(start) MoveToEx(dc,q.x+dx,q.y+dy,0); else LineTo(dc,q.x+dx,q.y+dy); start=false; }
  SelectObject(dc,o); DeleteObject(p);
}
void Erase(int i,int x,int y){
  auto& v=now.k[i]; size_t a=0;
  for(size_t b=0;b<v.size();b++){
    if(v[b].x!=-30000) continue;
    for(size_t j=a;j<b;j++) if(abs(v[j].x-x)<12&&abs(v[j].y-y)<12){ v.erase(v.begin()+a,v.begin()+b+1); return; }
    a=b+1;
  }
}
LRESULT CALLBACK EdProc(HWND h,UINT m,WPARAM w,LPARAM l,UINT_PTR,DWORD_PTR i){
  int x=(short)LOWORD(l), y=(short)HIWORD(l);
  if(mode&&(m==WM_LBUTTONDOWN||(m==WM_MOUSEMOVE&&down))){
    if(m==WM_LBUTTONDOWN){down=true;pane=(int)i;SetCapture(h);}
    if(mode==1){ now.k[i].push_back({x,y}); HDC dc=GetDC(h); Ink(dc,(int)i,0,0); ReleaseDC(h,dc); }
    else { Erase((int)i,x,y); InvalidateRect(h,0,TRUE); }
    return 0;
  }
  if(down&&m==WM_LBUTTONUP){ down=false; ReleaseCapture(); if(mode==1) now.k[i].push_back({-30000,0}); Commit(); return 0; }
  if(m==WM_KEYDOWN&&GetKeyState(VK_CONTROL)<0){
    if(w=='Z'||w=='Y'){ PostMessageW(win,WM_COMMAND,w=='Z'?3:4,0); return 0; }
    if(w=='A'){ SendMessageW(h,EM_SETSEL,0,-1); return 0; }
  }
  if(m==WM_CHAR&&(w==1||w==25||w==26)) return 0;
  LRESULT r=DefSubclassProc(h,m,w,l);
  if(m==WM_PAINT){ HDC dc=GetDC(h); Ink(dc,(int)i,0,0); ReleaseDC(h,dc); }
  if(m==WM_KEYDOWN||m==WM_CHAR||m==WM_MOUSEWHEEL||m==WM_VSCROLL) InvalidateRect(h,0,TRUE);
  return r;
}
void MakeBg(){
  if(brush) DeleteObject(brush); if(solid) DeleteObject(solid); solid=CreateSolidBrush(S.bg);
  if(S.alpha>=255){ brush=CreateSolidBrush(S.bg); return; }
  RECT a; SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0); int W=a.right,H=a.bottom;
  int sw=GetSystemMetrics(SM_CXSCREEN), sh=GetSystemMetrics(SM_CYSCREEN);
  HDC s=GetDC(0), dc=CreateCompatibleDC(s); HBITMAP b=CreateCompatibleBitmap(s,W,H); HGDIOBJ o=SelectObject(dc,b);
  { Gdiplus::Graphics g(dc); g.Clear(Gdiplus::Color(255,0,0,0));
    wchar_t path[MAX_PATH]=L""; SystemParametersInfoW(SPI_GETDESKWALLPAPER,MAX_PATH,path,0);
    Gdiplus::Image wp(path);
    if(wp.GetWidth()){ float k=max((float)sw/wp.GetWidth(),(float)sh/wp.GetHeight()), iw=wp.GetWidth()*k, ih=wp.GetHeight()*k; g.DrawImage(&wp,(sw-iw)/2-a.left,(sh-ih)/2-a.top,iw,ih); }
    else { COLORREF c=GetSysColor(COLOR_DESKTOP); g.Clear(Gdiplus::Color(255,GetRValue(c),GetGValue(c),GetBValue(c))); }
    Gdiplus::SolidBrush t(Gdiplus::Color((BYTE)S.alpha,GetRValue(S.bg),GetGValue(S.bg),GetBValue(S.bg))); g.FillRectangle(&t,0,0,W,H); }
  SelectObject(dc,o); brush=CreatePatternBrush(b); DeleteObject(b); DeleteDC(dc); ReleaseDC(0,s);
}
HWND Static(HWND p,const wstring& t,int id,int x,int y,int w,int h,HFONT f){
  HWND c=CreateWindowW(L"STATIC",t.c_str(),WS_CHILD|WS_VISIBLE|SS_NOTIFY|SS_NOPREFIX,x,y,w,h,p,(HMENU)(INT_PTR)id,0,0);
  SendMessageW(c,WM_SETFONT,(WPARAM)f,TRUE); return c;
}
// Markdown untuk mode kunci. mk=true: buat jendela link yang bisa diklik
void Markdown(HDC dc,int i,int x0,int width,int top,bool mk){
  const wstring& s=now.t[i]; int y=top; bool code=false; size_t p=0; SetBkMode(dc,TRANSPARENT);
  while(p<=s.size()){
    size_t e=s.find(L"\r\n",p); if(e==wstring::npos) e=s.size();
    wstring l=s.substr(p,e-p); p=e+2; for(size_t k=l.size();k--;) if(l[k]==L'\r'||l[k]==L'\n') l.erase(k,1);
    if(l.rfind(L"```",0)==0){ code=!code; continue; }
    LOGFONTW base=S.font; int x=x0; size_t n=0; wstring pre;
    if(!code){
      while(n<l.size()&&l[n]==L'#') n++;
      if(n&&n<7&&n<l.size()&&l[n]==L' '){ base.lfHeight=base.lfHeight*(n==1?20:n==2?16:n==3?13:11)/10; base.lfWeight=FW_BOLD; l.erase(0,n+1); }
      size_t ind=l.find_first_not_of(L' '); if(ind==wstring::npos) ind=0; wstring r=l.substr(ind);
      if(r==L"---"||r==L"***"||r==L"___"){ pre=wstring(40,L'-'); l=L""; }
      else if(r.rfind(L"- [ ] ",0)==0){ pre=L"[ ] "; l=r.substr(6); }
      else if(r.rfind(L"- [x] ",0)==0){ pre=L"[x] "; l=r.substr(6); }
      else if(r.rfind(L"- ",0)==0||r.rfind(L"* ",0)==0||r.rfind(L"+ ",0)==0){ pre=L"* "; l=r.substr(2); }
      else if(r.rfind(L">",0)==0){ pre=L"| "; l=r.substr(1); }
      if(!pre.empty()) x+=(int)ind*10;
    }
    int lh=abs(base.lfHeight)*13/10, start=x; bool b=false,it=false,st=false,mono=code;
    auto put=[&](const wstring& t,const wstring* url){
      LOGFONTW f=base; if(b) f.lfWeight=FW_BOLD; f.lfItalic=it; f.lfStrikeOut=st; f.lfUnderline=url!=0;
      if(mono) wcscpy_s(f.lfFaceName,L"Consolas");
      HFONT h=CreateFontIndirectW(&f); HGDIOBJ o=SelectObject(dc,h); SIZE z; GetTextExtentPoint32W(dc,t.c_str(),(int)t.size(),&z);
      if(x+z.cx>x0+width&&x>start){ x=start; y+=lh; }
      SetTextColor(dc,url?S.link:S.fg);
      if(url&&mk){
        RECT a; SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0);
        HWND lw=CreateWindowExW(WS_EX_TOOLWINDOW,L"WN",L"",WS_POPUP|WS_VISIBLE,a.left+x,a.top+y,z.cx,z.cy,FindWindowW(L"Progman",0),0,0,0);
        Static(lw,t,200+(int)urls.size(),0,0,z.cx,z.cy,h); urls.push_back(*url); links.push_back(lw);
      } else TextOutW(dc,x,y,t.c_str(),(int)t.size());
      x+=z.cx; SelectObject(dc,o); if(!(url&&mk)) DeleteObject(h);
    };
    if(!pre.empty()) put(pre,0);
    wstring word; auto flush=[&]{ if(!word.empty()) put(word,0); word.clear(); };
    for(size_t c=0;c<l.size();c++){
      wchar_t ch=l[c]; bool two=c+1<l.size()&&l[c+1]==ch;
      if(!code&&ch==L'`'){ flush(); mono=!mono; }
      else if(!mono&&(ch==L'*'||ch==L'_')&&two){ flush(); b=!b; c++; }
      else if(!mono&&ch==L'~'&&two){ flush(); st=!st; c++; }
      else if(!mono&&ch==L'*'){ flush(); it=!it; }
      else if(!mono&&ch==L'['){
        size_t m=l.find(L"](",c), q=m==wstring::npos?m:l.find(L')',m+2);
        if(q==wstring::npos){ word+=ch; continue; }
        flush(); wstring url=l.substr(m+2,q-m-2); put(l.substr(c+1,m-c-1),&url); c=q;
      }
      else { word+=ch; if(ch==L' ') flush(); }
    }
    flush(); y+=lh;
  }
}
void Paint(HDC dc,bool mk){
  RECT r; GetClientRect(win,&r); SetBrushOrgEx(dc,0,0,0); FillRect(dc,&r,brush);
  int top=S.locked?0:34, wd=r.right/S.panes, ht=r.bottom-top;
  for(int i=0;i<S.panes;i++){
    if(S.locked){ Markdown(dc,i,i*wd+12,wd-24,42,mk); Ink(dc,i,i*wd+8,42); }
    if(img[i]&&img[i]->GetWidth()){ Gdiplus::Graphics g(dc); float k=min((wd-16.f)/img[i]->GetWidth(),ht*.45f/img[i]->GetHeight()); g.DrawImage(img[i],i*wd+8.f,top+ht*.55f,img[i]->GetWidth()*k,img[i]->GetHeight()*k); }
    if(i){ HGDIOBJ o=SelectObject(dc,ui); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,S.fg); for(int y=top;y<r.bottom;y+=18) TextOutW(dc,i*wd-4,y,L"|",1); SelectObject(dc,o); }
  }
}
void Layout(){
  RECT r; GetClientRect(win,&r); int wd=r.right/S.panes, ht=r.bottom-34;
  for(int i=0;i<3;i++){
    ShowWindow(ed[i],!S.locked&&i<S.panes?SW_SHOW:SW_HIDE);
    MoveWindow(ed[i],i*wd+8,42,wd-16,(img[i]?ht*55/100:ht)-16,TRUE);
  }
  InvalidateRect(win,0,TRUE);
}
HWND Worker(){
  HWND pm=FindWindowW(L"Progman",0); DWORD_PTR x; SendMessageTimeoutW(pm,0x052C,0xD,1,SMTO_NORMAL,1000,&x);
  HWND wk=FindWindowExW(pm,0,L"WorkerW",0); if(wk) return wk;
  for(HWND t=0;(t=FindWindowExW(0,t,L"WorkerW",0));) if(FindWindowExW(t,0,L"SHELLDLL_DefView",0)) return FindWindowExW(0,t,L"WorkerW",0);
  return pm;
}
void Build(){
  HWND desk=FindWindowW(L"Progman",0); if(!desk) return; // Explorer belum siap
  building=true;
  for(HWND h:links) if(IsWindow(h)) DestroyWindow(h); links.clear(); urls.clear();
  if(IsWindow(win)) DestroyWindow(win); if(IsWindow(bar)) DestroyWindow(bar); bar=0;
  MakeBg();
  RECT a; SystemParametersInfoW(SPI_GETWORKAREA,0,&a,0); int W=a.right-a.left,H=a.bottom-a.top;
  if(S.locked){
    HWND wk=Worker(); POINT p={a.left,a.top}; ScreenToClient(wk,&p);
    win=CreateWindowExW(WS_EX_LAYERED,L"WN",L"",WS_POPUP,0,0,W,H,0,0,0,0);
    SetWindowLongPtrW(win,GWL_STYLE,WS_CHILD|WS_CLIPCHILDREN); SetParent(win,wk);
    SetLayeredWindowAttributes(win,0,255,LWA_ALPHA);
    SetWindowPos(win,HWND_TOP,p.x,p.y,W,H,SWP_SHOWWINDOW|SWP_NOACTIVATE);
    bar=CreateWindowExW(WS_EX_TOOLWINDOW,L"WN",L"",WS_POPUP|WS_VISIBLE,a.right-90,a.top+4,86,20,desk,0,0,0);
    Static(bar,L"[ BUKA ]",1,0,0,86,20,ui);
  } else {
    win=CreateWindowExW(WS_EX_TOOLWINDOW,L"WN",L"",WS_POPUP|WS_CLIPCHILDREN,a.left,a.top,W,H,desk,0,0,0);
    const wchar_t* t[]={L"[Kunci]",L"[Ketik]",L"[Undo]",L"[Redo]",L"[Link]",L"[Gambar]",L"[-Gbr]",L"[Split-]",L"[Split+]",L"[Font]",L"[Teks]",L"[Latar]",L"[Pena]",L"[BG-]",L"[BG+]",L"[Keluar]",L"[W.Link]"};
    int x=8; for(int i=0;i<17;i++){ int w=(int)wcslen(t[i])*9+8; HWND c=Static(win,i==1?(mode==0?L"[Ketik]":mode==1?L"[Coret]":L"[Hapus]"):t[i],i+1,x,8,w,20,ui); if(i==1) modeBtn=c; x+=w+4; }
  }
  for(int i=0;i<3;i++){
    ed[i]=CreateWindowW(L"EDIT",L"",WS_CHILD|ES_MULTILINE|ES_AUTOVSCROLL|ES_WANTRETURN,0,0,0,0,win,(HMENU)(INT_PTR)(100+i),0,0);
    SendMessageW(ed[i],EM_SETLIMITTEXT,1000000,0); SendMessageW(ed[i],WM_SETFONT,(WPARAM)font,0);
    SetWindowTextW(ed[i],now.t[i].c_str()); SendMessageW(ed[i],EM_SETREADONLY,mode!=0,0); SetWindowSubclass(ed[i],EdProc,1,i);
  }
  Layout();
  if(!S.locked){ ShowWindow(win,SW_SHOW); SetWindowPos(win,HWND_BOTTOM,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE); }
  else { HDC dc=GetDC(win); Paint(dc,true); ReleaseDC(win,dc); }
  building=false;
}
void Rebuild(){ PostThreadMessageW(GetCurrentThreadId(),WM_APP,0,0); }
bool Color(COLORREF& c){ static COLORREF cu[16]; CHOOSECOLORW d={sizeof d}; d.hwndOwner=win; d.rgbResult=c; d.lpCustColors=cu; d.Flags=CC_RGBINIT|CC_FULLOPEN; if(!ChooseColorW(&d)) return false; c=d.rgbResult; return true; }
void MakeFont(){ HFONT old=font; font=CreateFontIndirectW(&S.font); for(HWND e:ed) if(IsWindow(e)) SendMessageW(e,WM_SETFONT,(WPARAM)font,TRUE); if(old) DeleteObject(old); }
void Link(){
  DWORD a=0,b=0; SendMessageW(ed[pane],EM_GETSEL,(WPARAM)&a,(LPARAM)&b); wstring u;
  if(OpenClipboard(win)){ HANDLE h=GetClipboardData(CF_UNICODETEXT); if(h){ u=(wchar_t*)GlobalLock(h); GlobalUnlock(h); } CloseClipboard(); }
  if(u.size()>1&&u[0]==L'"') u=u.substr(1,u.size()-2);
  if(a==b||u.empty()||u.find_first_of(L"\r\n")!=wstring::npos){ MessageBoxW(win,L"1. Copy alamat web / path folder\n2. Blok teksnya\n3. Klik [Link]",L"Buat link",0); return; }
  wstring r=L"["+now.t[pane].substr(a,b-a)+L"]("+u+L")";
  SendMessageW(ed[pane],EM_REPLACESEL,TRUE,(LPARAM)r.c_str()); Commit();
}
void History(std::vector<Snap>& from,std::vector<Snap>& to){
  Commit(); if(from.empty()) return; to.push_back(now); now=from.back(); from.pop_back(); last=now; building=true;
  for(int i=0;i<3;i++) SetWindowTextW(ed[i],now.t[i].c_str()); building=false; Save();
}
void Command(int id){
  if(id>=200){ if(id-200<(int)urls.size()) ShellExecuteW(0,L"open",urls[id-200].c_str(),0,0,SW_SHOWNORMAL); return; }
  if(id==1){ S.locked=!S.locked; mode=0; Commit(); Rebuild(); return; }
  if(id==2){ mode=(mode+1)%3; SetWindowTextW(modeBtn,mode==0?L"[Ketik]":mode==1?L"[Coret]":L"[Hapus]"); for(HWND e:ed) SendMessageW(e,EM_SETREADONLY,mode!=0,0); }
  if(id==3) History(un,re);
  if(id==4) History(re,un);
  if(id==5) Link();
  if(id==6){ wchar_t p[MAX_PATH]=L""; OPENFILENAMEW o={sizeof o}; o.hwndOwner=win; o.lpstrFile=p; o.nMaxFile=MAX_PATH; o.lpstrFilter=L"Gambar\0*.png;*.jpg;*.jpeg;*.bmp;*.gif\0"; o.Flags=OFN_FILEMUSTEXIST;
    int k=pane; if(GetOpenFileNameW(&o)){ delete img[k]; CopyFileW(p,P(L"img",k).c_str(),FALSE); img[k]=new Gdiplus::Image(P(L"img",k).c_str()); } }
  if(id==7){ delete img[pane]; img[pane]=0; DeleteFileW(P(L"img",pane).c_str()); }
  if(id==8&&S.panes>1) S.panes--;
  if(id==9&&S.panes<3) S.panes++;
  if(pane>=S.panes) pane=0;
  if(id==10){ CHOOSEFONTW c={sizeof c}; c.hwndOwner=win; c.lpLogFont=&S.font; c.Flags=CF_SCREENFONTS|CF_INITTOLOGFONTSTRUCT; if(ChooseFontW(&c)) MakeFont(); }
  if(id==11) Color(S.fg);
  if(id==12&&Color(S.bg)) MakeBg();
  if(id==13) Color(S.pen);
  if(id==17) Color(S.link);
  if(id==14||id==15){ S.alpha=max(0,min(255,S.alpha+(id==14?-32:32))); MakeBg(); }
  if(id==16){ Commit(); PostQuitMessage(0); return; }
  Save(); Layout(); for(HWND e:ed) InvalidateRect(e,0,TRUE);
}
LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
  switch(m){
  case WM_COMMAND:{
    int id=LOWORD(w);
    if(id>=100&&id<103){
      if(HIWORD(w)==EN_SETFOCUS) pane=id-100;
      if(HIWORD(w)==EN_CHANGE&&!building){ HWND e=ed[id-100]; int n=GetWindowTextLengthW(e); wstring s(n+1,0); GetWindowTextW(e,&s[0],n+1); s.resize(n); now.t[id-100]=s; SetTimer(h,1,500,0); }
    } else Command(id);
    return 0; }
  case WM_TIMER: KillTimer(h,1); Commit(); return 0;
  case WM_CTLCOLOREDIT:{ POINT p={0,0}; MapWindowPoints((HWND)l,win,&p,1); SetBrushOrgEx((HDC)w,-p.x,-p.y,0); SetTextColor((HDC)w,S.fg); SetBkMode((HDC)w,TRANSPARENT); return (LRESULT)brush; }
  case WM_CTLCOLORSTATIC:{ int id=GetDlgCtrlID((HWND)l); if(id>=100&&id<103) return Proc(h,WM_CTLCOLOREDIT,w,l); if(id>=200){ Proc(h,WM_CTLCOLOREDIT,w,l); SetTextColor((HDC)w,S.link); return (LRESULT)brush; } SetTextColor((HDC)w,S.fg); SetBkColor((HDC)w,S.bg); return (LRESULT)solid; }
  case WM_ERASEBKGND: if(h==win){ Paint((HDC)w,false); return 1; } break;
  case WM_WINDOWPOSCHANGING: if(h==win&&!S.locked&&IsWindowVisible(h)) ((WINDOWPOS*)l)->flags|=SWP_NOZORDER; break;
  case WM_DISPLAYCHANGE: if(h==bar||(!S.locked&&h==win)) Rebuild(); break;
  case WM_QUERYENDSESSION: Save(); return TRUE;
  }
  return DefWindowProcW(h,m,w,l);
}
int WINAPI wWinMain(HINSTANCE in,HINSTANCE,PWSTR,int){
  CreateMutexW(0,0,L"WallNotepadOne"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
  SetProcessDPIAware();
  wchar_t a[MAX_PATH]; GetEnvironmentVariableW(L"APPDATA",a,MAX_PATH); dir=wstring(a)+L"\\WallNotepad\\"; CreateDirectoryW(dir.c_str(),0);
  ULONG_PTR tok; Gdiplus::GdiplusStartupInput gi; Gdiplus::GdiplusStartup(&tok,&gi,0);
  S.font.lfHeight=-22; wcscpy_s(S.font.lfFaceName,L"Consolas");
  auto s=ReadF(dir+L"state"); if(!s.empty()&&s.size()<=sizeof S) memcpy(&S,s.data(),s.size());
  for(int i=0;i<3;i++){
    auto t=ReadF(P(L"text",i)); now.t[i].assign((wchar_t*)t.data(),t.size()/2); while(!now.t[i].empty()&&!now.t[i].back()) now.t[i].pop_back();
    auto v=ReadF(P(L"ink",i)); now.k[i].assign((POINT*)v.data(),(POINT*)v.data()+v.size()/sizeof(POINT));
    if(Exists(P(L"img",i))) img[i]=new Gdiplus::Image(P(L"img",i).c_str());
  }
  last=now; MakeFont();
  ui=CreateFontW(-16,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,0,FIXED_PITCH,L"Consolas");
  WNDCLASSW c={}; c.lpfnWndProc=Proc; c.hInstance=in; c.lpszClassName=L"WN"; c.hCursor=LoadCursor(0,IDC_ARROW); RegisterClassW(&c);
  Build(); SetTimer(0,0,2000,0); MSG m;
  while(GetMessageW(&m,0,0,0)>0){
    // bangun ulang kalau diminta, atau jendela hilang karena Explorer/GPU restart
    if(!m.hwnd&&(m.message==WM_APP||(m.message==WM_TIMER&&(!IsWindow(win)||(S.locked&&!IsWindow(bar)))))){ Build(); continue; }
    TranslateMessage(&m); DispatchMessageW(&m);
  }
  return 0;
}

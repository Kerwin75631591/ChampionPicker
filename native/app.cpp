#define NOMINMAX
#include <windows.h>
#include <shlwapi.h>
#include <wrl.h>
#include <winrt/Windows.Data.Json.h>
#include <WebView2.h>
#include <thread>
#include <filesystem>
#include <fstream>
#include <wbemidl.h>
#include <winrt/Windows.Foundation.Collections.h>
using namespace std;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Callback;
using namespace winrt::Windows::Data::Json;
namespace fs=std::filesystem;
HWND window;
bool checkMode=false,preview=false,readOnly=false;
fs::path home;
ComPtr<ICoreWebView2> view;
ComPtr<ICoreWebView2Controller> controller;
void deliver(wstring value){
 auto p=new wstring(move(value));
 if(!PostMessage(window,WM_APP,0,(LPARAM)p))delete p;
}
void logLine(string);
void trace(string s){if(readOnly)logLine(s);}
bool playing=false,autoMinimized=false,preferredPin=true;
void setPin(bool enabled){
 SetWindowPos(window,enabled?HWND_TOPMOST:HWND_NOTOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 deliver(enabled?L"[\"pinned\",true]":L"[\"pinned\",false]");
}
void gameWindow(bool active){
 if(active==playing)return;
 playing=active;
 if(playing){
  setPin(false);
  autoMinimized=!IsIconic(window);
  if(autoMinimized)ShowWindow(window,SW_SHOWMINNOACTIVE);
 }else{
  if(autoMinimized&&IsIconic(window))ShowWindow(window,SW_SHOWNOACTIVATE);
  autoMinimized=false;
  setPin(preferredPin);
 }
}
#include "client.h"
atomic<shared_ptr<Client>> client;
void logLine(string s){ofstream(home/L"startup-v5.log",ios::app)<<s<<endl;}
void fail(string s){
 logLine(s);if(!checkMode)MessageBox(window,L"启动失败，请检查 Microsoft Edge WebView2 运行时和数据目录。",L"抢英雄助手",MB_ICONERROR);
 PostQuitMessage(1);
}
void reply(int id,wstring payload,bool err=false){
 deliver(L"["+to_wstring(id)+L","+payload+(err?L",\"request failed\"]":L"]"));
}
void bridge(wstring text){
 auto a=JsonArray::Parse(text);
 auto id=(int)a.GetNumberAt(0);wstring op(a.GetStringAt(1));
 if(op==L"checked"&&checkMode){
  bool ok=a.GetNumberAt(2)==5;
  gameWindow(true);
  bool minimized=IsIconic(window)&&!(GetWindowLongPtr(window,GWL_EXSTYLE)&WS_EX_TOPMOST);
  gameWindow(false);
  bool restored=!IsIconic(window)&&(GetWindowLongPtr(window,GWL_EXSTYLE)&WS_EX_TOPMOST);
  logLine(minimized&&restored?"PASS: minimize and restore":"FAIL: minimize and restore");
  ok=ok&&minimized&&restored;
  logLine(ok?"PASS: Vue ready, 5 switches; LCU disabled":"FAIL: Vue switches");
  PostQuitMessage(ok?0:2);return;
 }
 if(op==L"init"){
  logLine("UI init");
  if(readOnly)return reply(id,L"{}");
  if(checkMode)return reply(id,LR"({"check":true})");
  ifstream f(home/L"preferences/settings.json",ios::binary);
  string data((istreambuf_iterator<char>(f)),{});
  if(data.starts_with("\xef\xbb\xbf"))data.erase(0,3);
  if(data.empty())return reply(id,L"{}");
  JsonObject obj;
  if(!JsonObject::TryParse(winrt::to_hstring(data),obj))return reply(id,L"null",true);
  return reply(id,L"{\"settings\":"+wstring(obj.Stringify())+L"}");
 }
 if(checkMode)return;
 if(op==L"close"){PostMessage(window,WM_CLOSE,0,0);return;}
 if(op==L"pin"){preferredPin=a.GetBooleanAt(2);setPin(preferredPin);return;}
 if(op==L"min"){autoMinimized=false;ShowWindow(window,SW_MINIMIZE);return;}
 wstring method(a.GetStringAt(2)),body(a.GetAt(3).Stringify());
 if(readOnly&&op!=L"connect"&&method!=L"GET")return reply(id,L"null",true);
 if(op==L"save"){
  auto tmp=home/L"preferences/settings.json.tmp";
  ofstream file(tmp,ios::binary);file<<winrt::to_string(body);file.close();
  bool ok=file&&MoveFileEx(tmp.c_str(),(home/L"preferences/settings.json").c_str(),MOVEFILE_REPLACE_EXISTING);
  return reply(id,L"null",!ok);
 }
 if(preview)return reply(id,L"false");
 auto c=client.load();
 thread([=]{
  try{
   winrt::init_apartment();
   if(op==L"connect"){
    trace("discover");auto gen=++generation;auto next=connectClient();
    if(generation!=gen)throw 1;
    trace(next?"client ready":"no PID");client.store(next);
    if(next)thread([next,gen]{next->listen(gen);}).detach();
    reply(id,next?L"true":L"false");
   }else if(c){
    trace("request");auto result=c->call(op,method,body);
    if(op==L"/lol-gameflow/v1/gameflow-phase"&&c==client.load()){
     if(readOnly)logLine("Read-only phase: "+winrt::to_string(result));
     if(result==L"\"GameStart\""||result==L"\"InProgress\""||result==L"\"Reconnect\"")
      PostMessage(window,WM_APP+1,1,0);
     else if(result==L"\"Lobby\""||result==L"\"Matchmaking\""||result==L"\"ReadyCheck\""||
             result==L"\"ChampSelect\""||result==L"\"EndOfGame\""||result==L"\"PreEndOfGame\"")
      PostMessage(window,WM_APP+1,0,0);
    }
    reply(id,result);
   }
   else throw 1;
  }catch(DiscoveryError e){
   trace("discovery failed");reply(id,e==DiscoveryError::multiple?L"\"multiple\"":L"\"unavailable\"");
  }catch(...){trace("error "+to_string(GetLastError()));reply(id,L"null",true);}
 }).detach();
}
const wstring origin=L"https://picker.local/";
HRESULT ready(HRESULT hr,ICoreWebView2Controller* ctrl){
 if(FAILED(hr)||!ctrl){fail("controller "+to_string(hr));return S_OK;}
 controller=ctrl;controller->get_CoreWebView2(&view);
 RECT r;GetClientRect(window,&r);InflateRect(&r,-5,-5);ctrl->put_Bounds(r);
 ComPtr<ICoreWebView2Settings> settings;view->get_Settings(&settings);
 settings->put_AreDefaultContextMenusEnabled(FALSE);
 settings->put_AreDevToolsEnabled(FALSE);
 ComPtr<ICoreWebView2Settings3> s3;if(SUCCEEDED(settings.As(&s3)))s3->put_AreBrowserAcceleratorKeysEnabled(FALSE);
 ComPtr<ICoreWebView2Settings9> s9;if(SUCCEEDED(settings.As(&s9)))s9->put_IsNonClientRegionSupportEnabled(TRUE);
 EventRegistrationToken t;
 view->add_NavigationStarting(Callback<ICoreWebView2NavigationStartingEventHandler>(
 [](ICoreWebView2*,ICoreWebView2NavigationStartingEventArgs* a){
  LPWSTR uri=nullptr;a->get_Uri(&uri);a->put_Cancel(!uri||origin!=uri);CoTaskMemFree(uri);return S_OK;
 }).Get(),&t);
 view->add_NewWindowRequested(Callback<ICoreWebView2NewWindowRequestedEventHandler>(
 [](ICoreWebView2*,ICoreWebView2NewWindowRequestedEventArgs* a){a->put_Handled(TRUE);return S_OK;}).Get(),&t);
 view->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>(
 [](ICoreWebView2*,ICoreWebView2WebMessageReceivedEventArgs* a){
  LPWSTR uri=nullptr,msg=nullptr;a->get_Source(&uri);a->get_WebMessageAsJson(&msg);
  try{if(uri&&origin==uri&&msg)bridge(msg);}catch(...){logLine("Invalid UI request");}
  CoTaskMemFree(uri);CoTaskMemFree(msg);return S_OK;
 }).Get(),&t);
 view->AddWebResourceRequestedFilter(L"*",COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
 view->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>(
 [](ICoreWebView2* browser,ICoreWebView2WebResourceRequestedEventArgs* a){
  ComPtr<ICoreWebView2WebResourceRequest> req;a->get_Request(&req);
  LPWSTR url=nullptr;req->get_Uri(&url);wstring u(url);CoTaskMemFree(url);
  int id=u==origin?101:u==origin+L"app.js"?102:u==origin+L"app.css"?103:0;
  ComPtr<IStream> stream;
  if(id){
   auto res=FindResource(nullptr,MAKEINTRESOURCE(id),RT_RCDATA);
   stream.Attach(SHCreateMemStream((BYTE*)LockResource(LoadResource(nullptr,res)),SizeofResource(nullptr,res)));
  }
  ComPtr<ICoreWebView2_2> v2;browser->QueryInterface(IID_PPV_ARGS(&v2));
  ComPtr<ICoreWebView2Environment> env;v2->get_Environment(&env);
  ComPtr<ICoreWebView2WebResourceResponse> response;
  wstring headers=L"Cache-Control: no-store\r\nContent-Type: ";
  headers+=id==102?L"text/javascript":id==103?L"text/css":L"text/html";
  env->CreateWebResourceResponse(stream.Get(),id?200:404,id?L"OK":L"Not Found",headers.c_str(),&response);
  a->put_Response(response.Get());return S_OK;
 }).Get(),&t);
 view->add_NavigationCompleted(Callback<ICoreWebView2NavigationCompletedEventHandler>(
 [](ICoreWebView2* b,ICoreWebView2NavigationCompletedEventArgs* a){
  BOOL ok;a->get_IsSuccess(&ok);logLine(ok?"page loaded":"page failed");
  if(checkMode)b->ExecuteScript(L"[typeof window.picker,document.querySelectorAll('[role=switch]').length,location.origin]",Callback<ICoreWebView2ExecuteScriptCompletedHandler>(
   [](HRESULT,LPCWSTR v){if(v)logLine(winrt::to_string(v));return S_OK;}).Get());
  return S_OK;
 }).Get(),&t);
 view->Navigate(origin.c_str());
 ShowWindow(window,checkMode?SW_SHOWNOACTIVATE:SW_SHOW);controller->put_IsVisible(TRUE);
 SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 if(checkMode||preview)logLine((GetWindowLongPtr(window,GWL_EXSTYLE)&WS_EX_TOPMOST)?"Topmost enabled":"Topmost unavailable");
 return S_OK;
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM wp,LPARAM lp){
 switch(m){
 case WM_APP+1:gameWindow(wp!=0);return 0;
 case WM_APP:{
  unique_ptr<wstring> data((wstring*)lp);
  if(view){auto result=view->PostWebMessageAsJson(data->c_str());if(FAILED(result))logLine("WebView message failed");}return 0;
 }
 case WM_NCCALCSIZE:if(wp)return 0;break;
 case WM_GETMINMAXINFO: {
  int dpi=GetDpiForWindow(w);((MINMAXINFO*)lp)->ptMinTrackSize={MulDiv(360,dpi,96),MulDiv(380,dpi,96)};return 0;
 }
 case WM_DPICHANGED:{
  auto r=(RECT*)lp;SetWindowPos(w,nullptr,r->left,r->top,r->right-r->left,r->bottom-r->top,SWP_NOZORDER);return 0;
 }
 case WM_NCHITTEST:{
  POINT p{(short)LOWORD(lp),(short)HIWORD(lp)};ScreenToClient(w,&p);
  RECT r;GetClientRect(w,&r);int b=MulDiv(6,GetDpiForWindow(w),96);
  bool l=p.x<b,t=p.y<b,rt=p.x>=r.right-b,bt=p.y>=r.bottom-b;
  return t?(l?HTTOPLEFT:rt?HTTOPRIGHT:HTTOP):bt?(l?HTBOTTOMLEFT:rt?HTBOTTOMRIGHT:HTBOTTOM):l?HTLEFT:rt?HTRIGHT:HTCLIENT;
 }
 case WM_MOVE:if(controller)controller->NotifyParentWindowPositionChanged();break;
 case WM_SIZE:if(controller)controller->put_IsVisible(wp!=SIZE_MINIMIZED);if(controller&&wp!=SIZE_MINIMIZED){
  RECT r;GetClientRect(w,&r);InflateRect(&r,-5,-5);controller->put_Bounds(r);
 }return 0;
 case WM_TIMER:fail("startup timeout");return 0;
 case WM_CLOSE:{
  if(!checkMode&&!IsIconic(w)&&!IsZoomed(w)){
   RECT r;GetWindowRect(w,&r);int dpi=GetDpiForWindow(w);
   ofstream(home/L"window-v5.txt")<<MulDiv(r.right-r.left,96,dpi)<<" "<<MulDiv(r.bottom-r.top,96,dpi)<<" v2";
  }
  DestroyWindow(w);return 0;
 }
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProc(w,m,wp,lp);
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR args,int){
 checkMode=wcsstr(args,L"--check")!=nullptr;
 preview=wcsstr(args,L"--preview")!=nullptr;
 readOnly=wcsstr(args,L"--read-only")!=nullptr;
 if(!checkMode&&!preview&&!readOnly){
  HANDLE mutex=CreateMutex(nullptr,FALSE,L"Local\\AkariLiteMayhem01");
  if(!mutex||GetLastError()==ERROR_ALREADY_EXISTS){
   MessageBox(nullptr,L"请先退出已运行的抢英雄助手或轻量版。",L"抢英雄助手",MB_OK);return 7;
  }
 }
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 winrt::init_apartment(winrt::apartment_type::single_threaded);
 wchar_t exe[32768];GetModuleFileName(nullptr,exe,32768);
 auto folder=fs::path(exe).parent_path();
 home=readOnly?folder/L"diagnostic":checkMode?folder/L"selftest":preview?folder/L"preview":fs::path(_wgetenv(L"APPDATA"))/L"抢英雄助手";
 error_code ec;fs::create_directories(home/L"preferences",ec);
 if(ec||!ofstream(home/L"startup-v5.log",ios::app)){
  home=folder/L"picker-data";fs::create_directories(home/L"preferences",ec);
 }
 logLine("1.1.0 Win32 start");
 WNDCLASSEX wc{};wc.cbSize=sizeof(wc);wc.lpfnWndProc=proc;wc.hInstance=h;wc.lpszClassName=L"ChampionPickerWindow";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
 wc.hbrBackground=CreateSolidBrush(RGB(16,20,25));
 auto appIcon=[h](int size){return (HICON)LoadImage(h,MAKEINTRESOURCE(1),IMAGE_ICON,size,size,LR_SHARED);};
 wc.hIcon=appIcon(GetSystemMetricsForDpi(SM_CXICON,GetDpiForSystem()));
 wc.hIconSm=appIcon(GetSystemMetricsForDpi(SM_CXSMICON,GetDpiForSystem()));
 if(!wc.hIcon||!wc.hIconSm||!RegisterClassEx(&wc))return 4;
 constexpr int defaultWidth=360,defaultHeight=464;
 int width=defaultWidth,height=defaultHeight,dpi=GetDpiForSystem();
 if(!checkMode){
  ifstream saved(home/L"window-v5.txt");
  int w,h;string marker;
  if(saved>>w>>h){
   saved>>marker;
   if(marker=="v2"){width=w;height=h;}
  }
 }
 RECT area;SystemParametersInfo(SPI_GETWORKAREA,0,&area,0);
 int x=min((int)(area.right-area.left),MulDiv(clamp(width,360,4096),dpi,96));
 int y=min((int)(area.bottom-area.top),MulDiv(clamp(height,380,4096),dpi,96));
 window=CreateWindowEx(WS_EX_TOPMOST,wc.lpszClassName,readOnly?L"抢英雄助手 - 只读诊断":preview?L"抢英雄助手 - 离线预览":L"抢英雄助手",WS_POPUP|WS_THICKFRAME|WS_MINIMIZEBOX|WS_SYSMENU,
 min(area.left+MulDiv(12,dpi,96),area.right-x),area.bottom-y,x,y,nullptr,nullptr,h,nullptr);
 if(!window)return 3; SetWindowPos(window,HWND_TOPMOST,0,0,0,0,SWP_FRAMECHANGED|SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
 if(checkMode)SetTimer(window,1,20000,nullptr);
 HRESULT hr=CreateCoreWebView2EnvironmentWithOptions(nullptr,(home/L"WebView5").c_str(),nullptr,
 Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
 [](HRESULT result,ICoreWebView2Environment* env){
  if(FAILED(result)||!env){fail("environment "+to_string(result));return S_OK;}
  env->CreateCoreWebView2Controller(window,Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(ready).Get());return S_OK;
 }).Get());
 if(FAILED(hr))fail("loader "+to_string(hr));
 MSG msg{};while(GetMessage(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessage(&msg);}
 if(controller)controller->Close();view.Reset();controller.Reset();
 return (int)msg.wParam;
}




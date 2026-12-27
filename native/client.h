#pragma once
#include <winhttp.h>
#include <wincrypt.h>
#include <wbemidl.h>
#include <tlhelp32.h>
#include <vector>
#include <regex>
#include <atomic>
#include <memory>
#pragma comment(lib,"winhttp")
#pragma comment(lib,"crypt32")
#pragma comment(lib,"wbemuuid")
#pragma comment(lib,"oleaut32")
struct Http {
 HINTERNET h;
 Http(HINTERNET x):h(x){if(!h)throw 1;}
 Http(const Http&)=delete;
 ~Http(){WinHttpCloseHandle(h);}
 operator HINTERNET()const{return h;}
};
wstring base64(const string& bytes){
 DWORD n=0,flags=CRYPT_STRING_BASE64|CRYPT_STRING_NOCRLF;
 auto b=(const BYTE*)bytes.data();
 if(!CryptBinaryToStringW(b,(DWORD)bytes.size(),flags,nullptr,&n))throw 1;
 wstring result(n,0);
 if(!CryptBinaryToStringW(b,(DWORD)bytes.size(),flags,result.data(),&n))throw 1;
 result.resize(n);return result;
}
enum class DiscoveryError { multiple, unavailable };
wstring clientLine(DWORD);
wstring discoverWmi(){
 ComPtr<IWbemLocator> loc;ComPtr<IWbemServices> svc;ComPtr<IEnumWbemClassObject> rows;
 winrt::check_hresult(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&loc)));
 auto bstr=[](const wchar_t* s){return unique_ptr<wchar_t,decltype(&SysFreeString)>(SysAllocString(s),SysFreeString);};
 winrt::check_hresult(loc->ConnectServer(bstr(L"ROOT\\CIMV2").get(),nullptr,nullptr,nullptr,0,nullptr,nullptr,&svc));
 winrt::check_hresult(CoSetProxyBlanket(svc.Get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE));
 winrt::check_hresult(svc->ExecQuery(bstr(L"WQL").get(),bstr(L"SELECT ProcessId,CommandLine FROM Win32_Process WHERE Name='LeagueClientUx.exe'").get(),WBEM_FLAG_FORWARD_ONLY,nullptr,&rows));
 wstring line;
 for(int i=0;i<2;i++){
  ComPtr<IWbemClassObject> row;ULONG count=0;
  if(rows->Next(2000,1,&row,&count)!=S_OK||!count)break;
  if(i)throw DiscoveryError::multiple;
  VARIANT proc{};row->Get(L"ProcessId",0,&proc,nullptr,nullptr);
  if(proc.vt==VT_I4&&proc.lVal>0)line=clientLine(proc.lVal);
  VariantClear(&proc);
  VARIANT v{};row->Get(L"CommandLine",0,&v,nullptr,nullptr);
  if(line.empty()&&v.vt==VT_BSTR&&v.bstrVal)line=v.bstrVal;VariantClear(&v);
 }
 return line;
}
atomic<unsigned> generation{0};
struct Client{
 Http session{WinHttpOpen(L"ChampionPicker/5",WINHTTP_ACCESS_TYPE_NO_PROXY,nullptr,nullptr,0)};
 Http server;
 wstring auth;
 Client(int port,const wstring& token):server(WinHttpConnect(session,L"127.0.0.1",(INTERNET_PORT)port,0)){
  WinHttpSetTimeouts(session,2000,2000,2000,2500);
  auth=L"Authorization: Basic "+base64("riot:"+winrt::to_string(token));
 }
 void send(Http& req,string body={},bool ws=false){
  DWORD flags=SECURITY_FLAG_IGNORE_UNKNOWN_CA|SECURITY_FLAG_IGNORE_CERT_CN_INVALID|SECURITY_FLAG_IGNORE_CERT_DATE_INVALID;
  DWORD redirects=WINHTTP_OPTION_REDIRECT_POLICY_NEVER;
  if(!WinHttpSetOption(req,WINHTTP_OPTION_REDIRECT_POLICY,&redirects,sizeof redirects)||
     !WinHttpSetOption(req,WINHTTP_OPTION_SECURITY_FLAGS,&flags,sizeof flags))throw 1;
  if(ws&&!WinHttpSetOption(req,WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET,nullptr,0))throw 1;
  auto headers=auth+L"\r\nContent-Type: application/json\r\n";
  if(!WinHttpSendRequest(req,headers.c_str(),-1,body.empty()?nullptr:body.data(),(DWORD)body.size(),(DWORD)body.size(),0)||
     !WinHttpReceiveResponse(req,nullptr))throw 1;
 }
 wstring call(const wstring& path,const wstring& method,const wstring& json){
  static const wregex get(LR"(/(lol-gameflow/v1/(session|gameflow-phase)|lol-matchmaking/v1/ready-check|lol-champ-select/v1/(session|current-champion|pickable-champion-ids|skin-selector-info|skin-carousel-skins)|lol-lobby-team-builder/champ-select/v1/subset-champion-list|lol-chat/v1/conversations|lol-game-data/assets/v1/champion-icons/[0-9]+\.png))");
  static const wregex post(LR"(/(lol-matchmaking/v1/ready-check/accept|lol-champ-select/v1/session/bench/swap/[0-9]+|lol-chat/v1/conversations/[^/?#\\]+/messages))");
  static const wregex patch(LR"(/lol-champ-select/v1/session/(actions/[0-9]+|my-selection))");
  if(!(method==L"GET"&&regex_match(path,get))&&!(method==L"POST"&&regex_match(path,post))&&!(method==L"PATCH"&&regex_match(path,patch)))throw 1;
  Http req=WinHttpOpenRequest(server,method.c_str(),path.c_str(),nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE);
  trace("sending");send(req,json==L"null"?"":winrt::to_string(json));
  DWORD status=0,n=sizeof status;
  if(!WinHttpQueryHeaders(req,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,nullptr,&status,&n,nullptr))throw 1;
  trace("HTTP "+to_string(status));if(status==404&&method==L"GET")return L"null";
  if(status>=300)throw 1;
  string bytes;char buf[16384];
  for(;;){
   if(!WinHttpReadData(req,buf,sizeof buf,&n))throw 1;
   if(!n)break;
   bytes.append(buf,n);if(bytes.size()>8388608)throw 1;
  }
  if(bytes.empty())return L"null";
  if(path.ends_with(L".png"))return L"\""+base64(bytes)+L"\"";
  return wstring(winrt::to_hstring(bytes));
 }
 void listen(unsigned gen){
  while(gen==generation){
   try{
    Http req=WinHttpOpenRequest(server,L"GET",L"/",nullptr,nullptr,nullptr,WINHTTP_FLAG_SECURE);
    send(req,{},true);
    Http ws=WinHttpWebSocketCompleteUpgrade(req,0);
    for(string topic:{"_lol-gameflow_v1_gameflow-phase","_lol-matchmaking_v1_ready-check","_lol-champ-select_v1_session","_lol-champ-select_v1_pickable-champion-ids","_lol-lobby-team-builder_champ-select_v1_subset-champion-list","_lol-champ-select_v1_current-champion"}){
     auto msg="[5,\"OnJsonApiEvent"+topic+"\"]";
     if(WinHttpWebSocketSend(ws,WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE,msg.data(),(DWORD)msg.size()))throw 1;
    }
    char buf[8192];DWORD n;WINHTTP_WEB_SOCKET_BUFFER_TYPE type;
    while(gen==generation&&!WinHttpWebSocketReceive(ws,buf,sizeof buf,&n,&type)){
     if(type==WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)break;
     if(type==WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)deliver(L"[\"wake\"]");
    }
   }catch(...){}
   Sleep(1500);
  }
 }
};
struct ScopedHandle {
 HANDLE value;
 ~ScopedHandle(){if(value&&value!=INVALID_HANDLE_VALUE)CloseHandle(value);}
};
DWORD clientPid(){
 ScopedHandle snapshot{CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0)};
 PROCESSENTRY32W entry{sizeof(entry)};
 if(!Process32FirstW(snapshot.value,&entry))throw DiscoveryError::unavailable;
 DWORD pid=0,session=0;
 if(!ProcessIdToSessionId(GetCurrentProcessId(),&session))throw DiscoveryError::unavailable;
 do{
  if(_wcsicmp(entry.szExeFile,L"LeagueClientUx.exe")!=0)continue;
  DWORD other=0;
  if(!ProcessIdToSessionId(entry.th32ProcessID,&other)||other!=session)continue;
  if(pid)throw DiscoveryError::multiple;
  pid=entry.th32ProcessID;
 }while(Process32NextW(snapshot.value,&entry));
 return pid;
}
// Windows can return a null CommandLine through WMI even when limited process queries work.
wstring clientLine(DWORD pid){
 ScopedHandle process{OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid)};
 if(!process.value)return {};
 using Query=LONG (NTAPI*)(HANDLE,ULONG,void*,ULONG,ULONG*);
 auto query=reinterpret_cast<Query>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQueryInformationProcess"));
 if(!query)return {};
 struct CommandLine{USHORT length,capacity;PWSTR data;};
 constexpr ULONG ProcessCommandLineInformation=60;
 ULONG size=0;
 query(process.value,ProcessCommandLineInformation,nullptr,0,&size);
 if(size<sizeof(CommandLine)||size>131072)return {};
 vector<unsigned char> bytes(size);
 if(query(process.value,ProcessCommandLineInformation,bytes.data(),size,nullptr)<0)return {};
 auto line=reinterpret_cast<const CommandLine*>(bytes.data());
 auto start=reinterpret_cast<uintptr_t>(bytes.data()),address=reinterpret_cast<uintptr_t>(line->data);
 if(address<start||address-start>size||line->length>size-(address-start)||line->length%2)return {};
 return wstring(line->data,line->length/sizeof(wchar_t));
}
shared_ptr<Client> connectClient(){
 auto pid=clientPid();
 wstring line=pid?clientLine(pid):wstring{};
 if(line.empty())line=discoverWmi();
 if(line.empty()){
  DWORD ux=0;
  if(auto hwnd=FindWindowW(L"RCLIENT",nullptr))GetWindowThreadProcessId(hwnd,&ux);
  if(ux){
   line=clientLine(ux);
   if(line.find(L"LeagueClientUx.exe")==wstring::npos)line.clear();
  }
  if(line.empty()&&!pid&&!ux)return {};
 }
 trace(line.empty()?"empty":"line available");
 wsmatch port,token;
 if(!regex_search(line,port,wregex(L"--app-port=([0-9]+)"))||
    !regex_search(line,token,wregex(L"--remoting-auth-token=([^\"\\s]+)")))throw DiscoveryError::unavailable;
 auto n=stoi(port[1]);if(n<=0||n>65535)throw DiscoveryError::unavailable;
 return make_shared<Client>(n,token[1].str());
}

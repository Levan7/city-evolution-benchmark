// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <filesystem>
#include <string>
#include <array>
#include <cwchar>
#include <fstream>
#include <sstream>
#include <iterator>
#include <vector>
#include <cstring>
#include <algorithm>
namespace {
HWND api,preset,res,test,display,label,vsync,start,report,logs,status;
HFONT font=nullptr,big=nullptr,score_font=nullptr,small_font=nullptr;
HWND score_window=nullptr,score_details=nullptr;
std::wstring score_summary,score_state;
std::array<std::wstring,4> score_values{};
HANDLE process=nullptr;
std::filesystem::path base,output,logpath,progresspath;
std::filesystem::file_time_type progress_time{};ULONGLONG last_progress=0;std::wstring last_stage;bool timed_out=false,cancelled=false;DWORD last_exit=1;
HWND control(HWND parent,const wchar_t* cls,const wchar_t* text,DWORD style,int x,int y,int w,int h,int id=0,HFONT f=nullptr){
 auto hnd=CreateWindowExW(0,cls,text,WS_CHILD|WS_VISIBLE|style,x,y,w,h,parent,reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)),GetModuleHandleW(nullptr),nullptr);
 SendMessageW(hnd,WM_SETFONT,reinterpret_cast<WPARAM>(f?f:font),TRUE);return hnd;
}
void set(HWND h,const wchar_t* t){SetWindowTextW(h,t);}
template<size_t N> void fill(HWND h,const std::array<const wchar_t*,N>& vals,int selected){for(auto v:vals)SendMessageW(h,CB_ADDSTRING,0,reinterpret_cast<LPARAM>(v));SendMessageW(h,CB_SETCURSEL,selected,0);}
int sel(HWND h){return int(SendMessageW(h,CB_GETCURSEL,0,0));}
std::wstring value(HWND h){int n=GetWindowTextLengthW(h);std::wstring s(size_t(n)+1,L'\0');GetWindowTextW(h,s.data(),n+1);s.resize(n);return s;}
std::wstring quote(const std::wstring& s){std::wstring q=L"\"";unsigned slash=0;for(wchar_t c:s){if(c==L'\\'){++slash;continue;}if(c==L'"'){q.append(slash*2+1,L'\\');q+=c;}else{q.append(slash,L'\\');q+=c;}slash=0;}q.append(slash*2,L'\\');q+=L'"';return q;}
std::wstring widen(const std::string& s){if(s.empty())return {};int n=MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),nullptr,0);if(!n)return L"";std::wstring t(size_t(n),0);MultiByteToWideChar(CP_UTF8,0,s.data(),int(s.size()),t.data(),n);return t;}
std::wstring read_text(const std::filesystem::path& p){std::ifstream f(p,std::ios::binary);return widen(std::string(std::istreambuf_iterator<char>(f),{}));}
void open_report(HWND w){auto p=output;p.replace_extension(L".html");if(std::filesystem::exists(p))ShellExecuteW(w,L"open",p.c_str(),nullptr,base.c_str(),SW_SHOWNORMAL);}
std::wstring summary_field(const std::wstring& summary,const std::wstring& key){
 const auto prefix=key+L": ";std::wistringstream lines(summary);std::wstring line;
 while(std::getline(lines,line)){if(line.rfind(prefix,0)==0){auto v=line.substr(prefix.size());if(!v.empty()&&v.back()==L'\r')v.pop_back();return v;}}
 return L"N/A";
}
void copy_summary(HWND w){
 if(!OpenClipboard(w))return;EmptyClipboard();auto bytes=(score_summary.size()+1)*sizeof(wchar_t);
 HGLOBAL mem=GlobalAlloc(GMEM_MOVEABLE,bytes);if(mem){if(auto* data=GlobalLock(mem)){std::memcpy(data,score_summary.c_str(),bytes);GlobalUnlock(mem);if(!SetClipboardData(CF_UNICODETEXT,mem))GlobalFree(mem);}else GlobalFree(mem);}CloseClipboard();
}
void paint_results(HWND w){
 PAINTSTRUCT ps{};HDC dc=BeginPaint(w,&ps);RECT client{};GetClientRect(w,&client);
 auto fill=[&](RECT r,COLORREF color){auto b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);};
 auto text=[&](RECT r,const std::wstring& s,HFONT f,COLORREF color,UINT flags=DT_LEFT|DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX){auto old=SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);DrawTextW(dc,s.c_str(),int(s.size()),&r,flags);SelectObject(dc,old);};
 fill(client,RGB(238,243,248));fill({0,0,client.right,166},RGB(18,35,53));
 text({24,15,client.right-24,51},L"City Evolution Benchmark",big,RGB(242,248,255));
 text({25,58,client.right-24,83},score_state,font,RGB(140,208,230));
 auto api=summary_field(score_summary,L"API");auto quality=summary_field(score_summary,L"Quality");
 text({25,92,client.right-24,120},api,font,RGB(222,235,246));
 text({25,121,client.right-24,148},quality,small_font,RGB(174,199,217));
 const wchar_t* labels[]={L"Overall score",L"Graphics score",L"CPU score",L"Feature score"};
 std::vector<int> cards;for(int k=0;k<4;++k)if(score_values[k]!=L"N/A")cards.push_back(k);
 if(cards.empty())cards.push_back(0);
 int width=(client.right-48-12*(int(cards.size())-1))/int(cards.size());
 for(size_t i=0;i<cards.size();++i){int k=cards[i],x=24+int(i)*(width+12);RECT card{x,182,x+width,270};fill(card,RGB(255,255,255));fill({x,182,x+width,185},RGB(33,144,172));
  text({x+12,190,x+width-12,215},labels[k],small_font,RGB(60,83,102));
  text({x+12,216,x+width-12,262},score_values[k],score_font,RGB(21,48,68));}
 text({24,280,client.right-24,312},L"Performance & hardware telemetry",font,RGB(31,54,73));
 EndPaint(w,&ps);
}
LRESULT CALLBACK score_proc(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_CREATE:{
  std::wstring detail;for(wchar_t c:score_summary){if(c==L'\n')detail+=L'\r';if(c!=L'\r')detail+=c;}
  score_details=control(w,L"EDIT",detail.c_str(),WS_BORDER|WS_TABSTOP|WS_VSCROLL|ES_MULTILINE|ES_READONLY|ES_AUTOVSCROLL,24,314,612,202,101,small_font);
  control(w,L"BUTTON",L"Detailed report",BS_PUSHBUTTON|WS_TABSTOP,24,536,155,40,102);
  control(w,L"BUTTON",L"Copy results",BS_PUSHBUTTON|WS_TABSTOP,190,536,145,40,103);
  control(w,L"BUTTON",L"Results folder",BS_PUSHBUTTON|WS_TABSTOP,346,536,145,40,104);
  control(w,L"BUTTON",L"Close",BS_DEFPUSHBUTTON|WS_TABSTOP,502,536,134,40,105);
  auto p=output;p.replace_extension(L".html");EnableWindow(GetDlgItem(w,102),std::filesystem::exists(p));return 0;}
 case WM_PAINT:paint_results(w);return 0;
 case WM_COMMAND:switch(LOWORD(a)){
  case 102:open_report(w);return 0;
  case 103:copy_summary(w);return 0;
  case 104:ShellExecuteW(w,L"open",output.parent_path().c_str(),nullptr,base.c_str(),SW_SHOWNORMAL);return 0;
  case 105:case IDCANCEL:DestroyWindow(w);return 0;}break;
 case WM_CLOSE:DestroyWindow(w);return 0;
 case WM_DESTROY:score_window=nullptr;score_details=nullptr;return 0;
 case WM_KEYDOWN:if(a==VK_ESCAPE){DestroyWindow(w);return 0;}break;
 }return DefWindowProcW(w,m,a,b);
}
void show_score(HWND w,DWORD code){
 if(score_window)DestroyWindow(score_window);
 auto p=output;p.replace_extension(L".summary.txt");score_summary=read_text(p);if(score_summary.empty())score_summary=L"No completed samples were saved.\n";
 if(timed_out)score_summary=L"Renderer stopped responding for 90 seconds.\nLast stage: "+last_stage+L"\n\n"+score_summary;
 else if(cancelled)score_summary=L"Benchmark cancelled.\n\n"+score_summary;
 else if(code!=0)score_summary=L"Benchmark did not finish (exit "+std::to_wstring(code)+L").\n\n"+score_summary;
 bool complete=code==0&&summary_field(score_summary,L"Status")==L"Complete";
 score_state=complete?(summary_field(score_summary,L"Run mode")==L"Diagnostic"?L"Completed — diagnostic run":L"Benchmark completed"):L"Incomplete — partial measurements";
 const wchar_t* keys[]={L"Overall score",L"GPU score",L"CPU score",L"Feature score"};
 for(int i=0;i<4;++i)score_values[i]=complete?summary_field(score_summary,keys[i]):L"N/A";
 // Win32-owned results window, independent of browser/HTML association.
 RECT r{0,0,660,597};AdjustWindowRect(&r,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,FALSE);
 RECT work{};SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
 int width=r.right-r.left,height=r.bottom-r.top;
 score_window=CreateWindowExW(WS_EX_DLGMODALFRAME,L"CEBenchmarkScore",L"CE Benchmark | Score",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU,
  std::max(int(work.left),int(work.left+(work.right-work.left-width)/2)),std::max(int(work.top),int(work.top+(work.bottom-work.top-height)/2)),width,height,w,nullptr,GetModuleHandleW(nullptr),nullptr);
 if(score_window){ShowWindow(score_window,SW_SHOW);UpdateWindow(score_window);SetForegroundWindow(score_window);SetFocus(GetDlgItem(score_window,105));}
 else MessageBoxW(w,score_summary.c_str(),L"CE Benchmark | Results (window creation failed)",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
}

void run(HWND wnd){
 if(process){cancelled=true;TerminateProcess(process,2);return;}
 if(score_window)DestroyWindow(score_window);
 const wchar_t* apis[]={L"dx7",L"dx8",L"dx9",L"dx10",L"dx11",L"dx12",L"gl",L"vulkan"};const wchar_t* ps[]={L"low",L"medium",L"high"};const wchar_t* sizes[]={L"1280x720",L"1920x1080",L"2560x1440",L"3840x2160",L"1024x768",L"1600x900"};const wchar_t* modes[]={L"all",L"gpu",L"cpu",L"outpost",L"squares"};
 int a=sel(api),p=sel(preset),r=sel(res),t=sel(test),d=sel(display);if(a<0||p<0||r<0||t<0||d<0)return;
 const auto exe=(a<=1&&t!=2)?base/L"legacy"/L"CEBenchmark-Legacy.exe":base/L"CEBenchmark.exe";if(!std::filesystem::is_regular_file(exe)){MessageBoxW(wnd,L"The selected benchmark executable is missing. Extract the complete package.",L"Cannot launch",MB_ICONERROR);return;}
 if(t!=2&&(!std::filesystem::exists(base/L"assets"/L"models.cebm")||(a>=5&&(!std::filesystem::exists(base/L"CEBenchmark-Godot.exe")||!std::filesystem::exists(base/L"CEBenchmark-Godot.pck"))))){MessageBoxW(wnd,L"The selected renderer's compiled engine assets are missing.",L"Cannot launch",MB_ICONERROR);return;}
 std::error_code ec;std::filesystem::create_directories(base/L"results",ec);if(ec){MessageBoxW(wnd,L"Cannot create results directory. Extract to a writable folder.",L"Cannot launch",MB_ICONERROR);return;}
 SYSTEMTIME time;GetLocalTime(&time);wchar_t name[110];swprintf(name,110,L"run-%04u%02u%02u-%02u%02u%02u-%03u.json",time.wYear,time.wMonth,time.wDay,time.wHour,time.wMinute,time.wSecond,time.wMilliseconds);
 output=base/L"results"/name;logpath=output;logpath.replace_extension(L".log");progresspath=output;progresspath.replace_extension(L".progress");last_progress=GetTickCount64();progress_time={};last_stage=L"Starting process";timed_out=false;cancelled=false;
 auto environment=value(label);if(environment.empty())environment=L"Unspecified";
 // Keep paths relative to the writable package directory; user label is carefully quoted.
 std::wstring cmd=quote(exe.wstring())+L" --api "+apis[a]+L" --preset "+ps[p]+L" --resolution "+sizes[r]+L" --test "+modes[t]+L" --label "+quote(environment)+L" --output "+quote((std::filesystem::path(L"results")/name).wstring());
 if(d==1)cmd+=L" --fullscreen";
 if(SendMessageW(vsync,BM_GETCHECK,0,0)==BST_CHECKED)cmd+=L" --vsync";
 SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
 HANDLE out=CreateFileW(logpath.c_str(),GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
 HANDLE in=CreateFileW(L"NUL",GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
 if(out==INVALID_HANDLE_VALUE||in==INVALID_HANDLE_VALUE){if(out!=INVALID_HANDLE_VALUE)CloseHandle(out);if(in!=INVALID_HANDLE_VALUE)CloseHandle(in);MessageBoxW(wnd,L"Cannot create log file.",L"Cannot launch",MB_ICONERROR);return;}
 STARTUPINFOW si{};si.cb=sizeof(si);si.dwFlags=STARTF_USESTDHANDLES;si.hStdInput=in;si.hStdOutput=out;si.hStdError=out;PROCESS_INFORMATION pi{};
 BOOL launched=CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,base.c_str(),&si,&pi);CloseHandle(out);CloseHandle(in);
 if(!launched){
  MessageBoxW(wnd,L"Could not start the benchmark executable.",L"Cannot launch",MB_ICONERROR);return;
 }
 CloseHandle(pi.hThread);process=pi.hProcess;set(start,L"Cancel run");EnableWindow(report,FALSE);EnableWindow(logs,TRUE);set(status,L"Running benchmark... switch to the render window. Esc cancels.");SetTimer(wnd,1,350,nullptr);
}
LRESULT CALLBACK proc(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_CREATE:{
  font=CreateFontW(-19,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  big=CreateFontW(-32,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  score_font=CreateFontW(-38,0,0,0,FW_SEMIBOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  small_font=CreateFontW(-16,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
  control(w,L"STATIC",L"City Evolution Benchmark",0,24,18,520,45,0,big);
  control(w,L"STATIC",L"0.6.1 RENDERING UPDATE  •  CE Native / Godot",0,26,65,520,30);
  control(w,L"STATIC",L"Graphics API",0,28,115,220,27);
  api=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,28,144,244,280,1);fill(api,std::array{L"DirectX 7 (fixed function)",L"DirectX 8 (fixed function)",L"DirectX 9 (SM 3.0)",L"DirectX 10 (SM 4.0)",L"DirectX 11 (SM 5.0)",L"DirectX 12 (Godot)",L"OpenGL (Godot)",L"Vulkan (Godot)"},4);
  control(w,L"STATIC",L"Quality preset",0,300,115,220,27);
  preset=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,300,144,244,140,2);fill(preset,std::array{L"Low",L"Medium",L"High"},1);
  control(w,L"STATIC",L"Resolution",0,28,197,220,27);
  res=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,28,226,244,210,3);fill(res,std::array{L"1280 × 720",L"1920 × 1080",L"2560 × 1440",L"3840 × 2160",L"1024 × 768",L"1600 × 900"},1);
  control(w,L"STATIC",L"Test suite",0,300,197,220,27);
  test=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP,300,226,244,240,4);fill(test,std::array{L"CPU + GPU (full suite)",L"GPU only",L"CPU only",L"Aurora Station only",L"Floating Cubes only"},0);
  control(w,L"STATIC",L"Display mode",0,28,277,220,27);
  display=control(w,L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_TABSTOP|WS_VSCROLL,28,307,244,150,7);fill(display,std::array{L"Windowed",L"Fullscreen"},1);
  control(w,L"STATIC",L"Environment label",0,300,277,244,27);
  label=control(w,L"EDIT",L"Windows",WS_BORDER|WS_TABSTOP|ES_AUTOHSCROLL,300,307,244,33,5);SendMessageW(label,EM_SETLIMITTEXT,128,0);
  vsync=control(w,L"BUTTON",L"VSync (diagnostic; not scored)",BS_AUTOCHECKBOX|WS_TABSTOP,28,359,516,31,6);
  start=control(w,L"BUTTON",L"Run benchmark",BS_DEFPUSHBUTTON|WS_TABSTOP,28,411,170,46,10);
  report=control(w,L"BUTTON",L"Open results",BS_PUSHBUTTON|WS_TABSTOP,207,411,164,46,11);EnableWindow(report,FALSE);logs=control(w,L"BUTTON",L"Open log",BS_PUSHBUTTON|WS_TABSTOP,380,411,164,46,12);EnableWindow(logs,FALSE);
  status=control(w,L"STATIC",L"Ready. The renderer is checked before any measured frames.",SS_LEFT,28,480,516,76);
  return 0;}
 case WM_COMMAND:
  if(LOWORD(a)==10&&HIWORD(a)==BN_CLICKED){run(w);return 0;}
  if(LOWORD(a)==12&&HIWORD(a)==BN_CLICKED){if(std::filesystem::exists(logpath))ShellExecuteW(w,L"open",logpath.c_str(),nullptr,base.c_str(),SW_SHOWNORMAL);return 0;}
  if(LOWORD(a)==11&&HIWORD(a)==BN_CLICKED){show_score(w,last_exit);return 0;}break;
 case WM_TIMER:
  if(process){
   if(WaitForSingleObject(process,0)==WAIT_OBJECT_0){
    DWORD code=1;GetExitCodeProcess(process,&code);last_exit=code;CloseHandle(process);process=nullptr;KillTimer(w,1);
    set(start,L"Run benchmark");auto p=output;p.replace_extension(L".html");bool exists=std::filesystem::exists(p);
    auto summary=output;summary.replace_extension(L".summary.txt");EnableWindow(report,exists||std::filesystem::exists(summary));set(status,code==0?L"Complete. Open results for scores, hardware load and frame pacing.":L"Run incomplete. Partial results and renderer log are available.");ShowWindow(w,SW_RESTORE);SetForegroundWindow(w);show_score(w,code);
   }else{
    std::error_code ec;auto stamp=std::filesystem::last_write_time(progresspath,ec);
    if(!ec&&stamp!=progress_time){progress_time=stamp;last_progress=GetTickCount64();last_stage=read_text(progresspath);set(status,(L"Running: "+last_stage+L"Esc or Cancel run to stop.").c_str());}
    if(GetTickCount64()-last_progress>90000&&!timed_out){timed_out=true;TerminateProcess(process,3);}
   }
  }return 0;
 case WM_CLOSE:if(process){MessageBoxW(w,L"Close the benchmark using Esc first.",L"Benchmark is running",MB_OK|MB_ICONINFORMATION);return 0;}DestroyWindow(w);return 0;
 case WM_DESTROY:if(score_window)DestroyWindow(score_window);if(process)CloseHandle(process);if(font)DeleteObject(font);if(big)DeleteObject(big);if(score_font)DeleteObject(score_font);if(small_font)DeleteObject(small_font);PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(w,m,a,b);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR command,int show){
 SetProcessDPIAware();wchar_t path[32768];DWORD n=GetModuleFileNameW(nullptr,path,32768);if(!n||n==32768)return 1;base=std::filesystem::path(path).parent_path();
 WNDCLASSW wc{};wc.lpfnWndProc=proc;wc.hInstance=instance;wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.hbrBackground=reinterpret_cast<HBRUSH>(COLOR_WINDOW+1);wc.lpszClassName=L"CEBenchmarkLauncher";if(!RegisterClassW(&wc))return 1;
 WNDCLASSW sc=wc;sc.lpfnWndProc=score_proc;sc.lpszClassName=L"CEBenchmarkScore";if(!RegisterClassW(&sc))return 1;
 RECT r{0,0,574,565};AdjustWindowRect(&r,WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,FALSE);
 HWND wnd=CreateWindowW(wc.lpszClassName,L"CE Benchmark | Configuration",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,instance,nullptr);if(!wnd)return 1;ShowWindow(wnd,show);UpdateWindow(wnd);
 // CI launches the actual results window with the deterministic GPU-suite fixture.
 if(std::wstring(command)==L"--score-window-test"){
  output=std::filesystem::current_path()/L"test-results"/L"suite.json";show_score(wnd,0);
  bool ok=score_window&&IsWindowVisible(score_window)&&score_values[1]==L"5000"&&score_details&&GetWindowTextLengthW(score_details)>20&&IsWindowEnabled(GetDlgItem(score_window,102));
  DestroyWindow(wnd);return ok?0:1;
 }
 MSG msg;while(GetMessageW(&msg,nullptr,0,0)>0){if(!(score_window&&IsDialogMessageW(score_window,&msg))&&!IsDialogMessageW(wnd,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}}return int(msg.wParam);
}

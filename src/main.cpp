#include <memory>
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Security.Cryptography.h>
#include <winrt/Windows.Security.Cryptography.Core.h>
#include <filesystem>
#include <fstream>
#include <thread>
#include <vector>
#include <atomic>
#include "core.h"
#include <objidl.h>
#include <gdiplus.h>
#include <dwmapi.h>
#include <wininet.h>
#include <windowsx.h>
#include "../imports/qr/qrcodegen.hpp"
#include <chrono>
#include <cmath>
#include <cwctype>
#include <iterator>

namespace fs=std::filesystem;
using namespace std;
using namespace winrt::Windows::Data::Json;
using namespace winrt::Windows::Security::Cryptography;
constexpr UINT Progress=WM_APP+1, Finish=WM_APP+2;
constexpr int caps[]={0,1,3,5,10,20,50,100};
HWND dlg;
vector<wstring> files;
wstring linkText;
atomic_bool stop;
thread worker;
ULONGLONG started,bytes;
bool busy;
struct Result {wstring link,message,expires;};
struct Handle {
    HANDLE h=nullptr;
    ~Handle(){reset();}
    void reset(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
    Handle()=default;
    Handle(const Handle&)=delete;
};
void check(bool ok,const wchar_t* msg){if(!ok)throw msg;}
int pct=0,days=1,limit=0,first=0;
bool dark=false;
wstring note;
#include "history.h"
void refresh(){InvalidateRect(dlg,nullptr,FALSE);}
void status(const wstring& s){note=s;refresh();}
void update(){
    linkText.clear();note.clear();first=0;bytes=0;
    for(auto& f:files){
        error_code ec;
        auto size=fs::file_size(f,ec);
        if(!ec)bytes+=size;
    }
    refresh();
}
wstring rejection(const wstring& f){
    if(auto ext=blockedExtension(f);!ext.empty())return L"storage.to 不支持 "+ext+L" 文件";
    if(!safePath(f))return L"路径含上传工具不支持的字符";
    auto a=GetFileAttributesW(f.c_str());
    if(a==INVALID_FILE_ATTRIBUTES||(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)))
        return L"不是可读的普通文件，不支持目录或链接";
    error_code ec;
    auto size=fs::file_size(f,ec);
    if(ec||!size||size>25000000000ULL)return L"文件不可读、为空或超过 25 GB";
    return {};
}
void add(vector<wstring> input){
    auto next=files;
    size_t length=200,rejected=0;
    for(auto& f:next)length+=f.size()+3;
    wstring details;
    for(auto& p:input){
        wstring problem,f;
        try{
            f=fs::absolute(p).lexically_normal().wstring();
            if(find(next.begin(),next.end(),f)!=next.end())continue;
            problem=rejection(f);
            if(problem.empty()&&length+f.size()+3>=32000)problem=L"选择文件的路径总长度已达上限";
        }catch(...){problem=L"无法读取文件路径";}
        if(problem.empty()){length+=f.size()+3;next.push_back(move(f));}
        else if(++rejected<=6){details+=L"\n"+fs::path(p).filename().wstring()+L"： "+problem;}
    }
    size_t added=next.size()-files.size();
    if(added){files.swap(next);update();}
    if(rejected){
        if(rejected>6)details+=L"\n另有 "+to_wstring(rejected-6)+L" 个文件未添加。";
        status(added||!files.empty()?L"已跳过 "+to_wstring(rejected)+L" 个文件；其余可继续分享。":L"没有可分享的文件。");
        auto summary=L"已添加 "+to_wstring(added)+L" 项，跳过 "+to_wstring(rejected)+L" 项。";
        MessageBoxW(dlg,(summary+details).c_str(),L"文件类型或路径提示",MB_ICONWARNING);
    }
}
void pick(){
    winrt::com_ptr<IFileOpenDialog> d;
    if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(d.put()))))return;
    d->SetOptions(FOS_ALLOWMULTISELECT|FOS_FORCEFILESYSTEM|FOS_FILEMUSTEXIST|FOS_DONTADDTORECENT|FOS_NODEREFERENCELINKS);
    if(FAILED(d->Show(dlg)))return;
    winrt::com_ptr<IShellItemArray> list;
    DWORD count=0;
    if(FAILED(d->GetResults(list.put()))||FAILED(list->GetCount(&count)))return;
    vector<wstring> paths;
    for(DWORD i=0;i<count;i++){
        winrt::com_ptr<IShellItem> item;
        PWSTR path=nullptr;
        if(FAILED(list->GetItemAt(i,item.put()))||FAILED(item->GetDisplayName(SIGDN_FILESYSPATH,&path)))return;
        paths.emplace_back(path);
        CoTaskMemFree(path);
    }
    add(paths);
}
bool copyLink(const wstring& value){
    if(value.empty()||!OpenClipboard(dlg))return false;
    auto size=(value.size()+1)*sizeof(wchar_t);
    auto mem=GlobalAlloc(GMEM_MOVEABLE,size);
    bool ok=false;
    if(mem){
        if(auto p=GlobalLock(mem)){
            memcpy(p,value.c_str(),size);
            GlobalUnlock(mem);
            ok=EmptyClipboard()&&SetClipboardData(CF_UNICODETEXT,mem);
        }
        if(!ok)GlobalFree(mem);
    }
    CloseClipboard();
    return ok;
}
NOTIFYICONDATAW icon{sizeof(NOTIFYICONDATAW)};
void notify(const wchar_t* msg){
    icon.hWnd=dlg;icon.uID=1;
    icon.uFlags=NIF_ICON|NIF_INFO;
    icon.hIcon=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
    icon.dwInfoFlags=NIIF_INFO;
    wcscpy_s(icon.szInfoTitle,L"QuickShareCN");
    wcscpy_s(icon.szInfo,msg);
    Shell_NotifyIconW(NIM_DELETE,&icon);
    Shell_NotifyIconW(NIM_ADD,&icon);
    SetTimer(dlg,1,15000,nullptr);
}
wstring parse(const string& output,bool group,DWORD code,wstring* expiry=nullptr){
    check(!code,L"上传失败，请检查网络或额度。部分文件可能已上传。");
    auto pos=output.rfind("\n{");
    auto json=JsonObject::Parse(winrt::to_hstring(output.substr(pos==string::npos?0:pos+1)));
    check(json.GetNamedBoolean(L"is_collection")==group&&
        (!json.HasKey(L"failed")||!json.GetNamedArray(L"failed").Size()),L"返回类型不符或有文件失败，未复制链接。");
    auto row=json.GetNamedObject(group?L"collection":L"file_info");
    wstring url(row.GetNamedString(L"url"));
    wstring expires(row.GetNamedString(L"expires_at"));
    check(validLink(url,group)&&!expires.empty(),L"返回地址或到期信息异常。");
    if(expiry)*expiry=move(expires);
    return url;
}
wstring cliPath(){
    wchar_t path[32768]{};
    GetModuleFileNameW(nullptr,path,32768);
    return (fs::path(path).parent_path()/L"storageto.exe").wstring();
}
void upload(int days,int cap){
    auto result=new Result;
    try{
        winrt::init_apartment();
        DWORD connection=0;
        auto exe=cliPath();
        Handle lock;
        lock.h=CreateFileW(exe.c_str(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,0,nullptr);
        check(lock.h!=INVALID_HANDLE_VALUE,L"请将官方 v0.5.0 storageto.exe 放在程序旁。");
        vector<uint8_t> data(5956096);
        DWORD got=0;
        check(GetFileSize(lock.h,nullptr)==data.size()&&ReadFile(lock.h,data.data(),(DWORD)data.size(),&got,nullptr)&&got==data.size(),L"CLI 文件大小异常。");
        auto hash=Core::HashAlgorithmProvider::OpenAlgorithm(L"SHA256").HashData(CryptographicBuffer::CreateFromByteArray(data));
        auto hex=CryptographicBuffer::EncodeToHexString(hash);
        check(!_wcsicmp(hex.c_str(),L"B197D32AA7D1ED1742CE61EA5159F9E98F7A7220D2F8872141B4786A979F59A3"),L"CLI 校验失败，已停止。");
        wstring cmd=L"\"storageto.exe\" upload --json --no-token --expire "+to_wstring(days)+L"d";
        if(cap)cmd+=L" --max-downloads "+to_wstring(cap);
        cmd+=L" --";
        for(auto& f:files){
            auto why=rejection(f);
            if(!why.empty()){result->message=fs::path(f).filename().wstring()+L"： "+why;PostMessageW(dlg,Finish,0,(LPARAM)result);return;}
            cmd+=L" \""+f+L"\"";
        }
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        Handle rd,wr,errRead,errWrite,nul,proc,th;
        check(CreatePipe(&rd.h,&wr.h,&sa,0)&&SetHandleInformation(rd.h,HANDLE_FLAG_INHERIT,0),L"无法创建输出管道。");
        check(CreatePipe(&errRead.h,&errWrite.h,&sa,0)&&SetHandleInformation(errRead.h,HANDLE_FLAG_INHERIT,0),L"无法创建上传错误管道。");
        nul.h=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags=STARTF_USESTDHANDLES;
        si.hStdOutput=wr.h;si.hStdError=errWrite.h;si.hStdInput=nul.h;
        PROCESS_INFORMATION pi{};
        check(!stop,L"已取消。");
        check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi),L"无法启动 CLI。");
        proc.h=pi.hProcess;th.h=pi.hThread;wr.reset();errWrite.reset();
        string out,line,errors;
        int last=-1;
        for(;;){
            if(stop){
                TerminateProcess(proc.h,1);
                WaitForSingleObject(proc.h,INFINITE);
                throw L"已停止本地上传。远端可能保留部分数据。";
            }
            DWORD errAvail=0;
            char errBuf[4096];
            if(PeekNamedPipe(errRead.h,nullptr,0,nullptr,&errAvail,nullptr)&&errAvail&&
                ReadFile(errRead.h,errBuf,min<DWORD>(errAvail,sizeof(errBuf)),&got,nullptr)){
                errors.append(errBuf,got);
                if(errors.size()>65536)errors.erase(0,32768);
            }
            DWORD avail=0;
            if(!PeekNamedPipe(rd.h,nullptr,0,nullptr,&avail,nullptr))break;
            if(!avail){WaitForSingleObject(proc.h,40);continue;}
            char buf[8192];
            if(!ReadFile(rd.h,buf,min<DWORD>(avail,sizeof(buf)),&got,nullptr)||!got)break;
            out.append(buf,got);
            if(out.size()>2097152)out.erase(0,1048576);
            for(DWORD i=0;i<got;i++){
                if(buf[i]=='\r'||buf[i]=='\n')line.clear();
                else if(line.size()<512)line+=buf[i];
                if(buf[i]==')'||buf[i]=='s'){
                    int p=percent(line);
                    if(p>=0&&p!=last){PostMessageW(dlg,Progress,p,0);last=p;}
                }
            }
        }
        WaitForSingleObject(proc.h,INFINITE);
        DWORD code=1;GetExitCodeProcess(proc.h,&code);
        for(DWORD pending=0;PeekNamedPipe(errRead.h,nullptr,0,nullptr,&pending,nullptr)&&pending;){
            char buf[4096];if(!ReadFile(errRead.h,buf,min<DWORD>(pending,sizeof(buf)),&got,nullptr)||!got)break;
            errors.append(buf,got); if(errors.size()>65536)errors.erase(0,32768);
        }
        if(code&&(serverRejectsType(errors)||serverRejectsType(out)))
            throw L"storage.to 拒绝了不支持的文件类型。请移除该文件再试。";
        if(code&&!InternetGetConnectedState(&connection,0))
            throw L"网络连接已中断，远端状态未知。请检查连接。";
        result->link=parse(out,files.size()>1,code,&result->expires);
    }catch(const wchar_t* msg){result->message=msg;}
    catch(...){result->message=L"未能确认上传结果，请勿盲目重传。";}
    PostMessageW(dlg,Finish,0,(LPARAM)result);
}
#include "view.h"
INT_PTR CALLBACK dialog(HWND h,UINT msg,WPARAM w,LPARAM l){
    using namespace ui;
    static int pressed=0;
    switch(msg){
    case WM_INITDIALOG:{
        dlg=h;SetWindowTextW(h,L"QuickShareCN");
        auto iconHandle=LoadIconW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1));
        SendMessageW(h,WM_SETICON,ICON_BIG,(LPARAM)iconHandle);
        SendMessageW(h,WM_SETICON,ICON_SMALL,(LPARAM)iconHandle);
        int corner=2;DwmSetWindowAttribute(h,DWMWA_WINDOW_CORNER_PREFERENCE,&corner,sizeof(corner));
        theme();resize(GetDpiForWindow(h));DragAcceptFiles(h,TRUE);
        int n=0;auto args=CommandLineToArgvW(GetCommandLineW(),&n);
        if(args&&n>1&&wstring(args[1])!=L"--self-test")add(vector<wstring>(args+1,args+n));
        LocalFree(args);return TRUE;
    }
    case WM_DPICHANGED:resize(HIWORD(w),(RECT*)l);return TRUE;
    case WM_SIZE:if(w!=SIZE_MINIMIZED){hover=0;focusId=0;targets.clear();metrics();refresh();}return TRUE;
    case WM_NCCALCSIZE:SetWindowLongPtrW(h,DWLP_MSGRESULT,0);return TRUE;
    case WM_GETMINMAXINFO:limits(h,*reinterpret_cast<MINMAXINFO*>(l));return TRUE;
    case WM_NCHITTEST:
        SetWindowLongPtrW(h,DWLP_MSGRESULT,resizeHit(h,GET_X_LPARAM(l),GET_Y_LPARAM(l)));
        return TRUE;
    case WM_SETTINGCHANGE:case WM_THEMECHANGED:theme();return TRUE;
    case WM_ERASEBKGND:return TRUE;
    case WM_PAINT:{
        PAINTSTRUCT ps;auto dc=BeginPaint(h,&ps);render(dc);EndPaint(h,&ps);return TRUE;
    }
    case WM_MOUSEWHEEL:scroll(GET_WHEEL_DELTA_WPARAM(w)>0?-1:1);return TRUE;
    case WM_MOUSEMOVE:{
        int id=hit(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(id)SetCursor(LoadCursorW(nullptr,IDC_HAND));
        if(hover!=id){hover=id;refresh();}
        TRACKMOUSEEVENT t{sizeof(t),TME_LEAVE,h,0};TrackMouseEvent(&t);return TRUE;
    }
    case WM_MOUSELEAVE:hover=0;refresh();return TRUE;
    case WM_LBUTTONDOWN:{
        int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);
        pressed=hit(x,y);focusId=0;
        if(!pressed&&y<px(42))SendMessageW(h,WM_NCLBUTTONDOWN,HTCAPTION,GetMessagePos());
        else SetCapture(h);
        return TRUE;
    }
    case WM_LBUTTONUP:{
        int id=pressed;pressed=0;ReleaseCapture();
        if(id&&id==hit(GET_X_LPARAM(l),GET_Y_LPARAM(l)))act(id);
        return TRUE;
    }
    case WM_CAPTURECHANGED:pressed=0;return TRUE;
    case WM_DROPFILES:{
        HDROP drop=(HDROP)w;vector<wstring> paths;
        UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
        for(UINT i=0;i<n;i++){
            wchar_t path[32768];
            if(DragQueryFileW(drop,i,path,32768))paths.emplace_back(path);
        }
        DragFinish(drop);
        if(!busy&&!history::panel&&linkText.empty())add(paths);
        return TRUE;
    }
    case WM_KEYDOWN:
        if(w==VK_UP||w==VK_DOWN){scroll(w==VK_UP?-1:1);return TRUE;}
        if(w=='H'&&GetKeyState(VK_CONTROL)<0&&!busy){toggleHistory();return TRUE;}
        if(w=='O'&&GetKeyState(VK_CONTROL)<0&&!busy&&!history::panel&&linkText.empty()){pick();return TRUE;}
        if(w=='C'&&GetKeyState(VK_CONTROL)<0&&!history::panel&&!linkText.empty()){copied();return TRUE;}
        if(w==VK_TAB&&!targets.empty()){
            int n=int(targets.size()),i=0;
            while(i<n&&targets[i].id!=focusId)i++;
            const bool back=GetKeyState(VK_SHIFT)<0;
            focusId=targets[i==n?(back?n-1:0):(i+n+(back?-1:1))%n].id;refresh();return TRUE;
        }
        if(w==VK_SPACE||w==VK_RETURN){
            for(auto a:targets)if(a.id==focusId){act(focusId);break;}
            return TRUE;
        }
        if(w==VK_ESCAPE){if(history::panel)toggleHistory();else SendMessageW(h,WM_CLOSE,0,0);return TRUE;}
        break;
    case Progress:pct=int(w);refresh();return TRUE;
    case Finish:{
        worker.join();busy=false;focusId=0;
        unique_ptr<Result> result((Result*)l);
        linkText=result->link;
        if(linkText.empty()){status(result->message);notify(L"上传未完成，请查看窗口。");}
        else{
            bool saved=history::record(linkText,result->expires,static_cast<int>(files.size()));
            copied();notify(note.c_str());
            if(!saved)status(note+L"；本次未保存历史。");
        }
        return TRUE;
    }
    case WM_TIMER:KillTimer(h,1);Shell_NotifyIconW(NIM_DELETE,&icon);return TRUE;
    case WM_CLOSE:
        if(busy){
            if(MessageBoxW(h,L"停止本地上传？已上传的部分可能保留在远端。",L"QuickShareCN",MB_YESNO|MB_DEFBUTTON2)==IDYES){stop=true;refresh();}
        }else{Shell_NotifyIconW(NIM_DELETE,&icon);DestroyWindow(h);}
        return TRUE;
    case WM_DESTROY:PostQuitMessage(0);return TRUE;
    }
    return FALSE;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR args,int){
    winrt::init_apartment(winrt::apartment_type::single_threaded);
    Gdiplus::GdiplusStartupInput input;ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok)return 12;
    struct Cleanup{ULONG_PTR t;~Cleanup(){Gdiplus::GdiplusShutdown(t);}} cleanup{token};
    if(wstring(args)==L"--self-test"){
        string one=R"(progress
{"is_collection":false,"file_info":{"url":"https://storage.to/test","expires_at":"2026-12-21T00:00:00Z"}})";
        string group=R"({"is_collection":true,"collection":{"url":"https://storage.to/c/test","expires_at":"2026-12-21T00:00:00Z"}})";
        if(parse(group,true,0)!=L"https://storage.to/c/test")return 4;
        try{parse(group.substr(0,group.size()-1)+R"(,"failed":[{}]})",true,0);return 5;}catch(...){}
        if(parse(one,false,0)!=L"https://storage.to/test")return 1;
        for(auto bad:{one+"x",string("{}"),string(R"({"is_collection":true,"failed":[{}]})")}){
            try{parse(bad,false,0);return 2;}catch(...){}
        }
        try{parse(one,false,1);return 3;}catch(...){}
        HWND testWindow=CreateDialogW(inst,MAKEINTRESOURCEW(100),nullptr,dialog);
        if(!testWindow||!SendMessageW(testWindow,WM_GETICON,ICON_BIG,0))return 13;
        RECT bounds{};GetClientRect(testWindow,&bounds);
        if(abs(bounds.right-ui::px(ui::W))>1||abs(bounds.bottom-ui::px(ui::H))>1)return 14;
        auto targetsFit=[]{
            for(auto t:ui::targets)
                if(t.x<0||t.y<0||t.x+t.w>ui::W||t.y+t.h>ui::H)return false;
            return true;
        };
        HDC dc=GetDC(testWindow);
        if(!dc)return 6;
        for(bool night:{false,true})for(float factor:{1.f,1.5f,2.f})for(bool compact:{false,true}){
            ui::scale=factor;ui::W=compact?ui::MinW:ui::DefaultW;ui::H=compact?ui::MinH:ui::DefaultH;
            dark=night;busy=false;history::panel=false;files.clear();update();
            ui::render(dc);if(ui::hit(ui::px(ui::W/2),ui::px(160))!=6||!targetsFit())return 7;
            files.assign(8,cliPath());update();ui::render(dc);
            if(ui::hit(ui::px(ui::W-110),ui::px(ui::footer()+20))!=10||!targetsFit())return 8;
            int visible=ui::fileRows(),controls=0;
            for(auto t:ui::targets)if(t.id>=100)++controls;
            if(visible!=(compact?2:4)||visible!=controls)return 16;
            ui::scroll(25);
            if(first!=int(files.size())-visible)return 17;
            ui::act(100+first);if(files.size()!=7)return 15;
            busy=true;pct=65;ui::render(dc);
            if(ui::hit(ui::px(ui::W-80),ui::px(ui::footer()+20))!=11||!targetsFit())return 9;
            busy=false;linkText=L"https://storage.to/c/test";ui::render(dc);
            if(ui::hit(ui::px(ui::W-80),ui::px(ui::footer()+20))!=13||!targetsFit())return 10;
            history::rows.assign(8,{L"https://storage.to/c/test",L"2034-06-01T05:00:00Z",history::now(),2});
            history::panel=true;history::offset=0;ui::render(dc);if(!targetsFit())return 18;
            ui::scroll(25);
            if(history::offset!=int(history::rows.size())-ui::historyRows())return 19;
        }
        {
            wchar_t tempPath[MAX_PATH]{},tempFile[MAX_PATH]{};
            if(!GetTempPathW(MAX_PATH,tempPath)||!GetTempFileNameW(tempPath,L"qsh",0,tempFile)||!DeleteFileW(tempFile))return 20;
            fs::path folder=tempFile;
            struct CleanHistoryFixture{
                fs::path path;
                ~CleanHistoryFixture(){DeleteFileW((path/L"history.bin").c_str());DeleteFileW((path/L"history.lock").c_str());RemoveDirectoryW(path.c_str());}
            } fixture{folder};
            try{
                history::Store test(folder);
                vector<history::Entry> sample{
                    {L"https://storage.to/test",L"2034-01-01T00:00:00Z",history::now(),1},
                    {L"https://storage.to/c/old",L"2025-01-01T00:00:00Z",history::now(),2}
                };
                test.write(sample);
                auto loaded=test.read();if(loaded.size()!=2||loaded[0].link!=sample[0].link)return 21;
                history::prune(loaded,*expiryTime(L"2026-01-01T00:00:00Z"));
                if(loaded.size()!=1||loaded[0].count!=1)return 22;
                ifstream protectedFile(folder/L"history.bin",ios::binary);
                string encrypted((istreambuf_iterator<char>(protectedFile)),{});
                if(encrypted.empty()||encrypted.find("https://storage.to/test")!=encrypted.npos)return 23;
                protectedFile.close();
                test.write({});if(!test.read().empty())return 24;
            }catch(...){return 25;}
        }
        ReleaseDC(testWindow,dc);
        DestroyWindow(testWindow);
        return 0;
    }
    HWND h=CreateDialogW(inst,MAKEINTRESOURCEW(100),nullptr,dialog);
    if(!h)return 11;
    ShowWindow(h,SW_SHOW);
    MSG msg{};
    while(GetMessageW(&msg,nullptr,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);}
    return 0;
}

#include <memory>
#define NOMINMAX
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
struct Result {wstring link,message;};
struct Handle {
    HANDLE h=nullptr;
    ~Handle(){reset();}
    void reset(){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=nullptr;}
    Handle()=default;
    Handle(const Handle&)=delete;
};
void check(bool ok,const wchar_t* msg){if(!ok)throw msg;}
void status(const wstring& s){SetDlgItemTextW(dlg,107,s.c_str());}
void controls(){
    for(int i:{101,102,104,105})EnableWindow(GetDlgItem(dlg,i),!busy);
    EnableWindow(GetDlgItem(dlg,110),busy&&!stop);
    EnableWindow(GetDlgItem(dlg,111),!busy&&!files.empty()&&linkText.empty());
    EnableWindow(GetDlgItem(dlg,109),!linkText.empty());
}
void update(){
    linkText.clear();
    SetDlgItemTextW(dlg,108,L"");
    SendDlgItemMessageW(dlg,106,PBM_SETPOS,0,0);
    SendDlgItemMessageW(dlg,103,LB_RESETCONTENT,0,0);
    bytes=0;
    for(auto& f:files){
        SendDlgItemMessageW(dlg,103,LB_ADDSTRING,0,(LPARAM)f.c_str());
        error_code ec;
        auto size=fs::file_size(f,ec);
        if(!ec)bytes+=size;
    }
    status(files.empty()?L"拖入文件或点击添加文件":to_wstring(files.size())+L" 个文件，共 "+to_wstring((bytes+1023)/1024)+L" KB");
    controls();
}
void validate(const wstring& f){
    check(allowed(f),L"包含禁止类型或通配符。路径含方括号时请先重命名。");
    auto a=GetFileAttributesW(f.c_str());
    check(a!=INVALID_FILE_ATTRIBUTES&&!(a&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)),L"只能分享可读取的普通文件，不支持目录或链接。");
    error_code ec;
    auto size=fs::file_size(f,ec);
    check(!ec&&size&&size<=25000000000ULL,L"文件不可读、为空或超过 25 GB。");
}
void add(vector<wstring> input){
    try{
        auto next=files;
        size_t len=200;
        for(auto& p:input){
            auto f=fs::absolute(p).lexically_normal().wstring();
            validate(f);
            if(find(next.begin(),next.end(),f)==next.end())next.push_back(f);
        }
        for(auto& f:next)len+=f.size()+3;
        check(len<32000,L"文件路径总长度过长，请分批分享。");
        files.swap(next);
        update();
    }catch(const wchar_t* m){MessageBoxW(dlg,m,L"本批未添加",MB_ICONWARNING);}
    catch(...){status(L"无法读取文件路径。");}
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
bool copyLink(){
    if(linkText.empty()||!OpenClipboard(dlg))return false;
    auto size=(linkText.size()+1)*sizeof(wchar_t);
    auto mem=GlobalAlloc(GMEM_MOVEABLE,size);
    bool ok=false;
    if(mem){
        if(auto p=GlobalLock(mem)){
            memcpy(p,linkText.c_str(),size);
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
    icon.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    icon.dwInfoFlags=NIIF_INFO;
    wcscpy_s(icon.szInfoTitle,L"QuickShareCN");
    wcscpy_s(icon.szInfo,msg);
    Shell_NotifyIconW(NIM_DELETE,&icon);
    Shell_NotifyIconW(NIM_ADD,&icon);
    SetTimer(dlg,1,15000,nullptr);
}
wstring parse(const string& output,bool group,DWORD code){
    check(!code,L"上传未完成，可能有部分文件已上传。请检查网络和额度。");
    auto pos=output.rfind("\n{");
    auto json=JsonObject::Parse(winrt::to_hstring(output.substr(pos==string::npos?0:pos+1)));
    check(json.GetNamedBoolean(L"is_collection")==group&&
        (!json.HasKey(L"failed")||!json.GetNamedArray(L"failed").Size()),L"返回类型不符或有文件失败，未复制链接。");
    auto row=json.GetNamedObject(group?L"collection":L"file_info");
    wstring url(row.GetNamedString(L"url"));
    check(validLink(url,group)&&!row.GetNamedString(L"expires_at").empty(),L"返回地址或到期信息异常。");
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
        for(auto& f:files){validate(f);cmd+=L" \""+f+L"\"";}
        SECURITY_ATTRIBUTES sa{sizeof(sa),nullptr,TRUE};
        Handle rd,wr,nul,proc,th;
        check(CreatePipe(&rd.h,&wr.h,&sa,0)&&SetHandleInformation(rd.h,HANDLE_FLAG_INHERIT,0),L"无法创建输出管道。");
        nul.h=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,nullptr);
        STARTUPINFOW si{sizeof(si)};
        si.dwFlags=STARTF_USESTDHANDLES;
        si.hStdOutput=wr.h;si.hStdError=si.hStdInput=nul.h;
        PROCESS_INFORMATION pi{};
        check(!stop,L"已取消。");
        check(CreateProcessW(exe.c_str(),cmd.data(),nullptr,nullptr,TRUE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi),L"无法启动 CLI。");
        proc.h=pi.hProcess;th.h=pi.hThread;wr.reset();
        string out,line;
        int last=-1;
        for(;;){
            if(stop){
                TerminateProcess(proc.h,1);
                WaitForSingleObject(proc.h,INFINITE);
                throw L"已停止本地上传。远端可能保留部分数据。";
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
        result->link=parse(out,files.size()>1,code);
    }catch(const wchar_t* msg){result->message=msg;}
    catch(...){result->message=L"未能确认上传结果，请勿盲目重传。";}
    PostMessageW(dlg,Finish,0,(LPARAM)result);
}
INT_PTR CALLBACK dialog(HWND h,UINT msg,WPARAM w,LPARAM l){
    switch(msg){
    case WM_INITDIALOG:{
        dlg=h;
        DragAcceptFiles(h,TRUE);
        SendDlgItemMessageW(h,103,LB_SETHORIZONTALEXTENT,3000,0);
        for(int i=1;i<=7;i++)SendDlgItemMessageW(h,104,CB_ADDSTRING,0,(LPARAM)(to_wstring(i)+L" 天").c_str());
        for(int c:caps)SendDlgItemMessageW(h,105,CB_ADDSTRING,0,(LPARAM)(c?(to_wstring(c)+L" 次").c_str():L"不限"));
        for(int i:{104,105})SendDlgItemMessageW(h,i,CB_SETCURSEL,0,0);
        update();
        int n=0;
        auto args=CommandLineToArgvW(GetCommandLineW(),&n);
        if(args){add(vector<wstring>(args+1,args+n));LocalFree(args);}
        return TRUE;
    }
    case WM_DROPFILES:{
        HDROP drop=(HDROP)w;
        vector<wstring> paths;
        UINT n=DragQueryFileW(drop,0xffffffff,nullptr,0);
        for(UINT i=0;i<n;i++){
            wchar_t path[32768];
            if(DragQueryFileW(drop,i,path,32768))paths.emplace_back(path);
        }
        DragFinish(drop);
        if(!busy)add(paths);
        return TRUE;
    }
    case WM_COMMAND:
        if(LOWORD(w)==IDCANCEL){SendMessageW(h,WM_CLOSE,0,0);return TRUE;}
        if(HIWORD(w)!=BN_CLICKED)return FALSE;
        if(LOWORD(w)==110&&busy){stop=true;controls();return TRUE;}
        if(busy)return FALSE;
        switch(LOWORD(w)){
        case 101:pick();break;
        case 102:files.clear();update();break;
        case 109:status(copyLink()?L"链接已复制":L"剪贴板忙，请手动复制。");break;
        case 111:{
            if(files.empty()||!linkText.empty())break;
            int days=1+(int)SendDlgItemMessageW(h,104,CB_GETCURSEL,0,0);
            int index=(int)SendDlgItemMessageW(h,105,CB_GETCURSEL,0,0);
            if(index<0||index>=8||days<1)break;
            busy=true;stop=false;controls();started=GetTickCount64();
            status(L"正在初始化上传…");
            SendDlgItemMessageW(h,106,PBM_SETPOS,0,0);
            try{worker=thread(upload,days,caps[index]);}
            catch(...){busy=false;controls();status(L"无法启动上传线程。");}
            break;
        }
        default:return FALSE;
        }
        return TRUE;
    case Progress:{
        SendDlgItemMessageW(h,106,PBM_SETPOS,w,0);
        wchar_t info[144];
        double elapsed=max(0.001,(GetTickCount64()-started)/1000.0);
        if(files.size()==1)swprintf_s(info,L"上传 %u%%    平均约 %.2f MB/s",(unsigned)w,bytes*w/100.0/elapsed/1000000);
        else swprintf_s(info,L"按文件数计算已上传 %u%%",(unsigned)w);
        status(w==100?L"正在确认分享链接…":info);
        return TRUE;
    }
    case Finish:{
        worker.join();busy=false;
        unique_ptr<Result> result((Result*)l);
        linkText=result->link;
        if(linkText.empty()){status(result->message);notify(L"上传未完成，请查看窗口。");}
        else{
            SetDlgItemTextW(h,108,linkText.c_str());
            SendDlgItemMessageW(h,106,PBM_SETPOS,100,0);
            auto message=copyLink()?L"分享成功，链接已复制。":L"分享成功，请手动复制链接。";
            status(message);notify(message);
        }
        controls();return TRUE;
    }
    case WM_TIMER:
        KillTimer(h,1);Shell_NotifyIconW(NIM_DELETE,&icon);return TRUE;
    case WM_CLOSE:
        if(busy){
            if(MessageBoxW(h,L"停止本地上传？已上传的部分可能保留在远端。",L"QuickShareCN",MB_YESNO|MB_DEFBUTTON2)==IDYES){stop=true;controls();}
        }else{Shell_NotifyIconW(NIM_DELETE,&icon);EndDialog(h,0);}
        return TRUE;
    }
    return FALSE;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE,PWSTR args,int){
    winrt::init_apartment(winrt::apartment_type::single_threaded);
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
        INITCOMMONCONTROLSEX testControls{sizeof(testControls),ICC_PROGRESS_CLASS};
        InitCommonControlsEx(&testControls);
        HWND window=CreateDialogW(inst,MAKEINTRESOURCEW(100),nullptr,
            [](HWND,UINT,WPARAM,LPARAM)->INT_PTR{return FALSE;});
        if(!window)return 6;
        for(int id=101;id<=111;id++)if(!GetDlgItem(window,id))return 7;
        DestroyWindow(window);
        return 0;
    }
    INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_PROGRESS_CLASS};
    InitCommonControlsEx(&ic);
    return DialogBoxW(inst,MAKEINTRESOURCEW(100),nullptr,dialog)==-1?1:0;
}

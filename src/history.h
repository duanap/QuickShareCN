#pragma once
#include <shlobj.h>
#include <wincrypt.h>

namespace history {
using namespace std::chrono;
struct Entry{std::wstring link,expires;sys_seconds added;int count;};
constexpr size_t maxEntries=100;
vector<Entry> rows;
bool panel=false;
int offset=0;
wstring notice;

sys_seconds now(){return floor<seconds>(system_clock::now());}
bool active(const Entry& row,sys_seconds at){
    auto expires=expiryTime(row.expires);
    return expires&&*expires>at;
}
fs::path folder(){
    PWSTR value=nullptr;
    if(FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData,0,nullptr,&value)))throw L"无法找到本地数据目录。";
    std::unique_ptr<wchar_t,decltype(&CoTaskMemFree)> path(value,CoTaskMemFree);
    return fs::path(path.get())/L"QuickShareCN";
}
struct Store {
    fs::path path;
    Handle lock;
    OVERLAPPED range{};
    explicit Store(const fs::path& dir):path(dir/L"history.bin"){
        fs::create_directories(dir);
        lock.h=CreateFileW((dir/L"history.lock").c_str(),GENERIC_READ|GENERIC_WRITE,
            FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        check(lock.h!=INVALID_HANDLE_VALUE&&LockFileEx(lock.h,LOCKFILE_EXCLUSIVE_LOCK|LOCKFILE_FAIL_IMMEDIATELY,0,1,0,&range),
            L"分享历史暂时被占用。");
    }
    ~Store(){if(lock.h&&lock.h!=INVALID_HANDLE_VALUE)UnlockFileEx(lock.h,0,1,0,&range);}
    vector<Entry> read(){
        error_code ec;
        bool exists=fs::exists(path,ec);
        check(!ec,L"无法读取本机分享历史。");
        if(!exists)return {};
        auto size=fs::file_size(path,ec);
        check(!ec&&size>0&&size<=262144,L"分享历史文件无效。");
        ifstream in(path,ios::binary);
        vector<BYTE> bytes(static_cast<size_t>(size));
        check(bool(in.read(reinterpret_cast<char*>(bytes.data()),bytes.size())),L"无法读取本机分享历史。");
        DATA_BLOB encrypted{static_cast<DWORD>(bytes.size()),bytes.data()}, plain{};
        check(CryptUnprotectData(&encrypted,nullptr,nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&plain),L"无法解密本机分享历史。");
        unique_ptr<void,decltype(&LocalFree)> owned(plain.pbData,LocalFree);
        auto content=winrt::to_hstring(string_view(reinterpret_cast<char*>(plain.pbData),plain.cbData));
        auto data=JsonArray::Parse(content);
        vector<Entry> out;
        for(auto value:data){
            if(out.size()>=maxEntries)break;
            auto item=value.GetObject();
            auto link=wstring(item.GetNamedString(L"link")),expiry=wstring(item.GetNamedString(L"expires"));
            auto count=item.GetNamedNumber(L"count"),added=item.GetNamedNumber(L"added");
            if(count<1||count>10000||floor(count)!=count||added<0||added>253402300799.||floor(added)!=added||
                !expiryTime(expiry)||!validLink(link,count>1))continue;
            out.push_back({move(link),move(expiry),sys_seconds(seconds(static_cast<int64_t>(added))),int(count)});
        }
        return out;
    }
    void write(const vector<Entry>& entries){
        if(entries.empty()){
            if(!DeleteFileW(path.c_str()))check(GetLastError()==ERROR_FILE_NOT_FOUND,L"无法清除分享历史。");
            return;
        }
        JsonArray data;
        for(const auto& row:entries){
            JsonObject item;
            item.SetNamedValue(L"link",JsonValue::CreateStringValue(winrt::hstring(row.link)));
            item.SetNamedValue(L"expires",JsonValue::CreateStringValue(winrt::hstring(row.expires)));
            item.SetNamedValue(L"count",JsonValue::CreateNumberValue(row.count));
            item.SetNamedValue(L"added",JsonValue::CreateNumberValue(double(row.added.time_since_epoch().count())));
            data.Append(item);
        }
        auto utf8=winrt::to_string(data.Stringify());
        DATA_BLOB plain{static_cast<DWORD>(utf8.size()),reinterpret_cast<BYTE*>(utf8.data())},encrypted{};
        check(CryptProtectData(&plain,L"QuickShareCN history",nullptr,nullptr,nullptr,CRYPTPROTECT_UI_FORBIDDEN,&encrypted),L"无法加密分享历史。");
        unique_ptr<void,decltype(&LocalFree)> owned(encrypted.pbData,LocalFree);
        auto temp=path;temp+=L".tmp";
        Handle output;
        output.h=CreateFileW(temp.c_str(),GENERIC_WRITE,0,nullptr,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
        if(output.h==INVALID_HANDLE_VALUE)throw L"无法写入本地分享历史。";
        DWORD written=0;
        bool ok=WriteFile(output.h,encrypted.pbData,encrypted.cbData,&written,nullptr)&&written==encrypted.cbData&&FlushFileBuffers(output.h);
        output.reset();
        if(ok)ok=MoveFileExW(temp.c_str(),path.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH);
        if(!ok)DeleteFileW(temp.c_str());
        check(ok,L"无法更新本地分享历史。");
    }
};
void prune(vector<Entry>& entries,sys_seconds at){erase_if(entries,[at](const auto& row){return !active(row,at);});}
void load(){
    notice.clear();rows.clear();offset=0;
    try{
        Store s(folder());
        rows=s.read();
        auto size=rows.size();prune(rows,now());
        if(size!=rows.size())s.write(rows);
    }catch(...){notice=L"无法读取或更新本机历史。";}
}
bool record(const wstring& link,const wstring& expires,int count){
    try{
        Entry row{link,expires,now(),count};
        if(!active(row,row.added))return false;
        Store s(folder());
        auto entries=s.read();prune(entries,row.added);
        erase_if(entries,[&](const auto& old){return old.link==link;});
        entries.insert(entries.begin(),move(row));
        if(entries.size()>maxEntries)entries.resize(maxEntries);
        s.write(entries);
        return true;
    }catch(...){return false;}
}
void clear(){
    if(MessageBoxW(dlg,L"只移除此电脑保存的历史，不会删除线上文件。确定清除？",L"清空分享历史",
        MB_OKCANCEL|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDOK)return;
    try{
        Store s(folder());s.write({});
        rows.clear();offset=0;notice=L"本机历史已清空。";
    }catch(...){notice=L"无法清空本机历史，请稍后重试。";}
}
wstring dateLabel(sys_seconds time){
    constexpr int64_t epoch=11644473600LL;
    ULARGE_INTEGER stamp{};stamp.QuadPart=(time.time_since_epoch().count()+epoch)*10000000ULL;
    FILETIME utc{stamp.LowPart,stamp.HighPart};
    SYSTEMTIME z{},local{};
    if(!FileTimeToSystemTime(&utc,&z)||!SystemTimeToTzSpecificLocalTime(nullptr,&z,&local))return {};
    wchar_t s[32]{};
    swprintf_s(s,L"%04u-%02u-%02u %02u:%02u",local.wYear,local.wMonth,local.wDay,local.wHour,local.wMinute);
    return s;
}
}

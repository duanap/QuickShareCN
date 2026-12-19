#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cwctype>
#include <optional>
#include <string>
#include <string_view>

inline std::wstring blockedExtension(std::wstring_view path){
    auto name=path.substr(path.find_last_of(L"/\\")+1);
    if(auto end=name.find_last_not_of(L" .");end!=name.npos)name=name.substr(0,end+1);
    auto i=name.rfind(L'.');
    if(i==name.npos)return {};
    std::wstring ext(name.substr(i));
    for(auto& c:ext)c=std::towlower(c);
    for(auto e:{L".exe",L".scr",L".com",L".pif",L".apk",L".ipa"})if(ext==e)return ext;
    return {};
}
inline bool safePath(std::wstring_view p){
    // The upstream CLI interprets glob characters even for quoted arguments.
    return p.find_first_of(L"[]*?\"")==p.npos && p.find(L':',2)==p.npos;
}
inline bool allowed(std::wstring_view p){return safePath(p)&&blockedExtension(p).empty();}
inline bool serverRejectsType(std::string_view log){
    return log.find("files can't be shared on storage.to")!=log.npos;
}
inline bool validLink(const std::wstring& s,bool group){
    std::wstring base=group?L"https://storage.to/c/":L"https://storage.to/";
    return s.starts_with(base)&&s.size()>base.size()&&s.size()<512&&
      s.find_first_not_of(L"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",base.size())==s.npos;
}
inline int percent(const std::string& line){
    unsigned done=0,total=0;
    if(std::sscanf(line.c_str()," Uploaded %u/%u files",&done,&total)==2&&total&&done<=total)
        return int(100.0*done/total);
    auto pos=line.rfind('(');
    double d;int n=0;
    if(pos!=line.npos&&std::sscanf(line.c_str()+pos,"(%lf%%)%n",&d,&n)==1&&n&&d>=0&&d<=100)return int(d);
    return -1;
}
inline std::optional<std::chrono::sys_seconds> expiryTime(std::wstring_view s){
    using namespace std::chrono;
    if(s.size()<20||s.size()>45||s[4]!=L'-'||s[7]!=L'-'||s[10]!=L'T'||s[13]!=L':'||s[16]!=L':')return {};
    auto number=[&](size_t i,size_t n){
        int value=0;
        for(;n;--n,++i){if(s[i]<L'0'||s[i]>L'9')return -1;value=value*10+int(s[i]-L'0');}
        return value;
    };
    int y=number(0,4),m=number(5,2),d=number(8,2),h=number(11,2),min=number(14,2),sec=number(17,2);
    if(y<1970||m<1||m>12||d<1||d>31||h<0||h>23||min<0||min>59||sec<0||sec>59)return {};
    year_month_day date{year(y),month(unsigned(m)),day(unsigned(d))};
    if(!date.ok())return {};
    size_t z=19;
    if(s[z]==L'.'){
        size_t start=++z;
        while(z<s.size()&&s[z]>=L'0'&&s[z]<=L'9')++z;
        if(z==start||z-start>9)return {};
    }
    int offset=0;
    if(z+1!=s.size()||s[z]!=L'Z'){
        if(z+6!=s.size()||(s[z]!=L'+'&&s[z]!=L'-')||s[z+3]!=L':')return {};
        int zh=number(z+1,2),zm=number(z+4,2);
        if(zh<0||zh>23||zm<0||zm>59)return {};
        offset=(zh*60+zm)*(s[z]==L'+'?1:-1);
    }
    return sys_days(date)+hours(h)+minutes(min)+seconds(sec)-minutes(offset);
}


inline constexpr std::wstring_view blockedExtensionsText=L".exe、.scr、.com、.pif、.apk、.ipa";

enum class TransferPhase { Preparing, Transferring, Confirming };
struct TransferMeter{
    explicit TransferMeter(unsigned count):expected(count){}
    unsigned expected;
    unsigned sent=0;
    int confirmedInput=-1;
    int pct=0;
    TransferPhase phase=TransferPhase::Preparing;
    std::string line;
    bool finishLine(){
        unsigned done=0,total=0;int end=0;
        auto oldPhase=phase;auto oldSent=sent;auto oldPct=pct;
        if(expected>1){
            if(std::sscanf(line.c_str(),"Uploading %u files (6 concurrent)...%n",&total,&end)==1&&end&&total==expected)
                phase=std::max(phase,TransferPhase::Transferring);
            else if(std::sscanf(line.c_str()," Uploaded %u/%u files%n",&done,&total,&end)==2&&end&&total==expected&&done<=total){
                sent=std::max(sent,done);
                phase=std::max(phase,TransferPhase::Transferring);
                pct=static_cast<int>(100ull*sent/expected);
            }else if(std::sscanf(line.c_str(),"Confirming %u files...%n",&done,&end)==1&&end&&done<=expected){
                confirmedInput=static_cast<int>(done);
                phase=TransferPhase::Confirming;
            }
        }else if(int p=percent(line);p>=0){
            pct=std::max(pct,p);
            phase=pct==100?TransferPhase::Confirming:TransferPhase::Transferring;
        }
        line.clear();
        return oldPhase!=phase||oldSent!=sent||oldPct!=pct;
    }
    template<class Report> void feed(std::string_view chunk,Report report){
        for(char ch:chunk){
            if(ch=='\r'||ch=='\n'){if(finishLine())report(*this);}
            else if(line.size()<700)line+=ch;
        }
    }
    bool batchComplete()const{return expected<=1||(sent==expected&&confirmedInput==static_cast<int>(expected));}
};
enum class FailurePhase { Unknown, CreateCollection, Initialize, NetworkTransfer, Confirm, Settings, Finalize, FileType };
inline FailurePhase reportFailure(std::string_view diagnostic,TransferPhase stage){
    if(serverRejectsType(diagnostic))return FailurePhase::FileType;
    auto says=[&](std::string_view needle){return diagnostic.find(needle)!=diagnostic.npos;};
    if(says("failed to create collection"))return FailurePhase::CreateCollection;
    if(says("failed to init batch")||says("failed to initialize upload"))return FailurePhase::Initialize;
    if(says("failed to confirm batch")||says("failed to confirm upload"))return FailurePhase::Confirm;
    if(says("failed to set collection expiry")||says("failed to set collection max-downloads")||says("failed to set max downloads"))return FailurePhase::Settings;
    if(says("failed to finalize collection"))return FailurePhase::Finalize;
    if(says("upload failed (HTTP ")||says("part upload timed out")||says("connection reset")||says("i/o timeout")){
        if(stage==TransferPhase::Transferring)return FailurePhase::NetworkTransfer;
    }
    return FailurePhase::Unknown;
}
inline int httpStatus(std::string_view diagnostic){
    auto at=diagnostic.find("HTTP ");
    if(at==diagnostic.npos||diagnostic.size()<at+8)return 0;
    auto num=diagnostic.substr(at+5,3);
    if(num.find_first_not_of("0123456789")!=num.npos)return 0;
    auto status=(num[0]-'0')*100+(num[1]-'0')*10+num[2]-'0';
    return status>=400&&status<=599?status:0;
}

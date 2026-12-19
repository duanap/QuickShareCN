#pragma once
#include <string>
#include <algorithm>
#include <cwctype>
#include <cstdio>
#include <cmath>
inline bool allowed(std::wstring p){
    // Go filepath.Glob interprets brackets even for quoted arguments.
    if(p.find_first_of(L"[]*?\"")!=p.npos || p.find(L':',2)!=p.npos) return false;
    auto i=p.rfind(L'.');
    if(i==p.npos)return true;
    p=p.substr(i);
    for(auto& c:p)c=std::towlower(c);
    for(auto e:{L".exe",L".scr",L".com",L".pif",L".apk",L".ipa"})if(p==e)return false;
    return true;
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
    double d;
    int n=0;
    if(pos!=line.npos&&std::sscanf(line.c_str()+pos,"(%lf%%)%n",&d,&n)==1&&n&&d>=0&&d<=100)return int(d);
    return -1;
}

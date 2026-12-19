#include "../src/core.h"
#include <cassert>
int main(){
 assert(allowed(L"C:\\中文 空格\\说明.txt"));
 assert(!allowed(L"a.ExE")&&!allowed(L"a[1].txt")&&!allowed(L"x.apk"));
 assert(validLink(L"https://storage.to/a_1",false));
 assert(validLink(L"https://storage.to/c/ABC-1",true));
 for(auto x:{L"https://storage.to/c/a",L"https://storage.to.evil/x",L"https://storage.to/a?x",L"https://storage.to/"})assert(!validLink(x,false));
 assert(percent("  Uploaded 2/4 files")==50);
 assert(percent("  1 MB / 10 MB (10.5%)  ")==10);
 assert(!allowed(L"C:\\data\\x.txt:stream"));
 assert(!validLink(L"https://storage.to/a#secret",false));
 assert(!validLink(L"https://storage.to/c/test?token=1",true));
 assert(percent("  1 MB / 10 MB (107.0%)")==-1);
 assert(percent(" Uploaded 0/0 files")==-1);
}


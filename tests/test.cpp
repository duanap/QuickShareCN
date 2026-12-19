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

 assert(blockedExtension(L"C:\\folder.apk\abc") .empty());
 assert(blockedExtension(L"C:\\folder\\abc.Exe") == L".exe");
 assert(blockedExtension(L"C:\\folder\\abc.scr. ") == L".scr");
 for(auto ext:{L".EXE",L".SCR",L".COM",L".PIF",L".APK",L".IPA"})
     assert(!allowed(std::wstring(L"C:\\folder\\fake")+ext));
 assert(allowed(L"document.program.txt")&&allowed(L"C:\\folder\\abc.unknown"));
 assert(serverRejectsType("error: .apk files can't be shared on storage.to"));
 assert(!serverRejectsType("connection reset"));
 auto time=expiryTime(L"2026-12-26T16:00:00Z");
 assert(time&&time==expiryTime(L"2026-12-27T00:00:00.000+08:00"));
 assert(expiryTime(L"2024-02-29T23:59:59.123456789Z"));
 for(auto wrong:{L"2025-02-29T10:00:00Z",L"2026-01-01T24:00:00Z",L"2026-01-01T00:00:00",L"2026-01-01T00:00:00.Z",L"2026-01-01T00:00:00+11:70"})
     assert(!expiryTime(wrong));

 TransferMeter batch(9);
 auto seen=[](const TransferMeter&){};
 batch.feed("Initializing 9 files...\r\nUploading 9 files (6 concur",seen);
 assert(batch.phase==TransferPhase::Preparing);
 batch.feed("rent)...\r\n  Uploaded 4/9 files\r",seen);
 assert(batch.phase==TransferPhase::Transferring&&batch.sent==4&&batch.pct==44);
 batch.feed("  Uploaded 2/9 files\r  Uploaded 5/8 files\r  Uploaded 9/9 files\r\n",seen);
 assert(batch.sent==9&&batch.pct==100&&!batch.batchComplete());
 batch.feed("Confirming 9 files...\r\n",seen);
 assert(batch.batchComplete()&&batch.phase==TransferPhase::Confirming);
 TransferMeter one(1);
 one.feed("  512 B / 1.0 KB (50.0%)\r",seen);
 assert(one.pct==50&&one.phase==TransferPhase::Transferring);
 assert(reportFailure("failed to init batch: quota (HTTP 429)",TransferPhase::Preparing)==FailurePhase::Initialize);
 assert(reportFailure("failed to set collection expiry",TransferPhase::Confirming)==FailurePhase::Settings);
 assert(reportFailure("failed to finalize collection",TransferPhase::Confirming)==FailurePhase::Finalize);
 assert(httpStatus("server error (HTTP 429)")==429&&httpStatus("HTTP 200")==0&&httpStatus("random string")==0);
}


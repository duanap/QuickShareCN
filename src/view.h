#pragma once
namespace ui {
using namespace Gdiplus;
using Ink=DWORD;
constexpr int MinW=480,MinH=500,DefaultW=560,DefaultH=650;
int W=DefaultW,H=DefaultH;
float scale=1;
int px(int n){return int(n*scale+.5f);}
constexpr int rowHeight=72,fileTop=110,historyTop=110,historyRowHeight=66;
int fileBottom(){return H-230;}
int footer(){return H-60;}
int optionsTop(){return H-176;}
int fileRows(){return max(1,(fileBottom()-fileTop-12)/rowHeight);}
int historyRows(){return max(1,(H-80-historyTop-12)/historyRowHeight);}
void metrics(){
    RECT client{};GetClientRect(dlg,&client);
    W=max(1,int(client.right/scale+.5f));H=max(1,int(client.bottom/scale+.5f));
    first=clamp(first,0,max(0,int(files.size())-fileRows()));
    history::offset=clamp(history::offset,0,max(0,int(history::rows.size())-historyRows()));
}
struct Target {int id,x,y,w,h;};
vector<Target> targets;
int hover=0,focusId=0;
int hit(int x,int y){
    for(auto& a:targets)if(x>=px(a.x)&&x<px(a.x+a.w)&&y>=px(a.y)&&y<px(a.y+a.h))return a.id;
    return 0;
}
wstring sizeText(ULONGLONG n){
    double value=double(n);int i=0;
    while(value>=1024&&i<4){value/=1024;i++;}
    wchar_t s[48];
    constexpr const wchar_t* units[]={L"B",L"KB",L"MB",L"GB",L"TB"};
    swprintf_s(s,value==floor(value)?L"%.0f %s":L"%.1f %s",value,units[i]);
    return s;
}
wstring summary(){return to_wstring(files.size())+L" 个文件 · "+sizeText(bytes);}
wstring cap(){return limit?to_wstring(caps[limit])+L" 次":L"不限";}
wstring expiry(){return to_wstring(days)+L" 天";}
void theme(){
    DWORD light=1,n=sizeof(light);
    RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"AppsUseLightTheme",RRF_RT_REG_DWORD,nullptr,&light,&n);
    dark=!light;refresh();
}
struct Canvas{
    Graphics g;
    Ink bg=dark?0xff202020:0xfff9fafc,fg=dark?0xfff5f5f5:0xff151618,
        dim=dark?0xffc5c5c5:0xff575a60,edge=dark?0xff555555:0xffcdd3db,
        accent=dark?0xff59f3cf:0xff007e80,field=dark?0xff2b2b2b:0xffffffff,
        on=dark?0xff101c1c:0xffffffff,muted=dark?0xff383838:0xffe3e5e9;
    Canvas(HDC dc):g(dc){
        g.ScaleTransform(scale,scale);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    void box(int x,int y,int w,int h,Ink color,Ink border=0,int r=6,bool dash=false){
        GraphicsPath p;int d=r*2;
        p.AddArc(x,y,d,d,180,90);p.AddArc(x+w-d,y,d,d,270,90);
        p.AddArc(x+w-d,y+h-d,d,d,0,90);p.AddArc(x,y+h-d,d,d,90,90);p.CloseFigure();
        if(color){SolidBrush b(color);g.FillPath(&b,&p);}
        if(border){Pen pen(border,1);if(dash)pen.SetDashStyle(DashStyleDash);g.DrawPath(&pen,&p);}
    }
    void line(int x,int y,int u,int v,Ink c,float width=1.5f){
        Pen pen(c,width);pen.SetLineCap(LineCapRound,LineCapRound,DashCapRound);g.DrawLine(&pen,x,y,u,v);
    }
    void label(wstring s,int x,int y,int w,int h,int sz,Ink color,bool bold=false,int align=0){
        Font font(L"Microsoft YaHei UI",float(sz),bold?FontStyleBold:FontStyleRegular,UnitPixel);
        StringFormat fmt;fmt.SetAlignment(StringAlignment(align));fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap);fmt.SetTrimming(StringTrimmingEllipsisCharacter);
        SolidBrush b(color);g.DrawString(s.c_str(),-1,&font,RectF(float(x),float(y),float(w),float(h)),&fmt,&b);
    }
    void target(int id,int x,int y,int w,int h){
        targets.push_back({id,x,y,w,h});
        if(focusId==id)box(x-2,y-2,w+4,h+4,0,accent);
    }
    void plane(int x,int y,Ink c){
        Point p[]={{x,y+8},{x+20,y},{x+15,y+19},{x+9,y+14},{x+6,y+18},{x+6,y+12},{x+16,y+4},{x+4,y+10}};
        SolidBrush b(c);g.FillPolygon(&b,p,8);
    }
    void button(int id,wstring s,int x,int y,int w,int h,bool primary=false,bool enabled=true){
        Ink c=enabled?(primary?on:fg):0xff96999e;
        box(x,y,w,h,!enabled?muted:primary?accent:hover==id?muted:field,enabled&&!primary?edge:0);
        if(primary&&id==10)plane(x+20,y+11,c);
        if(primary&&id==13)copySymbol(x+21,y+12,c);
        label(s,x+(primary?22:0),y,w-(primary?22:0),h,16,c,primary,1);
        if(enabled)target(id,x,y,w,h);
        if(primary&&enabled&&hover==id)box(x,y,w,h,0x18000000);
    }
    void copySymbol(int x,int y,Ink c){
        box(x+4,y,11,13,0,c,2);box(x,y+4,11,13,0,c,2);
    }
    void header(){
        SolidBrush b(dark?0xff282828:0xffeff3f7);g.FillRectangle(&b,0,0,W,42);
        plane(18,11,0xff00a4a4);label(L"QuickShareCN",52,0,176,42,17,fg);
        button(20,history::panel?L"返回":L"分享历史",W-249,8,96,26,false,!busy);
        for(int i=1;i<=3;i++){
            int x=W-147+(i-1)*47;
            if(hover==i)box(x,4,46,34,i==3?0xffc42b1c:muted);
            target(i,x,4,46,34);
        }
        static constexpr BYTE alpha[]={
#include "../resources/github.inc"
        };
        static_assert(sizeof(alpha)==4096);
        DWORD pixels[4096];
        for(int i=0;i<4096;i++)pixels[i]=(DWORD(alpha[i])<<24)|(fg&0xffffff);
        Bitmap mark(64,64,256,PixelFormat32bppARGB,(BYTE*)pixels);
        g.DrawImage(&mark,W-135,10,22,22);
        line(W-100,12,W-100,30,dim,1);line(W-83,21,W-71,21,fg);
        Ink x=hover==3?0xffffffff:fg;
        line(W-36,15,W-24,27,x);line(W-24,15,W-36,27,x);
    }
    void settings(){
        int col=(W-64)/2,top=optionsTop();
        for(int i=0;i<2;i++){
            int x=21+(col+22)*i;
            label(i?L"下载次数":L"有效期",x,top-35,col,32,16,fg);
            box(x,top,col,36,busy?muted:field,hover==7+i&&!busy?accent:edge);
            Ink c=busy?dim:fg;
            label(i?cap():expiry(),x+14,top,col-56,36,16,c);
            line(x+col-29,top+16,x+col-24,top+21,c);line(x+col-24,top+21,x+col-19,top+16,c);
            if(!busy)target(7+i,x,top,col,36);
        }
        label(note.empty()?(busy?L"ⓘ  上传完成后将自动复制链接。":L"ⓘ  上传至 storage.to，持有链接的人可下载。"):note,
              21,top+42,W-42,32,14,note.empty()?dim:dark?0xffffb59a:0xffab341a);
    }
    void fileRow(int index,int y,bool uploading){
        fs::path path(files[index]);
        SHFILEINFOW info{};
        if(SHGetFileInfoW(path.filename().c_str(),FILE_ATTRIBUTE_NORMAL,&info,sizeof(info),
            SHGFI_ICON|SHGFI_LARGEICON|SHGFI_USEFILEATTRIBUTES)){
            Bitmap image(info.hIcon);g.DrawImage(&image,41,y+16,38,38);DestroyIcon(info.hIcon);
        }
        label(path.filename().wstring(),95,y+5,W-(uploading?243:165),31,17,fg,true);
        error_code ec;auto len=fs::file_size(path,ec);
        wstring size=ec?L"不可用":sizeText(len);
        label((uploading?L"":size+L"   |   ")+path.parent_path().wstring(),95,y+35,W-161,26,14,dim);
        if(uploading)label(size,W-156,y,115,68,15,dim,false,2);
        else{
            target(100+index,W-69,y+14,36,38);
            label(L"×",W-69,y+14,36,38,22,hover==100+index?accent:dim,false,1);
        }
    }
    void scrollbar(int y,int h,int begin,int count,int visible){
        if(count<=visible)return;
        int thumb=min(h,max(24,h*visible/count));
        box(W-28,y+(h-thumb)*begin/(count-visible),3,thumb,dim,0,1);
    }
    void pending(){
        bool empty=files.empty();
        int h=fileBottom()-fileTop;
        label(empty?L"添加文件":L"待分享文件 ("+to_wstring(files.size())+L")",21,58,W-261,42,21,fg,true);
        button(4,empty?L"＋ 选择文件":L"＋ 添加文件",W-(empty?150:237),62,128,32);
        if(empty){
            int cx=W/2,y=fileTop+(h-159)/2;
            box(21,fileTop,W-42,h,dark?0xff1d2928:0xffeffafa,accent,10,true);
            target(6,21,fileTop,W-42,h);
            line(cx,y+15,cx,y+38,accent,3);line(cx-11,y+26,cx,y+15,accent,3);line(cx+11,y+26,cx,y+15,accent,3);
            line(cx-22,y+37,cx-22,y+49,accent,3);line(cx-22,y+49,cx+22,y+49,accent,3);line(cx+22,y+49,cx+22,y+37,accent,3);
            label(L"拖放文件到这里",21,y+58,W-42,35,21,accent,true,1);
            label(L"或点击选择文件，支持多选",21,y+95,W-42,27,16,dim,false,1);
            label(L"不支持："+wstring(blockedExtensionsText),21,y+126,W-42,22,13,dim,false,1);
        }else{
            button(5,L"清空",W-99,62,77,32);
            box(21,fileTop,W-42,h,bg,edge,9);
            int count=int(files.size()),visible=fileRows();
            for(int j=0;j<visible&&first+j<count;++j){
                int y=fileTop+6+j*rowHeight;
                if(j)line(33,y-2,W-35,y-2,edge,1);
                fileRow(first+j,y,false);
            }
            scrollbar(fileTop+6,h-12,first,count,visible);
            label(L"不支持："+wstring(blockedExtensionsText),21,fileBottom()+1,W-188,18,12,dim);
            if(count>visible)label(L"滚轮或 ↑ ↓ 查看更多",W-165,fileBottom()+1,144,18,12,dim,false,2);
        }
        settings();
        label(empty?L"未选择文件":summary(),21,footer(),W-213,41,16,dim);
        button(10,L"开始分享",W-177,footer(),156,41,true,!empty);
    }
    void uploading(){
        label(L"正在上传",21,58,W-225,42,21,fg,true);
        label(to_wstring(pct)+L"%",W-152,58,130,42,23,accent,true,2);
        box(21,110,W-42,151,bg,edge,9);
        bool one=files.size()==1;
        if(one)fileRow(0,120,true);
        else label(summary(),37,124,W-76,55,18,fg,true);
        int bar=W-74;
        box(37,198,bar,8,muted,0,4);
        if(pct)box(37,198,max(8,bar*pct/100),8,accent,0,4);
        bool moving=uploadPhase==TransferPhase::Transferring;
        bool confirming=uploadPhase==TransferPhase::Confirming;
        wstring transferred=one?sizeText(bytes*pct/100)+L" / "+sizeText(bytes)
            : L"已传输 "+to_wstring(sentFiles)+L" / "+to_wstring(files.size())+L" 项";
        label(transferred,37,213,W-220,32,14,dim);
        wstring speed;
        if(one&&moving&&pct&&pct<100){
            double seconds=max(.001,(GetTickCount64()-started)/1000.);
            speed=L"约 "+sizeText(ULONGLONG(bytes*pct/100./seconds))+L"/s";
        }else if(!one&&moving){
            if(!sentFiles||!transferStarted)speed=L"等待首个文件";
            else{
                double seconds=max(.25,(GetTickCount64()-transferStarted)/1000.);
                double rate=sentFiles/seconds;
                wchar_t value[48]{};
                if(rate<1)swprintf_s(value,L"平均 %.1f 项/分钟",rate*60);
                else swprintf_s(value,L"平均 %.1f 项/秒",rate);
                speed=value;
            }
        }
        label(speed,W-200,213,160,32,14,dim,false,2);
        settings();
        label(stop?L"正在停止…":confirming?(one?L"正在确认分享链接…":L"正在确认合集和分享设置…")
            :moving?L"正在传输文件…":one?L"正在准备上传…":L"正在创建合集…",21,footer(),W-187,41,16,dim);
        button(11,L"取消上传",W-132,footer(),111,41,false,!stop);
    }
    void success(){
        box(21,65,29,29,accent,0,14);
        line(28,79,34,85,on,2.5);line(34,85,44,74,on,2.5);
        label(L"分享成功",61,58,W-130,42,23,fg,true);
        label(summary(),21,122,W-213,37,19,fg,true);
        label(L"有效期",21,177,95,34,16,dim);label(expiry(),124,177,130,34,16,fg);
        label(L"下载次数",21,226,95,34,16,dim);label(cap(),124,226,130,34,16,fg);
        box(W-186,115,165,165,0xffffffff,edge,9);
        auto qr=makeQr(linkText);
        int n=qr.getSize(),unit=max(1,px(161)/(n+8));
        auto saved=g.Save();g.ResetTransform();g.SetSmoothingMode(SmoothingModeNone);
        SolidBrush ink(0xff000000);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(qr.getModule(x,y))
            g.FillRectangle(&ink,px(W-103)-unit*n/2+x*unit,px(198)-unit*n/2+y*unit,unit,unit);
        g.Restore(saved);
        int top=max(324,H-215);
        label(L"分享链接",21,top-35,W-42,32,16,fg);
        box(21,top,W-42,38,field,hover==12?accent:edge);
        label(linkText,34,top,W-104,38,16,fg);copySymbol(W-52,top+11,dim);
        target(12,21,top,W-42,38);
        label(note,21,top+44,W-42,34,15,accent);
        button(14,L"继续分享",21,footer(),111,41);
        button(15,L"保存二维码",(W-120)/2-10,footer(),120,41);
        button(13,L"复制链接",W-177,footer(),156,41,true);
    }
    void past(){
        label(L"分享历史",21,58,W-205,42,21,fg,true);
        button(21,L"清空历史",W-123,62,102,32,false,!history::rows.empty()||!history::notice.empty());
        int h=H-80-historyTop;
        box(21,historyTop,W-42,h,bg,edge,9);
        int count=int(history::rows.size()),visible=historyRows(),offset=history::offset;
        if(!count)label(L"没有可用的分享链接。",32,historyTop+(h-40)/2,W-64,40,17,dim,false,1);
        for(int j=0;j<visible&&j+offset<count;++j){
            int i=j+offset,y=historyTop+6+j*historyRowHeight;
            const auto& row=history::rows[i];
            bool ready=history::active(row,history::now());
            if(j)line(33,y-2,W-35,y-2,edge,1);
            label(row.link,38,y+1,W-219,32,15,ready?fg:dim);
            auto date=expiryTime(row.expires);
            auto state=ready&&date?L"到期 "+history::dateLabel(*date):L"已过期";
            label(history::dateLabel(row.added)+L" · "+to_wstring(row.count)+L" 项 · "+state,
                38,y+32,W-219,26,12,dim);
            button(-200-i,L"复制",W-166,y+14,60,34,false,ready);
            button(-400-i,L"打开",W-99,y+14,60,34,false,ready);
        }
        scrollbar(historyTop+6,h-12,offset,count,visible);
        label(history::notice.empty()?L"仅保存在本机；过期链接会自动移除。":history::notice,
            21,H-62,W-42,42,14,dim);
    }
    void paint(){
        targets.clear();g.Clear(bg);header();
        if(history::panel)past();else if(busy)uploading();else if(linkText.empty())pending();else success();
    }
};
void render(HDC dc){
    int w=px(W),h=px(H);
    HDC mem=CreateCompatibleDC(dc);
    HBITMAP bmp=mem?CreateCompatibleBitmap(dc,w,h):nullptr;
    if(!bmp){if(mem)DeleteDC(mem);Canvas(dc).paint();return;}
    auto old=SelectObject(mem,bmp);
    Canvas(mem).paint();BitBlt(dc,0,0,w,h,mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);
}
RECT workArea(HMONITOR mon){
    MONITORINFO mi{sizeof(mi)};
    if(GetMonitorInfoW(mon,&mi))return mi.rcWork;
    return {0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
}
float scaleFor(UINT dpi,RECT work){
    return min((dpi?dpi:96)/96.f,min((work.right-work.left)/float(MinW),(work.bottom-work.top)/float(MinH)));
}
void resize(UINT dpi,RECT* pos=nullptr){
    auto mon=pos?MonitorFromRect(pos,MONITOR_DEFAULTTONEAREST):MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST);
    RECT work=workArea(mon);
    scale=scaleFor(dpi,work);
    int w=clamp(pos?int(pos->right-pos->left):px(DefaultW),px(MinW),int(work.right-work.left));
    int h=clamp(pos?int(pos->bottom-pos->top):px(DefaultH),px(MinH),int(work.bottom-work.top));
    int x=pos?clamp(int(pos->left),int(work.left),int(work.right)-w):(work.left+work.right-w)/2;
    int y=pos?clamp(int(pos->top),int(work.top),int(work.bottom)-h):(work.top+work.bottom-h)/2;
    SetWindowPos(dlg,nullptr,x,y,w,h,SWP_NOZORDER|SWP_NOACTIVATE);
    metrics();refresh();
}
void limits(HWND hwnd,MINMAXINFO& info){
    auto work=workArea(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST));
    auto f=scaleFor(GetDpiForWindow(hwnd),work);
    info.ptMinTrackSize={LONG(MinW*f+.5f),LONG(MinH*f+.5f)};
}
int resizeHit(HWND hwnd,int x,int y){
    RECT r{};GetWindowRect(hwnd,&r);int e=px(6);
    bool left=x<r.left+e,right=x>=r.right-e,top=y<r.top+e,bottom=y>=r.bottom-e;
    if(top)return left?HTTOPLEFT:right?HTTOPRIGHT:HTTOP;
    if(bottom)return left?HTBOTTOMLEFT:right?HTBOTTOMRIGHT:HTBOTTOM;
    if(left)return HTLEFT;if(right)return HTRIGHT;
    return HTCLIENT;
}
void scroll(int d){
    if(history::panel){
        history::offset=clamp(history::offset+d,0,max(0,int(history::rows.size())-historyRows()));
    }else if(!busy&&linkText.empty()){
        first=clamp(first+d,0,max(0,int(files.size())-fileRows()));
    }
    focusId=0;refresh();
}
void toggleHistory(){
    if(busy)return;
    history::panel=!history::panel;focusId=0;hover=0;targets.clear();
    if(history::panel)history::load();
    refresh();
}
void menu(bool count){
    HMENU popup=CreatePopupMenu();
    for(int i=0;i<(count?8:7);i++){
        wstring val=count?(i?to_wstring(caps[i])+L" 次":L"不限"):to_wstring(i+1)+L" 天";
        AppendMenuW(popup,MF_STRING|((count?limit:days-1)==i?MF_CHECKED:0),i+1,val.c_str());
    }
    POINT pt{px(count?21+(W-64)/2+22:21),px(optionsTop()+36)};ClientToScreen(dlg,&pt);
    int choice=TrackPopupMenu(popup,TPM_RETURNCMD,pt.x,pt.y,0,dlg,nullptr);
    if(choice){if(count)limit=choice-1;else days=choice;}
    DestroyMenu(popup);refresh();
}
void copied(){status(copyLink(linkText)?L"✓  链接已复制到剪贴板":L"剪贴板忙，请再次点击复制链接。");}
void act(int id){
    if(id==1)ShellExecuteW(dlg,L"open",L"https://github.com/duanap/QuickShareCN",nullptr,nullptr,SW_SHOWNORMAL);
    if(id==2)ShowWindow(dlg,SW_MINIMIZE);
    if(id==3){SendMessageW(dlg,WM_CLOSE,0,0);return;}
    if(id==20){toggleHistory();return;}
    if(history::panel){
        if(id==21)history::clear();
        if(id<=-200){
            bool open=id<=-400;
            int index=(open?-400:-200)-id;
            if(index>=0&&index<int(history::rows.size())){
                const auto& row=history::rows[index];
                if(!history::active(row,history::now())){history::load();history::notice=L"此链接已过期。";}
                else if(open){
                    auto result=ShellExecuteW(dlg,L"open",row.link.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
                    if(reinterpret_cast<INT_PTR>(result)<=32)history::notice=L"无法打开链接。";
                }else history::notice=copyLink(row.link)?L"✓  已复制链接。":L"剪贴板忙，请再试一次。";
            }
        }
        focusId=0;refresh();return;
    }
    if(busy){if(id==11){stop=true;refresh();}return;}
    if(id==12||id==13){copied();return;}
    if(id==15){saveQr();return;}
    if(id==5||id==14){files.clear();update();return;}
    if(!linkText.empty())return;
    if(id==4||id==6)pick();
    if(id==7||id==8)menu(id==8);
    if(id>=100&&id-100<int(files.size())){files.erase(files.begin()+id-100);update();}
    if(id==10&&!files.empty()){
        busy=true;stop=false;pct=0;sentFiles=0;uploadPhase=TransferPhase::Preparing;transferStarted=0;
        started=GetTickCount64();status(L"");
        try{worker=thread(upload,days,caps[limit]);}
        catch(...){busy=false;status(L"无法启动上传线程。");}
    }
}
}

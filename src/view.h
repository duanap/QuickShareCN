#pragma once
namespace ui {
using namespace Gdiplus;
using Ink=DWORD;
constexpr int W=500,H=500;
float scale=1;
int px(int n){return int(n*scale+.5f);}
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
        plane(18,11,0xff00a4a4);label(L"QuickShareCN",52,0,210,42,17,fg);
        for(int i=1;i<=3;i++){
            int x=404+(i-2)*48;
            if(hover==i)box(x,0,48,42,i==3?0xffc42b1c:muted);
            target(i,x,2,48,38);
        }
        static constexpr BYTE alpha[]={
#include "../resources/github.inc"
        };
        static_assert(sizeof(alpha)==4096);
        DWORD pixels[4096];
        for(int i=0;i<4096;i++)pixels[i]=(DWORD(alpha[i])<<24)|(fg&0xffffff);
        Bitmap mark(64,64,256,PixelFormat32bppARGB,(BYTE*)pixels);
        g.DrawImage(&mark,369,10,22,22);
        line(405,12,405,30,dim,1);line(422,21,434,21,fg);
        Ink x=hover==3?0xffffffff:fg;
        line(470,15,482,27,x);line(482,15,470,27,x);
    }
    void settings(){
        for(int i=0;i<2;i++){
            int x=21+240*i;
            label(i?L"下载次数":L"有效期",x,288,216,32,16,fg);
            box(x,324,216,36,busy?muted:field,hover==7+i&&!busy?accent:edge);
            Ink c=busy?dim:fg;
            label(i?cap():expiry(),x+14,324,160,36,16,c);
            line(x+187,340,x+192,345,c);line(x+192,345,x+197,340,c);
            if(!busy)target(7+i,x,324,216,36);
        }
        label(note.empty()?(busy?L"ⓘ  上传完成后将自动复制链接。":L"ⓘ  上传至 storage.to，持有链接的人可下载。"):note,
              21,374,460,36,14,note.empty()?dim:dark?0xffffb59a:0xffab341a);
    }
    void fileRow(int index,int y,bool uploading){
        fs::path path(files[index]);
        SHFILEINFOW info{};
        if(SHGetFileInfoW(path.filename().c_str(),FILE_ATTRIBUTE_NORMAL,&info,sizeof(info),
            SHGFI_ICON|SHGFI_LARGEICON|SHGFI_USEFILEATTRIBUTES)){
            Bitmap image(info.hIcon);g.DrawImage(&image,41,y+16,38,38);DestroyIcon(info.hIcon);
        }
        label(path.filename().wstring(),95,y+5,uploading?244:310,31,17,fg,true);
        error_code ec;auto len=fs::file_size(path,ec);
        wstring size=ec?L"不可用":sizeText(len);
        label((uploading?L"":size+L"   |   ")+path.parent_path().wstring(),95,y+35,321,26,14,dim);
        if(uploading)label(size,344,y,115,68,15,dim,false,2);
        else{
            target(100+index,431,y+14,36,38);
            label(L"×",431,y+14,36,38,22,hover==100+index?accent:dim,false,1);
        }
    }
    void pending(){
        bool empty=files.empty();
        label(empty?L"添加文件":L"待分享文件 ("+to_wstring(files.size())+L")",21,58,235,42,21,fg,true);
        button(4,empty?L"＋ 选择文件":L"＋ 添加文件",empty?350:263,62,128,32);
        if(empty){
            box(21,110,458,158,dark?0xff1d2928:0xffeffafa,accent,10,true);
            target(6,21,110,458,158);
            line(250,134,250,157,accent,3);line(239,145,250,134,accent,3);line(261,145,250,134,accent,3);
            line(228,156,228,168,accent,3);line(228,168,272,168,accent,3);line(272,168,272,156,accent,3);
            label(L"拖放文件到这里",21,177,458,35,21,accent,true,1);
            label(L"或点击选择文件，支持多选",21,214,458,30,16,dim,false,1);
        }else{
            button(5,L"清空",401,62,77,32);
            box(21,110,458,158,bg,edge,9);
            fileRow(first,115,false);
            if(first+1<int(files.size())){line(33,189,465,189,edge,1);fileRow(first+1,194,false);}
            if(files.size()>2){
                box(473,116+int(108ull*first/(files.size()-2)),3,36,dim,0,1);
                label(L"滚轮或 ↑ ↓ 查看更多",21,268,458,20,12,dim,false,2);
            }
        }
        settings();
        label(empty?L"未选择文件":summary(),21,440,290,41,16,dim);
        button(10,L"开始分享",323,440,156,41,true,!empty);
    }
    void uploading(){
        label(L"正在上传",21,58,300,42,21,fg,true);
        label(to_wstring(pct)+L"%",348,58,130,42,23,accent,true,2);
        box(21,110,458,151,bg,edge,9);
        bool one=files.size()==1;
        if(one)fileRow(0,120,true);
        else label(summary(),37,124,415,55,18,fg,true);
        box(37,198,426,8,muted,0,4);
        if(pct)box(37,198,max(8,426*pct/100),8,accent,0,4);
        label(one?sizeText(bytes*pct/100)+L" / "+sizeText(bytes):L"按已上传文件数计算",37,213,267,32,14,dim);
        if(one&&pct&&pct<100){
            double seconds=max(.001,(GetTickCount64()-started)/1000.);
            label(L"约 "+sizeText(ULONGLONG(bytes*pct/100./seconds))+L"/s",300,213,160,32,14,dim,false,2);
        }
        settings();
        label(stop?L"正在停止…":pct==100?L"正在确认分享链接…":L"正在上传 "+to_wstring(files.size())+L" 个文件",21,440,292,41,16,dim);
        button(11,L"取消上传",368,440,111,41,false,!stop);
    }
    void success(){
        box(21,65,29,29,accent,0,14);
        line(28,79,34,85,on,2.5);line(34,85,44,74,on,2.5);
        label(L"分享成功",61,58,300,42,23,fg,true);
        label(summary(),21,122,285,37,19,fg,true);
        label(L"有效期",21,177,95,34,16,dim);
        label(expiry(),124,177,150,34,16,fg);
        label(L"下载次数",21,226,95,34,16,dim);
        label(cap(),124,226,150,34,16,fg);
        box(314,115,165,165,0xffffffff,edge,9);
        using QR=qrcodegen::QrCode;
        auto qr=QR::encodeText(winrt::to_string(winrt::hstring(linkText)).c_str(),QR::Ecc::MEDIUM);
        int n=qr.getSize(),unit=px(161)/(n+8);
        auto saved=g.Save();g.ResetTransform();g.SetSmoothingMode(SmoothingModeNone);
        SolidBrush ink(0xff000000);
        for(int y=0;y<n;y++)for(int x=0;x<n;x++)if(qr.getModule(x,y))
            g.FillRectangle(&ink,px(397)-unit*n/2+x*unit,px(198)-unit*n/2+y*unit,unit,unit);
        g.Restore(saved);
        label(L"分享链接",21,289,320,32,16,fg);
        box(21,324,458,38,field,hover==12?accent:edge);
        label(linkText,34,324,396,38,16,fg);copySymbol(448,335,dim);
        target(12,21,324,458,38);
        label(note,21,369,458,34,15,accent);
        button(14,L"继续分享",21,440,111,41);
        button(13,L"复制链接",323,440,156,41,true);
    }
    void paint(){
        targets.clear();g.Clear(bg);header();
        if(busy)uploading();else if(linkText.empty())pending();else success();
    }
};
void render(HDC dc){
    HDC mem=CreateCompatibleDC(dc);
    HBITMAP bmp=CreateCompatibleBitmap(dc,px(W),px(H));
    auto old=SelectObject(mem,bmp);
    Canvas(mem).paint();
    if(IsWindowVisible(dlg))BitBlt(dc,0,0,px(W),px(H),mem,0,0,SRCCOPY);
    SelectObject(mem,old);DeleteObject(bmp);DeleteDC(mem);
}
void resize(UINT dpi,RECT* pos=nullptr){
    scale=dpi/96.f;
    RECT work{};
    MONITORINFO mi{sizeof(mi)};
    GetMonitorInfoW(MonitorFromWindow(dlg,MONITOR_DEFAULTTONEAREST),&mi);
    work=mi.rcWork;
    scale=min(scale,min((work.right-work.left)/float(W),(work.bottom-work.top)/float(H)));
    SetWindowPos(dlg,nullptr,pos?pos->left:(work.left+work.right-px(W))/2,pos?pos->top:(work.top+work.bottom-px(H))/2,
        px(W),px(H),SWP_NOZORDER|SWP_NOACTIVATE);
    refresh();
}
void scroll(int d){
    if(!busy&&linkText.empty()&&files.size()>2){
        first=clamp(first+d,0,int(files.size())-2);focusId=0;refresh();
    }
}
void menu(bool count){
    HMENU popup=CreatePopupMenu();
    for(int i=0;i<(count?8:7);i++){
        wstring val=count?(i?to_wstring(caps[i])+L" 次":L"不限"):to_wstring(i+1)+L" 天";
        AppendMenuW(popup,MF_STRING|((count?limit:days-1)==i?MF_CHECKED:0),i+1,val.c_str());
    }
    POINT pt{px(count?261:21),px(360)};ClientToScreen(dlg,&pt);
    int choice=TrackPopupMenu(popup,TPM_RETURNCMD,pt.x,pt.y,0,dlg,nullptr);
    if(choice){if(count)limit=choice-1;else days=choice;}
    DestroyMenu(popup);refresh();
}
void copied(){status(copyLink()?L"✓  链接已复制到剪贴板":L"剪贴板忙，请再次点击复制链接。");}
void act(int id){
    if(id==1)ShellExecuteW(dlg,L"open",L"https://github.com/duanap/QuickShareCN",nullptr,nullptr,SW_SHOWNORMAL);
    if(id==2)ShowWindow(dlg,SW_MINIMIZE);
    if(id==3){SendMessageW(dlg,WM_CLOSE,0,0);return;}
    if(busy){if(id==11){stop=true;refresh();}return;}
    if(id==12||id==13){copied();return;}
    if(id==5||id==14){files.clear();update();return;}
    if(!linkText.empty())return;
    if(id==4||id==6)pick();
    if(id==7||id==8)menu(id==8);
    if(id>=100&&id-100<int(files.size())){files.erase(files.begin()+id-100);update();}
    if(id==10&&!files.empty()){
        busy=true;stop=false;pct=0;started=GetTickCount64();status(L"");
        try{worker=thread(upload,days,caps[limit]);}
        catch(...){busy=false;status(L"无法启动上传线程。");}
    }
}
}

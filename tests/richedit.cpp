#define AI_PINYIN_ISOLATED_HOST 1
#include "../src/tip.cpp"
#include <richedit.h>
#include <filesystem>
#include <iostream>
static void pump(){MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}}
int main(){
    CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);LoadLibraryW(L"Msftedit.dll");Ptr<ITfThreadMgr>tm;
    if(FAILED(CoCreateInstance(CLSID_TF_ThreadMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfThreadMgr,(void**)tm.out())))return 1;
    TfClientId id=0;auto hr=tm->Activate(&id);if(FAILED(hr))return 2;
    HWND host=CreateWindowExW(0,L"STATIC",L"AI Pinyin isolated test",WS_OVERLAPPEDWINDOW,10,10,380,100,nullptr,nullptr,nullptr,nullptr);
    HWND box=CreateWindowExW(0,L"RICHEDIT50W",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,360,50,host,nullptr,nullptr,nullptr);
    if(!host||!box)return 3;SendMessageW(box,EM_SETEDITSTYLE,SES_USECTF,SES_USECTF);ShowWindow(host,SW_SHOW);SetForegroundWindow(host);SetFocus(box);pump();
    // A private RichEdit host dispatches keys directly. No system keyboard registration.
    auto* instance=new Tip;Ptr<ITfTextInputProcessor>tip;tip.reset(instance);Ptr<ITfKeyEventSink>keys;tip->QueryInterface(IID_ITfKeyEventSink,(void**)keys.out());
    dll=GetModuleHandleW(nullptr);
    hr=instance->attach(tm,id,false);if(FAILED(hr))return 5;
    Ptr<ITfDocumentMgr>d;Ptr<ITfContext>c;tm->GetFocus(d.out());if(d)d->GetTop(c.out());std::cerr<<"Real RichEdit TSF context "<<(bool)c<<", focused "<<(GetFocus()==box)<<"\n";if(!c)return 6;
    auto stroke=[&](WPARAM key){BOOL eat=FALSE;auto scan=MapVirtualKeyW(key,MAPVK_VK_TO_VSC)<<16;keys->OnTestKeyDown(c,key,scan,&eat);if(!eat){std::cerr<<"not wanted "<<key<<" focused="<<instance->focused(c)<<" secure="<<instance->secure<<" foreground="<<(GetForegroundWindow()==host)<<" char="<<instance->character(key,scan)<<"\n";return false;}keys->OnKeyDown(c,key,scan,&eat);std::cerr<<"key "<<key<<" eaten="<<eat<<" raw="<<instance->raw<<" shown="<<instance->shown<<"\n";BOOL up;keys->OnKeyUp(c,key,scan,&up);pump();return eat!=0;};
    auto value=[&](){wchar_t s[256]={};GetWindowTextW(box,s,256);return std::wstring(s);};
    bool good=true;for(char ch:std::string("nihao"))good&=stroke(toupper(ch));good&=value()==L"你好";good&=stroke(VK_TAB)&&value()==L"你好";std::cerr<<"preview + commit "<<good<<"\n";
    good&=stroke('W')&&stroke('O')&&stroke(VK_RETURN)&&value()==L"你好wo";good&=stroke('N')&&stroke('I')&&stroke(VK_ESCAPE)&&value()==L"你好wo";std::cerr<<"raw + cancel "<<good<<"\n";
    const auto before=value();
    for(char ch:std::string("shurfa"))good&=stroke(toupper(ch));
    good&=value()==before+L"输入法";good&=stroke(VK_RETURN)&&value()==before+L"shurfa";
    for(char ch:std::string("jintain"))good&=stroke(toupper(ch));
    good&=stroke(VK_TAB)&&value()==before+L"shurfa今天";std::cerr<<"typo preview, original and commit "<<good<<"\n";
    const auto prefix=value();
    for(char ch:std::string("shuruatf2deshihou"))good&=stroke(toupper(ch));
    good&=value()==prefix+L"输入atf2的时候";
    good&=stroke(VK_TAB)&&value()==prefix+L"输入atf2的时候";
    for(char ch:std::string("atf2"))good&=stroke(toupper(ch));
    good&=stroke(VK_TAB)&&value()==prefix+L"输入atf2的时候atf2";
    good&=stroke('A')&&stroke(VK_TAB)&&value()==prefix+L"输入atf2的时候atf2a";
    std::cerr<<"joined identifier and literal a "<<good<<"\n";
    const auto beforeResearch=value();
    const std::string research="zheciyanjiudejiyinbaokuoatf2he scpx denggengduodexiangguanjiyin";
    for(unsigned char ch:research)good&=stroke(toupper(ch));
    const auto converted=beforeResearch+L"这次研究的基因包括atf2和 scpx 等更多的相关基因";
    good&=value()==converted&&stroke(VK_TAB)&&value()==converted;
    std::cerr<<"research sentence commit "<<good<<"\n";
    SendMessageW(box,EM_SETPASSWORDCHAR,L'*',0);BOOL taken=TRUE;keys->OnTestKeyDown(c,'A',0,&taken);good&=!taken;std::cerr<<"password control bypass "<<!taken<<"\n";
    tip->Deactivate();keys.reset();tip.reset();c.reset();d.reset();DestroyWindow(host);tm->Deactivate();tm.reset();CoUninitialize();return good?0:7;
}

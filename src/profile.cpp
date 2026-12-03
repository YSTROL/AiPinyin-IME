#include "common.hpp"
#include "engine.hpp"
#include <iostream>
#include <filesystem>
#include <wincred.h>
static const wchar_t name[]=L"AI 拼音 · 中英混输";
static std::filesystem::path folder(){wchar_t b[32768]{};GetModuleFileNameW(nullptr,b,32768);return std::filesystem::path(b).parent_path();}
static HRESULT reg(bool install){
    Ptr<ITfInputProcessorProfileMgr>p;Ptr<ITfCategoryMgr>c;
    auto h=CoCreateInstance(CLSID_TF_InputProcessorProfiles,nullptr,CLSCTX_INPROC_SERVER,IID_ITfInputProcessorProfileMgr,(void**)p.out());if(FAILED(h))return h;
    h=CoCreateInstance(CLSID_TF_CategoryMgr,nullptr,CLSCTX_INPROC_SERVER,IID_ITfCategoryMgr,(void**)c.out());if(FAILED(h))return h;
    if(!install){auto r=p->UnregisterProfile(serviceId,0x0804,profileId,0);auto s=c->UnregisterCategory(serviceId,GUID_TFCAT_TIP_KEYBOARD,serviceId);return FAILED(r)?r:s;}
    h=c->RegisterCategory(serviceId,GUID_TFCAT_TIP_KEYBOARD,serviceId);if(FAILED(h))return h;
    auto path=(folder()/L"AiPinyin.dll").wstring();h=p->RegisterProfile(serviceId,0x0804,profileId,name,wcslen(name),path.c_str(),path.size(),0,nullptr,0,TRUE,0);
    if(FAILED(h))c->UnregisterCategory(serviceId,GUID_TFCAT_TIP_KEYBOARD,serviceId);return h;
}
static int cloud(bool on){
    const wchar_t*target=L"AiPinyinPrototype.OpenAI";
    if(on){
        auto in=GetStdHandle(STD_INPUT_HANDLE);DWORD mode=0;if(!GetConsoleMode(in,&mode)||!SetConsoleMode(in,mode&~ENABLE_ECHO_INPUT))return 1;
        std::cout<<"OpenAI API key (hidden): "<<std::flush;wchar_t buf[512]{};DWORD n=0;auto ok=ReadConsoleW(in,buf,511,&n,nullptr);SetConsoleMode(in,mode);std::cout<<"\n";
        while(n&&(buf[n-1]=='\r'||buf[n-1]=='\n'))--n;
        bool valid=ok&&n>8&&n<500;for(DWORD i=0;i<n;++i)valid=valid&&buf[i]>32&&buf[i]<127;
        CREDENTIALW c{};c.Type=CRED_TYPE_GENERIC;c.TargetName=const_cast<wchar_t*>(target);c.CredentialBlob=(BYTE*)buf;c.CredentialBlobSize=n*sizeof(wchar_t);c.Persist=CRED_PERSIST_LOCAL_MACHINE;
        ok=valid&&CredWriteW(&c,0);SecureZeroMemory(buf,sizeof buf);if(!ok)return 1;
    }
    HKEY key;auto r=RegCreateKeyExW(HKEY_CURRENT_USER,L"Software\\AiPinyinPrototype",0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr);
    if(r==ERROR_SUCCESS){DWORD x=on;r=RegSetValueExW(key,L"Cloud",0,REG_DWORD,(BYTE*)&x,sizeof x);RegCloseKey(key);}
    if(!on){if(!CredDeleteW(target,CRED_TYPE_GENERIC,0)&&GetLastError()!=ERROR_NOT_FOUND)return 1;}
    if(r==ERROR_SUCCESS)std::cout<<(on?"Cloud enabled.":"Cloud disabled. Key removed.")<<"\n";return r!=ERROR_SUCCESS;
}
static HWND entry,preview;static HFONT font;static pyime::Lexicon lex;
static HWND child(HWND w,const wchar_t*cls,const wchar_t*txt,DWORD style,int y,int h,int id){
    auto a=CreateWindowExW(0,cls,txt,WS_CHILD|WS_VISIBLE|style,20,y,668,h,w,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(a,WM_SETFONT,(WPARAM)font,TRUE);return a;
}
static LRESULT CALLBACK ui(HWND w,UINT m,WPARAM a,LPARAM b){
    if(m==WM_CREATE){font=CreateFontW(-19,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Microsoft YaHei UI");
        child(w,L"STATIC",L"输入拼音或中英混合文本",0,18,30,0);entry=child(w,L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,56,36,1);
        child(w,L"STATIC",L"本地实时预览",0,112,28,0);preview=child(w,L"EDIT",L"",WS_BORDER|ES_READONLY|ES_MULTILINE,149,66,2);
        child(w,L"STATIC",L"此窗口仅试用本地转换，不联网。系统输入法需单独安装。",0,233,40,0);
        SendMessageW(entry,EM_SETLIMITTEXT,512,0);SetWindowTextW(entry,L"wo juede jintian youdian kunle ,women mingtian zaijixu taolunba");SetFocus(entry);return 0;}
    if(m==WM_COMMAND&&LOWORD(a)==1&&HIWORD(a)==EN_CHANGE&&preview){wchar_t buf[513]={};GetWindowTextW(entry,buf,513);SetWindowTextW(preview,wide(lex.render(utf8(buf))).c_str());return 0;}
    if(m==WM_DESTROY){PostQuitMessage(0);return 0;}return DefWindowProcW(w,m,a,b);
}
static int demo(bool selftest=false){std::ifstream in(folder()/L"lexicon.tsv",std::ios::binary);lex.load(in);if(lex.words.empty())return 2;
    WNDCLASSW wc{};wc.lpfnWndProc=ui;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"AiPinyinPreview";wc.hCursor=LoadCursorW(nullptr,MAKEINTRESOURCEW(32512));wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);if(!RegisterClassW(&wc))return 2;
    auto w=CreateWindowW(wc.lpszClassName,L"AI 拼音 · 本地试用",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,735,332,nullptr,nullptr,wc.hInstance,nullptr);
    if(!w)return 2;if(selftest){wchar_t s[256]{};GetWindowTextW(preview,s,256);bool ok=std::wstring(s)==L"我觉得今天有点困了，我们明天再继续讨论吧";SetWindowTextW(entry,L"git status");GetWindowTextW(preview,s,256);ok=ok&&std::wstring(s)==L"git status";SetWindowTextW(entry,L"wojuede zhegeshurfayouyige bug,");GetWindowTextW(preview,s,256);ok=ok&&std::wstring(s)==L"我觉得这个输入法有一个 bug，";SetWindowTextW(entry,L"birushuowoxiangshuruatf2deshihou");GetWindowTextW(preview,s,256);ok=ok&&std::wstring(s)==L"比如说我想输入atf2的时候";SetWindowTextW(entry,L"zheciyanjiudejiyinbaokuoatf2hescpxdenggengduodexiangguanjiyin");GetWindowTextW(preview,s,256);ok=ok&&std::wstring(s)==L"这次研究的基因包括atf2和scpx等更多的相关基因";DestroyWindow(w);DeleteObject(font);std::cout<<"Preview UI "<<(ok?"passed":"failed")<<"\n";return ok?0:1;}ShowWindow(w,SW_SHOW);MSG m{};while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}DeleteObject(font);return 0;
}
int main(int n,char**a){if(n==1||std::string(a[1])=="demo")return demo();std::string arg=a[1];if(arg=="self-test")return demo(true);if(arg=="cloud-on"||arg=="cloud-off")return cloud(arg=="cloud-on");
    if(arg!="register"&&arg!="unregister")return 2;auto h=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);if(FAILED(h))return 1;h=reg(arg=="register");CoUninitialize();if(FAILED(h)){std::cerr<<"TSF HRESULT 0x"<<std::hex<<(unsigned long)h<<"\n";return 1;}return 0;}

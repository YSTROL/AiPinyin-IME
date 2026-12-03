#include "cloud.hpp"
#include <functional>
#include <filesystem>
#include <mutex>
#include <thread>
#include <atomic>
#include <bitset>

static HMODULE dll;
static std::atomic<long> objects{};
static const pyime::Lexicon& dictionary(){
    static const auto dict=[](){pyime::Lexicon d;wchar_t path[32768];DWORD n=GetModuleFileNameW(dll,path,32768);
        if(n&&n<32768){std::ifstream f(std::filesystem::path(path).parent_path()/L"lexicon.tsv",std::ios::binary);d.load(f);}return d;}();return dict;
}
struct Life{LONG refs=1;Life(){++objects;}virtual ~Life(){--objects;}ULONG add(){return InterlockedIncrement(&refs);}ULONG drop(){auto r=InterlockedDecrement(&refs);if(!r)delete this;return r;}};
#define REFS ULONG STDMETHODCALLTYPE AddRef() override{return add();} ULONG STDMETHODCALLTYPE Release() override{return drop();}
struct Edit final:ITfEditSession,Life{
    std::function<HRESULT(TfEditCookie)> fn;
    explicit Edit(decltype(fn) f):fn(std::move(f)){} REFS
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void**o)override{*o=nullptr;if(i!=IID_IUnknown&&i!=IID_ITfEditSession)return E_NOINTERFACE;*o=(ITfEditSession*)this;AddRef();return S_OK;}
    HRESULT STDMETHODCALLTYPE DoEditSession(TfEditCookie ec)override{try{return fn(ec);}catch(...){return E_FAIL;}}
};
enum class Scope{unknown,text,blocked};
static Scope scope(ITfContext*c,TfEditCookie ec,ITfRange*r){
    Ptr<ITfReadOnlyProperty>p;VARIANT v;VariantInit(&v);Scope result=Scope::unknown;
    if(SUCCEEDED(c->GetAppProperty(GUID_PROP_INPUTSCOPE,p.out()))&&p&&SUCCEEDED(p->GetValue(ec,r,&v))&&v.vt==VT_UNKNOWN&&v.punkVal){
        Ptr<ITfInputScope>s;if(SUCCEEDED(v.punkVal->QueryInterface(IID_ITfInputScope,(void**)s.out()))){
            InputScope*a=nullptr;UINT n=0;if(SUCCEEDED(s->GetInputScopes(&a,&n))&&a&&n){
                result=Scope::text;for(UINT i=0;i<n;i++)if(a[i]!=IS_DEFAULT&&a[i]!=IS_TEXT&&a[i]!=IS_CHAT&&a[i]!=IS_CHAT_WITHOUT_EMOJI&&a[i]!=IS_SEARCH){result=Scope::blocked;break;}
            }CoTaskMemFree(a);
        }
    }VariantClear(&v);return result;
}
struct Box {std::mutex m;bool busy=false;unsigned long long version=0;std::string result;};
struct Tip final:ITfTextInputProcessor,ITfKeyEventSink,ITfCompositionSink,ITfThreadMgrEventSink,Life{
    Ptr<ITfThreadMgr> manager;Ptr<ITfContext> ctx;Ptr<ITfComposition> comp;
    TfClientId client=0;DWORD cookie=TF_INVALID_COOKIE;HWND window=nullptr;bool secure=true,keySink=false;
    std::string raw,shown;unsigned long long version=0,launched=0,due=0;std::bitset<256> swallowed;
    std::shared_ptr<Box> box=std::make_shared<Box>();
    REFS
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void**o)override{
        if(!o)return E_POINTER;*o=nullptr;if(i==IID_IUnknown||i==IID_ITfTextInputProcessor)*o=(ITfTextInputProcessor*)this;
        else if(i==IID_ITfKeyEventSink)*o=(ITfKeyEventSink*)this;else if(i==IID_ITfCompositionSink)*o=(ITfCompositionSink*)this;
        else if(i==IID_ITfThreadMgrEventSink)*o=(ITfThreadMgrEventSink*)this;else return E_NOINTERFACE;AddRef();return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Activate(ITfThreadMgr*m,TfClientId id)override{
        return attach(m,id,true); } HRESULT attach(ITfThreadMgr*m,TfClientId id,bool subscribeKeys){if(manager||!m)return E_UNEXPECTED;m->AddRef();manager.reset(m);client=id;
        Ptr<ITfThreadMgrEx>ex;DWORD flags=0;secure=FAILED(m->QueryInterface(IID_ITfThreadMgrEx,(void**)ex.out()))||FAILED(ex->GetActiveFlags(&flags))||(flags&(TF_TMF_SECUREMODE|TF_TMF_CONSOLE));
        Ptr<ITfSource>src;Ptr<ITfKeystrokeMgr>keys;
        HRESULT hr=m->QueryInterface(IID_ITfSource,(void**)src.out());if(SUCCEEDED(hr))hr=src->AdviseSink(IID_ITfThreadMgrEventSink,(ITfThreadMgrEventSink*)this,&cookie);
        if(SUCCEEDED(hr))hr=m->QueryInterface(IID_ITfKeystrokeMgr,(void**)keys.out());
        if(SUCCEEDED(hr)&&subscribeKeys)hr=keys->AdviseKeyEventSink(id,this,TRUE);
        if(FAILED(hr)){Deactivate();return hr;}keySink=subscribeKeys;
        window=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,dll,nullptr);
        if(window)SetWindowLongPtrW(window,GWLP_USERDATA,(LONG_PTR)this);return S_OK;
    }
    HRESULT edit(ITfContext*c,DWORD access,std::function<HRESULT(TfEditCookie)> f){
        if(!c)return E_FAIL;auto* e=new Edit(std::move(f));HRESULT inner=E_FAIL,hr=c->RequestEditSession(client,e,TF_ES_SYNC|access,&inner);e->Release();return FAILED(hr)?hr:inner;
    }
    void clear(){++version;if(window)KillTimer(window,1);raw.clear();shown.clear();comp.reset();ctx.reset();}
    void end(TfEditCookie ec){Ptr<ITfComposition> keep;if(comp){comp->AddRef();keep.reset(comp);}clear();if(keep)keep->EndComposition(ec);}
    void blur(){if(!comp)return;Ptr<ITfContext>hold;ctx->AddRef();hold.reset(ctx);edit(hold,TF_ES_READWRITE,[&](auto ec){end(ec);return S_OK;});clear();}
    HRESULT STDMETHODCALLTYPE Deactivate()override{
        blur();if(window){DestroyWindow(window);window=nullptr;}
        if(manager){Ptr<ITfKeystrokeMgr>k;Ptr<ITfSource>s;
            if(keySink&&SUCCEEDED(manager->QueryInterface(IID_ITfKeystrokeMgr,(void**)k.out())))k->UnadviseKeyEventSink(client);
            if(cookie!=TF_INVALID_COOKIE&&SUCCEEDED(manager->QueryInterface(IID_ITfSource,(void**)s.out())))s->UnadviseSink(cookie);}
        keySink=false;cookie=TF_INVALID_COOKIE;manager.reset();swallowed.reset();return S_OK;
    }
    bool focused(ITfContext*c){
        if(!manager||!c||secure)return false;Ptr<ITfDocumentMgr>d;Ptr<ITfContext>top;
        if(FAILED(manager->GetFocus(d.out()))||!d||FAILED(d->GetTop(top.out()))||top.p!=c)return false;
                // An unattended integration test uses only its own active RichEdit window.
#ifdef AI_PINYIN_ISOLATED_HOST
        HWND foreground=GetActiveWindow();
#else
        HWND foreground=GetForegroundWindow();
#endif
        DWORD pid=0;GetWindowThreadProcessId(foreground,&pid);if(pid!=GetCurrentProcessId())return false;
        HWND w=GetFocus();if(!w)return false;wchar_t klass[128]={};GetClassNameW(w,klass,128);
        if((_wcsicmp(klass,L"Edit")==0||_wcsnicmp(klass,L"RichEdit",8)==0)&&(GetWindowLongPtrW(w,GWL_STYLE)&ES_PASSWORD))return false;
                Ptr<ITfCompartmentMgr> cm;
        if(SUCCEEDED(c->QueryInterface(IID_ITfCompartmentMgr,(void**)cm.out()))){
            for(const GUID*g:{&GUID_COMPARTMENT_KEYBOARD_DISABLED,&GUID_COMPARTMENT_EMPTYCONTEXT}){
                Ptr<ITfCompartment> cv;VARIANT v;VariantInit(&v);bool blocked=false;
                if(SUCCEEDED(cm->GetCompartment(*g,cv.out()))&&cv&&SUCCEEDED(cv->GetValue(&v)))blocked=(v.vt==VT_I4&&v.lVal!=0);
                VariantClear(&v);if(blocked)return false;
            }
        }
        TF_STATUS st{};return SUCCEEDED(c->GetStatus(&st))&&!(st.dwDynamicFlags&(TF_SD_READONLY|TF_SD_LOADING));
    }
    bool sel(ITfContext*c,TfEditCookie ec,Ptr<ITfRange>&r){TF_SELECTION s{};ULONG n=0;if(FAILED(c->GetSelection(ec,TF_DEFAULT_SELECTION,1,&s,&n))||n!=1||!s.range)return false;r.reset(s.range);return true;}
    bool atEnd(ITfContext*c,TfEditCookie ec,ITfRange*r){Ptr<ITfRange>s;LONG cmp=1;BOOL empty=FALSE;return sel(c,ec,s)&&SUCCEEDED(s->IsEmpty(ec,&empty))&&empty&&SUCCEEDED(s->CompareStart(ec,r,TF_ANCHOR_END,&cmp))&&cmp==0;}
    HRESULT paint(ITfContext*c,TfEditCookie ec,ITfRange*r,const std::string&v){
        auto w=wide(v);if(!v.empty()&&w.empty())return E_FAIL;auto hr=r->SetText(ec,0,w.c_str(),(LONG)w.size());if(FAILED(hr))return hr;
        Ptr<ITfRange>caret;if(SUCCEEDED(r->Clone(caret.out()))&&SUCCEEDED(caret->Collapse(ec,TF_ANCHOR_END))){TF_SELECTION s{caret,{TF_AE_NONE,FALSE}};c->SetSelection(ec,1,&s);}shown=v;return S_OK;
    }
    char character(WPARAM k,LPARAM lp){BYTE state[256];if(!GetKeyboardState(state))return 0;wchar_t w[8];int n=ToUnicodeEx(k,(lp>>16)&255,state,w,8,4,GetKeyboardLayout(0));return n==1&&w[0]>=32&&w[0]<=126?(char)w[0]:0;}
    bool wants(ITfContext*c,WPARAM k,LPARAM lp){
        if(k>=256||!focused(c))return false;if((lp&(1L<<30))&&swallowed[k])return true;
        if(GetKeyState(VK_CONTROL)<0||GetKeyState(VK_MENU)<0||GetKeyState(VK_LWIN)<0||GetKeyState(VK_RWIN)<0)return false;
        char a=character(k,lp);return (comp&&ctx.p==c)?(a||k==VK_BACK||k==VK_TAB||k==VK_RETURN||k==VK_ESCAPE):(a&&pyime::letter(a));
    }
    HRESULT STDMETHODCALLTYPE OnTestKeyDown(ITfContext*c,WPARAM k,LPARAM lp,BOOL*e)override{*e=wants(c,k,lp);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnKeyDown(ITfContext*c,WPARAM k,LPARAM lp,BOOL*e)override{
        *e=FALSE;if(!wants(c,k,lp))return S_OK;
        if((lp&(1L<<30))&&swallowed[k]&&(k==VK_TAB||k==VK_RETURN||k==VK_ESCAPE)){*e=TRUE;return S_OK;}
        if(ctx&&ctx.p!=c)blur();char a=character(k,lp);
        auto status=edit(c,TF_ES_READWRITE,[&](auto ec)->HRESULT{
            Ptr<ITfRange>r;if(comp){
                if(FAILED(comp->GetRange(r.out())))return E_FAIL;
                if(!atEnd(c,ec,r)||scope(c,ec,r)==Scope::blocked){end(ec);return S_FALSE;}
            }else{
                if(!a||!sel(c,ec,r)||scope(c,ec,r)==Scope::blocked)return S_FALSE;
                BOOL empty=FALSE;if(FAILED(r->IsEmpty(ec,&empty))||!empty)return S_FALSE;
                Ptr<ITfContextComposition>cc;if(FAILED(c->QueryInterface(IID_ITfContextComposition,(void**)cc.out()))||FAILED(cc->StartComposition(ec,r,this,comp.out()))||!comp)return S_FALSE;
                c->AddRef();ctx.reset(c);if(FAILED(comp->GetRange(r.out()))){end(ec);return E_FAIL;}
            }
            if(k==VK_TAB||k==VK_RETURN||k==VK_ESCAPE){
                if(k!=VK_TAB && FAILED(paint(c,ec,r,k==VK_RETURN?raw:"")))return E_FAIL;end(ec);return S_OK;}
            std::string next=raw;if(k==VK_BACK){if(!next.empty())next.pop_back();}else if(a&&next.size()<512)next+=a;else if(a){end(ec);return S_FALSE;}else return S_FALSE;
            auto hr=paint(c,ec,r,dictionary().render(next));if(FAILED(hr))return hr;raw=next;++version;due=GetTickCount64()+700;
            if(raw.empty())end(ec);else if(window&&configured())SetTimer(window,1,100,timer);return S_OK;
        });*e=status==S_OK;if(*e)swallowed.set(k);return S_OK;
    }
    static void CALLBACK timer(HWND w,UINT,UINT_PTR,DWORD){auto*t=(Tip*)GetWindowLongPtrW(w,GWLP_USERDATA);if(t){t->AddRef();try{t->tick();}catch(...){}t->Release();}}
    void tick(){
        if(!comp||!ctx||!configured()||!focused(ctx)){if(window)KillTimer(window,1);return;}
        if(GetTickCount64()<due)return;Ptr<ITfContext>c;ctx->AddRef();c.reset(ctx);
        edit(c,TF_ES_READWRITE,[&](auto ec)->HRESULT{
            Ptr<ITfRange>r;if(!comp||FAILED(comp->GetRange(r.out()))||!atEnd(c,ec,r)||scope(c,ec,r)!=Scope::text){KillTimer(window,1);return S_FALSE;}
            auto state=box;std::unique_lock lock(state->m);if(state->busy)return S_FALSE;
            if(launched==version){if(state->version==version&&!state->result.empty())paint(c,ec,r,state->result);KillTimer(window,1);return S_OK;}
            if(raw.size()<4||pyime::command(raw)){KillTimer(window,1);return S_FALSE;}
            auto text=raw;auto v=version;launched=v;state->busy=true;lock.unlock();
            // A worker can finish after COM has released the instance.
            HMODULE pinned=nullptr;GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,(LPCWSTR)&timer,&pinned);
            try{std::thread([state,text,v](){std::string out;try{out=predict(text,&dictionary());}catch(...){}std::lock_guard g(state->m);state->result=std::move(out);state->version=v;state->busy=false;}).detach();}
            catch(...){std::lock_guard g(state->m);state->busy=false;}return S_OK;
        });
    }
    HRESULT STDMETHODCALLTYPE OnSetFocus(BOOL yes)override{if(!yes){blur();swallowed.reset();}return S_OK;}
    HRESULT STDMETHODCALLTYPE OnTestKeyUp(ITfContext*,WPARAM k,LPARAM,BOOL*e)override{*e=k<256&&swallowed[k];return S_OK;}
    HRESULT STDMETHODCALLTYPE OnKeyUp(ITfContext*,WPARAM k,LPARAM,BOOL*e)override{*e=k<256&&swallowed[k];if(k<256)swallowed.reset(k);return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPreservedKey(ITfContext*,REFGUID,BOOL*e)override{*e=FALSE;return S_OK;}
    HRESULT STDMETHODCALLTYPE OnCompositionTerminated(TfEditCookie,ITfComposition*p)override{if(p==comp.p)clear();return S_OK;}
    HRESULT STDMETHODCALLTYPE OnInitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnUninitDocumentMgr(ITfDocumentMgr*)override{return S_OK;}
    HRESULT STDMETHODCALLTYPE OnSetFocus(ITfDocumentMgr*a,ITfDocumentMgr*b)override{if(a!=b){blur();swallowed.reset();}return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPushContext(ITfContext*c)override{if(ctx&&ctx.p!=c)blur();return S_OK;}
    HRESULT STDMETHODCALLTYPE OnPopContext(ITfContext*c)override{if(ctx.p==c)blur();return S_OK;}
};
struct Factory:IClassFactory,Life{
    REFS HRESULT STDMETHODCALLTYPE QueryInterface(REFIID i,void**o)override{*o=nullptr;if(i!=IID_IUnknown&&i!=IID_IClassFactory)return E_NOINTERFACE;*o=(IClassFactory*)this;AddRef();return S_OK;}
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown*outer,REFIID i,void**o)override{*o=nullptr;if(outer)return CLASS_E_NOAGGREGATION;auto*t=new Tip;auto h=t->QueryInterface(i,o);t->Release();return h;}
    HRESULT STDMETHODCALLTYPE LockServer(BOOL lock)override{if(lock)++objects;else --objects;return S_OK;}
};
extern "C" HRESULT WINAPI DllGetClassObject(REFCLSID cls,REFIID i,void**o){*o=nullptr;if(cls!=serviceId)return CLASS_E_CLASSNOTAVAILABLE;auto*f=new Factory;auto h=f->QueryInterface(i,o);f->Release();return h;}
extern "C" HRESULT WINAPI DllCanUnloadNow(){return objects.load()?S_FALSE:S_OK;}
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID){if(why==DLL_PROCESS_ATTACH){dll=h;DisableThreadLibraryCalls(h);}return TRUE;}

#include "../src/cloud.hpp"
#include <iostream>
#include <filesystem>
#include <stdexcept>
static int count=0;
static void check(bool ok,const char*name){if(!ok)throw std::runtime_error(name);++count;std::cout<<"PASS "<<name<<"\n";}
typedef HRESULT (WINAPI *FactoryFn)(REFCLSID,REFIID,void**);
int main(int argc,char** argv){try{
    std::ifstream f("dist/lexicon.tsv",std::ios::binary);pyime::Lexicon d;d.load(f);check(d.words.size()>50000,"bundled vocabulary");
    if(argc>1){for(int i=1;i<argc;i++)std::cout<<argv[i]<<" -> "<<d.render(argv[i])<<"\n";return 0;}
    check(d.render("wo juede jintian youdian kunle ,women mingtian zaijixu taolunba ")=="我觉得今天有点困了，我们明天再继续讨论吧","user sentence");
    check(d.render("bangwo kanxia GitHub Actions weishenme fail le")=="帮我看下 GitHub Actions 为什么 fail 了","mixed English");
    check(d.render("git status --short")=="git status --short","whole command preserved");
    check(d.render("kanxia src/api.ts")=="看下 src/api.ts","path preserved");
    check(d.render("nihao,mingtian!")=="你好，明天！","punctuation");
    check(d.render("hello world")=="hello world","English");
    check(d.render("zaijixu taolunba")=="再继续讨论吧","joined syllables");
    check(d.render("kanxia `git diff --stat`")=="看下 `git diff --stat`","quoted command");
    check(d.render("kanxia https://a.b/c?q=3")=="看下 https://a.b/c?q=3","URL");
    check(d.render("")=="","empty");
    check(d.render("wo you yige bug")=="我有一个 bug","pinyin/English homograph in context");
    check(d.render("nihao.")=="你好。","attached period");
    check(d.render("can you review this file")=="can you review this file","English sentence");
    const std::string full="我觉得这个输入法有一个 bug，";
    for(const auto& word:{"zhegeshurufayouyige","zhegeshurfayouyige","zhegeshurufxayouyige",
                          "zhegeshurfuayouyige","zhegeshurufsyouyige","zhegeshurufayouyigge"})
        check(d.render("wojuede "+std::string(word)+" bug,")==full,word);
    check(d.render("jintain")=="今天","swap despite a low-quality exact decomposition");
    check(d.render("wojued shuruffa")=="我觉得输入法","typos across two words");
    check(d.render("zhegeqzxqshurufa")=="这个qzxq输入法","recover both sides of unknown span");
    check(d.render("qzxqshurufa")=="qzxq输入法","recover after unknown prefix");
    check(d.render("shurufaqzxq")=="输入法qzxq","preserve unknown suffix");
    check(d.render("qzxq")=="qzxq","no plausible anchor");
    check(d.render("zhengduanciyu")=="整段词语","joined homophone collocation");
    check(d.render("zhengduan ciyu")=="整段词语","spaced homophone collocation");
    check(d.render("guoji zhengduan")=="国际争端","opposite reading with different context");
    check(d.render("zhengduan")=="争端","preserve unqualified original reading");
    check(d.render("shurfa Python 3.12 007")=="输入法 Python 3.12 007","typo beside version and leading zeros");
    check(d.render("shurfa `shurfa --id=007`")=="输入法 `shurfa --id=007`","typo inside code stays literal");
    check(d.render("git commit -m shurfa")=="git commit -m shurfa","no correction inside commands");
    check(d.render("please update node 22.1")=="please update node 22.1","lowercase English and numbers");
    check(d.render("kanxia v2.1.0")=="看下 v2.1.0","version remains literal");
    std::string longraw,longexpected;
    for(int i=0;i<16;i++){longraw+="shurufa";longexpected+="输入法";}
    longraw+="shurfa";longexpected+="输入法";
    check(d.decode(longraw)==longexpected,"long joined segment beyond old 72-letter cutoff");
    check(d.render("birushuowoxiangshuruatf2deshihou jiumeifashuru a")==
          "比如说我想输入atf2的时候就没法输入 a","reported joined identifier sentence");
    check(d.render("shuruatf2")=="输入atf2","identifier attached to pinyin");
    check(d.render("atf2deshihou")=="atf2的时候","identifier before pinyin");
    check(d.render("shurutf2")=="输入tf2","different identifier");
    for(const auto& literal:{"atf2","a","tf2","abc007","v2.1.0","python3","win32","sha256","utf8","wo3"})
        check(d.render(literal)==literal,literal);
    check(d.render("shuru atf2 deshihou")=="输入 atf2 的时候","spaced identifier");
    check(d.render("shuru `atf2deshihou`")=="输入 `atf2deshihou`","explicit literal span");
    pyime::Mask joined("birushuowoxiangshuruatf2deshihou",&d);
    check(joined.saved==std::vector<std::string>{"atf2"},"cloud masks only embedded identifier");
    check(joined.restore("比如说我想输入@@0@@的时候")=="比如说我想输入atf2的时候","cloud restores embedded identifier");
    const std::string research="zheciyanjiudejiyinbaokuoatf2he scpx denggengduodexiangguanjiyin";
    check(d.render(research)=="这次研究的基因包括atf2和 scpx 等更多的相关基因","research sentence with mixed spacing");
    check(d.render("zheciyanjiudejiyinbaokuoatf2hescpxdenggengduodexiangguanjiyin")==
          "这次研究的基因包括atf2和scpx等更多的相关基因","research sentence with no spaces");
    check(d.render("zheci yanjiu de jiyin baokuo atf2he scpx deng gengduo de xiangguan jiyin")==
          "这次研究的基因包括 atf2和 scpx 等更多的相关基因","research sentence with pinyin spaces");
    check(d.render("atf2he")=="atf2he","standalone suffix is ambiguous");
    check(d.render("atf2he ui")=="atf2he ui","includes no recognizable second label");
    check(d.render("bcl2he brcx deng")=="bcl2和 brcx 等","connector works with another pair");
    check(d.render("scpx")=="scpx","standalone lowercase label");
    pyime::Mask researchMask(research,&d);
    check(researchMask.saved==std::vector<std::string>{"atf2","scpx"}&&
          researchMask.input=="zheciyanjiudejiyinbaokuo@@0@@he @@1@@ denggengduodexiangguanjiyin",
          "cloud keeps both research labels literal and transcribes the connector");
    pyime::Mask m("kanxia GitHub Actions");check(m.input=="kanxia @@0@@ @@1@@","mask technical tokens");
    check(m.restore("看下 @@0@@ @@1@@")=="看下 GitHub Actions","restore unchanged payload");
    check(m.restore("改了 @@1@@ @@0@@").empty(),"reject reordered markers");
    check(m.restore("看下 @@0@@").empty(),"reject missing marker");
    check(m.restore("@@0@@ @@1@@ @@1@@").empty(),"reject extra marker");
    check(m.restore("看下\n@@0@@ @@1@@").empty(),"reject multiline completion");
    check(!pyime::Mask("git status").valid,"never predict shell command");check(!pyime::Mask("wo @@0@@").valid,"marker collision");
    J completion={{"choices",J::array({{{"finish_reason","stop"},{"message",{{"content","看下 @@0@@ @@1@@"}}}}})}};
    check(replyText(completion,m)=="看下 GitHub Actions","parse simulated API response");
    completion["choices"][0]["finish_reason"]="length";check(replyText(completion,m).empty(),"ignore truncated response");
    check(utf8(wide("拼音 Test"))=="拼音 Test","UTF-8 round trip");
    auto dll=LoadLibraryW(std::filesystem::absolute("dist/AiPinyin.dll").c_str());check(dll,"load production DLL");
    auto gc=(FactoryFn)GetProcAddress(dll,"DllGetClassObject");auto unload=(HRESULT(WINAPI*)())GetProcAddress(dll,"DllCanUnloadNow");check(gc&&unload,"standard COM exports");
    {Ptr<IClassFactory>fac;check(gc(serviceId,IID_IClassFactory,(void**)fac.out())==S_OK,"COM class factory");
     Ptr<ITfTextInputProcessor>tip;check(SUCCEEDED(fac->CreateInstance(nullptr,IID_ITfTextInputProcessor,(void**)tip.out())),"instantiate text service");
     Ptr<ITfKeyEventSink>keys;check(SUCCEEDED(tip->QueryInterface(IID_ITfKeyEventSink,(void**)keys.out())),"TSF keyboard interface");
     BOOL eaten=TRUE;keys->OnTestKeyDown(nullptr,'A',0,&eaten);check(!eaten,"unfocused context passes through");}
    check(unload()==S_OK,"release COM objects");FreeLibrary(dll);
    std::cout<<count<<" checks passed.\n";return 0;
}catch(const std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}}

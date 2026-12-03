#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <sstream>
#include <fstream>
#include <cctype>
#include <climits>
#include <algorithm>
#include <array>
#include <cstdlib>

namespace pyime {
using std::string;
inline bool alower(char c){return c>='a' && c<='z';}
inline bool letter(char c){return alower(c)||(c>='A'&&c<='Z');}
inline bool command(const string&s){
    auto i=s.find_first_not_of(' '); if(i==string::npos)return false;
    auto a=s.substr(i,s.find(' ',i)-i);
    static const std::unordered_set<string> cmds={"git","npm","pnpm","yarn","pip","python","python3","node","cargo","docker","kubectl","dotnet","go","curl","ssh","cd","ls","pwsh"};
    return cmds.count(a)||a.starts_with("./")||a.starts_with(".\\");
}
struct Token {string s; bool keep;};
inline std::vector<Token> tokens(const string&s){
    static const std::unordered_set<string> english={"bug","fix","fail","build","test","tests","push","pull","request","merge","branch","commit","code","review","file","main","function","class","return","false","true","null","on","off","run","running","can","you","please","the","is","this","and","in","it","to","me","a","an","we","for","do","not","use","with","of","hello","world","api","ui","python","linux","debug","status","version","cache","parser","server","client","token","docker","redis","webpack","postgres","react","json","string","number","error","update","config","keyboard","input","output","system","node","banana","buffer","render","async","await"};
    std::vector<Token> out;
    for(size_t i=0;i<s.size();){
        size_t j=i; bool keep=false;
        if(s[i]=='`'){ j=s.find('`',i+1); j=(j==string::npos?s.size():j+1); keep=true; }
        else if(s[i]==' '||s[i]==','||s[i]=='?'||s[i]=='!'||s[i]==';'){++j;}
        else {
            while(j<s.size() && s[j]!=' ' && s[j]!=',' && s[j]!='?' && s[j]!='!' && s[j]!=';' && s[j]!='`') ++j;
            // A bare period is punctuation. Internal periods, slashes and symbols protect identifiers.
            auto t=s.substr(i,j-i);
            keep=t!="." && (!std::all_of(t.begin(),t.end(),alower)||english.count(t));
            if((t.starts_with("https://")||t.starts_with("http://")) && j<s.size()){
                while(j<s.size() && s[j]!=' ' && s[j]!='`')++j;
            }
        }
                auto token=s.substr(i,j-i);
        // Sentence-final dots may touch the pinyin. Preserve extensions and identifiers.
        if(token.size()>1 && token.back()=='.' && std::all_of(token.begin(),token.end()-1,alower) && !english.count(token.substr(0,token.size()-1))){
            out.push_back({token.substr(0,token.size()-1),false});out.push_back({".",false});
        }else out.push_back({token,keep}); i=j;
        }
    // Common English homographs can also be pinyin syllables. Let sentence context choose.
    bool pinyinContext=false;static const std::unordered_set<string> cues={"wo","ni","wozai","women","zhege","nage","jintian","yige","meiyou","weishenme","zenme","yao","xiang","bangwo","qing"};
    for(const auto&t:out)if(cues.count(t.s))pinyinContext=true;
    if(pinyinContext)for(auto&t:out)if(t.s=="you"||t.s=="an")t.keep=false;
    if(s.starts_with("women are ")||s.starts_with("women in "))out.front().keep=true;
    return out;
}
struct Lexicon{
    struct Entry{string text;int cost;}; std::unordered_map<string,Entry> words;
    // Index single deletions of frequent multisyllable words. Keep every match so
    // competing corrections can be rejected instead of relying on hash iteration order.
    std::unordered_map<string,std::vector<string>> deletions;
    static bool eligible(const string& k,const Entry& e){
        return k.size()>=5 && k.size()<=16 && e.text.size()>=6 && e.cost<=1150;
    }
    std::unordered_set<string> contexts;
    void load(std::istream& in){
        words.clear();deletions.clear();contexts.clear();string l;
        while(std::getline(in,l)){
            auto a=l.find('\t');if(a==string::npos)continue;auto b=l.find('\t',a+1);
            if(b!=string::npos && l.substr(b).ends_with("\tcontext"))contexts.insert(l.substr(0,a));
            if(b!=string::npos&&b>a)words[l.substr(0,a)]={l.substr(a+1,b-a-1),std::atoi(l.c_str()+b+1)};
        }
        for(const auto& [key,e]:words)if(eligible(key,e)){
            for(size_t j=0;j<key.size();j++)if(!j||key[j]!=key[j-1])
                deletions[key.substr(0,j)+key.substr(j+1)].push_back(key);
        }
    }
    struct Match {
        const Entry* entry=nullptr; int cost=INT_MAX,second=INT_MAX;
        void offer(const Entry&e,int penalty){
            int v=e.cost+penalty;
            if(entry==&e){cost=std::min(cost,v);return;}
            if(v<cost){second=cost;cost=v;entry=&e;}else second=std::min(second,v);
        }
        bool confident()const{return entry && second-cost>=90;}
    };
    static bool neighbor(char a,char b){
        static const std::array<string,3> rows={"qwertyuiop","asdfghjkl","zxcvbnm"};
        int ax=0,ay=0,bx=0,by=0;
        for(int y=0;y<3;y++){
            auto i=rows[y].find(a),j=rows[y].find(b);
            if(i!=string::npos){ax=2*int(i)+y;ay=y;}
            if(j!=string::npos){bx=2*int(j)+y;by=y;}
        }
        return a!=b && std::abs(ax-bx)<=2 && std::abs(ay-by)<=1;
    }
    Match correct(const string&w)const{
        Match m;
        if(w.size()<4||w.size()>17)return m;
        // One omitted letter in the input.
        auto missing=deletions.find(w);
        if(missing!=deletions.end())for(const auto& k:missing->second)m.offer(words.at(k),930);
        for(size_t j=0;j<w.size();j++){
            if(j && w[j]==w[j-1])continue;
            string shorter=w.substr(0,j)+w.substr(j+1);
            auto extra=words.find(shorter);
            bool repeated=j+1<w.size()&&w[j]==w[j+1];
            if(extra!=words.end()&&(eligible(extra->first,extra->second)||
               (repeated&&shorter.size()==4&&extra->second.text.size()>=6&&extra->second.cost<=1050)))
                m.offer(extra->second,repeated?610:1040);
            // A substituted key must be physically adjacent. Compare the undeleted
            // spans as the shared deletion signature alone also matches other edits.
            auto it=deletions.find(shorter);
            if(it!=deletions.end())for(const auto& k:it->second){
                if(k.size()==w.size()&&neighbor(w[j],k[j])&&
                   w.compare(0,j,k,0,j)==0&&w.compare(j+1,string::npos,k,j+1,string::npos)==0)
                    m.offer(words.at(k),990);
            }
        }
        string swapped=w;
        for(size_t j=1;j<w.size();j++)if(w[j]!=w[j-1]){
            std::swap(swapped[j],swapped[j-1]);auto it=words.find(swapped);
            if(it!=words.end()&&eligible(it->first,it->second))m.offer(it->second,720);
            std::swap(swapped[j],swapped[j-1]);
        }
        return m;
    }
    struct Step {int cost=INT_MAX;size_t prev=0;const Entry*e=nullptr;};
    string decode(const string&s)const{
        if(s.empty()||s.size()>512||!std::all_of(s.begin(),s.end(),alower))return s;
        const size_t n=s.size();
        std::vector<Step> exact(n+1),best(n+1),partial(n+1);
        exact[0].cost=best[0].cost=partial[0].cost=0;
        auto relax=[](std::vector<Step>&path,size_t i,size_t j,const Entry*e,int cost){
            if(path[i].cost!=INT_MAX && path[i].cost+cost<path[j].cost)
                path[j]={path[i].cost+cost,i,e};
        };
        auto collect=[&](const std::vector<Step>& d){
            string r;for(size_t j=n;j;j=d[j].prev)r=d[j].e->text+r;return r;
        };
        for(size_t i=0;i<n;i++){
            relax(partial,i,i+1,nullptr,650);
            for(size_t j=i+1;j<=std::min(n,i+32);j++){
                auto it=words.find(s.substr(i,j-i));if(it==words.end())continue;
                const auto& e=it->second;relax(exact,i,j,&e,e.cost);relax(partial,i,j,&e,e.cost);
            }
        }
        // Preserve a known whole word, or an exact segmentation composed entirely
        // of well-supported words. A low-frequency one-letter tail can hide a typo.
        if(exact[n].e){
            bool strong=true;
            for(size_t j=n;j;){const auto& t=exact[j];if(j-t.prev<2||t.e->cost>1250)strong=false;j=t.prev;}
            if(strong||words.count(s))return collect(exact);
        }
        for(size_t i=0;i<n;i++)if(best[i].cost!=INT_MAX){
            for(size_t j=i+1;j<=std::min(n,i+32);j++){
                auto w=s.substr(i,j-i);auto it=words.find(w);
                if(it!=words.end())relax(best,i,j,&it->second,it->second.cost);
                else if(j-i>=4&&j-i<=17){auto m=correct(w);if(m.confident())relax(best,i,j,m.entry,m.cost);}
            }
        }
        if(best[n].e){
            if(exact[n].e && best[n].cost+120>=exact[n].cost)return collect(exact);
            return collect(best);
        }
        // No full parse is credible. Recover exact runs, leaving unknown spans
        // verbatim. A short accidental syllable in an English word is not an anchor.
        std::vector<size_t> ends;
        for(size_t j=n;j;j=partial[j].prev)ends.push_back(j);
        std::reverse(ends.begin(),ends.end());
        string out,run;size_t begin=0,covered=0;bool anchor=false;
        auto flush=[&](size_t end){
            if(anchor && end-begin>=5){out+=run;covered+=end-begin;}
            else out+=s.substr(begin,end-begin);
            run.clear();anchor=false;
        };
        for(auto j:ends){const auto& t=partial[j];
            if(t.e){run+=t.e->text;anchor|=j-t.prev>=4 && t.e->text.size()>=6;}
            else{flush(t.prev);out+=s[t.prev];begin=j;}
        }
        flush(n);return covered*2>=n?out:s;
    }
    bool strongPinyin(const string& text) const {
        if(text.size()<5||!std::all_of(text.begin(),text.end(),alower))return false;
        std::vector<bool> reachable(text.size()+1);
        reachable[0]=true;
        for(size_t start=0;start<text.size();++start)if(reachable[start]){
            for(size_t end=start+2;end<=std::min(text.size(),start+32);++end){
                auto word=words.find(text.substr(start,end-start));
                if(word!=words.end()&&word->second.cost<=1250)reachable[end]=true;
            }
        }
        return reachable.back();
    }
    // A leading consonant cluster can be a short literal label. Only detach
    // a suffix if it starts with a common connector at a valid pinyin boundary.
    size_t labelPrefix(const string& text) const {
        const auto vowel=text.find_first_of("aeiouv");
        const size_t limit=std::min(vowel,text.size());
        if(limit<3||!std::all_of(text.begin(),text.end(),letter))return 0;
        if(limit==text.size())return limit;
        for(size_t end=3;end<=limit;++end){
            auto after=text.substr(end);
            if((after.starts_with("deng")||after.starts_with("deshi"))&&
               (after=="deng"||strongPinyin(after)))return end;
        }
        return 0;
    }
    std::vector<Token> mixedTokens(const string& s) const {
        auto ts=tokens(s);
        std::vector<Token> out;
        auto appendLabel=[&](const string& text,size_t end){
            out.push_back({text.substr(0,end),true});
            if(end<text.size())out.push_back({text.substr(end),false});
        };
        for(size_t i=0;i<ts.size();++i){
            const auto& t=ts[i];
            const auto& text=t.s;
            auto first=text.find_first_of("0123456789");
            if(first==string::npos){
                size_t end=t.keep?0:labelPrefix(text);
                if(end)appendLabel(text,end);
                else out.push_back(t);
                continue;
            }
            const auto digit=[](char c){return c>='0'&&c<='9';};
            if(first==0||!std::all_of(text.begin(),text.end(),[&](char c){return alower(c)||digit(c);})){
                out.push_back(t);
                continue;
            }
            std::vector<Step> prefix(first+1);
            prefix[0].cost=0;
            for(size_t a=0;a<first;++a)if(prefix[a].cost!=INT_MAX){
                for(size_t b=a+2;b<=std::min(first,a+32);++b){
                    auto entry=words.find(text.substr(a,b-a));
                    if(entry!=words.end()&&entry->second.cost<=1250&&prefix[a].cost+entry->second.cost<prefix[b].cost)
                        prefix[b]={prefix[a].cost+entry->second.cost,a,&entry->second};
                }
            }
            size_t cut=0;
            for(size_t b=first;b>=5;--b){
                if(first-b>=2&&prefix[b].e&&b-prefix[b].prev>=3){cut=b;break;}
            }
            const size_t afterDigits=text.find_last_of("0123456789")+1;
            const auto suffix=text.substr(afterDigits);
            size_t next=i+1;
            while(next<ts.size()&&ts[next].s==" ")++next;
            // When followed by another recognizable label, 'he' links the two
            // labels. A standalone name ending in 'he' stays untouched.
            const auto secondLabel=suffix.starts_with("he")?suffix.substr(2):string{};
            const auto joinedLabelEnd=labelPrefix(secondLabel);
            const bool beforeSpacedLabel=suffix=="he"&&next<ts.size()&&labelPrefix(ts[next].s);
            const bool connector=beforeSpacedLabel||joinedLabelEnd!=0;
            const bool suffixChinese=strongPinyin(suffix);
            const size_t literalEnd=connector||suffixChinese?afterDigits:text.size();
            if(cut)out.push_back({text.substr(0,cut),false});
            out.push_back({text.substr(cut,literalEnd-cut),true});
            if(connector){
                out.push_back({"he",false});
                if(joinedLabelEnd)appendLabel(secondLabel,joinedLabelEnd);
            }else if(suffixChinese)out.push_back({suffix,false});
        }
        return out;
    }
    string render(const string&s)const{
        if(command(s))return s;
        auto ts=mixedTokens(s);
        // Space in romanized Chinese is optional. Join only explicitly annotated
        // collocations; never cross punctuation, a protected token or a code span.
        for(size_t i=0;i<ts.size();++i){
            if(ts[i].keep||!std::all_of(ts[i].s.begin(),ts[i].s.end(),alower))continue;
            string key=ts[i].s,chosen;size_t end=i;
            for(size_t j=i+1,parts=1;j<ts.size()&&parts<4;){
                if(ts[j].s!=" ")break;
                while(j<ts.size()&&ts[j].s==" ")++j;
                if(j==ts.size()||ts[j].keep||!std::all_of(ts[j].s.begin(),ts[j].s.end(),alower))break;
                key+=ts[j].s;if(key.size()>32)break;
                if(contexts.count(key)){chosen=key;end=j;}
                ++j;++parts;
            }
            if(end>i){ts[i].s=chosen;ts.erase(ts.begin()+i+1,ts.begin()+end+1);}
        }
        bool chinese=false;for(auto&t:ts)if(!t.keep){auto v=decode(t.s);chinese|=v!=t.s;t.s=v;}
        if(!chinese)return s;
        string o;bool space=false;for(auto&t:ts){
            if(t.s==" "){space=true;continue;}auto v=t.s;bool punct=true;
            if(v==",")v="，";else if(v=="?")v="？";else if(v=="!")v="！";else if(v==";")v="；";else if(v==".")v="。";else punct=false;
            bool ascii=!o.empty() && ((unsigned char)o.back()<128 || (unsigned char)v.front()<128);
            if(space&&!o.empty()&&!punct&&ascii&& !o.ends_with("，")&&!o.ends_with("。")&&!o.ends_with("？")&&!o.ends_with("！")&&!o.ends_with("；"))o+=" ";
            o+=v;space=false;
        }return o;
    }
};
struct Mask{
    string input;std::vector<string> saved;bool valid=true;
    explicit Mask(const string&s,const Lexicon*lex=nullptr){
        if(s.find("@@")!=string::npos||command(s)){valid=false;return;}
        for(auto&t:(lex?lex->mixedTokens(s):tokens(s))){if(t.keep){input+="@@"+std::to_string(saved.size())+"@@";saved.push_back(t.s);}else input+=t.s;}
    }
    string restore(const string&s)const{
        if(!valid||s.empty()||s.size()>4096||std::any_of(s.begin(),s.end(),[](unsigned char c){return c<32||c==127;}))return {};
        string r;size_t i=0,n=0;
        for(;;){auto p=s.find("@@",i);r+=s.substr(i,p==string::npos?p:p-i);if(p==string::npos)break;
            string k="@@"+std::to_string(n)+"@@";if(n>=saved.size()||s.compare(p,k.size(),k))return {};r+=saved[n++];i=p+k.size();}
        return n==saved.size()?r:string{};
    }
};
}

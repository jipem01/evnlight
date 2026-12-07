#pragma once
#include <windows.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include <algorithm>
using std::string;
using std::vector;
using std::runtime_error;
namespace fs = std::filesystem;
using Names = vector<string>;
const Names modes={"off","pip","pbp"}, inputs={"dp","hdmi1","hdmi2","auto"};
const Names effects={"off","follow-video","follow-audio","color-shift","color-wave","color-breathing","starry-night","static"};
const Names colors={"rainbow","white","red","rose","magenta","violet","blue","azure","cyan","aqua","green","pear","yellow","orange"};
int indexOf(const Names& options,const string& name){
    auto it=std::find(options.begin(),options.end(),name);
    if(it==options.end()) throw runtime_error("Valeur inconnue : "+name);
    return int(it-options.begin());
}
struct Preset {int mode=0,main=0,second=0; std::map<int,int> lights;};
using Presets=std::map<string,Preset>;
fs::path profile(){
    wchar_t path[32768];
    DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",path,32768);
    if(!n || n>=32768) throw runtime_error("Profil Windows introuvable.");
    return fs::path(path)/L"PhilipsEvnia";
}
fs::path folder(){
    wchar_t path[32768];
    GetModuleFileNameW(nullptr,path,32768);
    return fs::path(path).parent_path();
}
// Reader for the existing preset schema. Its identifiers and enumerations are ASCII.
class Reader {
    string s; size_t p=0;
    void spaces(){p=s.find_first_not_of(" \t\r\n",p); if(p==string::npos)p=s.size();}
    bool eat(char c){spaces(); if(p<s.size() && s[p]==c){++p;return true;} return false;}
    void need(char c){if(!eat(c))throw runtime_error("JSON invalide a la position "+std::to_string(p));}
    string word(){
        need('"'); size_t end=s.find('"',p);
        if(end==string::npos)throw runtime_error("Chaine incomplete.");
        string v=s.substr(p,end-p); p=end+1; return v;
    }
    void display(Preset& v){
        need('['); v.mode=indexOf(modes,word());need(',');v.main=indexOf(inputs,word());need(',');v.second=indexOf(inputs,word());need(']');
        if(v.second==3 || (v.main==3 && v.mode))throw runtime_error("Source auto incompatible.");
    }
    void lighting(Preset& v){
        need('{');
        do{
            string k=word();need(':');
            if(k=="mode")v.lights[0x19]=indexOf(effects,word());
            else if(k=="color")v.lights[0x1a]=indexOf(colors,word());
            else if(k=="intensity"||k=="speed"){
                spaces(); char c=s.at(p++); if(c<'1'||c>'3')throw runtime_error("Niveau hors limites.");
                v.lights[k=="speed"?0x1d:0x1c]=c-'1';
            }else throw runtime_error("Parametre Ambiglow inconnu.");
        }while(eat(',')); need('}');
        if(!v.lights.count(0x19))throw runtime_error("Mode Ambiglow manquant.");
        int m=v.lights.at(0x19);
        if((!m && v.lights.size()>1)||(m<2 && v.lights.count(0x1a))||((m<3||m>6)&&v.lights.count(0x1d)))
            throw runtime_error("Options Ambiglow incompatibles.");
    }
public:
    explicit Reader(string data):s(std::move(data)){if(s.compare(0,3,"\xef\xbb\xbf")==0)p=3;}
    Presets parse(){
        Presets all;need('{');
        do{
            string name=word();need(':'); Preset v;
            if(name.empty()||name.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=string::npos)throw runtime_error("Nom de preset invalide.");
            if(eat('{')){
                bool hasDisplay=false;
                do{string key=word(); need(':');
                    if(key=="display"){display(v);hasDisplay=true;}
                    else if(key=="ambiglow")lighting(v);else throw runtime_error("Champ inconnu.");
                }while(eat(',')); need('}'); if(!hasDisplay)throw runtime_error("Disposition manquante.");
            }else display(v);
            if(!all.emplace(name,v).second)throw runtime_error("Preset en double.");
        }while(eat(',')); need('}');spaces();if(p!=s.size())throw runtime_error("Fin JSON invalide.");return all;
    }
};
Presets load(){
    for(auto path:{profile()/L"evnia-presets.json",folder()/L"evnia-presets.json"}){
        if(!fs::exists(path))continue;
        std::ifstream f(path,std::ios::binary);
        if(!f || fs::file_size(path)>1048576)throw runtime_error("Lecture des presets impossible.");
        return Reader(string(std::istreambuf_iterator<char>(f),{})).parse();
    }
    auto r=FindResourceW(nullptr,MAKEINTRESOURCEW(2),MAKEINTRESOURCEW(10));
    if(!r)throw runtime_error("Presets integres absents.");
    return Reader(string((char*)LockResource(LoadResource(nullptr,r)),SizeofResource(nullptr,r))).parse();
}

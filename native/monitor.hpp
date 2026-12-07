#pragma once
#include "presets.hpp"
#include <cfgmgr32.h>
#include <winusb.h>
#include <wincrypt.h>
#include <sstream>
using Bytes=vector<UCHAR>;
void fail(const string& what){throw runtime_error(what+" (Windows "+std::to_string(GetLastError())+")");}
using Devices=std::map<string,std::wstring>;
string deviceId(const std::wstring& path){
    string ascii(path.begin(),path.end()); // USB device interface paths from this bridge are ASCII.
    BYTE digest[32];DWORD length=32;
    if(!CryptHashCertificate2(L"SHA256",0,nullptr,(BYTE*)ascii.data(),ascii.size(),digest,&length))fail("SHA256");
    string id; const char hex[]="0123456789abcdef";
    for(int i=0;i<8;i++){id+=hex[digest[i]>>4];id+=hex[digest[i]&15];}return id;
}
Devices devices(){
    GUID guid={0xa5dcbf10,0x6530,0x11d2,{0x90,0x1f,0,0xc0,0x4f,0xb9,0x51,0xed}};
    for(int attempt=0;attempt<3;attempt++){
        ULONG count=0;if(CM_Get_Device_Interface_List_SizeW(&count,&guid,nullptr,0)!=CR_SUCCESS)break;
        vector<wchar_t> paths(count);auto rc=CM_Get_Device_Interface_ListW(&guid,nullptr,paths.data(),count,0);
        if(rc==CR_BUFFER_SMALL)continue;
        if(rc!=CR_SUCCESS)break;
        Devices result;
        for(auto p=paths.data();*p;p+=wcslen(p)+1){
            std::wstring lower=p;CharLowerBuffW(lower.data(),lower.size());
            if(lower.find(L"usb#vid_2109&pid_8884#")!=lower.npos)result.emplace(deviceId(lower),p);
        }return result;
    }throw runtime_error("Inventaire USB impossible.");
}
const int primary[]={15,17,18}, secondary[]={47,33,34};
struct State{int mode,sources;};
constexpr bool matchesDisplay(State actual,int mode,int sources){
    const int mask=mode==0?0xff:0xffff;
    return actual.mode==mode && (sources<0 || (actual.sources&mask)==(sources&mask));
}
static_assert(matchesDisplay({0,0x220f},0,0x2f0f), "Secondary is inactive in fullscreen");
static_assert(!matchesDisplay({0,0x2212},0,0x2f0f), "Fullscreen still requires the main source");
static_assert(!matchesDisplay({512,0x220f},512,0x2f0f), "PBP requires both sources");
static_assert(!matchesDisplay({512,0x220f},0,-1), "Auto still requires the requested mode");
int sourceIndex(int value,const int* codes){
    for(int i=0;i<3;i++)if(value==codes[i])return i;
    return -1;
}
string nameAt(const Names& names,int n){return n>=0 && n<int(names.size())?names[n]:"inconnu";}
string describe(State s){
    return nameAt(modes,s.mode%256?-1:s.mode/256)+" | principale "+nameAt(inputs,sourceIndex(s.sources&255,primary))+
        " | secondaire "+nameAt(inputs,sourceIndex(s.sources>>8,secondary));
}
class Monitor{
    HANDLE file; WINUSB_INTERFACE_HANDLE usb=nullptr;
    Bytes transfer(UCHAR type,UCHAR req,USHORT index,Bytes data){
        WINUSB_SETUP_PACKET setup={type,req,0,index,(USHORT)data.size()};ULONG n=0;
        if(!WinUsb_ControlTransfer(usb,setup,data.data(),data.size(),&n,nullptr))fail("Transfert USB");
        if(type==0x40 && n!=data.size())throw runtime_error("Ecriture USB incomplete.");
        data.resize(n);return data;
    }
    void write(UCHAR op,Bytes values){
        Bytes pkt={0x6e,0x51,(UCHAR)(0x81+values.size()),op};pkt.insert(pkt.end(),values.begin(),values.end());
        UCHAR sum=0;for(auto b:pkt)sum^=b;pkt.push_back(sum);transfer(0x40,0xb2,0,pkt);
    }
    Bytes read(Bytes args){
        write(1,args);Sleep(160);auto r=transfer(0xc0,0xa3,0x6f,Bytes(32));Sleep(70);return r;
    }
    void set(UCHAR code,int val){write(3,{code,(UCHAR)(val>>8),(UCHAR)val});}
public:
    explicit Monitor(const std::wstring& path){
        file=CreateFileW(path.c_str(),GENERIC_READ|GENERIC_WRITE,0,nullptr,OPEN_EXISTING,FILE_FLAG_OVERLAPPED,nullptr);
        if(file==INVALID_HANDLE_VALUE)fail("Ouverture USB");
        if(!WinUsb_Initialize(file,&usb)){auto e=GetLastError();CloseHandle(file);SetLastError(e);fail("WinUSB");}
    }
    Monitor(const Monitor&)=delete;
    ~Monitor(){WinUsb_Free(usb);CloseHandle(file);}
    void verify(){
        Bytes prefix={0x6e,0x8e,2,0xfe,0xe9};
        for(int i=0;i<5;i++){
            auto r=read({0xfe,0xe9,13,0,0});
            if(r.size()>5 && std::equal(prefix.begin(),prefix.end(),r.begin())){
                string model(r.begin()+5,std::find(r.begin()+5,r.end(),0));
                if(model!="34M2C5501A")throw runtime_error("Modele incompatible : "+model);
                return;
            }Sleep(350);
        }throw runtime_error("Identification du moniteur impossible.");
    }
    int value(Bytes args,int tries=5){
        for(int i=0;i<tries;i++){
            auto r=read(args);
            if(r.size()>=11 && r[0]==0x6e && r[1]==0x88 && r[2]==2 && !r[3] && r[4]==args[0]){
                int sum=0x50;for(int j=0;j<11;j++)sum^=r[j];if(!sum)return r[8]*256+r[9];
            }if(i+1<tries)Sleep(350);
        }throw runtime_error("Reponse VCP invalide.");
    }
    State state(){return {value({0xa5}),value({0x60})};}
    void automatic(int target){
        set(0xed,target);Sleep(250);if(value({0xed})!=target)throw runtime_error("Source auto non confirmee.");
    }
    State apply(Preset p,bool manual=false){
        auto s=state();
        const int target=p.mode<0?s.mode:p.mode<<8;
        const bool display=p.mode>=0 || p.main>=0 || p.second>=0;
        if(manual && p.main==3 && target!=0)
            throw runtime_error("La source Auto exige le plein ecran. Relire le mode.");
        if(manual && p.second>=0 && target==0 && p.mode<0)
            throw runtime_error("La source secondaire exige PIP ou PBP. Relire le mode.");
        if(manual && !p.lights.empty()){
            const int effect=p.lights.count(0x19)?p.lights.at(0x19):value({0xe2,0xa0,0x19});
            if(effect<0 || effect>=int(effects.size()) ||
                (p.lights.count(0x1a) && effect<2) ||
                (p.lights.count(0x1c) && effect<1) ||
                (p.lights.count(0x1d) && (effect<3 || effect>6)))
                throw runtime_error("Reglage incompatible avec le mode Ambiglow actuel. Relire l'etat.");
        }
        int a=-1;
        if(display && (p.main>=0 || (p.mode>0 && s.mode==0))){
            try{a=value({0xed});}catch(const runtime_error&){if(manual)throw;}
            if(p.main!=3 && a==1)automatic(0);
        }
        // Keep both untouched bytes from this USB transaction, including vendor-specific values.
        int sources=p.main==3 || !display?-1:s.sources;
        if(sources>=0){
            if(p.main>=0)sources=(sources&0xff00)|primary[p.main];
            if(p.second>=0 && target!=0)sources=(sources&255)|(secondary[p.second]<<8);
        }
        auto poll=[&](DWORD timeout,DWORD pause){
            auto start=GetTickCount64();
            bool readable=false;
            do{
                Sleep(pause);
                try{s={value({0xa5},1),value({0x60},1)};}
                catch(const runtime_error&){continue;}
                readable=true;
                if(matchesDisplay(s,target,sources))return true;
            }while(GetTickCount64()-start<timeout);
            if(!readable)throw runtime_error("Aucune reponse VCP valide apres la bascule (A5 / 60).");
            return false;
        };
        if(s.mode!=target){
            set(0xa5,target);
            poll(target==0?4000:2000,250);
            if(s.mode!=target)throw runtime_error("Mode non confirme : "+describe(s));
        }
        if(!matchesDisplay(s,target,sources)){
            int command=target==0?(s.sources&0xff00)|(sources&0xff):sources;
            set(0xec,0x101);Sleep(220);set(0x60,command);Sleep(220);set(0xa4,0xffff);
            if(!poll(5000,350)){
                std::ostringstream error;
                error<<"Sources non confirmees : "<<describe(s)<<" (VCP 60 lu : 0x"<<std::hex<<s.sources
                     <<", demande : 0x"<<command<<").";
                throw runtime_error(error.str());
            }
        }
        if(p.main==3 && a!=1){automatic(1);s=state();}
        for(auto [code,val]:p.lights){
            Bytes query={0xe2,0xa0,(UCHAR)code};if(value(query)==val)continue;
            write(3,{0xe2,0xa0,(UCHAR)code,0,(UCHAR)val});Sleep(350);
            if(value(query)!=val)throw runtime_error("Ambiglow non confirme.");
        }
        return s;
    }
};

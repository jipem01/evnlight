#include "monitor.hpp"
#include <shellapi.h>
#include <memory>
#include <process.h>
using std::wstring;
wstring wide(const string& s){return wstring(s.begin(),s.end());}
string narrow(const wstring& s){return string(s.begin(),s.end());}
struct Result{wstring message;Preset current;bool valid=false;};
string run(string id,string action,Preset preset={},Result* result=nullptr){
    auto d=devices();
    if(id.empty() && d.size()==1)id=d.begin()->first;
    if(!d.count(id))throw runtime_error(d.empty()?"Aucun ecran Evnia detecte.":"Selectionner un ecran avec --device ID.");
    Monitor monitor(d.at(id));monitor.verify();
    if(action=="swap"){
        auto s=monitor.state();preset.mode=s.mode>>8;preset.main=sourceIndex(s.sources>>8,secondary);preset.second=sourceIndex(s.sources&255,primary);
        if((s.mode!=256 && s.mode!=512)||preset.main<0||preset.second<0)throw runtime_error("PIP ou PBP requis.");
    }
    auto state=action=="status"?monitor.state():monitor.apply(preset,action=="manual");
    if(result){
        auto optional=[&](Bytes q){try{return monitor.value(q,1);}catch(const runtime_error&){return -1;}};
        auto& current=result->current;
        current.mode=(state.mode==0||state.mode==256||state.mode==512)?state.mode/256:-1;
        int main=sourceIndex(state.sources&255,primary);
        current.main=current.mode==0 && optional({0xed})==1?3:main;
        current.second=sourceIndex(state.sources>>8,secondary);
        int effect=optional({0xe2,0xa0,0x19});
        if(effect>=0 && effect<int(effects.size())){
            current.lights[0x19]=effect;
            auto readLight=[&](UCHAR code,int max){int n=optional({0xe2,0xa0,code});if(n>=0 && n<max)current.lights[code]=n;};
            if(effect>=1)readLight(0x1c,3);
            if(effect>=2)readLight(0x1a,colors.size());
            if(effect>=3 && effect<=6)readLight(0x1d,3);
        }
        int smart=optional({0xdc}),sync=optional({0xe2,0xa0,0x40});
        const wchar_t* hdr=smart<0?L"indisponible":smart<32?L"profil SDR":smart==32?L"HDR désactivé":
            ((smart>=33 && smart<=36)||smart==48)?L"profil HDR":L"profil inconnu";
        const wchar_t* labels[]={L"DP",L"HDMI 1",L"HDMI 2",L"Auto"};
        auto source=[&](int n){return n>=0 && n<4?labels[n]:L"inconnue";};
        SYSTEMTIME now;GetLocalTime(&now);wchar_t time[16];swprintf(time,16,L"%02u:%02u:%02u",now.wHour,now.wMinute,now.wSecond);
        result->message=wstring(L"34M2C5501A   ·   ")+(current.mode==2?L"PBP":current.mode==1?L"PIP":current.mode==0?L"Plein écran":L"Mode inconnu");
        result->message+=wstring(L"\r\nPrincipale : ")+(current.main==3?L"Auto · ":L"")+source(main);
        if(current.mode>0)result->message+=wstring(L"   ·   Secondaire : ")+source(current.second);
        result->message+=wstring(L"\r\nSmartImage : ")+hdr+L"\r\nAdaptive-Sync : "+(sync==0?L"désactivé":sync==1?L"activé":L"inconnu")+L"\r\nRelevé à "+time;
        result->valid=true;
    }
    return "34M2C5501A | "+describe(state);
}
const char* usage="evnlight.exe notray [--device ID] list-devices | list-presets | status | swap | apply NOM [--dry-run]";
void output(const string& s,bool error=false){
    HANDLE h=GetStdHandle(error?STD_ERROR_HANDLE:STD_OUTPUT_HANDLE);
    if(!h || h==INVALID_HANDLE_VALUE){AttachConsole(ATTACH_PARENT_PROCESS);h=GetStdHandle(error?STD_ERROR_HANDLE:STD_OUTPUT_HANDLE);}
    DWORD n;string line=s+"\r\n";WriteFile(h,line.data(),line.size(),&n,nullptr);
}
int cli(Names args){
    auto it=std::find(args.begin(),args.end(),"--device");string id;
    if(it!=args.end()){if(it+1==args.end())throw runtime_error(usage);id=*(it+1);args.erase(it,it+2);}
    if(args==Names{"list-devices"}){for(auto& item:devices())output(item.first);return 0;}
    if(args==Names{"list-presets"}){for(auto& item:load())output(item.first);return 0;}
    if(args==Names{"--help"} || args.empty()){output(usage);return 0;}
    if(args==Names{"status"}||args==Names{"swap"}){output(run(id,args[0]));return 0;}
    if(args.size()>=2 && args[0]=="apply" && (args.size()==2 || (args.size()==3&&args[2]=="--dry-run"))){
        auto all=load();if(!all.count(args[1]))throw runtime_error("Preset inconnu : "+args[1]);
        auto p=all.at(args[1]);
        if(args.size()==3){output(args[1]+" : "+modes[p.mode]+" / "+inputs[p.main]+" / "+inputs[p.second]+
            (p.lights.count(0x19)?" / Ambiglow "+effects[p.lights.at(0x19)]:""));return 0;}
        output(run(id,"apply",p));return 0;
    }throw runtime_error(usage);
}
#include "dashboard.hpp"
void quickPreset(const string& name){
    if(!presets.count(name)||busy)return;
    if(built){if(screenIds.empty())show();else start("apply",presets.at(name));return;}
    auto found=devices();
    auto target=found.find(rememberedScreen);
    if(target==found.end() && found.size()==1)target=found.begin();
    if(target==found.end()){show(true,false);SetWindowTextW(info,L"Choisir un écran pour ce preset.");return;}
    rememberedScreen=target->first;
    startOn(target->first,"apply",presets.at(name));
}
LRESULT CALLBACK procedure(HWND h,UINT msg,WPARAM wp,LPARAM lp){
    try{
        if(msg==trayEvent){
            if(lp==WM_LBUTTONUP)show();
            if(lp==WM_RBUTTONUP){HMENU menu=CreatePopupMenu();AppendMenuW(menu,MF_STRING,1,L"Ouvrir evnlight");int presetId=200;
                Names names;for(const auto& item:presets){AppendMenuW(menu,busy?MF_GRAYED:MF_STRING,presetId++,wide(item.first).c_str());names.push_back(item.first);}
                AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,busy?MF_GRAYED:MF_STRING,2,L"Quitter");
                POINT pt;GetCursorPos(&pt);SetForegroundWindow(h);int cmd=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,h,nullptr);
                DestroyMenu(menu);if(cmd==1)show();if(cmd==2 && !busy)DestroyWindow(h);if(cmd>=200 && size_t(cmd-200)<names.size())quickPreset(names[cmd-200]);}
            return 0;
        }
        if(msg==WM_TIMER && wp==refreshTimer){
            if(built && !busy && IsWindowVisible(h) && !IsIconic(h) && IsWindowEnabled(h) && row(screenBox)>=0){
                for(HWND box:{screenBox,presetBox,windowsBox,lightBox,colorBox})
                    if(SendMessageW(box,CB_GETDROPPEDSTATE,0,0))return 0;
                start("refresh");
            }
            return 0;
        }
        if(msg==finished){
            std::unique_ptr<Result> r((Result*)lp);busy=false;
            const bool refresh=backgroundRead;backgroundRead=false;
            if(releaseWhenIdle){releaseWhenIdle=false;releasePanel();return 0;}
            if(!built)return 0;
            observedValid=r->valid;
            if(r->valid){observed=r->current;if(!refresh)edited.clear();fill(observed,refresh);}
            rules();SetWindowTextW(info,r->message.c_str());windowsStatus();return 0;
        }
        if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLORBTN){
            HDC dc=(HDC)wp;SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,GetDlgCtrlID((HWND)lp)==91?RGB(0,91,105):RGB(33,45,57));
            return (LRESULT)GetStockObject(WHITE_BRUSH);
        }
        if(msg==WM_PAINT){
            PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);RECT r;GetClientRect(h,&r);
            FillRect(dc,&r,(HBRUSH)GetStockObject(WHITE_BRUSH));
            HBRUSH line=CreateSolidBrush(RGB(209,222,228));RECT divider={397,20,398,r.bottom-20};FillRect(dc,&divider,line);DeleteObject(line);
            HBRUSH accent=CreateSolidBrush(RGB(0,125,140));RECT stripe={0,0,r.right,3};FillRect(dc,&stripe,accent);DeleteObject(accent);
            EndPaint(h,&ps);return 0;
        }
        if(msg==WM_INITMENU && built){
            HMENU bar=GetMenu(h),options=GetSubMenu(bar,1),edit=GetSubMenu(bar,0);
            for(int id:{101,102,103})EnableMenuItem(edit,id,MF_BYCOMMAND|(busy?MF_GRAYED:MF_ENABLED));
            CheckMenuItem(options,104,MF_BYCOMMAND|(minimized()?MF_CHECKED:MF_UNCHECKED));
            CheckMenuItem(options,105,MF_BYCOMMAND|(startsWithWindows()?MF_CHECKED:MF_UNCHECKED));
        }
        if(msg==WM_HOTKEY && wp>=1 && wp<=4){quickPreset(shortcuts[wp-1]);return 0;}
        if(msg==WM_DISPLAYCHANGE && built){displays();return 0;}
        if(msg==WM_COMMAND){
            int id=LOWORD(wp);
            if(!busy && built){
                if(HIWORD(wp)==BN_CLICKED){
                    if(id>=30 && id<=32)edited.insert(30);
                    if(id>=40 && id<=43)edited.insert(40);
                    if(id>=50 && id<=52)edited.insert(50);
                    if(id>=60 && id<=62)edited.insert(60);
                    if(id>=70 && id<=72)edited.insert(70);
                }
                if((id==80 || id==81) && HIWORD(wp)==CBN_SELCHANGE)edited.insert(id);
            }
            if((id>=30 && id<=72 && HIWORD(wp)==BN_CLICKED)||((id==80||id==81) && HIWORD(wp)==CBN_SELCHANGE)){rules();return 0;}
            switch(id){
            case 10:if(HIWORD(wp)==CBN_SELCHANGE){edited.clear();observedValid=false;start("status");}break;
            case 11:detect();break;
            case 13:{auto it=presets.find(presetName());if(it==presets.end())throw runtime_error("Choisir un preset existant.");start("apply",it->second);break;}
            case 14:if(IsWindowEnabled(GetDlgItem(h,14)))start("manual",manualChanges());break;
            case 15:start("swap");break;
            case 16:start("status");break;
            case 17:if(HIWORD(wp)==CBN_SELCHANGE)windowsStatus();break;
            case 101:case 102:case 103:if(!busy)editPreset(id);break;
            case 104:saveFile(L"start-minimized.txt",minimized()?"0":"1");break;
            case 105:{
                HKEY key;LONG rc=RegCreateKeyExW(HKEY_CURRENT_USER,runKey,0,nullptr,0,KEY_SET_VALUE,nullptr,&key,nullptr);
                if(rc!=ERROR_SUCCESS)throw runtime_error("Acces au demarrage de session impossible.");
                auto command=exeCommand();rc=startsWithWindows()?RegDeleteValueW(key,runName):
                    RegSetValueExW(key,runName,0,REG_SZ,(const BYTE*)command.c_str(),(command.size()+1)*sizeof(wchar_t));
                RegCloseKey(key);if(rc!=ERROR_SUCCESS)throw runtime_error("Modification du demarrage impossible.");break;
            }}
            return 0;
        }
        if(msg==WM_CLOSE || (msg==WM_SYSCOMMAND && (wp & 0xfff0)==SC_MINIMIZE)){hidePanel();return 0;}
        if(msg==WM_APP+3){show();return 0;}
        if(msg==WM_DESTROY){DeleteObject(bodyFont);DeleteObject(headingFont);DeleteObject(changedFont);Shell_NotifyIconW(NIM_DELETE,&icon);PostQuitMessage(0);return 0;}
    }catch(const std::exception& e){MessageBoxW(h,wide(e.what()).c_str(),L"evnlight",MB_ICONERROR);return 0;}
    return DefWindowProcW(h,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,PWSTR,int){
    int n;auto argv=CommandLineToArgvW(GetCommandLineW(),&n);Names args;
    for(int i=1;i<n;i++)args.push_back(narrow(argv[i]));LocalFree(argv);
    bool terminal=!args.empty()&&args[0]=="notray";
    try{
        if(terminal){args.erase(args.begin());return cli(args);}
        if(!args.empty() && args!=Names{"--minimized"})throw runtime_error(usage);
        HANDLE mutex=CreateMutexW(nullptr,FALSE,L"Local\\evnlight-native-v1");
        if(!mutex)fail("Instance");
        if(GetLastError()==ERROR_ALREADY_EXISTS){auto existing=FindWindowW(L"EvnlightNative",nullptr);if(existing)PostMessageW(existing,WM_APP+3,0,0);return 0;}
        presets=load();WNDCLASSW c={};c.lpfnWndProc=procedure;c.hInstance=instance;c.lpszClassName=L"EvnlightNative";
        c.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(1));c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.hbrBackground=(HBRUSH)(COLOR_BTNFACE+1);
        RegisterClassW(&c);window=CreateWindowW(c.lpszClassName,L"evnlight",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,909,623,nullptr,nullptr,instance,nullptr);
        if(!window)fail("Fenetre");
        icon.hWnd=window;icon.uID=1;icon.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;icon.hIcon=c.hIcon;icon.uCallbackMessage=trayEvent;wcscpy(icon.szTip,L"evnlight");
        if(!Shell_NotifyIconW(NIM_ADD,&icon))fail("Icone de notification");
        for(int i=0;i<4;i++)if(presets.count(shortcuts[i]))RegisterHotKey(window,i+1,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'1'+i);
        char minimized='0';std::ifstream(profile()/L"start-minimized.txt")>>minimized;
        if(args.empty() && minimized!='1')show();
        MSG m;while(GetMessageW(&m,nullptr,0,0)>0){if(!built || !IsDialogMessageW(window,&m)){TranslateMessage(&m);DispatchMessageW(&m);}}CloseHandle(mutex);return 0;
    }catch(const std::exception& e){if(terminal)output(e.what(),true);else MessageBoxW(nullptr,wide(e.what()).c_str(),L"evnlight",MB_ICONERROR);return 1;}
}

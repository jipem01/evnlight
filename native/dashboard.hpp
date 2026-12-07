#pragma once
#include <set>
std::set<int> edited;
const UINT trayEvent=WM_APP+1,finished=WM_APP+2;
HWND window,screenBox,presetBox,info,windowsBox,lightBox,colorBox,displayInfo;
bool built=false,busy=false;
NOTIFYICONDATAW icon={sizeof(icon)};
Presets presets;
HFONT bodyFont,headingFont,changedFont;
Preset observed;
bool observedValid=false;
vector<string> screenIds;
vector<wstring> displayIds;
string rememberedScreen,rememberedPreset;
wstring rememberedDisplay;
bool releaseWhenIdle=false;
bool backgroundRead=false;
constexpr UINT_PTR refreshTimer=1;
constexpr UINT refreshIntervalMs=15000;
const Names shortcuts={"pc","partage","partage-inverse","pip"};
const wchar_t* modeLabels[]={L"Plein écran",L"PIP",L"PBP"};
const wchar_t* sourceLabels[]={L"DP",L"HDMI 1",L"HDMI 2",L"Auto"};
const wchar_t* levelLabels[]={L"1",L"2",L"3"};
const wchar_t* effectLabels[]={L"Éteint",L"Suivre la vidéo",L"Suivre l’audio",L"Transition de couleurs",L"Vague de couleurs",L"Respiration",L"Nuit étoilée",L"Couleur fixe"};
const wchar_t* colorLabels[]={L"Arc-en-ciel",L"Blanc",L"Rouge",L"Rose",L"Magenta",L"Violet",L"Bleu",L"Azur",L"Cyan",L"Turquoise",L"Vert",L"Vert poire",L"Jaune",L"Orange"};
HWND widget(const wchar_t* type,const wstring& text,int x,int y,int w,int h,int id,DWORD style=0){
    auto ctl=CreateWindowExW(0,type,text.c_str(),WS_CHILD|WS_VISIBLE|style,x,y,w,h,window,(HMENU)(INT_PTR)id,GetModuleHandleW(nullptr),nullptr);
    SendMessageW(ctl,WM_SETFONT,(WPARAM)bodyFont,TRUE);return ctl;
}
void label(const wchar_t* text,int x,int y,int width,bool heading=false,int id=0){
    auto h=widget(L"STATIC",text,x,y,width,heading?32:22,heading?91:id);
    if(heading)SendMessageW(h,WM_SETFONT,(WPARAM)headingFont,TRUE);
}
HWND box(int id,int x,int y,int width,bool edit=false){
    return widget(L"COMBOBOX",L"",x,y,width,280,id,WS_TABSTOP|WS_VSCROLL|(edit?CBS_DROPDOWN:CBS_DROPDOWNLIST));
}
void button(int id,const wchar_t* text,int x,int y,int w){widget(L"BUTTON",text,x,y,w,30,id,WS_TABSTOP);}
void add(HWND h,const wstring& v){SendMessageW(h,CB_ADDSTRING,0,(LPARAM)v.c_str());}
int row(HWND h){return int(SendMessageW(h,CB_GETCURSEL,0,0));}
void selectRow(HWND h,int n){SendMessageW(h,CB_SETCURSEL,n,0);}
string presetName(){
    int n=GetWindowTextLengthW(presetBox);wstring buf(n+1,0);GetWindowTextW(presetBox,buf.data(),n+1);
    buf.resize(n);return narrow(buf);
}
void refreshPresets(string name={}){
    SendMessageW(presetBox,CB_RESETCONTENT,0,0);int i=0,selected=0;
    for(auto& it:presets){add(presetBox,wide(it.first));if(it.first==name)selected=i;++i;}
    selectRow(presetBox,selected);
}
void radios(int id,int y,const wchar_t* caption,const wchar_t* const* names,int count){
    label(caption,420,y+3,130,false,200+id);
    int x=553;
    HDC dc=GetDC(window);auto previous=SelectObject(dc,bodyFont);
    for(int i=0;i<count;i++){
        SIZE size={};GetTextExtentPoint32W(dc,names[i],lstrlenW(names[i]),&size);
        int width=(std::max)(79,static_cast<int>(size.cx)+32);
        widget(L"BUTTON",names[i],x,y,width,24,id+i,BS_AUTORADIOBUTTON|(i?0:WS_GROUP|WS_TABSTOP));
        x+=width+4;
    }
    SelectObject(dc,previous);ReleaseDC(window,dc);
    CheckRadioButton(window,id,id+count-1,id);
}
int checked(int id,int n){for(int i=0;i<n;i++)if(IsDlgButtonChecked(window,id+i)==BST_CHECKED)return i;return -1;}
void enabled(int id,bool on){EnableWindow(GetDlgItem(window,id),on);}
int fieldValue(const Preset& p,int id){
    if(id==30)return p.mode;
    if(id==40)return p.main;
    if(id==50)return p.second;
    int code=id==80?0x19:id==81?0x1a:id==60?0x1c:0x1d;
    auto it=p.lights.find(code);return it==p.lights.end()?-1:it->second;
}
Preset manualChanges();
void updateDifferences(){
    auto draft=manualChanges();bool any=false;
    for(int id:{30,40,50,80,81,60,70}){
        int desired=fieldValue(draft,id),actual=fieldValue(observed,id);
        if(observedValid && desired>=0 && desired==actual)edited.erase(id);
        bool changed=observedValid && desired>=0 && desired!=actual;
        any|=changed;
        SendDlgItemMessageW(window,200+id,WM_SETFONT,(WPARAM)(changed?changedFont:bodyFont),TRUE);
    }
    enabled(14,any && !busy && !screenIds.empty());
}
void rules(){
    int mode=checked(30,3),effect=row(lightBox);
    bool device=!screenIds.empty()&&!busy;
    for(int id:{10,11,12,17})enabled(id,!busy);
    for(int id:{13,14,15,16})enabled(id,device);
    for(int i=0;i<3;i++){enabled(30+i,!busy);enabled(40+i,!busy);enabled(50+i,!busy && mode>0);}
    enabled(43,!busy && mode==0);
    if(mode>0 && checked(40,4)==3)CheckRadioButton(window,40,43,40);
    EnableWindow(lightBox,!busy);EnableWindow(colorBox,!busy && effect>=2);
    for(int i=0;i<3;i++){enabled(60+i,!busy && effect>0);enabled(70+i,!busy && effect>=3 && effect<=6);}
    updateDifferences();
}
Preset manual(){
    Preset p{checked(30,3),checked(40,4),checked(50,3),{}};
    if(p.mode==0 && p.second<0)p.second=0;
    if(p.mode<0||p.main<0||p.second<0)throw runtime_error("Choisir le mode et les sources.");
    int e=row(lightBox);
    if(e>=0){p.lights[0x19]=e;
        if(e>=2 && row(colorBox)>=0)p.lights[0x1a]=row(colorBox);
        int level=checked(60,3),speed=checked(70,3);
        if(e && level>=0)p.lights[0x1c]=level;
        if(e>=3 && e<=6 && speed>=0)p.lights[0x1d]=speed;
    }return p;
}
Preset manualChanges(){
    Preset p{-1,-1,-1,{}};
    if(edited.count(30))p.mode=checked(30,3);
    if(edited.count(40))p.main=checked(40,4);
    if(edited.count(50) && checked(30,3)>0)p.second=checked(50,3);
    int effect=row(lightBox);
    if(edited.count(80) && effect>=0)p.lights[0x19]=effect;
    if(edited.count(81) && effect>=2 && row(colorBox)>=0)p.lights[0x1a]=row(colorBox);
    if(edited.count(60) && effect>=1 && checked(60,3)>=0)p.lights[0x1c]=checked(60,3);
    if(edited.count(70) && effect>=3 && effect<=6 && checked(70,3)>=0)p.lights[0x1d]=checked(70,3);
    return p;
}
void checkChoice(int base,int count,int selected){
    for(int i=0;i<count;i++)CheckDlgButton(window,base+i,i==selected?BST_CHECKED:BST_UNCHECKED);
}
void fill(const Preset& p,bool preserve=false){
    if(!preserve || !edited.count(30))checkChoice(30,3,p.mode);
    if(!preserve || !edited.count(40))checkChoice(40,4,p.main);
    if(!preserve || !edited.count(50))checkChoice(50,3,p.second);
    auto v=[&](int code){auto i=p.lights.find(code);return i==p.lights.end()?-1:i->second;};
    if(!preserve || !edited.count(80))selectRow(lightBox,v(0x19));
    if(!preserve || !edited.count(81))selectRow(colorBox,v(0x1a));
    if(!preserve || !edited.count(60))checkChoice(60,3,v(0x1c));
    if(!preserve || !edited.count(70))checkChoice(70,3,v(0x1d));
    rules();
}
void windowsStatus(){
    int i=row(windowsBox);DEVMODEW dm={};dm.dmSize=sizeof(dm);
    wstring text=L"Choisir l’affichage Windows associé.";
    if(i>0 && size_t(i)<=displayIds.size() && EnumDisplaySettingsW(displayIds[i-1].c_str(),ENUM_CURRENT_SETTINGS,&dm)){
        text=std::to_wstring(dm.dmPelsWidth)+L" × "+std::to_wstring(dm.dmPelsHeight);
        if(dm.dmDisplayFrequency>1)text+=L"   ·   "+std::to_wstring(dm.dmDisplayFrequency)+L" Hz";
    }
    SetWindowTextW(displayInfo,text.c_str());
}
void displays(){
    int old=row(windowsBox);wstring previous=old>0 && size_t(old)<=displayIds.size()?displayIds[old-1]:rememberedDisplay;
    SendMessageW(windowsBox,CB_RESETCONTENT,0,0);displayIds.clear();add(windowsBox,L"Choisir un affichage…");int chosen=0;
    DISPLAY_DEVICEW d={};d.cb=sizeof(d);
    for(int i=0;EnumDisplayDevicesW(nullptr,i,&d,0);i++){
        if(!(d.StateFlags&DISPLAY_DEVICE_ATTACHED_TO_DESKTOP))continue;
        displayIds.push_back(d.DeviceName);add(windowsBox,wstring(d.DeviceName)+(d.StateFlags&DISPLAY_DEVICE_PRIMARY_DEVICE?L" · principal":L""));
        if(previous==d.DeviceName)chosen=displayIds.size();
    }
    selectRow(windowsBox,screenIds.size()==1 && displayIds.size()==1?1:chosen);windowsStatus();
}
void start(string action,Preset p={});
void detect(bool read=true){
    edited.clear();observedValid=false;
    int old=row(screenBox);string previous=old>=0 && size_t(old)<screenIds.size()?screenIds[old]:rememberedScreen;
    auto d=devices();screenIds.clear();SendMessageW(screenBox,CB_RESETCONTENT,0,0);int chosen=0;
    for(auto& it:d){if(it.first==previous)chosen=screenIds.size();screenIds.push_back(it.first);
        add(screenBox,L"Evnia "+std::to_wstring(screenIds.size())+L" · "+wide(it.first));}
    selectRow(screenBox,chosen);displays();rules();
    if(screenIds.empty())SetWindowTextW(info,L"Aucun écran Evnia détecté.");else if(read)start("status");
}
const wchar_t* runKey=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
const wchar_t* runName=L"PhilipsEvniaController";
wstring exeCommand(){wchar_t path[32768];GetModuleFileNameW(nullptr,path,32768);return L"\""+wstring(path)+L"\"";}
bool startsWithWindows(){wchar_t value[32768];DWORD size=sizeof(value);return RegGetValueW(HKEY_CURRENT_USER,runKey,runName,RRF_RT_REG_SZ,nullptr,value,&size)==ERROR_SUCCESS && exeCommand()==value;}
bool minimized(){char c=0;std::ifstream(profile()/L"start-minimized.txt")>>c;return c=='1';}
void saveFile(const wchar_t* file,const string& data){
    fs::create_directories(profile());auto dest=profile()/file;
    auto tmp=dest.wstring()+L"."+std::to_wstring(GetCurrentProcessId())+L".tmp";
    std::ofstream out(fs::path(tmp),std::ios::binary);out<<data;out.close();
    if(!out || !MoveFileExW(tmp.c_str(),dest.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        DeleteFileW(tmp.c_str());throw runtime_error("Enregistrement du profil impossible.");}
}
void savePresets(const Presets& next){
    std::ostringstream s;s<<"{";bool comma=false;
    for(auto& [key,p]:next){if(comma)s<<",";comma=true;
        s<<"\n\""<<key<<"\": {\"display\":[\""<<modes.at(p.mode)<<"\",\""<<inputs.at(p.main)<<"\",\""<<inputs.at(p.second)<<"\"]";
        if(!p.lights.empty()){s<<",\"ambiglow\":{\"mode\":\""<<effects.at(p.lights.at(0x19))<<"\"";
            for(auto [code,v]:p.lights){if(code==0x1a)s<<",\"color\":\""<<colors.at(v)<<"\"";if(code==0x1c)s<<",\"intensity\":"<<v+1;if(code==0x1d)s<<",\"speed\":"<<v+1;}
            s<<"}";}s<<"}";}
    s<<"\n}\n";Reader(s.str()).parse();saveFile(L"evnia-presets.json",s.str());presets=next;
}
void editPreset(int cmd){
    string key=presetName();
    if(key.empty()||key.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")!=string::npos)
        throw runtime_error("Saisir un nom de preset (a-z, 0-9, tiret ou underscore).");
    if(cmd==101){edited={30,40,50,60,70,80,81};fill(presets.at(key));return;}
    auto next=presets;
    if(cmd==103){if(!next.count(key)||next.size()==1)throw runtime_error("Conserver au moins un preset.");
        if(MessageBoxW(window,(L"Supprimer « "+wide(key)+L" » ?").c_str(),L"Presets",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        next.erase(key);
    }else{
        if(next.count(key)&&MessageBoxW(window,(L"Remplacer les réglages de « "+wide(key)+L" » ?").c_str(),L"Presets",MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        next[key]=manual();
    }
    savePresets(next);refreshPresets(key);
}
void menuBar(){
    auto bar=CreateMenu(),p=CreatePopupMenu(),o=CreatePopupMenu();
    AppendMenuW(p,MF_STRING,101,L"Charger le preset dans les réglages");
    AppendMenuW(p,MF_STRING,102,L"Enregistrer les réglages sous le nom saisi");
    AppendMenuW(p,MF_STRING,103,L"Supprimer le preset sélectionné");
    AppendMenuW(o,MF_STRING,104,L"Démarrer minimisé");AppendMenuW(o,MF_STRING,105,L"Lancer à l’ouverture de ma session");
    AppendMenuW(bar,MF_POPUP,(UINT_PTR)p,L"&Presets");AppendMenuW(bar,MF_POPUP,(UINT_PTR)o,L"&Options");SetMenu(window,bar);
}
void show(bool visible=true,bool read=true){
    releaseWhenIdle=false;
    if(!built){
        bodyFont=CreateFontW(-15,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        headingFont=CreateFontW(-21,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        changedFont=CreateFontW(-15,0,0,0,FW_BOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
        menuBar();
        label(L"Mon écran",24,20,350,true);label(L"Écran USB",24,65,125);
        screenBox=box(10,24,90,252);button(11,L"Détecter",285,87,92);
        label(L"Preset",24,140,110);presetBox=box(12,24,165,252,true);refreshPresets(rememberedPreset);button(13,L"Appliquer",285,162,92);
        label(L"État de l’écran",24,221,345,true);info=widget(L"STATIC",L"",24,261,356,114,0);
        button(16,L"Lire l’état",24,378,113);button(15,L"Inverser les sources",148,378,183);
        label(L"Affichage Windows",24,430,350,true);windowsBox=box(17,24,469,354);
        displayInfo=widget(L"STATIC",L"",24,508,357,30,0);
        label(L"Réglages de l’écran",420,20,460,true);
        radios(30,76,L"Mode vidéo",modeLabels,3);radios(40,117,L"Source principale",sourceLabels,4);radios(50,158,L"Source secondaire",sourceLabels,3);
        label(L"Ambiglow",420,221,440,true);
        label(L"Mode",420,272,125,false,280);lightBox=box(80,553,267,302);for(auto t:effectLabels)add(lightBox,t);
        label(L"Couleur",420,312,125,false,281);colorBox=box(81,553,307,302);for(auto t:colorLabels)add(colorBox,t);
        radios(60,350,L"Intensité",levelLabels,3);radios(70,391,L"Vitesse",levelLabels,3);
        button(14,L"Appliquer à l’écran",673,470,182);built=true;detect(read);
    }
    if(visible){
        ShowWindow(window,SW_RESTORE);SetForegroundWindow(window);
        SetTimer(window,refreshTimer,refreshIntervalMs,nullptr);
    }
}
struct Job{string id,action;Preset target;};

unsigned __stdcall worker(void* raw){
    std::unique_ptr<Job> j((Job*)raw);auto r=std::make_unique<Result>();
    try{run(j->id,j->action,j->target,r.get());}catch(const std::exception& e){r->message=wide(e.what());}
    if(PostMessageW(window,finished,0,(LPARAM)r.get()))r.release();return 0;
}
void startOn(const string& device,string action,Preset p){
    if(busy)return;
    bool refresh=action=="refresh";
    auto job=new Job{device,refresh?"status":action,p};auto thread=_beginthreadex(nullptr,0,worker,job,0,nullptr);
    if(!thread){delete job;throw runtime_error("Lancement impossible.");}CloseHandle((HANDLE)thread);
    busy=true;backgroundRead=refresh;if(built){rules();if(!refresh)SetWindowTextW(info,L"Lecture de l’écran…");
    }
}

void start(string action,Preset p){
    int i=row(screenBox);
    if(i<0)throw runtime_error("Choisir un ecran USB.");
    startOn(screenIds.at(i),action,p);
}
void releasePanel(){
    if(!built)return;
    int i=row(screenBox);
    rememberedScreen=i>=0 && size_t(i)<screenIds.size()?screenIds[i]:"";
    rememberedPreset=presetName();i=row(windowsBox);
    rememberedDisplay=i>0 && size_t(i)<=displayIds.size()?displayIds[i-1]:L"";
    built=false;edited.clear();
    while(HWND child=GetWindow(window,GW_CHILD))DestroyWindow(child);
    if(HMENU menu=GetMenu(window)){SetMenu(window,nullptr);DestroyMenu(menu);}
    DeleteObject(bodyFont);DeleteObject(headingFont);DeleteObject(changedFont);bodyFont=headingFont=changedFont=nullptr;observedValid=false;
    screenBox=presetBox=info=windowsBox=lightBox=colorBox=displayInfo=nullptr;
    vector<string>().swap(screenIds);vector<wstring>().swap(displayIds);
}
void hidePanel(){
    KillTimer(window,refreshTimer);
    ShowWindow(window,SW_HIDE);
    releaseWhenIdle=busy;
    if(!busy)releasePanel();
}

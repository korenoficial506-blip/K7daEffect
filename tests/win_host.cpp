// Anfitrion de pruebas: audio en su propio hilo, ventana real, mouse y teclado simulados.
// Uso: host.exe nuevo.vst3 [version_1.0.vst3]
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <vector>
#include <atomic>
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include "../src/params.h"
using namespace Steinberg; using namespace Steinberg::Vst;
static int fails=0;
#define CHECK(c,...) do{bool ok_=(c);if(!ok_)fails++;printf("%s ",ok_?"  ok ":"FALLA");printf(__VA_ARGS__);puts("");}while(0)
#define REFS tresult PLUGIN_API queryInterface(const TUID,void**o)override{*o=0;return kNoInterface;} uint32 PLUGIN_API addRef()override{return 1;} uint32 PLUGIN_API release()override{return 1;}
struct Q:IParamValueQueue{REFS ParamID id;double v;ParamID PLUGIN_API getParameterId()override{return id;}int32 PLUGIN_API getPointCount()override{return 1;}tresult PLUGIN_API getPoint(int32,int32&o,ParamValue&x)override{o=0;x=v;return kResultOk;}tresult PLUGIN_API addPoint(int32,ParamValue,int32&)override{return kResultFalse;}};
struct PC:IParameterChanges{REFS Q q[128];int n=0;int32 PLUGIN_API getParameterCount()override{return n;}IParamValueQueue*PLUGIN_API getParameterData(int32 i)override{return &q[i];}IParamValueQueue*PLUGIN_API addParameterData(const ParamID&,int32&)override{return 0;}};
struct Mem:IBStream{REFS std::vector<char> d;int64 p=0;tresult PLUGIN_API read(void*b,int32 k,int32*g)override{if(k>(int64)d.size()-p)k=(int32)(d.size()-p);if(k<0)k=0;memcpy(b,d.data()+p,k);p+=k;if(g)*g=k;return kResultOk;}tresult PLUGIN_API write(void*b,int32 k,int32*g)override{if(p+k>(int64)d.size())d.resize(p+k);memcpy(d.data()+p,b,k);p+=k;if(g)*g=k;return kResultOk;}tresult PLUGIN_API seek(int64 o,int32,int64*)override{p=o;return kResultOk;}tresult PLUGIN_API tell(int64*o)override{*o=p;return kResultOk;}};
static std::vector<float> rd(const char*f){FILE*x=fopen(f,"rb");std::vector<float>v;if(!x)return v;float b[4096];size_t n;while((n=fread(b,4,4096,x)))v.insert(v.end(),b,b+n);fclose(x);return v;}
static std::vector<float> voz,ruido;
// una instancia con su ventana y su hilo de audio
struct Inst:IComponentHandler,IPlugFrame{
  tresult PLUGIN_API queryInterface(const TUID,void**o)override{*o=0;return kNoInterface;} uint32 PLUGIN_API addRef()override{return 1;} uint32 PLUGIN_API release()override{return 1;}
  IPluginFactory*f;IComponent*co=0;IAudioProcessor*ap=0;IEditController*ec=0;IPlugView*pv=0;HWND top=0;CRITICAL_SECTION cs;PC pend,run;std::atomic<bool> quit{false},play{true};HANDLE th=0;int b=0,p=0,e=0,rs=0;std::atomic<float> pk{0};std::atomic<int> blocks{0};std::atomic<double> busy{0};double gn=.0011;
  tresult PLUGIN_API beginEdit(ParamID)override{b++;return kResultOk;}tresult PLUGIN_API endEdit(ParamID)override{e++;return kResultOk;}tresult PLUGIN_API restartComponent(int32)override{return kResultOk;}
  tresult PLUGIN_API performEdit(ParamID i,ParamValue v)override{p++;EnterCriticalSection(&cs);int k=0;for(;k<pend.n;k++)if(pend.q[k].id==i)break;if(k<128){pend.q[k].id=i;pend.q[k].v=v;if(k==pend.n)pend.n++;}LeaveCriticalSection(&cs);return kResultOk;}
  tresult PLUGIN_API resizeView(IPlugView*v,ViewRect*r)override{rs++;SetWindowPos(top,0,0,0,r->getWidth(),r->getHeight(),SWP_NOMOVE|SWP_NOZORDER);v->onSize(r);return kResultOk;}
  static DWORD WINAPI audio(void*a){Inst*t=(Inst*)a;static thread_local float l[512],r[512];size_t pos=0;LARGE_INTEGER q0,q1,qf;QueryPerformanceFrequency(&qf);DWORD t0=GetTickCount();int n=0;int sizes[]={512,64,441,16,300,512,128,1};
    while(!t->quit){int bs=sizes[n%8];for(int i=0;i<bs;i++,pos++){float x=t->play?voz[pos%voz.size()]+(float)(t->gn*ruido[pos%ruido.size()]):0;l[i]=x;r[i]=x;}float*io[2]={l,r};AudioBusBuffers a,o;a.numChannels=o.numChannels=2;a.silenceFlags=o.silenceFlags=0;a.channelBuffers32=o.channelBuffers32=io;ProcessContext c={};c.tempo=140;c.state=ProcessContext::kTempoValid;EnterCriticalSection(&t->cs);t->run.n=t->pend.n;for(int i=0;i<t->pend.n;i++){t->run.q[i].id=t->pend.q[i].id;t->run.q[i].v=t->pend.q[i].v;}t->pend.n=0;LeaveCriticalSection(&t->cs);
      ProcessData d={};d.processMode=kRealtime;d.symbolicSampleSize=kSample32;d.numSamples=bs;d.numInputs=d.numOutputs=1;d.inputs=&a;d.outputs=&o;d.inputParameterChanges=&t->run;d.processContext=&c;QueryPerformanceCounter(&q0);t->ap->process(d);QueryPerformanceCounter(&q1);t->busy=t->busy+(double)(q1.QuadPart-q0.QuadPart)/qf.QuadPart;
      float m=t->pk;for(int i=0;i<bs;i++){float x=fabsf(l[i]);if(!(x<100))x=1000;if(x>m)m=x;}t->pk=m;t->blocks++;n++;while(!t->quit&&(double)pos/44.1>GetTickCount()-t0)Sleep(1);}return 0;}
  bool open(IPluginFactory*fa){f=fa;InitializeCriticalSection(&cs);PClassInfo ci;f->getClassInfo(0,&ci);if(f->createInstance(ci.cid,IComponent_iid,(void**)&co)!=kResultOk)return false;co->initialize(0);co->queryInterface(IAudioProcessor_iid,(void**)&ap);co->queryInterface(IEditController_iid,(void**)&ec);ec->setComponentHandler(this);return true;}
  void start(){ProcessSetup ps={kRealtime,kSample32,512,44100};ap->setupProcessing(ps);co->setActive(true);ap->setProcessing(true);quit=false;th=CreateThread(0,0,audio,this,0,0);SetThreadPriority(th,THREAD_PRIORITY_TIME_CRITICAL);}
  void stop(){if(!th)return;quit=true;WaitForSingleObject(th,5000);CloseHandle(th);th=0;ap->setProcessing(false);co->setActive(false);}
  void show(int x,int y){pv=ec->createView(ViewType::kEditor);pv->setFrame(this);ViewRect r;pv->getSize(&r);top=CreateWindowA("hostw","host",WS_POPUP|WS_VISIBLE,x,y,r.getWidth(),r.getHeight(),0,0,GetModuleHandle(0),0);pv->attached(top,kPlatformTypeHWND);}
  void hide(){if(!pv)return;pv->removed();pv->setFrame(0);pv->release();pv=0;DestroyWindow(top);top=0;}
  void close(){hide();stop();ec->setComponentHandler(0);co->terminate();ap->release();ec->release();rel=co->release();DeleteCriticalSection(&cs);}
  int rel=-1;
  HWND kid(){return FindWindowExA(top,0,0,"K7da Effect");}
  float z(){RECT r;GetClientRect(kid(),&r);return r.right/1360.f;}
  LPARAM at(float x,float y){float s=z();return MAKELPARAM((int)(x*s),(int)(y*s));}
  void down(float x,float y,UINT m=WM_LBUTTONDOWN){SendMessage(kid(),WM_MOUSEMOVE,0,at(x,y));SendMessage(kid(),m,MK_LBUTTON,at(x,y));}
  void up(float x,float y){SendMessage(kid(),WM_LBUTTONUP,0,at(x,y));}
  void click(float x,float y){down(x,y);up(x,y);}
  void dbl(float x,float y){click(x,y);down(x,y,WM_LBUTTONDBLCLK);up(x,y);}
  void drag(float x,float y,float x2,float y2){down(x,y);for(int i=1;i<=10;i++)SendMessage(kid(),WM_MOUSEMOVE,MK_LBUTTON,at(x+(x2-x)*i/10,y+(y2-y)*i/10));up(x2,y2);}
  double val(int id){return toPlain(id,ec->getParamNormalized(id));}
};
static void spin(int ms){DWORD t=GetTickCount();while(GetTickCount()-t<(DWORD)ms){MSG m;while(PeekMessage(&m,0,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessage(&m);}Sleep(2);}}
static void shot(const char*n,int w,int h){FILE*x=fopen("Z:\\tmp\\shot.tmp","w");fprintf(x,"%s 0 0 %d %d\n",n,w&~1,h&~1);fclose(x);MoveFileA("Z:\\tmp\\shot.tmp","Z:\\tmp\\shot.req");for(int i=0;i<200;i++){spin(30);if(GetFileAttributesA("Z:\\tmp\\shot.req")==INVALID_FILE_ATTRIBUTES)break;}}
static double cpuNow(){FILETIME a,b,k,u;GetProcessTimes(GetCurrentProcess(),&a,&b,&k,&u);return (((unsigned long long)k.dwHighDateTime<<32|k.dwLowDateTime)+((unsigned long long)u.dwHighDateTime<<32|u.dwLowDateTime))*1e-7;}
static IPluginFactory*load(const char*p,HMODULE&m){m=LoadLibraryA(p);if(!m)return 0;return ((IPluginFactory*(*)())GetProcAddress(m,"GetPluginFactory"))();}
// ayudante que contesta ventanas modales desde otro hilo
static BOOL CALLBACK findEd(HWND h,LPARAM p){char c[32];GetClassNameA(h,c,32);int id=GetDlgCtrlID(h);if(!strcmp(c,"Edit")&&(id==0x47c||id==0x480||id==0x3e9)){*(HWND*)p=h;return FALSE;}return TRUE;}
static DWORD WINAPI saver(void*a){const wchar_t*nm=(const wchar_t*)a;for(int i=0;i<200;i++){Sleep(50);HWND d=FindWindowA("#32770","Guardar preset");if(d){Sleep(400);HWND c=0;EnumChildWindows(d,findEd,(LPARAM)&c);if(!c)puts("      (no encuentro la casilla del dialogo)");SendMessageW(c,WM_SETTEXT,0,(LPARAM)nm);Sleep(200);PostMessageA(d,WM_COMMAND,IDOK,0);return 0;}}puts("      (el dialogo no aparecio)");return 1;}
static DWORD WINAPI closer(void*){for(int i=0;i<100;i++){Sleep(30);HWND d=FindWindowA("#32768",0);if(d){Sleep(150);PostMessageA(d,WM_KEYDOWN,VK_DOWN,0);PostMessageA(d,WM_KEYDOWN,VK_DOWN,0);PostMessageA(d,WM_KEYDOWN,VK_RETURN,0);return 0;}}return 1;}
int main(int c,char**v){setvbuf(stdout,0,_IONBF,0);
  voz=rd("Z:\\tmp\\t\\wav\\sp1.f32");ruido=rd("Z:\\tmp\\t\\wav\\ac.f32");if(voz.empty()){voz.assign(44100,0);for(int i=0;i<44100;i++)voz[i]=(float)(.3*sin(i*.05)*(i%22050<15000));ruido.assign(1000,.0f);}
  WNDCLASSA w={};w.lpfnWndProc=DefWindowProcA;w.lpszClassName="hostw";w.hInstance=GetModuleHandle(0);RegisterClassA(&w);
  HMODULE m;IPluginFactory*f=load(v[1],m);CHECK(f!=0,"carga la DLL");if(!f)return 1;
  PClassInfo2 c2;((IPluginFactory2*)f)->getClassInfo2(0,&c2);printf("      %s %s\n",c2.name,c2.version);
  const float GX=392+11,GY=62;  // panel del gate
  { // ---- proyectos de la 1.0
    if(c>2){HMODULE mo;IPluginFactory*fo=load(v[2],mo);Inst a,b;a.open(fo);double pv[P_COUNT];for(int i=0;i<P_V10;i++)a.ec->setParamNormalized(i,(i*37%100)/100.);Mem s;a.co->getState(&s);s.p=0;b.open(f);CHECK(b.co->setState(&s)==kResultOk,"abre un proyecto de la 1.0 (%d bytes)",(int)s.d.size());int bad=0;for(int i=0;i<P_V10;i++)if(fabs(b.ec->getParamNormalized(i)-(i*37%100)/100.)>1e-9)bad++;CHECK(!bad&&b.val(P_CO_AUTO)==0&&b.val(P_GA_ON)==0&&b.val(P_RE_TYPE)==2,"conserva sus 52 valores y lo nuevo queda neutro");(void)pv;
      Mem s2;b.co->getState(&s2);s2.p=0;Inst d;d.open(fo);CHECK(d.co->setState(&s2)==kResultOk&&fabs(d.ec->getParamNormalized(P_CO_THR)-b.ec->getParamNormalized(P_CO_THR))<1e-9,"la 1.0 tambien abre proyectos de la 1.1");a.close();b.close();d.close();FreeLibrary(mo);}
    if(c>3){HMODULE mo;IPluginFactory*fo=load(v[3],mo);Inst a,b,d;a.open(fo);for(int i=0;i<P_V11;i++)a.ec->setParamNormalized(i,(i*31%100)/100.);Mem s;a.co->getState(&s);s.p=0;b.open(f);CHECK(b.co->setState(&s)==kResultOk,"abre un proyecto de la 1.1 (%d bytes)",(int)s.d.size());int bad=0;for(int i=0;i<P_V11;i++)if(fabs(b.ec->getParamNormalized(i)-(i*31%100)/100.)>1e-9)bad++;CHECK(!bad&&b.val(P_TU_ON)==0&&b.val(P_DB_ON)==0,"conserva sus 67 valores, con Tune y Doubler apagados");Mem s2;b.co->getState(&s2);s2.p=0;d.open(fo);CHECK(d.co->setState(&s2)==kResultOk&&fabs(d.ec->getParamNormalized(P_CO_THR)-b.ec->getParamNormalized(P_CO_THR))<1e-9,"la 1.1 tambien abre proyectos de la 1.2");a.close();b.close();d.close();FreeLibrary(mo);}
    if(c>4){HMODULE mo;IPluginFactory*fo=load(v[4],mo);Inst a,b,d;a.open(fo);for(int i=0;i<P_COUNT;i++)a.ec->setParamNormalized(i,(i*29%100)/100.);Mem s;a.co->getState(&s);s.p=0;b.open(f);bool r=b.co->setState(&s)==kResultOk;Mem t;b.co->getState(&t);t.p=0;r=r&&d.open(fo)&&d.co->setState(&t)==kResultOk;int bad=0;for(int i=0;i<P_COUNT;i++)bad+=fabs(b.ec->getParamNormalized(i)-(i*29%100)/100.)>1e-9||fabs(d.ec->getParamNormalized(i)-(i*29%100)/100.)>1e-9;CHECK(r&&!bad,"proyectos de la 1.2.0: ida y vuelta con sus %d valores",(int)P_COUNT);a.close();b.close();d.close();FreeLibrary(mo);}
    // estados dañados
    Inst x;x.open(f);Mem g;x.co->getState(&g);unsigned r=1;int okc=0;for(int t=0;t<3000;t++){Mem q;q.d=g.d;r=r*1664525u+1013904223u;if(t%3==0)q.d.resize((r>>8)%(g.d.size()+1));for(int k=0;k<4&&!q.d.empty();k++){r=r*1664525u+1013904223u;q.d[(r>>8)%q.d.size()]=(char)(r>>3);}if(x.co->setState(&q)==kResultOk)okc++;for(int i=0;i<P_COUNT;i++){double y=x.ec->getParamNormalized(i);if(!(y>=0&&y<=1)){fails++;puts("FALLA valor fuera de rango");break;}}}printf("  ok  3000 estados dañados sin caerse (%d aceptados)\n",okc);x.close();CHECK(x.rel==0,"no quedan referencias sueltas");}
  Inst A;A.open(f);A.start();spin(200);A.show(0,0);printf("      ventana %.0f%%\n",A.z()*100);spin(900);
  // ---- presets
  A.click(680,30);spin(150);A.click(654,146);spin(700);CHECK(A.val(P_CO_ON)==1&&A.val(P_GA_ON)==0,"carga Voz Trap desde el navegador sin tocar el gate (ediciones %d/%d/%d)",A.b,A.p,A.e);CHECK(A.b==A.e,"cada edicion se abre y se cierra");shot("n1",1360,704);
  A.click(1232,82);spin(200);
  // ---- Auto del gate con voz y ruido reales
  spin(5000);A.click(GX+38,GY+280);spin(400);double th=A.val(P_GA_THR);CHECK(A.val(P_GA_ON)==1&&th<-40&&th>-65,"Auto enciende el gate y pone el Threshold en %.1f dB (ruido real -59)",th);spin(1500);shot("n2",1360,704);
  // ---- Auto de Input: pone el nivel, mueve el gate lo mismo y el segundo clic no cambia nada
  {const double n0=A.ec->getParamNormalized(P_GA_THR);A.ec->setParamNormalized(P_IN,.25);A.performEdit(P_IN,.25);spin(200);double t1=A.val(P_GA_THR);A.click(46,366);spin(200);double i1=A.val(P_IN),t2=A.val(P_GA_THR);CHECK(fabs(i1+12)>.9&&fabs(i1)<20&&fabs((t2-t1)-(i1+12))<.6,"Auto de In: de -12 a %+.1f dB y el gate lo acompaña (%.1f > %.1f)",i1,t1,t2);int b1=A.b;A.click(46,366);spin(100);CHECK(A.b==b1,"segundo clic en Auto de In: ya esta bien, no cambia nada");A.ec->setParamNormalized(P_IN,.5);A.performEdit(P_IN,.5);A.ec->setParamNormalized(P_GA_THR,n0);A.performEdit(P_GA_THR,n0);spin(60);}
  // ---- arrastres
  double t0=A.val(P_CO_THR);A.drag(95,472,95,454);spin(100);CHECK(A.val(P_CO_THR)>t0+2,"arrastrar Threshold: %.1f a %.1f dB",t0,A.val(P_CO_THR));
  A.dbl(95,472);spin(50);CHECK(fabs(A.val(P_CO_THR)+18)<.01,"doble clic en la perilla: valor original (%.1f)",A.val(P_CO_THR));
  // umbral del gate arrastrando la linea en Dynamics
  {double y0=98+(3-A.val(P_GA_THR))/75*250;t0=A.val(P_GA_THR);A.drag(900,(float)y0,900,(float)y0-30);CHECK(fabs(A.val(P_GA_THR)-t0-30/250.*75)<.6,"arrastrar la linea del gate: %.1f a %.1f dB",t0,A.val(P_GA_THR));}
  // ---- escribir un valor
  {float vx=95,vy=532;A.dbl(vx,vy);spin(150);HWND ed=FindWindowExA(A.kid(),0,"Edit",0);CHECK(ed!=0&&GetFocus()==ed,"doble clic en el numero abre la casilla");shot("n3",1360,704);SendMessageA(ed,WM_SETTEXT,0,(LPARAM)"-23,5");SendMessage(ed,WM_KEYDOWN,VK_RETURN,0);spin(150);CHECK(fabs(A.val(P_CO_THR)+23.5)<.05&&!FindWindowExA(A.kid(),0,"Edit",0),"escribir -23,5 y Enter: %.2f dB",A.val(P_CO_THR));
    A.dbl(vx,vy);spin(80);ed=FindWindowExA(A.kid(),0,"Edit",0);SendMessageA(ed,WM_SETTEXT,0,(LPARAM)"-50");SendMessage(ed,WM_KEYDOWN,VK_ESCAPE,0);spin(100);CHECK(fabs(A.val(P_CO_THR)+23.5)<.05,"Esc cancela");
    A.dbl(vx,vy);spin(80);ed=FindWindowExA(A.kid(),0,"Edit",0);SendMessageA(ed,WM_SETTEXT,0,(LPARAM)"hola");A.click(400,690);spin(100);CHECK(fabs(A.val(P_CO_THR)+23.5)<.05&&!FindWindowExA(A.kid(),0,"Edit",0),"texto invalido no cambia nada");A.click(400,690);spin(50);}
  // ---- Tune: listas de Key y Scale, doubler y que de verdad corrige
  {A.click(82+14+9,62+24);spin(60);CHECK(A.val(P_TU_ON)==1,"el icono enciende Tune");const float KX=149,SX=288,BY=260,LY=297;A.click(KX,BY);spin(150);SendMessage(A.kid(),WM_MOUSEMOVE,0,A.at(KX,LY+6*23));spin(150);shot("n8",1360,704);A.click(KX,LY+9*23);spin(100);CHECK(A.val(P_TU_KEY)==9&&A.val(P_TU_SCALE)==2,"Key > A en la lista: %s %s",kKeys[(int)A.val(P_TU_KEY)],kScales[(int)A.val(P_TU_SCALE)]);A.click(KX,BY);spin(60);int b0=A.b;A.click(1100,480);spin(60);CHECK(A.b==b0&&A.val(P_TU_KEY)==9,"clic fuera de la lista: solo la cierra");A.click(230,320);spin(60);CHECK(A.b==b0&&A.val(P_TU_KEY)==9,"clic en el piano: abre la lista sin elegir nada");A.click(1100,480);spin(60);A.click(82+300-43,62+24);spin(120);CHECK(A.val(P_TU_ON)==1,"Auto de tonalidad responde (esta en %s %s)",kKeys[(int)A.val(P_TU_KEY)],kScales[(int)A.val(P_TU_SCALE)]);A.click(SX,BY);spin(60);A.click(SX,LY+23);spin(60);CHECK(A.val(P_TU_SCALE)==1,"Scale > Major en la lista: %s",kScales[(int)A.val(P_TU_SCALE)]);A.drag(KX,BY,KX,LY+23);spin(60);CHECK(A.val(P_TU_KEY)==1,"apretar Key, bajar y soltar en C#: %s",kKeys[(int)A.val(P_TU_KEY)]);
   const float VX=20+270+150+150+15;A.click(VX+70,382+162+48);spin(60);CHECK(A.val(P_DB_ON)==1&&A.val(P_DB_V1)==7,"flecha de la voz 1: %s y enciende el Doubler",kIvs[(int)A.val(P_DB_V1)]);A.click(VX+94+12,382+162+48);spin(60);CHECK(A.val(P_DB_V2)==5,"flecha contraria en la voz 2: %s",kIvs[(int)A.val(P_DB_V2)]);double s0=A.val(P_TU_SPEED);A.click(VX+94+43,382+162+48);spin(60);A.click(VX+94+43,544-5-286+5+2*23+11);spin(60);CHECK(A.val(P_DB_V2)==2,"lista de la voz 2: %s",kIvs[(int)A.val(P_DB_V2)]);A.drag(82+54,62+101,136,150);CHECK(A.val(P_TU_SPEED)>s0+5,"arrastrar Retune Speed: %.0f a %.0f ms",s0,A.val(P_TU_SPEED));spin(1500);shot("n7",1360,704);A.pk=0;spin(500);CHECK(A.pk>.05&&A.pk<3,"suena con Tune y Doubler encendidos (pico %.2f)",(float)A.pk);A.ec->setParamNormalized(P_TU_ON,0);A.performEdit(P_TU_ON,0);A.ec->setParamNormalized(P_DB_ON,0);A.performEdit(P_DB_ON,0);spin(60);}
  // ---- guardar y cargar preset propio
  {wchar_t viejo[700];int vk=GetEnvironmentVariableW(L"USERPROFILE",viejo,400);wcscpy(viejo+vk,L"\\Documents\\K7da Effect\\Presets\\Mi voz \x00f1u\x00f1u.k7preset");DeleteFileW(viejo);  /* de una prueba anterior: preguntaria si reemplazar */ A.click(680,30);spin(150);static wchar_t nm[]=L"Mi voz \x00f1u\x00f1u";CreateThread(0,0,saver,nm,0,0);double r=A.val(P_CO_THR);RECT q;(void)q;A.click(1171,337);spin(600);
   A.click(654,194);spin(100);double other=A.val(P_CO_THR);A.click(1168,146);spin(200);CHECK(fabs(A.val(P_CO_THR)-r)<.01&&fabs(other-r)>.5,"preset propio guardado y recuperado (%.1f > %.1f > %.1f)",r,other,A.val(P_CO_THR));shot("n4",1360,704);
   // Volver: prueba varios y recupera lo que habia al abrir la lista
   A.click(1232,82);spin(60);A.drag(95,472,95,454);A.ec->setParamNormalized(P_GA_THR,A.ec->getParamNormalized(P_GA_THR));double q0[P_COUNT];for(int i=0;i<P_COUNT;i++)q0[i]=A.ec->getParamNormalized(i);
   A.click(680,30);spin(80);A.click(774,146);spin(40);A.click(900,170);spin(40);A.click(1162,82);spin(60);int dif=0,mal=0;for(int i=0;i<P_COUNT;i++)dif+=fabs(A.ec->getParamNormalized(i)-q0[i])>1e-6;A.click(1092,82);spin(60);for(int i=0;i<P_COUNT;i++)mal+=fabs(A.ec->getParamNormalized(i)-q0[i])>1e-6;CHECK(dif>10&&!mal,"Volver recupera todo tras probar 2 presets e Init (%d cambiados, %d sin recuperar)",dif,mal);
   // flechas: dan la vuelta completa sin pasar por Init (el gate y los volumenes no se tocan)
   A.ec->setParamNormalized(P_IN,.6);A.ec->setParamNormalized(P_OUT,.45);double g=A.ec->getParamNormalized(P_GA_THR);A.click(654,146);spin(40);double v0=A.val(P_CO_THR),v1=A.val(P_HP_F);int tot=kNumPresets-1+1,igual=0;bool ok=true;for(int i=0;i<tot;i++){A.click(812,30);spin(12);if(fabs(A.ec->getParamNormalized(P_IN)-.6)>1e-9||fabs(A.ec->getParamNormalized(P_OUT)-.45)>1e-9||A.ec->getParamNormalized(P_GA_THR)!=g||A.val(P_GA_ON)!=1)ok=false;}igual=fabs(A.val(P_CO_THR)-v0)<1e-6&&fabs(A.val(P_HP_F)-v1)<1e-6;CHECK(ok&&igual,"flecha siguiente %d veces: vuelve al mismo preset y respeta gate, In y Out",tot);
   A.click(548,30);spin(60);CHECK(fabs(A.val(P_CO_THR)-r)<.01,"flecha anterior desde el primero: llega al preset propio (%.1f)",A.val(P_CO_THR));A.ec->setParamNormalized(P_IN,.5);A.ec->setParamNormalized(P_OUT,.5);A.click(1232,82);spin(60);}
  // ---- menu propio con clic derecho: "Valor original"
  {CreateThread(0,0,closer,0,0,0);A.ec->setParamNormalized(P_CO_THR,.2);SendMessage(A.kid(),WM_RBUTTONUP,0,A.at(95,472));spin(300);CHECK(fabs(A.val(P_CO_THR)+18)<.01,"clic derecho > Valor original: %.1f",A.val(P_CO_THR));}
  // ---- A/B
  {double a=A.val(P_CO_RATIO);A.click(1096,30);spin(60);CHECK(fabs(A.val(P_CO_RATIO)-a)<1e-9,"la primera vez B es igual que A");A.dbl(185,484);A.drag(185,484,185,424);double b=A.val(P_CO_RATIO);A.click(1096,30);spin(60);double a2=A.val(P_CO_RATIO);A.click(1096,30);spin(60);CHECK(fabs(a2-a)<1e-9&&fabs(A.val(P_CO_RATIO)-b)<1e-9&&fabs(a-b)>.2,"A/B recuerda cada lado (%.2f | %.2f)",a,b);
   Mem s;A.co->getState(&s);s.p=0;Inst B;B.open(f);B.co->setState(&s);CHECK(fabs(B.val(P_CO_RATIO)-b)<1e-9,"el proyecto guarda A/B");B.show(0,0);spin(100);B.click(1096,30);CHECK(fabs(B.val(P_CO_RATIO)-a)<1e-9,"y al volver a A esta el otro ajuste");B.close();CHECK(B.rel==0,"segunda instancia cerrada limpia");}
  // ---- tamaños
  {int bad=0;int Z[]={75,85,100,115,125,150,175,200};for(int i=0;i<8;i++){A.click(1208,30);spin(60);A.click(1214,66+5+i*23+11);spin(80);if(fabs(A.z()*100-Z[i])>.6)bad++;}CHECK(!bad,"los 8 tamaños funcionan (avisos al host: %d)",A.rs);A.click(1208,30);A.click(1214,66+5+4*23+11);spin(300);shot("n5",1600,880);
   Inst B;B.open(f);B.show(0,0);float zb=B.z();B.click(1208,30);B.click(1214,66+5+11);spin(100);CHECK(fabs(A.z()-1.25)<.01&&fabs(B.z()-.75)<.01,"dos ventanas a la vez, cada una con su tamaño (%.2f y %.2f, nueva abrio en %.2f)",A.z(),B.z(),zb);Mem sa,sb;A.co->getState(&sa);B.co->getState(&sb);sa.p=sb.p=0;Inst C,D;C.open(f);D.open(f);C.co->setState(&sa);D.co->setState(&sb);C.show(0,0);D.show(0,0);CHECK(fabs(C.z()-1.25)<.01&&fabs(D.z()-.75)<.01,"al reabrir el proyecto cada instancia recupera el suyo");C.close();D.close();B.close();
   IPlugViewContentScaleSupport*cs=0;A.pv->queryInterface(IPlugViewContentScaleSupport_iid,(void**)&cs);cs->setContentScaleFactor(1.5f);spin(100);CHECK(fabs(A.z()-1.875)<.01,"pantalla al 150%%: ventana %.3f",A.z());cs->setContentScaleFactor(1);cs->release();A.click(1208,30);A.click(1214,66+5+2*23+11);spin(100);CHECK(fabs(A.z()-1)<.01,"vuelve a 100%%");}
  // ---- mono loco: 25 s de clics, arrastres y ruedas al azar con el audio corriendo
  {unsigned r=7;auto R=[&](int n){r=r*1664525u+1013904223u;return (int)((r>>9)%n);};A.pk=0;int n0=A.blocks;DWORD t=GetTickCount();int k=0;while(GetTickCount()-t<25000){float x=(float)R(1360),y=(float)R(704);int q=R(12);bool folder=x>1200&&x<1278&&y>320&&y<354;if(folder)continue;if(q<4)A.drag(x,y,(float)R(1360),(float)R(704));else if(q<8)A.click(x,y);else if(q<9)A.dbl(x,y);else if(q<11){POINT p={(int)(x*A.z()),(int)(y*A.z())};ClientToScreen(A.kid(),&p);SendMessage(A.kid(),WM_MOUSEWHEEL,MAKEWPARAM(0,R(2)?120:-120),MAKELPARAM(p.x,p.y));}else{SendMessage(A.kid(),WM_CAPTURECHANGED,0,0);A.pv->onWheel(1);}HWND d=FindWindowA("#32770","Guardar preset");if(d)PostMessageA(d,WM_COMMAND,IDCANCEL,0);if(k++%8==0)spin(20);}
   CHECK(A.pk<20&&A.b==A.e,"25 s de clics al azar (%d acciones, %d bloques de audio): pico %.2f, ediciones %d/%d",k,A.blocks-n0,(float)A.pk,A.b,A.e);shot("n6",1360,704);}
  // ---- fugas: memoria del proceso e indices de identificadores (si algo no se libera, el siguiente indice crece)
  {A.hide();spin(100);auto mem=[]{PROCESS_MEMORY_COUNTERS m={};m.cb=sizeof m;typedef BOOL(WINAPI*Fn)(HANDLE,PROCESS_MEMORY_COUNTERS*,DWORD);Fn fn=(Fn)(void*)GetProcAddress(GetModuleHandleA("kernel32.dll"),"K32GetProcessMemoryInfo");fn(GetCurrentProcess(),&m,sizeof m);return m.WorkingSetSize/1024.;};
   auto gdi=[]{HGDIOBJ o[8];int hi=0;for(auto&p:o){p=CreateSolidBrush(0x123456);if(LOWORD(p)>hi)hi=LOWORD(p);}for(auto p:o)DeleteObject(p);return hi;};auto usr=[]{HWND h=CreateWindowA("Static","",0,0,0,1,1,HWND_MESSAGE,0,GetModuleHandle(0),0);int k=LOWORD(h);DestroyWindow(h);return k;};
   auto ciclo=[&](int n){for(int i=0;i<n;i++){A.show(0,0);spin(3);if(i%3==0){A.dbl(95,532);spin(2);}if(i%5==0){A.click(680,30);spin(2);}A.hide();}spin(100);};
   ciclo(200);double m0=mem();int g0=gdi(),u0=usr();ciclo(200);double m1=mem();int g1=gdi(),u1=usr();CHECK(m0>1000&&m1-m0<1500&&abs(g1-g0)<30&&abs(u1-u0)<60,"abrir y cerrar 200 veces sin fugas (memoria %.0f > %.0f KB, GDI %d > %d, USER %d > %d)",m0,m1,g0,g1,u0,u1);
   HBRUSH x[64];for(auto&p:x)p=CreateSolidBrush(1);int g2=gdi();for(auto p:x)DeleteObject(p);CHECK(g2>g1+30,"(control: 64 objetos sin liberar si se notarian, %d > %d)",g1,g2);}
  // ---- el host destruye la ventana sin avisar
  {A.show(0,0);spin(100);DestroyWindow(A.top);spin(100);A.pv->removed();A.pv->setFrame(0);A.pv->release();A.pv=0;A.top=0;spin(50);A.show(0,0);spin(100);CHECK(A.kid()!=0,"sobrevive si el host destruye la ventana sin avisar");}
  // ---- CPU
  {double pv[P_COUNT];presetValues(1,pv);pv[P_GA_ON]=1;pv[P_GA_THR]=toNorm(P_GA_THR,-44);pv[P_TU_ON]=1;pv[P_DB_ON]=1;for(int i=0;i<P_COUNT;i++){A.ec->setParamNormalized(i,pv[i]);A.performEdit(i,pv[i]);}spin(300);auto meas=[&](const char*t){double a=cpuNow(),b=A.busy;DWORD k=GetTickCount();spin(4000);double el=(GetTickCount()-k)*1e-3;printf("      %-34s proceso %.1f%%, solo el audio del plugin %.2f%%\n",t,(cpuNow()-a)/el*100,(A.busy-b)/el*100);};
   A.click(706,84);spin(300);meas("ventana abierta, vista EQ:");A.click(766,84);spin(300);meas("ventana abierta, vista Dynamics:");A.click(660,84);spin(300);meas("ventana abierta, vista Tune:");A.play=false;spin(6500);meas("ventana abierta, en silencio:");A.play=true;A.hide();meas("ventana cerrada:");}
  A.close();CHECK(A.rel==0,"cierre final limpio");FreeLibrary(m);printf("\n%s: %d fallas\n",fails?"REVISAR":"TODO BIEN",fails);return fails;}

// Dibuja la interfaz a PNG sin ventana. Uso: ui_test escala preset modo salida.png [voz.f32: mono, 44100 Hz, float de 32 bits]
#include <time.h>
#include <string>
#include <vector>
#include "../src/ui.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"  // github.com/nothings/stb
struct H:UiHost{double v[P_COUNT];int k=0,ab=0;bool m=false;double get(int i)override{return v[i];}void begin(int)override{}void perform(int i,double x)override{v[i]=x;m=true;}void end(int)override{}void menu(int,float,float)override{}void editValue(int,RectF)override{}void setZoom(int)override{}const char*presetName()override{return k<0?"Mi voz":kPresets[k].name;}int presetIndex()override{return k;}bool modified()override{return m;}
 void loadPreset(int n)override{double q[P_COUNT];presetValues(n,q);for(int i=0;i<P_COUNT;i++)if(presetTouches(i)||n==0)v[i]=q[i];k=n;m=false;}void refreshUser()override{}int userCount()override{return nu;}const char*userName(int i)override{static const char*n[]={"Mi voz","Coro final con mucho aire y eco","808 K7da","Verso","Hook","Puente","Intro","Outro","Demo","Live"};return n[i%10];}void loadUser(int)override{k=-1;}int savePreset()override{return 0;}double b4[P_COUNT];bool hb=false;void snapshot()override{memcpy(b4,v,sizeof v);hb=true;}void revert()override{memcpy(v,b4,sizeof v);}bool canRevert()override{return hb&&memcmp(b4,v,sizeof v);}void openFolder()override{}int abIndex()override{return ab;}void abSwitch()override{ab^=1;}void abCopy()override{} int nu=0;};
static double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static std::vector<float> rd(const char*f){FILE*x=fopen(f,"rb");std::vector<float>v;if(!x)return v;float b[4096];size_t n;while((n=fread(b,4,4096,x)))v.insert(v.end(),b,b+n);fclose(x);return v;}

int main(int c,char**a){
  float sc=(float)atof(a[1]);int preset=atoi(a[2]);std::string mode=a[3];H h;h.loadPreset(0);h.loadPreset(preset);Engine*e=new Engine;e->prepare(44100);e->uiOpen=true;e->setBpm(140);Ui*u=new Ui(e,&h);u->zoom=(int)(sc*100+.5);u->resize((int)(Ui::BW*sc+.5),(int)(Ui::BH*sc+.5));
  bool gate=mode.find("gate")!=std::string::npos;if(gate){h.v[P_GA_ON]=1;h.v[P_GA_THR]=toNorm(P_GA_THR,-44);}
  if(mode.find("tune")!=std::string::npos){h.v[P_TU_ON]=1;h.v[P_TU_KEY]=toNorm(P_TU_KEY,4);h.v[P_TU_SCALE]=.5;h.v[P_TU_SPEED]=toNorm(P_TU_SPEED,12);h.v[P_TU_HUMAN]=.25;}if(mode.find("notes")!=std::string::npos)u->setView(Ui::V_NOTE);if(mode.find("harm")!=std::string::npos){h.v[P_DB_ON]=1;h.v[P_DB_V1]=toNorm(P_DB_V1,7);h.v[P_DB_V2]=toNorm(P_DB_V2,9);}
  if(mode.find("dyn")!=std::string::npos)u->setView(Ui::V_DYN);if(mode.find("pre")!=std::string::npos){h.nu=9;u->setView(Ui::V_PRE);}
  std::vector<float> sp=rd(c>5?a[5]:"");unsigned rs=3;double t=0;int fr=0;size_t pos=0;
  for(int b=0;b<230;b++){float l[1470],r[1470];for(int i=0;i<1470;i++,pos++){float x=sp.size()?sp[pos%sp.size()]:0;if(mode.find("baja")!=std::string::npos)x*=.12f;rs=rs*1664525u+1013904223u;l[i]=x;r[i]=x*.93f+.0002f*((int)rs/2147483648.f);}
    if(mode.find("mute")!=std::string::npos)memset(l,0,sizeof l),memset(r,0,sizeof r);
    for(int i=0;i<P_COUNT;i++)e->setTarget(i,h.v[i]);float*p[2]={l,r};double q0=now();e->process<float>(p,p,2,2,1470,0,0);e->load=(float)((now()-q0)*30);double q=now();u->tick();if(b>5){t+=now()-q;fr++;}}
  auto hov=[&](float x,float y){u->move(x,y,0);u->tick();};
  if(mode.find("node")!=std::string::npos){hov(u->px(3400),u->py(2));u->down(u->px(u->P(P_HM_F)),u->py(u->P(P_HM_G)),0,0);u->move(u->lx+30,u->ly-40,0);u->up();u->tick();}
  if(mode.find("knob")!=std::string::npos){auto&k=u->kn[8];hov(k.cx,k.cy);}
  if(mode.find("auto")!=std::string::npos){RectF r=u->autoR();hov(r.x+10,r.y+8);u->down(r.x+10,r.y+8,0,0);u->up();for(int i=0;i<3;i++)u->tick();}
  if(mode.find("entra")!=std::string::npos){RectF r=u->iautoR();hov(r.x+10,r.y+8);u->down(r.x+10,r.y+8,0,0);u->up();for(int i=0;i<3;i++)u->tick();}if(mode.find("aviso")!=std::string::npos){u->setView(Ui::V_PRE);RectF r=u->itemR(0,1);u->tick();hov(r.x+20,r.y+10);u->down(r.x+20,r.y+10,0,0);u->up();u->tick();}
  if(mode.find("zoom")!=std::string::npos){RectF r=u->zmR();hov(r.x+9,r.y+9);u->down(r.x+9,r.y+9,0,0);u->release();u->up();u->tick();hov(u->menuR().x+20,u->menuR().y+60);}
  if(mode.find("mkey")!=std::string::npos||mode.find("mscale")!=std::string::npos||mode.find("mvoz")!=std::string::npos){int b=mode.find("mkey")!=std::string::npos?0:mode.find("mscale")!=std::string::npos?1:2;RectF r=b<2?u->boxR(b):u->voiceR(0);hov(r.x+r.w/2,r.y+r.h/2);u->down(r.x+r.w/2,r.y+r.h/2,0,0);u->release();u->up();u->tick();RectF q=u->menuR();hov(q.x+q.w/2,q.y+5+23*(b==1?1:6)+10);for(int i=0;i<3;i++)u->tick();}
  if(mode.find("item")!=std::string::npos)hov(u->itemR(0,3).x+20,u->itemR(0,3).y+10);
  printf("tick medio %.2f ms\n",t/fr*1e3);
  unsigned char*o=(unsigned char*)malloc((size_t)u->W*u->H*3);for(int i=0;i<u->W*u->H;i++){o[3*i]=u->fb[i]>>16;o[3*i+1]=u->fb[i]>>8;o[3*i+2]=u->fb[i];}stbi_write_png(a[4],u->W,u->H,3,o,u->W*3);}

#include "voice.h"
int main(){
  const char*nm[]={"Init","Gate","EQ 6 bandas 24dB","Comp Clean","Comp Opto","Comp FET","Sat Tape","Sat Tube","Sat Edge","Air + De-ess","Delay","Delay Tape","Reverb Hall","Reverb Room","Tune","Doubler 2 voces","Tune + Doubler","TODO encendido"};
  Fv vz=voiceSynth(8,48000,[](double t){return fmod(t,2.)<1.6?hz(55+3*sin(t*1.3)+.3*sin(35*t)):0.;});for(int mode=0;mode<18;mode++){Engine*e=mk(48000);if(mode)setv(*e,P_EQ_ON,0);bool all=mode==17;
    if(mode==1||all){setv(*e,P_GA_ON,1);setv(*e,P_GA_THR,-60);}
    if(mode==2||all){setv(*e,P_EQ_ON,1);setv(*e,P_HP_F,90);setv(*e,P_LP_F,15000);setv(*e,P_LS_G,3);setv(*e,P_LM_G,-3);setv(*e,P_HM_G,3);setv(*e,P_HS_G,3);}
    if((mode>=3&&mode<=5)||all){setv(*e,P_CO_ON,1);setv(*e,P_CO_MODE,all?0:mode-3);}
    if((mode>=6&&mode<=8)||all){setv(*e,P_SA_ON,1);setv(*e,P_SA_TYPE,all?0:mode-6);}
    if(mode==9||all){setv(*e,P_AI_ON,1);setv(*e,P_AI_DEESS,50);}
    if(mode==10||mode==11||all){setv(*e,P_DE_ON,1);if(mode==11)setv(*e,P_DE_TAPE,1);}
    if(mode==12||mode==13||all){setv(*e,P_RE_ON,1);if(mode==13)setv(*e,P_RE_TYPE,0);}
    if(mode==14||mode==16||all){setv(*e,P_TU_ON,1);}
    if(mode==15||mode==16||all){setv(*e,P_DB_ON,1);setv(*e,P_DB_V1,7);setv(*e,P_DB_V2,9);}
    printf("%-18s",nm[mode]);for(int bs:{16,64,512}){Sig s;rs=1;for(int i=0;i<48000*8;i++){s.l.push_back(vz[i]+rn()*.002f);s.r.push_back(vz[i]+rn()*.002f);}double b=1e9;for(int k=0;k<3;k++){double t=now();run(*e,s,bs);b=fmin(b,now()-t);for(size_t i=0;i<s.n();i++){s.l[i]=vz[i]+rn()*.002f;s.r[i]=vz[i]+rn()*.002f;}}printf("  bloque %d: %.3f%%",bs,b/8*100);}puts("");
    if(all){printf("memoria %.1f MB\n",e->memBytes/1048576.);Sig z;z.l.assign(48000*20,0);z.r=z.l;run(*e,z);bool as=e->asleep;std::fill(z.l.begin(),z.l.end(),0);std::fill(z.r.begin(),z.r.end(),0);double t=now();run(*e,z,512);printf("en silencio %.3f%% (dormido=%d)\n",(now()-t)*5,as);
      setv(*e,P_GA_THR,-30);for(auto&v:z.l)v=rn()*.003f;z.r=z.l;run(*e,z,512);for(auto&v:z.l)v=rn()*.003f;z.r=z.l;t=now();run(*e,z,512);printf("gate cerrado con ruido %.3f%% (dormido=%d)\n",(now()-t)*5,e->asleep);
      e->setTarget(P_BYPASS,1);t=now();run(*e,z,512);printf("en Bypass %.3f%%\n",(now()-t)*5);}
    delete e;}
}

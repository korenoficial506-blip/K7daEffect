#pragma once
#include <vector>
#include <algorithm>
#include <complex>
#include <stdio.h>
#include <time.h>
#include "../src/dsp.h"
typedef std::vector<float> Fv; typedef std::complex<double> C;
static inline double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return t.tv_sec+t.tv_nsec*1e-9;}
static unsigned rs=1;static inline float rn(){rs=rs*1664525u+1013904223u;return (int)rs/2147483648.f;}
struct Sig{Fv l,r;size_t n()const{return l.size();}};
static inline void setv(Engine&e,int id,double v){e.tgt[id]=e.cur[id]=toNorm(id,v);e.pl[id]=toPlain(id,e.cur[id]);e.dirty=~0u;}
static inline Engine* mk(double fs){Engine*e=new Engine;e->prepare(fs);return e;}
static inline void run(Engine&e,Sig&s,int bs=256){for(size_t p=0;p<s.n();p+=bs){int n=(int)std::min((size_t)bs,s.n()-p);float*b[2]={&s.l[p],&s.r[p]};e.process<float>(b,b,2,2,n,0,0);}}
static inline double tone(const Fv&x,size_t a,size_t n,double f,double fs){C z=0;for(size_t i=0;i<n;i++){double w=.5-.5*cos(2*PI*i/n);z+=(double)x[a+i]*w*std::polar(1.,-2*PI*f*i/fs);}return std::abs(z)*4/n;}
static inline double rms(const Fv&x,size_t a,size_t b){double s=0;for(size_t i=a;i<b;i++)s+=(double)x[i]*x[i];return 10*log10(s/(b-a)+1e-20);}
static inline Sig sine(double f,double a,double sec,double fs){Sig s;int n=(int)(sec*fs);for(int i=0;i<n;i++)s.l.push_back((float)(a*sin(2*PI*f*i/fs)));s.r=s.l;return s;}
static inline double dB(double x){return 20*log10(fabs(x)+1e-12);}

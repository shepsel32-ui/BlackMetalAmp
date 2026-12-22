#pragma once
#include <cmath>
enum {BRIGHT,DEEP,CG,CB,CM,CT,RG,RB,RM,RT,LG,LB,LM,LT,PRES,MASTER,POWER,CHAN,MIX,BOOST,CAB,NP};
static const double PI=3.14159265358979323846;
struct Biquad{ // RBJ cookbook filters
  double b0=1,b1=0,b2=0,a1=0,a2=0,z1=0,z2=0;
  double run(double x){double y=b0*x+z1;z1=b1*x-a1*y+z2+1e-20;z2=b2*x-a2*y;return y;}
  void set(double B0,double B1,double B2,double A0,double A1,double A2){b0=B0/A0;b1=B1/A0;b2=B2/A0;a1=A1/A0;a2=A2/A0;}
  // type: 0 lowpass, 1 highpass, 2 peak, 3 low shelf, 4 high shelf
  void make(int t,double fs,double f,double q,double db=0){
    double w=2*PI*fmin(f,fs*0.45)/fs,c=cos(w),al=sin(w)/(2*q),A=pow(10,db/40),s=2*sqrt(A)*al;
    if(t==0)set((1-c)/2,1-c,(1-c)/2,1+al,-2*c,1-al);
    else if(t==1)set((1+c)/2,-1-c,(1+c)/2,1+al,-2*c,1-al);
    else if(t==2)set(1+al*A,-2*c,1-al*A,1+al/A,-2*c,1-al/A);
    else{double k=t==3?1:-1;
      set(A*((A+1)-k*(A-1)*c+s),k*2*A*((A-1)-k*(A+1)*c),A*((A+1)-k*(A-1)*c-s),
          (A+1)+k*(A-1)*c+s,-k*2*((A-1)+k*(A+1)*c),(A+1)+k*(A-1)*c-s);}
  }
};
struct Amp{ // one mono channel, 4x oversampled
  Biquad in,bright,h1,l1,h2,l2,bass,mid,treb,deep,pres,dc,chp,cpk,cl1,cl2,aa1,aa2;
  double last=0;
  void update(const float*p,double sr){
    double fs=sr*4; int ch=(int)(p[CHAN]*2+0.5f); const float*k=p+CG+ch*4;
    in.make(1,fs,ch==0?40:ch==1?120:90,0.7);
    bright.make(4,fs,2000,0.7,p[BRIGHT]>0.5f?6:0);
    h1.make(1,fs,ch==0?20:150,0.7); l1.make(0,fs,9000,0.7);
    h2.make(1,fs,ch==0?20:100,0.7); l2.make(0,fs,7000,0.7);
    bass.make(3,fs,130,0.7,(k[1]-0.5)*24);
    mid.make(2,fs,ch==1?550:750,0.8,(k[2]-0.5)*20);
    treb.make(4,fs,2800,0.7,(k[3]-0.5)*24);
    deep.make(3,fs,90,0.7,p[DEEP]>0.5f?6:0);
    pres.make(4,fs,4000,0.7,p[PRES]*9);
    dc.make(1,fs,20,0.7);
    chp.make(1,fs,80,0.8); cpk.make(2,fs,2400,1.0,4);
    cl1.make(0,fs,5200,0.54); cl2.make(0,fs,5200,1.3);
    aa1.make(0,fs,sr*0.45,0.54); aa2.make(0,fs,sr*0.45,1.3);
  }
  static double tube(double x){return tanh(x+0.25)-0.24491866;} // asymmetric triode curve
  double run(double x,const float*p){
    int ch=(int)(p[CHAN]*2+0.5f); double g=p[CG+ch*4], out=0;
    for(int i=1;i<=4;i++){
      double v=last+(x-last)*i/4.0;
      v=bright.run(in.run(v))*(1+3*p[BOOST]);
      if(ch==0) v=tube(v*(0.5+5*g*g))*0.8;
      else{
        v=h1.run(l1.run(tube(v*(2+(ch==1?30:60)*g*g))));
        v=h2.run(l2.run(tube(v*(ch==1?4:7))));
        if(ch==2) v=tube(v*3);
        v*=0.6;
      }
      v=treb.run(mid.run(bass.run(v)));
      v=dc.run(tanh(v*1.5));                 // 6L6 power stage
      v=pres.run(deep.run(v));
      if(p[CAB]>0.5f) v=cl2.run(cl1.run(cpk.run(chp.run(v))));
      out=aa2.run(aa1.run(v));
    }
    last=x;
    double wet=out*p[MASTER]*p[MASTER]*1.6;
    return p[POWER]>0.5f ? x+(wet-x)*p[MIX] : 0.0;
  }
};

#include <stdio.h>
#include <string.h>
#include "meas_stock.h"
/* FW-DEV-01 CAL-01 analysis helper (not part of the firmware): prints the ratio of the stock-equivalent readouts (meas_stock.c, gain 1000) to the ideal ground-referred value.
 * Build: cc -I shared_f1c100s/include tools/cal_readout_factors.c shared_f1c100s/src/meas_stock.c -lm -o cal_readout_factors */
int main(void){
  static const int32_t VT[14]={500,1000,2000,5000,10000,20000,50000,100000,200000,500000,1000000,2000000,5000000,10000000};
  printf("vdiv_uV step_uV | pos_codes | ideal(Vmax,Vmin,Vavg,Vrms) uV | stock gain1000 ratios max/min/avg/rms/top/base\n");
  int vi[]={0,4,7,10,13}; int pc[]={-50,0,50};
  for(int a=0;a<5;a++)for(int b=0;b<3;b++){
    int32_t vd=VT[vi[a]]; int32_t lr=vd/25; int64_t pos=(int64_t)pc[b]*lr; uint8_t buf[300]; int i;
    /* square wave codes 128+40 / 128-30 around the displayed position, i.e. true signal = lr*(code-128)-pos */
    for(i=0;i<300;i++) buf[i]=(i/50)%2?(128+40):(128-30);
    struct meas_stock_out o; struct meas_stock_tb t; meas_stock_volts_n(buf,300,168,98,vd,pos,1000,&o);
    meas_stock_topbase(buf,300,o.raw_max,o.raw_min,168,98,vd,pos,1000,&t);
    double imax=(double)lr*40-pos, imin=(double)lr*-30-pos, iavg=((double)lr*((40.0-30.0)/2))-pos;
    double sq=0; for(i=0;i<300;i++){double v=(double)lr*((int)buf[i]-128)-pos; sq+=v*v;} double irms=__builtin_sqrt(sq/300);
    printf("%8d %6d | %4d | max %.4f min %.4f avg %.4f rms %.4f top %.4f base %.4f\n",vd,lr,pc[b],o.max/imax,o.min/imin,iavg!=0?o.avg/iavg:0.0,o.rms/irms,t.top/imax,t.base/imin);
  }
  return 0;}

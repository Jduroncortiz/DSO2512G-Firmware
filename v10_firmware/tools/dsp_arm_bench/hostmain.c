#include <stdio.h>
#include <stdint.h>
void bench_init(void); int bench_fft(unsigned,unsigned,unsigned); uint32_t bench_sum(void); uint32_t bench_msum(unsigned);
int main(void){ bench_init(); for(unsigned N=256;N<=1024;N*=2) for(unsigned w=0;w<2;w++){ bench_fft(N,w,0); printf("FFT %u %u %08x\n",N,w,bench_sum()); } for(unsigned op=0;op<5;op++) printf("MATH %u %08x\n",op,bench_msum(op)); return 0; }

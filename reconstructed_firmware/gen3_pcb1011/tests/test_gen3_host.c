/* Deterministic host-side software tests of the Gen-III extension logic (keys, USB rings/TX policy, command parser).
 * Models only documented behaviour of original routines (take_key_event, usb_ep_write); NOT evidence about the instrument. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include "../binding.h"
#include "../gen3_key.h"
#include "../gen3_usb.h"
#include "../gen3_cmd.h"
Gen3KeyMailbox g_test_mailbox; uint8_t g_t_settings[0xE00]; static uint32_t resets_acked; void orig_usb_reset_ack(void){ resets_acked++; }
uint8_t g_t_acq0[4096], g_t_acq1[4096]; uint32_t g_t_acq_count; static uint32_t acq_calls; static uint8_t acq_fill; void orig_acq_process(void){ acq_calls++; for(unsigned i=0;i<4096;i++){ g_t_acq0[i]=(uint8_t)(i+acq_fill); g_t_acq1[i]=(uint8_t)(0xFF-i-acq_fill);} }
uint8_t g_t_desc[0x430]; static uint32_t ep0_calls, model_speed; uint32_t orig_usb_speed(void){ return model_speed; } void orig_ep0_handler(void){ ep0_calls++; }
uint32_t g_t_maxp; Gen3UsbState g_t_usb; uint8_t g_t_index; uint16_t g_t_csr; uint32_t g_t_intc;
static uint32_t swallow;                         /* models sysParm[0x142] != 0 */
uint32_t take_key_event_model(void){ uint8_t v=g_test_mailbox.pending; g_test_mailbox.pending=0; if(v&&swallow) return 0; return v; }
static int ep_fail; static uint32_t wr_calls, wr_lens[4096]; static uint8_t wr_data[20000]; static uint32_t wr_total; static uint32_t intc_seen_off;
int usb_ep_write(uint32_t ep,const void*b,uint32_t n){ if(ep!=1) return -1; if(!(g_t_intc&(1u<<26))) intc_seen_off++; if(ep_fail) return -1; wr_lens[wr_calls++]=n; memcpy(wr_data+wr_total,b,n); wr_total+=n; return 0; }
int usb_set_mode(uint32_t m){ g_t_usb.mode=(uint8_t)m; g_t_usb.active=1; return 0; }
void gen3_cmd_service(void);
uint32_t gen3_take_key_usbscreen(void);
static int fails;
#define CHECK(c,msg) do{ if(!(c)){ printf("FAIL %s (line %d)\n",msg,__LINE__); fails++; } }while(0)
static void feed(const char*s){ gen3_usb_rx_isr((const uint8_t*)s,(uint32_t)strlen(s)); }
static char out[8192]; static size_t outn;
static void test_keys(void){
  g_test_mailbox.pending=0; swallow=0;
  CHECK(gen3_key_inject(0,0)==GEN3_KEY_BAD_CODE && gen3_key_inject(18,0)==GEN3_KEY_BAD_CODE && gen3_key_inject(256,0)==GEN3_KEY_BAD_CODE,"bad codes");
  CHECK(gen3_key_inject(2,0)==GEN3_KEY_OK,"inject"); CHECK(gen3_take_key()==0x82,"physical-space code 2 -> mailbox 0x82");
  gen3_key_inject(3,1); CHECK(gen3_take_key()==0xC3,"shift flag 0x40");
  CHECK(gen3_key_queued()==0,"queue drained");
  gen3_key_inject(5,0); g_test_mailbox.pending=0x83;
  CHECK(gen3_take_key()==0x83,"physical first"); CHECK(gen3_key_queued()==1,"injected still queued");
  CHECK(gen3_take_key()==0x85,"injected delivered next iteration");
  swallow=1; gen3_key_inject(7,0); CHECK(gen3_take_key()==0,"swallowed like a physical key"); swallow=0;
  int acc=0; for(int i=0;i<40;i++) if(gen3_key_inject(1+(uint32_t)(i%17),0)==GEN3_KEY_OK) acc++;
  CHECK(acc==32,"queue bound 32"); gen3_key_clear(); CHECK(gen3_key_queued()==0 && gen3_take_key()==0,"clear drops queued keys");
  srand(12345); uint32_t sent=0,phys=0,got_i=0,got_p=0; uint8_t next=1; uint8_t pend_inj[100000]; size_t ih=0,it=0;
  for(int it_=0;it_<20000;it_++){
    if(rand()%3==0 && gen3_key_inject(next,0)==GEN3_KEY_OK){ pend_inj[ih++]=(uint8_t)(0x80|next); sent++; next=(uint8_t)(next%17+1); }
    if(rand()%4==0 && g_test_mailbox.pending==0){ g_test_mailbox.pending=0xC0; phys++; }
    uint32_t k=gen3_take_key(); if(k==0xC0) got_p++; else if(k){ CHECK(k==pend_inj[it],"injected order"); it++; got_i++; }
  }
  while(gen3_key_queued()){ uint32_t k=gen3_take_key(); if(k==0xC0) got_p++; else if(k){ it++; got_i++; } }
  CHECK(got_i==sent && got_p==phys,"no loss, no duplication");
}
static void test_usb(void){
  memset(&g_t_usb,0,sizeof g_t_usb); g_t_intc=1u<<26; g_t_csr=0; ep_fail=0; g_t_maxp=512;
  uint8_t big[600]; memset(big,'x',sizeof big); gen3_usb_rx_isr(big,600);
  CHECK(gen3_usb_rx_dropped()==88,"rx overflow counted (600-512)"); int n=0; while(gen3_usb_rx_byte()>=0) n++; CHECK(n==512,"rx ring holds 512");
  /* service never starts USB (no auto-start): mode stays 0 */
  for(int i=0;i<2000;i++) gen3_usb_service(); CHECK(g_t_usb.mode==0 && wr_calls==0,"service never calls usb_set_mode");
  /* explicit mode selection: MSC(4) request -> CDC(2); other modes pass through */
  gen3_usb_select_mode(4); CHECK(g_t_usb.mode==2,"4 -> 2"); gen3_usb_select_mode(1); CHECK(g_t_usb.mode==1,"1 stays 1"); gen3_usb_select_mode(4);
  /* TX gates (link state established first: data queued across a link change is dropped by design) */
  g_t_usb.mode=2; g_t_usb.active=1; g_t_csr=1; g_t_maxp=512; gen3_usb_service();
  gen3_usb_tx("hello",5); gen3_usb_service(); CHECK(wr_calls==0,"no TX while TXPKTRDY set");
  g_t_maxp=0; g_t_csr=0; gen3_usb_service(); CHECK(wr_calls==0,"no TX before speed known (maxp 0)");
  g_t_maxp=512; wr_calls=0; wr_total=0; intc_seen_off=0; gen3_usb_service();
  CHECK(wr_calls==1 && wr_lens[0]==5 && !memcmp(wr_data,"hello",5),"TX delivers queued bytes in ONE packet");
  CHECK(intc_seen_off==1 && (g_t_intc&(1u<<26)) && g_t_index==0,"USB IRQ masked during write, restored; INDEX restored");
  /* full-speed packet size 64: 130 bytes -> 64+64+2, one packet per call, never more */
  g_t_maxp=64; wr_calls=0; wr_total=0; static char b130[130]; for(int i=0;i<130;i++) b130[i]=(char)i; gen3_usb_tx(b130,130);
  for(int i=0;i<3;i++){ gen3_usb_service(); CHECK(wr_calls==(uint32_t)i+1,"one packet per service call"); }
  CHECK(wr_lens[0]==64&&wr_lens[1]==64&&wr_lens[2]==2&&!memcmp(wr_data,b130,130),"FS chunking 64/64/2, data intact");
  gen3_usb_service(); CHECK(wr_calls==3,"no ZLP after short packet");
  /* ZLP: transfer ending on a packet boundary gets a zero-length packet in a LATER call, only when TXPKTRDY clear */
  g_t_maxp=512; wr_calls=0; wr_total=0; static char blob[512]; memset(blob,'a',512); gen3_usb_tx(blob,512);
  gen3_usb_service(); CHECK(wr_calls==1 && wr_lens[0]==512,"512-byte packet first");
  g_t_csr=1; gen3_usb_service(); CHECK(wr_calls==1,"ZLP waits for TXPKTRDY clear (no blocking write)");
  g_t_csr=0; gen3_usb_service(); CHECK(wr_calls==2 && wr_lens[1]==0,"ZLP sent later"); gen3_usb_service(); CHECK(wr_calls==2,"no repeated ZLP");
  /* more data after a full packet: no ZLP in between */
  wr_calls=0; gen3_usb_tx(blob,512); gen3_usb_tx("z",1); gen3_usb_service(); gen3_usb_service(); CHECK(wr_calls==2 && wr_lens[0]==512 && wr_lens[1]==1,"continuing stream: no ZLP");
  /* failed write keeps data */
  ep_fail=1; wr_calls=0; wr_total=0; gen3_usb_tx("keep",4); gen3_usb_service(); ep_fail=0; gen3_usb_service(); CHECK(wr_total==4 && !memcmp(wr_data,"keep",4),"data retained after write failure");
  gen3_usb_service(); /* drain ZLP state (none) */
  static char huge[5000]; memset(huge,'z',sizeof huge); g_t_usb.active=0; uint32_t acc=gen3_usb_tx(huge,5000); CHECK(acc==4096,"tx ring bound"); CHECK(gen3_usb_tx("q",1)==0,"full -> 0 accepted");
  g_t_usb.active=1; g_t_maxp=512; for(int i=0;i<40;i++) gen3_usb_service();
}
static void run_cmds(void){ for(int i=0;i<64;i++){ gen3_cmd_service(); gen3_usb_service(); } }
static void test_cmd(void){
  g_t_usb.mode=2; g_t_usb.active=1; g_t_csr=0; g_t_maxp=512; swallow=0; g_test_mailbox.pending=0; g_t_intc=1u<<26;
  gen3_usb_service(); gen3_cmd_service();                       /* establish epoch */
  while(gen3_key_queued()) gen3_take_key(); while(gen3_usb_rx_byte()>=0){}
  wr_total=0; wr_calls=0; feed("#VER\n"); run_cmds(); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL\n"),"#VER");
  /* parse_u32: overflow must be rejected (previously 4294967297 -> 1) */
  uint32_t v; CHECK(gen3_parse_u32("4294967295",&v)&&v==4294967295u,"max u32 ok"); CHECK(!gen3_parse_u32("4294967296",&v),"2^32 rejected");
  CHECK(!gen3_parse_u32("4294967297",&v),"2^32+1 rejected"); CHECK(!gen3_parse_u32("99999999999",&v),"11 digits rejected"); CHECK(!gen3_parse_u32("",&v)&&!gen3_parse_u32("12a",&v)&&!gen3_parse_u32("-1",&v),"empty/garbage rejected");
  /* #KEY: 0..17 only, never an arbitrary mailbox byte; overflow value delivers nothing */
  wr_total=0; feed("#KEY,4294967297\n#KEY,0\n#KEY,18\n#KEY,255\n#KEY,1,2\n#KEY\n#WMEM,1,2\ngarbage\n#KEY,4\n#KEY,4,S\n"); run_cmds(); memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strcmp(out,"#ERR\n#ERR\n#ERR\n#ERR\n#ERR\n#ERR\n#ERR\n#OK\n#OK\n"),"command set (garbage line without '#' gets no reply)");
  CHECK(gen3_take_key()==0x84 && gen3_take_key()==0xC4 && gen3_take_key()==0,"queued keys 0x84 then 0xC4 only");
  /* overlong line */
  char big[400]; memset(big,'A',sizeof big); big[0]='#'; big[398]='\n'; big[399]=0; wr_total=0; feed(big); run_cmds(); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR\n"),"overlong line rejected");
}
static void test_atomic_and_epoch(void){
  g_t_usb.mode=2; g_t_usb.active=1; g_t_csr=0; g_t_maxp=512; g_t_intc=1u<<26; gen3_usb_service(); gen3_cmd_service();
  /* fill the TX ring so replies cannot be queued: nothing may be dropped or truncated */
  static char junk[4096]; memset(junk,'j',sizeof junk); g_t_csr=1;                    /* host not reading: TXPKTRDY stays set */
  gen3_usb_tx(junk,4090);
  wr_total=0; wr_calls=0; feed("#VER\n"); for(int i=0;i<10;i++){ gen3_usb_service(); gen3_cmd_service(); }
  g_t_csr=0; for(int i=0;i<2000;i++){ gen3_usb_service(); gen3_cmd_service(); }
  const char *ver="#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL\n"; size_t vl=strlen(ver);
  CHECK(wr_total==4090+vl && !memcmp(wr_data+4090,ver,vl),"reply queued whole after the ring drained, in order, no truncation");
  /* two back-to-back commands while the ring is full: second waits for the first */
  g_t_csr=1; gen3_usb_tx(junk,4090); wr_total=0; feed("#VER\n#VER\n"); for(int i=0;i<10;i++){ gen3_usb_service(); gen3_cmd_service(); }
  g_t_csr=0; for(int i=0;i<4000;i++){ gen3_usb_service(); gen3_cmd_service(); } CHECK(wr_total==4090+2*vl,"both replies delivered");
  /* reconnect: stale partial line, stale queued key, pending reply are dropped */
  for(int i=0;i<300;i++){ gen3_usb_service(); gen3_cmd_service(); } while(gen3_key_queued()) gen3_take_key();
  feed("#KEY,4\n"); gen3_cmd_service(); CHECK(gen3_key_queued()==1,"key queued before disconnect");
  feed("#KE");                                             /* partial line */
  g_t_usb.active=0; gen3_usb_service(); gen3_cmd_service(); g_t_usb.active=1; gen3_usb_service(); gen3_cmd_service();
  CHECK(gen3_key_queued()==0,"queued key dropped on reconnect");
  wr_total=0; feed("Y,5\n#VER\n"); for(int i=0;i<50;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strcmp(out,"#OK,V2.0.5-III G3-USB-0.2 EXPERIMENTAL\n") && gen3_key_queued()==0,"partial '#KE' not completed by new connection's 'Y,5'");
  /* bus reset hook: counts reset and flushes */
  gen3_key_inject(6,0); uint32_t a0=resets_acked; gen3_usb_bus_reset(); CHECK(resets_acked==a0+1,"original reset ack still called"); gen3_usb_service(); gen3_cmd_service(); CHECK(gen3_key_queued()==0,"bus reset drops queued key");
  /* mode selection flushes too; MSC selector */
  gen3_key_inject(6,0); gen3_usb_select_mode(4); gen3_cmd_service(); CHECK(gen3_key_queued()==0 && g_t_usb.mode==2,"select_mode(4)->CDC and flush");
  wr_total=0; feed("#MODE,MSC\n"); for(int i=0;i<50;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strcmp(out,"#OK,MSC\n") && g_t_usb.mode==4,"#MODE,MSC replies first, then switches to stock MSC");
  gen3_usb_select_mode(4); CHECK(g_t_usb.mode==4,"MSC selector sticks: screen entry gives stock MSC"); g_t_usb.mode=2; /* restore for later tests */
}
static void test_wave(void){
  g_t_usb.mode=2; g_t_usb.active=1; g_t_csr=0; g_t_maxp=512; g_t_intc=1u<<26; gen3_usb_service(); gen3_cmd_service();
  memset(g_t_settings,0,sizeof g_t_settings); g_t_settings[0]=1; g_t_settings[2]=1;
  for(unsigned i=0;i<300;i++){ g_t_settings[0x60E + i]=(uint8_t)i; g_t_settings[0x73A + i]=(uint8_t)(255-i); g_t_settings[0xAC4 + i]=(uint8_t)(i^0x55); g_t_settings[0xBF0 + i]=(uint8_t)(i+7); }
  wr_total=0; wr_calls=0; feed("#WAV2,1\n"); for(int i=0;i<3000;i++){ gen3_usb_service(); gen3_cmd_service(); }
  size_t exp=4+640+1+1200+1+1200+1; CHECK(wr_total==exp,"response length with channel B"); CHECK(!memcmp(wr_data,"#OK,",4)&&wr_data[wr_total-1]=='\n',"framing");
  CHECK(!memcmp(wr_data+4,"01000100",8),"header bytes 0..3 = 01 00 01 00 (run state, CH-B flag)");
  CHECK(wr_data[4+640]==',',"comma after 320-byte header");
  /* decode and compare payload */
  char *p=(char*)wr_data+4+640+1; int ok=1; for(unsigned i=0;i<300;i++){ unsigned x; char t[3]={p[2*i],p[2*i+1],0}; x=(unsigned)strtoul(t,0,16); if(x!=(i&255u)) ok=0; }
  CHECK(ok,"CH-A array 1 equals live buffer"); p+=600; for(unsigned i=0;i<300;i++){ unsigned x; char t[3]={p[2*i],p[2*i+1],0}; x=(unsigned)strtoul(t,0,16); if(x!=((255u-i)&255u)) ok=0; } CHECK(ok,"CH-A array 2");
  CHECK(wr_data[4+640+1+1200]==',',"comma between channels");
  /* channel B disabled: B section absent */
  g_t_settings[2]=0; wr_total=0; feed("#WAV2,1\n"); for(int i=0;i<3000;i++){ gen3_usb_service(); gen3_cmd_service(); } CHECK(wr_total==4+640+1+1200+1,"CH-B disabled -> no B section");
  /* coherence: buffer changes mid-stream must not corrupt the response; freeze keeps old data for later requests */
  g_t_settings[2]=1; wr_total=0; feed("#WAV2,1\n"); gen3_cmd_service(); for(unsigned i=0;i<300;i++) g_t_settings[0x60E + i]=0xEE;
  for(int i=0;i<3000;i++){ gen3_usb_service(); gen3_cmd_service(); }
  p=(char*)wr_data+4+640+1; ok=1; for(unsigned i=0;i<300;i++){ char t[3]={p[2*i],p[2*i+1],0}; if(strtoul(t,0,16)!=(i&255u)) ok=0; } CHECK(ok,"snapshot taken at request time (mid-stream change not mixed in)");
  for(unsigned i=0;i<300;i++) g_t_settings[0x60E + i]=0xEE;
  wr_total=0; feed("#FREEZE\n"); for(int i=0;i<50;i++){ gen3_usb_service(); gen3_cmd_service(); } for(unsigned i=0;i<300;i++) g_t_settings[0x60E + i]=0x11;
  wr_total=0; feed("#WAV2,1\n"); for(int i=0;i<3000;i++){ gen3_usb_service(); gen3_cmd_service(); } p=(char*)wr_data+4+640+1; ok=1; for(unsigned i=0;i<300;i++){ char t[3]={p[2*i],p[2*i+1],0}; if(strtoul(t,0,16)!=0xEE) ok=0; } CHECK(ok,"frozen: old data served");
  wr_total=0; feed("#UNFREEZE\n#WAV2,1\n"); for(int i=0;i<3000;i++){ gen3_usb_service(); gen3_cmd_service(); } p=(char*)wr_data+5+0; CHECK(!memcmp(wr_data,"#OK\n",4),"unfreeze ack"); 
  wr_total=0; feed("#WAV2,2\n#WAV2,3\n#WAV2\n#WAV2,1,1\n"); for(int i=0;i<200;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strcmp(out,"#ERR,UNSUPPORTED\n#ERR,UNSUPPORTED\n#ERR\n#ERR\n"),"modes 2/3 unsupported, bad forms rejected");
}
static void svc(int n){ for(int i=0;i<n;i++){ gen3_usb_service(); gen3_cmd_service(); } }
static void run_acq(void){ gen3_acq_refresh(); }
static void test_wav3(void){
  g_t_usb.mode=2; g_t_usb.active=1; g_t_csr=0; g_t_maxp=512; g_t_intc=1u<<26; svc(2);
  memset(g_t_settings,0,sizeof g_t_settings); g_t_settings[0]=1; g_t_settings[2]=1; g_t_settings[0x78]=1; g_t_settings[0xE0]=0; g_t_settings[0xE2]=0x2B; g_t_settings[0xEF]=0; g_t_acq_count=100; acq_fill=0;
  wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strcmp(out,"#ERR,UNAVAILABLE,NODATA\n"),"no refresh yet -> unavailable (no invented data)");
  run_acq(); CHECK(acq_calls>=1 && gen3_wav3_refresh_seq()==1,"original worker still called; REF counts snapshot");
  wr_total=0; feed("#WAV3,1\n"); svc(200); memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(!strncmp(out,"#OK,WAV3,1,ENC=U8OFF128,MASK=3,CNT=100,LEN=200,RUN=1,MODE=0,REF=1,EXP=1,LIVE=1,CAP=NA,DATA=",87),"header fields");
  { const char *d=strstr(out,"DATA=")+5; int ok=1; for(unsigned i=0;i<200;i++){ char tt[3]={d[2*i],d[2*i+1],0}; unsigned x=(unsigned)strtoul(tt,0,16); unsigned e=(i<100)?(uint8_t)i:(uint8_t)(0xFF-(i-100)); if(x!=e) ok=0; }
    CHECK(ok,"payload = buffer0 then buffer1, exact bytes"); CHECK(d[400]=='\n' && strlen(d)==401,"length / terminator"); }
  /* channel B not read: mask 1, no buffer 1 bytes */
  g_t_settings[0x78]=0; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(200); memcpy(out,wr_data,wr_total); out[wr_total]=0;
  CHECK(strstr(out,"MASK=1,CNT=100,LEN=100,")&&strstr(out,"REF=2,EXP=2,")&&strlen(strstr(out,"DATA=")+5)==201,"B not read -> mask 1");
  g_t_settings[0x78]=1; g_t_settings[2]=0; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(200); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(strstr(out,"MASK=1,"),"settings[2]!=1 -> mask 1"); g_t_settings[2]=1;
  /* each unavailable condition replaces the previous snapshot */
  g_t_settings[0xEF]=1; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNAVAILABLE,MODE1\n"),"mode 1 -> unavailable");
  g_t_settings[0xEF]=0; g_t_settings[0]=2; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNAVAILABLE,RUNSTATE2\n"),"single-armed -> unavailable");
  g_t_settings[0]=1; g_t_settings[0xE0]=9; g_t_settings[0xE2]=3; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNAVAILABLE,WINDOW\n"),"window lo>hi");
  g_t_settings[0xE0]=0; g_t_settings[0xE2]=0x2B; g_t_acq_count=0; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNAVAILABLE,COUNT\n"),"count 0");
  g_t_acq_count=3001; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(50); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNAVAILABLE,COUNT\n"),"count 3001");
  /* maximum size */
  g_t_acq_count=3000; run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(4000); CHECK(wr_total>12000 && wr_data[wr_total-1]=='\n' && !memcmp(wr_data,"#OK,WAV3,1,ENC=U8OFF128,MASK=3,CNT=3000,LEN=6000,",49),"3000-point two-buffer export complete");
  /* coherence: refresh while streaming must not change the response, and must not advance REF */
  g_t_acq_count=3000; acq_fill=0; run_acq(); uint32_t r0=gen3_wav3_refresh_seq(); wr_total=0; feed("#WAV3,1\n"); gen3_cmd_service(); acq_fill=0x40; run_acq(); CHECK(gen3_wav3_refresh_seq()==r0,"refresh during stream skipped");
  svc(6000); { const char *d=strstr((char*)wr_data,"DATA=")+5; int ok=1; for(unsigned i=0;i<500;i++){ char tt[3]={d[2*i],d[2*i+1],0}; if(strtoul(tt,0,16)!=(uint8_t)i) ok=0; } CHECK(ok,"response holds the pre-refresh snapshot"); }
  run_acq(); CHECK(gen3_wav3_refresh_seq()==r0+1,"snapshot refreshes after the stream ends");
  /* distinct sequences / unsupported / syntax / modal */
  CHECK(gen3_wav3_export_seq()>0 && gen3_wav3_export_seq()!=gen3_wav3_refresh_seq(),"export and refresh sequences are separate counters");
  wr_total=0; feed("#WAV3,2\n#WAV3\n#WAV3,1,1\n#WAV3,x\n"); svc(100); memcpy(out,wr_data,wr_total); out[wr_total]=0; CHECK(!strcmp(out,"#ERR,UNSUPPORTED\n#ERR\n#ERR\n#ERR\n"),"version / syntax errors");
  { uint32_t r1; g_t_acq_count=3000; g_t_settings[0]=1; g_t_settings[0xE0]=0; g_t_settings[0xE2]=0x2B; g_t_settings[0x78]=1; g_t_settings[2]=1; run_acq(); r1=gen3_wav3_refresh_seq();
    gen3_take_key_usbscreen(); acq_fill=0x33; wr_total=0; feed("#WAV3,1\n"); svc(4000); CHECK(!memcmp(wr_data,"#OK,WAV3,1,",11) && strstr((char*)wr_data,",LIVE=0,CAP=NA,") && gen3_wav3_refresh_seq()==r1,"stock modal USB screen: last snapshot served, flagged LIVE=0, REF unchanged");
    run_acq(); wr_total=0; feed("#WAV3,1\n"); svc(4000); CHECK(strstr((char*)wr_data,",LIVE=1,CAP=NA,")!=0,"a later refresh makes it live again"); }
}
static void desc_init(void){
    static const struct { uint32_t a; uint8_t ep, at; } e[] = { {0x8009E43D,0x81,2},{0x8009E444,0x01,2},{0x8009E65B,0x81,2},{0x8009E802,0x81,2},{0x8009E809,0x01,2},{0x8009E42D,0x82,3},{0x8009E5D7,0x81,3},{0x8009E5DE,0x01,3} };
    memset(g_t_desc,0xA5,sizeof g_t_desc);
    for(unsigned i=0;i<sizeof e/sizeof e[0];i++){ uint8_t *p=g_t_desc+(e[i].a-0x8009E400u); p[0]=7;p[1]=5;p[2]=e[i].ep;p[3]=e[i].at;p[4]=(e[i].at==3&&e[i].ep==0x82)?0x0A:0x00;p[5]=(e[i].at==3&&e[i].ep==0x82)?0:2;p[6]=(e[i].at==3&&e[i].ep==0x82)?9:0; }
}
static unsigned mps(uint32_t a){ uint8_t *p=g_t_desc+(a-0x8009E400u); return p[4]|p[5]<<8; }
static void test_desc(void){
    static const uint32_t S[5]={0x8009E43D,0x8009E444,0x8009E65B,0x8009E802,0x8009E809};
    uint8_t before[sizeof g_t_desc]; int i; uint32_t w;
    desc_init(); memcpy(before,g_t_desc,sizeof before);
    CHECK(gen3_usb_desc_sync(3)==0 && gen3_usb_desc_writes()==0,"HS on stock image: no writes");
    CHECK(memcmp(before,g_t_desc,sizeof before)==0,"HS leaves image byte-identical");
    CHECK(gen3_usb_desc_sync(0)==0 && gen3_usb_desc_sync(7)==0 && memcmp(before,g_t_desc,sizeof before)==0,"unknown speed: untouched");
    CHECK(gen3_usb_desc_sync(2)==0 && gen3_usb_desc_writes()==5,"FS patches exactly five sites");
    for(i=0;i<5;i++) CHECK(mps(S[i])==64,"FS mps 64");
    for(i=0;i<(int)sizeof before;i++){ int site=0,k; for(k=0;k<5;k++) if((uint32_t)i>=S[k]-0x8009E400u+4 && (uint32_t)i<=S[k]-0x8009E400u+5) site=1; if(!site && before[i]!=g_t_desc[i]){ CHECK(0,"byte outside the 10 mps bytes changed"); break; } }
    CHECK(mps(0x8009E5D7)==512 && mps(0x8009E5DE)==512 && mps(0x8009E42D)==10,"HID interrupt and CDC notification endpoints untouched");
    w=gen3_usb_desc_writes(); CHECK(gen3_usb_desc_sync(2)==0 && gen3_usb_desc_writes()==w,"idempotent at FS");
    CHECK(gen3_usb_desc_sync(3)==0 && gen3_usb_desc_writes()==w+5 && memcmp(before,g_t_desc,sizeof before)==0,"FS->HS restores stock bytes exactly");
    CHECK(gen3_usb_desc_sync(2)==0 && gen3_usb_desc_sync(3)==0 && gen3_usb_desc_sync(2)==0 && mps(S[0])==64 && mps(S[4])==64,"repeated speed changes tracked");
    desc_init(); g_t_desc[0x8009E802-0x8009E400+2]=0x82; {uint32_t r=gen3_usb_desc_refusals(); memcpy(before,g_t_desc,sizeof before);
    CHECK(gen3_usb_desc_sync(2)<0 && gen3_usb_desc_refusals()==r+1 && memcmp(before,g_t_desc,sizeof before)==0,"one unexpected site: refuse, write NOTHING");}
    desc_init(); g_t_desc[0x8009E65B-0x8009E400u+4]=0x12; memcpy(before,g_t_desc,sizeof before);
    CHECK(gen3_usb_desc_sync(2)<0 && memcmp(before,g_t_desc,sizeof before)==0,"unexpected wMaxPacketSize refused");
    desc_init(); model_speed=2; ep0_calls=0; gen3_usb_ep0(); CHECK(ep0_calls==1 && mps(S[2])==64,"EP0 wrapper: patch first, then original handler");
    model_speed=3; gen3_usb_ep0(); CHECK(ep0_calls==2 && mps(S[2])==512,"EP0 wrapper restores HS");
}

/* ---- R8: non-modal CDC (#MODE,LIVE), speed-state reset, MSC key fallback ---- */
void gen3_usb_test_reset_selection(void);
static void test_live(void)
{
    uint32_t lr;
    gen3_usb_test_reset_selection(); g_t_usb.mode=2; g_t_usb.active=1; g_t_maxp=64; g_t_csr=0; g_t_settings[0x134]=1;
    run_cmds(); wr_total=0;
    CHECK(gen3_usb_request_live()==GEN3_LIVE_NOSCREEN,"LIVE refused outside the stock USB screen");
    gen3_screen_valid=1; gen3_screen_lr=0x80018D80u; gen3_screen_f134=7;
    CHECK(gen3_screen_exit_check()==0,"no exit without a request");
    wr_total=0; feed("#MODE,LIVE\n"); gen3_cmd_service();
    CHECK(gen3_screen_exit_check()==0,"no exit while the reply is still queued");
    for(int i=0;i<10;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
    CHECK(!strcmp(out,"#OK,LIVE\n"),"#MODE,LIVE reply");
    g_t_csr=1; CHECK(gen3_screen_exit_check()==0,"no exit while TXPKTRDY is still set"); g_t_csr=0;
    lr=gen3_screen_exit_check(); CHECK(lr==0x80018D80u,"exit returns the saved caller lr");
    CHECK(g_t_settings[0x134]==7 && gen3_usb_live_active() && !gen3_screen_valid,"settings[0x134] restored, live active, screen no longer valid");
    CHECK(gen3_screen_exit_check()==0,"exit only once");
    wr_total=0; feed("#MODE,LIVE\n"); for(int i=0;i<10;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
    CHECK(!strcmp(out,"#OK,LIVE,ALREADY\n"),"LIVE twice is idempotent");
    wr_total=0; feed("#MODE,MSC\n"); for(int i=0;i<10;i++){ gen3_usb_service(); gen3_cmd_service(); } memcpy(out,wr_data,wr_total); out[wr_total]=0;
    CHECK(!strcmp(out,"#ERR,NOTMODAL\n"),"MSC refused while the main loop runs (flash is written by the stock firmware)");
    /* R8.1: repeated entry/exit with different saved contexts; a request cancelled by disconnect/reset must not exit later */
    gen3_screen_valid=1; gen3_screen_lr=0x80018D80u; gen3_screen_f134=0; g_t_settings[0x134]=1; gen3_usb_select_mode(4);
    CHECK(gen3_usb_request_live()==GEN3_LIVE_OK,"second screen entry accepts LIVE again");
    g_t_usb.active=0; for(int i=0;i<4;i++){ gen3_usb_service(); gen3_cmd_service(); } g_t_usb.active=1; for(int i=0;i<4;i++){ gen3_usb_service(); gen3_cmd_service(); }
    CHECK(gen3_screen_exit_check()==0 && !gen3_usb_live_active(),"request cancelled by disconnect/reconnect: no silent exit");
    CHECK(gen3_usb_request_live()==GEN3_LIVE_OK,"host can ask again after reconnect"); for(int i=0;i<4;i++){ gen3_usb_service(); gen3_cmd_service(); }
    CHECK(gen3_screen_exit_check()==0x80018D80u && g_t_settings[0x134]==0 && gen3_usb_live_active(),"second cycle exits with its own saved context and restores flag 0 (sysParm saves re-enabled)");
    uint32_t m0=g_t_usb.mode; gen3_usb_select_mode(4); CHECK(!gen3_usb_live_active() && g_t_usb.mode==m0,"re-entering the stock USB screen ends live mode");
    /* screen entered again, MSC selected through a key fallback: LIVE refused */
    gen3_screen_valid=1; wr_total=0; gen3_usb_test_reset_selection(); gen3_screen_valid=1;
    for(int i=0;i<20001;i++) gen3_usb_screen_key(0);
    gen3_usb_screen_key(3); CHECK(gen3_usb_msc_selected()==1,"physical key after the arm period selects stock MSC (no CDC host seen)");
    CHECK(gen3_usb_request_live()==GEN3_LIVE_MSC,"LIVE refused after MSC selection");
    gen3_usb_test_reset_selection(); gen3_usb_screen_key(3); gen3_usb_screen_key(0); gen3_usb_screen_key(3);
    CHECK(!gen3_usb_msc_selected(),"keys before the arm period (entry key / its release) are ignored");
    for(int i=0;i<20001;i++) gen3_usb_screen_key(0); feed("#VER\n"); gen3_usb_screen_key(3);
    CHECK(!gen3_usb_msc_selected(),"no key fallback once a CDC host has talked");
    g_t_usb.ep0_state=3; gen3_usb_bus_reset(); CHECK(g_t_usb.ep0_state==0,"bus reset clears the stock speed-state byte (packet-size table recomputed after renegotiation)");
    gen3_usb_test_reset_selection(); while(gen3_usb_rx_byte()>=0){} g_t_usb.mode=0; g_t_usb.active=0; wr_calls=0; wr_total=0; g_t_maxp=0; g_t_csr=1; g_t_settings[0x134]=0;
}
int main(void){ test_desc(); test_keys(); test_live(); test_usb(); test_cmd(); test_atomic_and_epoch(); test_wave(); test_wav3(); puts(fails?"FAILURES":"ALL GEN3 HOST TESTS PASS"); return fails!=0; }

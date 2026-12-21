# V10-R21 collaboration handoff
No third-party code used; no private repository consulted. Shared V9/V10 findings (stock body addresses):
* Roll: worker `0x8001747C` fetch = clamped ring start `s[0x44]-s[0x30]` (roll, `s[0xEE]==0`), `n=E2-E0+1`, `x=f2u(n*s_float[0xE4])`, `param=ceil(x/3000)`, `count=x/param`, `0x8000F7DC(buf,start,count,ch,param)` (no setup/wait/trigger-pos); CH-B only with `s[0x78]!=0`. Main-loop timers: `0x8009E864` 50 ms display pass, `0x8009E870` 200 ms worker (auto-restart, checked inside the display pass), `0x8009E858` 2 s watchdog, `0x8009E87C` 50 ms.
* `s[0xED]=1` only for tb >= 200 ms/div, where `s[0xEF]=s[0xF4]=0` always: roll uses the envelope read-out `0x80011B34`; `0x8001331C/0x8001C42C` belong to the fast-timebase path, not roll.
* Frequency/duty engine inputs: `sb+0x14 = count*25000/n` and `s[0x18]`; not column spacing.
* Native: `acq_session_roll_fetch` (shared_f1c100s/src/acq_session.c), `app.c roll_service`; vectors `tests/vectors/r21_roll.txt` (generator `tests/emu_diff_r21_roll.py`, needs the local stock body).
Open: ring/window time alignment and CH-B gate `s[0x78]` in roll; AUTO states and FPGA regs 0x12/0x14/0x18/0x19; zoom second view; fast-timebase interpolation path.
Licensing: skysurf material carries no licence and is evidence only; no licences assigned on others' behalf.

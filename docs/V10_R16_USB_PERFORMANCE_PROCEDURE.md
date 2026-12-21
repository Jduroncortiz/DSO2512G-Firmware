# Hardware performance-characterization procedure (to be run only with separate Operator authorization)

No USB throughput or latency has been measured; none is claimed. No arbitrary software throughput limit exists in the code: limits are structural (one max-packet per service call, ≤8 packets per direction per call, 1 KB RX ring, 2 KB TX ring, 1 s TX watchdog).
1. **Enumeration:** connect to a Linux host (`dmesg`, `lsusb -v`) and a Windows host (usbser). Record negotiated speed, descriptor dump, any reset loop. Repeat after hot-unplug/replug ×20, and with the host closed/opened (DTR).
2. **Control latency:** time `#VER` round trips (1000×) idle; then while the instrument runs at the fastest and slowest timebase; log the max. Compare to the USB 500 ms request limit.
3. **Loop timing:** toggle a spare observable (UART2 timestamp lines) around `app_step`, `app_view_draw`, `app_usb_service` to measure worst-case iteration time without USB traffic; then with continuous `#WAV3,1` polling.
4. **Throughput:** host reads `#WAV3,1` frames back-to-back (hex, 12 KB for two channels) for 60 s; record frames/s, bytes/s, `cdc.tx_aborts`, `rx_full_events`, `skipped` snapshots.
5. **Acquisition interaction:** compare capture rate (`frames` per second from `#STATUS`) with and without USB polling; verify trigger behaviour and key response unchanged.
6. **Fault paths:** unplug during a frame; reset during a frame; stop reading mid-frame (watchdog 1 s); send over-long lines; send command bursts while a frame streams.
7. **Remote configuration:** step every setting both ways under run/stop/single; confirm the same results as the keys and no unexpected FAULT.
Outputs: raw logs plus a table of measured values. Only then can any performance statement be made.

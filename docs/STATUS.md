# Project status

English summary of [HANDOFF.md](../HANDOFF.md) (Russian). Snapshot of 14 Dec 2026; the project is paused.

## Latest version

**0.7.0.67**, Windows 10 x64 build 19044, card PCI `17CB:1107` / subsystem `105B:E0F7` (NCM865).
The driver is a diagnostic NDIS miniport: Windows shows it as an Ethernet adapter. Run plan of this version:
[run-plan-0.7.0.67.md](../build/run-plan-0.7.0.67.md). Package lists, diffs and traces of the runs are not part of the
public copy.

State left on the test PC after the last run (checked read-only): the stored passphrase and the per-run registry
parameters were removed; the cold-start marker (`State\MhiColdTransferM2`) is in place, so the device reports
code 10 until the next cold boot. That is expected.

## Verified on hardware

| Milestone | Result | Report (Russian) |
|---|---|---|
| M1 | QRTR/QMI link to the firmware | [mhi-0.7.0.16-m1](../build/archive/mhi-0.7.0.16-m1.md) |
| M2 | WLFW ready | [mhi-0.7.0.22-m2-oem](../build/archive/mhi-0.7.0.22-m2-oem.md) |
| M3 | CE, HTC, WMI READY, MAC | [mhi-0.7.0.26-m3b](../build/archive/mhi-0.7.0.26-m3b.md) |
| M4 | Scan of 24 channels | [mhi-0.7.0.33-m4d](../build/archive/mhi-0.7.0.33-m4d.md) |
| M5 | DHCP, ping 20/20 | [mhi-0.7.0.43-m5c3-3](../build/archive/mhi-0.7.0.43-m5c3-3.md) |
| M6 | WPA2, group key rekey | [mhi-0.7.0.50-m6-5b2](../build/archive/mhi-0.7.0.50-m6-5b2.md) |
| M7 | Items 1–10 closed: REO/Block Ack, PN replay check, disconnect, recovery R1–R4, warm-path checks ([mhi.md](../build/notes/mhi.md)), 2100 s run, 35/35 rekeys | [mhi-0.7.0.66-m7-11b](../build/mhi-0.7.0.66-m7-11b.md) |
| M8-1 | All mandatory criteria met, report awaiting review. TX drops 24 164 → 0, ping 900/900, SHA-256 of 4/4 transfers matched, 35/35 rekeys, no PN failures, no lost ETW events, clean stop | [mhi-0.7.0.67-m8-1](../build/mhi-0.7.0.67-m8-1.md) |

## Open questions

- **WLFW memory fallback** ([boot-qmi.md](../build/notes/boot-qmi.md)). The firmware asks for 7 MB, which with
  alignment becomes 15.4 MB of contiguous memory below 4 GB. If that memory is fragmented (e.g. after starting a VM),
  the card cannot start. Next step: study how to answer the request with smaller segments.
- **Upload/download speed ratio** is 0.880 alone but 0.686 with a parallel ping (target 0.8). Under load the TX FIFO
  reached 615/1024, queue wait up to 79 ms, TCL ring up to 507 slots.
- **Ping latency** reaches 110 ms with a phone as the access point; with the Ubuntu hostapd access point (M7-11b) the
  maximum was 32 ms.
- **Recovery R5 and driver restart** without a power cycle are not confirmed
  ([m7-d5b-plan.md](../build/archive/m7-d5b-plan.md)). Only R1–R4, as implemented, are allowed.
- Further M8 work and the move to **WDI** (a real Wi-Fi adapter in Windows) need a separate task.

## How to resume

1. Read [CLAUDE.md](../CLAUDE.md) in full (development rules), the [notes index](NOTES-INDEX.md), the
   [archive index](../build/archive/INDEX.md) and the M8-1 report. Get a task from the reviewer.
2. Check the package, hashes and signatures. For any change build a new version following rule 6 of CLAUDE.md
   (new version number, `/W4 /WX`, all model tests, InfVerif, Inf2Cat, signature check). Get the package and the run
   plan reviewed before running.
3. The owner powers the PC off, boots it cold and explicitly allows **one** run. Do not start virtual machines before
   the run; if a `vmware-vmx` process exists, stop.
4. Read-only checks: cold-start marker, Internet Connection Sharing, the adapter, the access point
   (`tools/ap-check.ps1 -Mode Check`) and the stored passphrase (`wpa-key.ps1 -Check`). Only the owner types passwords.
5. Give the owner one command from the plan. The marker is cleared only by `run-m3b.ps1` inside an allowed run.
   Afterwards: access point log tail, summary, report, power-off. One run per power cycle.

Keep DMA memory below 4 GB held until power-off. Never touch PCI Bus Master. Never write or print secrets.

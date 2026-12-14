Русская версия → [README.ru.md](README.ru.md)

# WCN7850 / NCM865 — unofficial Wi-Fi driver for Windows 10 x64

An unofficial, experimental driver for the **Qualcomm WCN7850** Wi-Fi chip (FastConnect 7800, M.2 module **NCM865**,
PCI `17CB:1107`, subsystem `105B:E0F7`) on **Windows 10 x64** (21H2, build 19044).

Qualcomm ships drivers for this card for Windows 11 only. This project is a from-scratch KMDF/NDIS 6.50 miniport that
boots the card's own firmware, talks to it over MHI/QMI/WMI/HTT and joins a WPA2-Personal network. It is research code:
it works on one test machine and is **not** a product. Most design notes and reports are in Russian; this page,
[docs/STATUS.md](docs/STATUS.md) and [docs/NOTES-INDEX.md](docs/NOTES-INDEX.md) are in English.

The main reference was the OpenBSD [qwz(4)](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c) driver; Linux
ath12k and MHI were used only to cross-check the protocol (no GPL code was copied).

## Status

Current version: **0.7.0.67** (14 Dec 2026). Every milestone below was verified on real hardware; the linked reports are in Russian.

| Milestone | Verified on hardware | Report |
|---|---|---|
| M1 | Firmware loaded over MHI; QRTR/QMI link to it | [mhi-0.7.0.16-m1](build/archive/mhi-0.7.0.16-m1.md) |
| M2 | WLFW (firmware service) ready with the OEM firmware | [mhi-0.7.0.22-m2-oem](build/archive/mhi-0.7.0.22-m2-oem.md) |
| M3 | Copy engines, HTC, WMI READY, MAC address read | [mhi-0.7.0.26-m3b](build/archive/mhi-0.7.0.26-m3b.md) |
| M4 | Scan of 24 channels (2.4 and 5 GHz) | [mhi-0.7.0.33-m4d](build/archive/mhi-0.7.0.33-m4d.md) |
| M5 | Open network: association, DHCP, ping 20/20 | [mhi-0.7.0.43-m5c3-3](build/archive/mhi-0.7.0.43-m5c3-3.md) |
| M6 | WPA2-PSK (CCMP) 4-way handshake, group key rekey | [mhi-0.7.0.50-m6-5b2](build/archive/mhi-0.7.0.50-m6-5b2.md) |
| M7 | Block Ack/REO, replay (PN) check, disconnect, recovery R1–R4, 2100 s run under load | [mhi-0.7.0.66-m7-11b](build/mhi-0.7.0.66-m7-11b.md) |
| M8-1 | Lossless TX under load: 0 dropped packets, ping 900/900, ~130 Mbit/s down / ~117 up, 35/35 rekeys | [mhi-0.7.0.67-m8-1](build/mhi-0.7.0.67-m8-1.md) |

**Works:** one WPA2-Personal (CCMP) network, DHCP, normal IP traffic, group key rekeying, disconnect and limited
recovery. WPA2 was tested against a hostapd access point on 5 GHz channel 44 (HT40).

**Does not work / not implemented:**
- **WDI** — Windows sees the card as an *Ethernet* adapter, not as Wi-Fi: no network list, no Wi-Fi UI. The SSID is set
  in the INF, the passphrase with `wpa-key.ps1` (stored with DPAPI).
- **WPA3** (SAE), WPA2-Enterprise, networks that require PMF (802.11w), roaming.
- **6 GHz**, Wi-Fi 6/7 features (HE/EHT, MLO), power saving, Bluetooth.
- **Signing** — no production or WHQL signature; test signing only.
- Driver restart without a power cycle, Windows 11, other WCN7850 modules.

See [docs/STATUS.md](docs/STATUS.md) for open questions.

## ⚠️ Warnings

- **This is experimental kernel code.** A bug means a blue screen, a hang or memory corruption. Use a spare machine,
  have a backup and a way to recover it. Read [ROLLBACK.md](ROLLBACK.md) (Russian) before installing.
- **Test-signing mode is required** (`bcdedit /set testsigning on`). It requires **Secure Boot to be disabled** and
  BitLocker to be suspended, which weakens the security of the system.
- **DMA is held until power-off.** The driver allocates DMA memory below 4 GB and never releases it while the card can
  still write to it. After the driver stops, **fully power off the PC (cut power, not just restart)** before loading it
  again. A warm restart of the driver is not supported and may hang the system.
- Memory below 4 GB must not be fragmented at start (about 15.4 MB contiguous for the firmware). Starting virtual
  machines before the driver loads has made the start fail.
- Tested on one card only (`PCI\VEN_17CB&DEV_1107&SUBSYS_E0F7105B&REV_01`); the INF matches only this ID.
- No firmware is included (see below). No warranty of any kind — see [LICENSE](LICENSE).

## Building

Requirements: [Enterprise WDK](https://learn.microsoft.com/windows-hardware/drivers/download-the-wdk) for Windows 10,
version 2004 (eWDK 19041, Visual Studio 2019 Build Tools), and your own code-signing test certificate.

1. Mount or unpack the eWDK. Edit the paths in `ewdk-build.cmd` (eWDK location and project directory).
2. Build the driver (`/W4 /WX`): `cmd /c ewdk-build.cmd` → `x64\Debug\wcn7850.sys`.
3. Model tests (no hardware needed): `build\m3b-test-0.7.0.67\run.cmd`. They use MSVC from the eWDK and need
   `um\x64` libraries from the eWDK ISO (drive letter in `WCN_ISO`). Expected result: `ALL PASS`.
   `tests/run.sh` (gcc/clang) covers only the early stages (up to M4b) and is not maintained.
4. Put the firmware files next to `wcn7850.sys`, run `InfVerif`, sign the SYS, run `Inf2Cat`, sign the CAT
   (`signtool sign /fd sha256 ...`).
5. Install on a test-signing machine: `pnputil /add-driver wcn7850.inf /install`. The run procedure and diagnostics
   (ETW) are in `run-m3b.ps1` and [README-dev.md](README-dev.md) (Russian).

Details: [build/notes/build.md](build/notes/build.md) (Russian). Paths in scripts and reports were anonymized:
`<root>` stands for the original working directory, where the project lived in `<root>\NCM865-Win10-Codex-Handoff\WCN7850`.
Replace it with your own paths. No prebuilt `.sys`/`.cat` files are provided.

## Firmware

Qualcomm firmware and board data belong to their owners and are **not distributed** here. The driver reads them from
the directory of the loaded `wcn7850.sys`, so they must be in the driver package next to the SYS before `Inf2Cat`:

| File | Source |
|---|---|
| `wlanfw20.mbn` | Qualcomm WLAN driver package 3.1.0.1794 for the NCM865 module (`New/Wlan`), SHA-256 `27634b3cd3d676cf28171b2c22b1eccdc3d6c86f9d4e78a2aacf77ebf25aa1e3` |
| `bdwlan_wcn785x_2p0_ncm865.elf` | same package, SHA-256 `44846045988e12fbac491a8de6f17db30d8f9ca464619f9d8c919b52d0e70978` |
| `regdb.bin`, `phy_ucode20.elf` | same package |

The package is the Windows 11 driver distributed by the laptop or module vendor. Use only files you obtained lawfully and
whose terms allow this use. Firmware from `linux-firmware` (`ath12k/WCN7850/hw2.0`) uses a different board-data format
and has not been tested with this driver.

## Repository layout

| Path | Contents |
|---|---|
| `src/` | the driver: `wdi_miniport.c` — entry point and stages; `mhi_*`, `boot_*` — boot; `qrtr_m1`, `wlfw_m2` — QMI; `ce_*`, `wmi_*`, `htt_*` — commands; `rx_*`, `tx_*`, `reo_*` — data path; `wpa*`, `rsn`, `m6_*` — WPA2 |
| `tests/` | model tests for each stage (plain C, no hardware), `frames/` — frames captured via ETW, `mock/` — WDK stubs |
| `tools/` | constant generators and cross-checks, ETW frame decoder, test access point checks |
| `wcn7850.inf`, `wcn7850.vcxproj` | driver package and WDK project |
| `ewdk-build.cmd`, `build-core.cmd` | build scripts for the eWDK |
| `run-m3b.ps1`, `wpa-key.ps1`, `clear-m2-marker.ps1`, `identify.ps1` | test run, Wi-Fi passphrase (DPAPI), cold-start marker, card identification |
| `docs/` | English status summary and notes index |
| `build/notes/` | technical notes by topic (Russian) — index in English: [docs/NOTES-INDEX.md](docs/NOTES-INDEX.md) |
| `build/*.md`, `build/archive/*.md`, `build/review-codex/` | milestone plans, run reports and reviews (Russian) |
| `CLAUDE.md`, `HANDOFF.md`, `START-HERE.md`, `README-dev.md` | development rules, current state, original brief, developer README (Russian) |

MAC and network addresses in reports were replaced (`XX:XX:XX:XX:XX:XX`, `192.0.2.x`; in tests `02:00:00:00:00:0N`).

## Acknowledgements

- **Stefan Sperling** and the OpenBSD developers — the [qwz(4)](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c)
  driver, the main reference for this project.
- **Damien Bergamini** and the OpenBSD net80211 developers — 4-way handshake and CCMP logic.
- The Linux **ath12k** and **MHI** developers (Qualcomm Innovation Center, The Linux Foundation) — protocol cross-checks.
- Exact revisions of all references: [build/notes/sources.md](build/notes/sources.md).

## License

[ISC](LICENSE), with the notices of the OpenBSD qwz(4) and net80211 authors for the derived parts. Firmware is not
covered by this license.

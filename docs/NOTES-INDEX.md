# Notes index

English index of the technical notes in [build/notes/](../build/notes/). The notes themselves are in Russian.
Milestone names (M1…M8) and versions (0.7.0.N) in the notes match the run reports in `build/` and `build/archive/`
([archive index](../build/archive/INDEX.md), Russian).

## Boot and transport

| File | Contents |
|---|---|
| [boot-qmi.md](../build/notes/boot-qmi.md) | Start-up order up to WMI READY: firmware boot, QMI/WLFW, M2, SERVICE_READY, firmware memory requests (mem_req) |
| [mhi.md](../build/notes/mhi.md) | MMIO window, MSI, wake, MHI event rings, DMA rules; stop sequence and SoC reset steps (channel STOP, MHI RESET, SoC reset — recovery R1–R4) |
| [ce-htc.md](../build/notes/ce-htc.md) | Copy engine rings, HTC, WMI credit waits |

## Data path

| File | Contents |
|---|---|
| [dp-htt.md](../build/notes/dp-htt.md) | RXDMA and refill rings, HTT SRING_SETUP, T2H message 0x30, CMEM, REO/TCL set-up before INIT |
| [dp-rx.md](../build/notes/dp-rx.md) | Receive path through REO: `hal_rx_desc_wcn7850`, protected frames, decrypt status, PN (replay) rules |
| [dp-tx.md](../build/notes/dp-tx.md) | Transmit path: TCL, TX bank, WBM completions, refill replenishment |
| [reo-cmd.md](../build/notes/reo-cmd.md) | REO command and status rings: commands, statuses, queue stats, PN check per TID, Block Ack (ADDBA/DELBA) handling |
| [ndis.md](../build/notes/ndis.md) | NDIS 802.3 miniport: Initialize, Halt, frame conversion between Ethernet and 802.11 |

## WMI

| File | Contents |
|---|---|
| [wmi-pdev-vdev.md](../build/notes/wmi-pdev-vdev.md) | pdev parameters, world channel list, capabilities, VDEV_CREATE |
| [wmi-scan.md](../build/notes/wmi-scan.md) | START_SCAN, SCAN_EVENT, MGMT_RX |
| [wmi-mgmt.md](../build/notes/wmi-mgmt.md) | BSS selection, channel mode and rate, VDEV_START, AUTH/ASSOC, PEER_ASSOC, VDEV_UP; disconnect order (deauth, PEER_DELETE, VDEV_STOP) |
| [wmi-peer.md](../build/notes/wmi-peer.md) | PEER_CREATE, PEER_MAP, DEFAULT_ROUTING, REO queues |
| [wmi-key.md](../build/notes/wmi-key.md) | INSTALL_KEY for CCMP: command, order, RSC; group key rekey; TX bank; handling of secrets |
| [oem-ids.md](../build/notes/oem-ids.md) | WMI tags and IDs, unnamed OEM events |

## Security

| File | Contents |
|---|---|
| [wpa.md](../build/notes/wpa.md) | WPA2-PSK 4-way handshake and keys; what must never reach ETW traces |

## Cross-checks and analysis

| File | Contents |
|---|---|
| [peers-review.md](../build/notes/peers-review.md) | How other drivers (OpenBSD qwz, Linux ath12k, FreeBSD, macOS) drive WCN7850: question × driver table, findings 1–20 and their status |
| [layouts.md](../build/notes/layouts.md) | Structure layout differences between qwz and ath12k, `hal_rx_desc`, where the offset tables are |

## Environment

| File | Contents |
|---|---|
| [build.md](../build/notes/build.md) | Building with the eWDK, mounting the eWDK ISO, model tests, signing |
| [sources.md](../build/notes/sources.md) | Reference sources and licenses: OpenBSD qwz and net80211, Linux ath12k and MHI, with revisions and hashes |
| [INDEX.md](../build/notes/INDEX.md) | The original Russian index of these notes (also links plans and analyses in the archive) |

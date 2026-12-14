# Источники и лицензии

В публичный репозиторий не входят локальные копии эталонного кода (`build/m2-reference`, `build/ath12k-reference`,
`build/mhi-reference`, `build/net80211-m6`) и прошивка. Ниже — откуда их взять. Упоминания этих папок в отчётах и
CLAUDE.md относятся к рабочей копии разработчика.

Основной эталон — OpenBSD qwz (ISC + BSD-3-Clause-Clear, см. [LICENSE](../../LICENSE)). ath12k и MHI из Linux
(GPL-2.0 / BSD-3-Clause-Clear) использовались только для сверки протокола; GPL-код в драйвер не копировался.

## OpenBSD qwz (основной эталон)

Репозиторий [openbsd/src](https://github.com/openbsd/src). Снимок взят из `master` 10.12.2026; ревизии CVS:

| Файл | Ревизия | SHA256 снимка |
|---|---|---|
| [sys/dev/ic/qwz.c](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwz.c) | 1.93 (2026/10/29) | 9C3BF7490F8A9AFA35512A1D792C5201A09C4422FD7D2546587B9135105C74DA |
| [sys/dev/ic/qwzreg.h](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwzreg.h) | 1.19 (2026/10/01) | 149FF3B6DA0F9247A483CDB6277F7C7692A25F6757A8AC3ACEAC7DE7255565DB |
| [sys/dev/ic/qwzvar.h](https://github.com/openbsd/src/blob/master/sys/dev/ic/qwzvar.h) | 1.31 (2026/10/29) | 4689A4809D58C19423F3F1A893E306B6CAFF293B8579AD4A02A0227CC6E90629 |
| [sys/dev/pci/if_qwz_pci.c](https://github.com/openbsd/src/blob/master/sys/dev/pci/if_qwz_pci.c) | 1.21 (2026/10/17) | 8D0D460A7B63876B576EB01431E3031B85B12FCE1ACB94E44E65961C443F501A |

Коммит git-зеркала для этих ревизий не записан: при сверке выбирать коммит, в котором строка `$OpenBSD$` файла
совпадает с таблицей (или проверять по SHA256).

## OpenBSD net80211

### M6 (WPA2): коммит `71bff18b7cfbc7bdfa345cff9180cde097211651`

[sys/net80211 @ 71bff18b](https://github.com/openbsd/src/tree/71bff18b7cfbc7bdfa345cff9180cde097211651/sys/net80211).
Лицензия — ISC (Damien Bergamini). `src/wpa.c` написан заново по их логике.

| Файл | Версия | SHA256 |
|---|---|---|
| ieee80211_pae_input.c | 1.40 | fcb9126e1e5878843f5ef88d641975c527979740365994adf5c5aef367cced10 |
| ieee80211_pae_output.c | 1.34 | cea97b70cdfeb718a10a8b584d1b1e4198df5d7a099403ff230f3da04a45722c |
| ieee80211_crypto.c | 1.82 | 4f516c4a3847860340a309aaab0cb5b1dc80a8356d9603cf4e6b02e9e4f4e75c |
| ieee80211_crypto.h | 1.29 | a06112c65e182778f343fe61bd593ecd4292d7f03c86eefa5820f4bfd77768fb |
| ieee80211_crypto_ccmp.c | 1.22 | a4d4cd2e819f04d939a2b9f84031597dd7e5f70663804225cf33954553d6a384 |

### M2–M5 (только числа и логика): `master`, 10.12.2026

| Файл `sys/net80211/` | Ревизия | SHA256 |
|---|---|---|
| ieee80211.c | 1.92 | 2352BB96D782C335FDEAFD9DD55A47F90D6DFD672071B19310E91465C62B66A7 |
| ieee80211.h | 1.69 | 8F5B3B7383547F758EF183DA5EEBBB49FFBBC94967D647C7C927E3BDD2342554 |
| ieee80211_input.c | 1.265 | 955273D4F5C3FBD2037AC69D27C4F05B72A97744650CE9405E908F14A08097EC |
| ieee80211_node.c | 1.219 | DBB8AE1F529B256D5AFE9D5F79BB7E8B52EA96CFA786285ECF80D6D358375579 |
| ieee80211_node.h | 1.104 | D9F005E00B99EDAA4970ABC05D20BBC1E57549747E63C9A8990937C1D327027D |
| ieee80211_output.c | 1.149 | 142B7D746415E7152FF39A088A48AA0485151231391E569D400AB54AA56511A0 |
| ieee80211_proto.c | 1.114 | 953BEA072E42508145FA1EC1C87A34D2A62527D12DCB0D5AAF21D99AB7FAFEFE |
| ieee80211_var.h | 1.116 | ED86E43380DDB9675CC9CB2C2D4A93C4216B951A5A36DB0E9525ED600540912C |

## Linux ath12k и MHI (только сверка, GPL-код не копировать)

- MHI и ath12k PCI (`build/mhi-reference`): коммит
  [`d39a1d7486d98668dd34aaa6732aad7977c45f5a`](https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/tree/drivers/bus/mhi/host?id=d39a1d7486d98668dd34aaa6732aad7977c45f5a)
  — `drivers/bus/mhi/host/{boot,init,main,pm}.c`, `internal.h`, `include/linux/mhi.h`,
  `drivers/net/wireless/ath/ath12k/{mhi,pci}.c`.
- TX-банк, ENCRYPT_TYPE, EAPOL: коммит
  [`6fec999446d926e1f5d2c0efc306134f64f29686`](https://git.kernel.org/pub/scm/linux/kernel/git/torvalds/linux.git/tree/drivers/net/wireless/ath/ath12k/wifi7/dp_tx.c?id=6fec999446d926e1f5d2c0efc306134f64f29686),
  `drivers/net/wireless/ath/ath12k/wifi7/dp_tx.c` (SHA256 9579CA84914D18A973EC7E277084C9CEC6AC498E8539716B930C6B31A34FD32D).
- Остальные файлы `build/ath12k-reference` взяты из `master` 10.12.2026; коммит не записан, ревизию сверять по SHA256:

| Файл `drivers/net/wireless/ath/ath12k/` | SHA256 снимка |
|---|---|
| wmi.h | 630A75254368205EC64EE5AC08DA44C8AFAECCAD1FE00EC14C9DB1F36D830D56 |
| wmi.c | F8D3C1B4EF8274E22A63DCFF6DC371BA7152B93748C9F6631BD6732339E6A874 |
| dp.h | 03CAA4499A6CD124379AE8BF37011F8D42D7872B2F3C992A3E076C1998BD2322 |
| dp.c | D70C9B30E5F0E2AB62C95A60FE99EB6DF70AE68504625766DC1888594912640F |
| dp_htt.h | 4D30E6AB24B05D796E4C21D33531B7C9BEE7B078850C210FE324917AA998089B |
| dp_rx.h | C521FA419A77D9FD7157A4A0AA55E2805091CF52260DCF6F9034650ECCDE5816 |
| dp_rx.c | C72F56140F108129ACDC547AED17F770C8D335D08352BA4DF0AAA311EAC6A982 |
| hal.h | B6E9870E13C58CEDC297CAFDD1A06D4773C919794246D03B51F0C997DE77043E |
| core.c | D13F675B92D5701D36DE8B0F142C6B0B8190C88B79D4B4E341B4E91224B4522D |
| wifi7/hal.h | B8F8AA17D2E5D0AC8D59886F2F5718080C02BE2567E310011DE0A289F7DD0207 |
| wifi7/hal_desc.h | B0B21B3EDB625198D9B3E0E60EEC4F87AAB0BF99E67648A49FD96D6AF42141DF |
| wifi7/hal_rx_desc.h | A321F1A56723647C0DB5A648B42CA3B4421E4BBB8BCA6F4093A6D0590CD0FAF2 |
| wifi7/hal_wcn7850.h | 336A1759CBD8EAAD42F7044D8D74BD7A8B22F0E8B55991E484890E9EC5F32134 |

## Прошивка

Не распространяется. Где взять — [README](../../README.md#прошивка).

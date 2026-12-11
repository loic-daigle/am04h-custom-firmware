# Notices

The code and documentation written for this project are under the MIT License (`LICENSE`),
except for the following.

| Path | Owner / license |
|---|---|
| `firmware/stock_dump.bin` | Annlov AM04H stock firmware (a dump of one unit's SPI flash). The stock code is the property of its owners (Annlov, GeneralPlus and their suppliers); it is shared here, unmodified, so owners of this microscope can restore or build. Not covered by the MIT License. |
| `firmware/FW_full.bin`, `firmware/FW_v7e_full.bin`, `firmware/gp_cardvr_upgrade.bin`, release files | built from the stock firmware with this project's code added: the stock parts keep their owners' rights; our additions are MIT |
| `re/dec/`, `re/funcs.txt` | decompiled listings of the stock firmware, for interoperability research; same owners as the stock firmware |
| `assets/fonts/` | Inter and Nunito, SIL Open Font License 1.1 (`assets/fonts/OFL.txt`) |
| `arduino/frser-duino-uno-115200.hex` | frser-duino, GPL-2.0 (`arduino/frser-duino-COPYING.txt`, source: https://github.com/urjaman/frser-duino) |

"Annlov" and other product names belong to their owners. This project is not affiliated with or
endorsed by them. Flashing modified firmware is at your own risk (see the README).

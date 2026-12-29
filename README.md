# edk2-rmx2001

Experimental ARM64 UEFI (Project Silicium / `Mu-Silicium`, based on `KiryxaMeow/begonia-UEFI`) for **Realme 6 (`RMX2001` / `MT6785T`)**.

| Feature | Status | Notes |
|---|---|---|
| Display (`1080×2400`) | 🟡 | Live OVL scanout discovery (`0x14008000`) |
| Side Buttons | 🟡 | `MT6359` Power/Vol Up + `KP_MEM1` Vol Down |
| PMIC (`MT6359`) | ✅ | Shared `MT6785` / `MT6359` driver |
| SD Card (`MSDC-1`) | 🟡 | Inherited from `begonia-UEFI` |
| DualCore Integration | 🟡 | Chainloaded from `XNUP` `uefi` entry @ `0x40080000` |

## Build

Triggered via **Actions → Build RMX2001 UEFI** (`ubuntu-24.04`), uploading `UEFI-RMX2001.fd`.

> Built on `Project-Silicium/Mu-Silicium` and `KiryxaMeow/begonia-UEFI`. Experimental — keep a backup of your stock `boot` partition.

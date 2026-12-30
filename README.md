# edk2-rmx2001

Experimental ARM64 UEFI (Project Silicium / `Mu-Silicium`, based on `KiryxaMeow/begonia-UEFI`) for **Realme 6 (`RMX2001` / `MT6785T`)**.

| Feature | Status | Notes |
|---|---|---|
| DualCore Chainload | ✅ | Boots from `XNUP` `uefi` entry via `0x44300000` trampoline → `0x40080000` |
| Display (`1080×2400`) | ✅ | Live OVL scanout (`0x14008000`), GOP renders Project Silicium UI |
| PMIC (`MT6359`) | ✅ | Shared `MT6785` / `MT6359` driver |
| Side Buttons | ✅ | `MT6359` Power/Vol Up + `KP_MEM1` Vol Down |
| USB OTG (`xHCI`) | ✅ | `MT6785T` `SSUSB` Host + `MT6360` 5V/1.8A VBUS (`Hub` / `MassStorage` / `Kb` / `Mouse`) |
| Touchscreen (`NT36672C`) | 🟡 | `SPI3` `EFI_ABSOLUTE_POINTER_PROTOCOL` (`1080×2400`, FW loaded by DualCore) |
| SD Card (`MSDC-1`) | 🟡 | Put FAT32 `\EFI\BOOT\BOOTAA64.EFI` to boot an OS / UEFI Shell |

## Build

Triggered via **Actions → Build RMX2001 UEFI** (`ubuntu-24.04`), uploading `UEFI-RMX2001.fd`.

> Built on `Project-Silicium/Mu-Silicium` and `KiryxaMeow/begonia-UEFI`. Experimental — keep a backup of your stock `boot` partition.

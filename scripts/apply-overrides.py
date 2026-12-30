#!/usr/bin/env python3
"""Apply RMX2001 hardware overrides, USB/touch stack, and persistent ramoops/USB FAT32 logging."""
from pathlib import Path

# 1. Display height: begonia 1080x2340 -> RMX2001 1080x2400
disp = Path("Platforms/Xiaomi/begoniaPkg/Library/BegoniaDisplayLib/BegoniaDisplayLib.c")
t = disp.read_text()
if "2340" in t:
    disp.write_text(t.replace("2340", "2400"))

dsc = Path("Platforms/Xiaomi/begoniaPkg/begonia.dsc")
d = dsc.read_text()
d = d.replace("PcdFrameBufferHeight|2340", "PcdFrameBufferHeight|2400")
d = d.replace('"Redmi Note 8 Pro"', '"Realme 6"')
d = d.replace('"begonia"', '"RMX2001"')
d = d.replace('"Redmi_Note_8_Pro"', '"RMX2001"')

# 2. Enable DEBUG() output into RamoopsSerialPortLib on RELEASE builds (without ASSERT deadloops)
sil_dsc = Path("Silicon/Silicium/SiliciumPkg/SiliciumPkg.dsc.inc")
sd = sil_dsc.read_text()
if "-D MDEPKG_NDEBUG" in sd:
    sil_dsc.write_text(sd.replace(" -D MDEPKG_NDEBUG", "").replace("-D MDEPKG_NDEBUG", ""))
    print("Removed -D MDEPKG_NDEBUG from SiliciumPkg.dsc.inc for live Ramoops DEBUG logging")

# 2b. Map Android ramoops console (0x4D09F000, 256 KiB) as reserved write-through memory
mmap = Path("Platforms/Xiaomi/begoniaPkg/Library/MemoryMapLib/MemoryMapLib.c")
mm = mmap.read_text()
if "Ramoops Console" not in mm:
    disp_anchor = '  {"Display Reserved",   0,          0,          AddMem, MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH}'
    assert disp_anchor in mm, "Display Reserved anchor missing in MemoryMapLib.c"
    mm = mm.replace(
        disp_anchor,
        '  {"Ramoops Console",    0x4D09F000, 0x00040000, AddMem, MEM_RES, SYS_MEM_CAP, Reserv, WRITE_THROUGH},\n'
        + disp_anchor,
        1,
    )
    mmap.write_text(mm)
    print("Patched MemoryMapLib.c with Ramoops Console (0x4D09F000, 256 KiB)")

# 3. Patch begonia.dsc with USB xHCI host + hub/keyboard/mouse/storage + NvtTouch + RamoopsSerialPortLib
marker = "Mt6785XhciDxe.inf"
if marker not in d:
    d += (
        "\n[Components]\n"
        "  begoniaPkg/Drivers/Mt6785XhciDxe/Mt6785XhciDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
        "  MdeModulePkg/Bus/Pci/NonDiscoverablePciDeviceDxe/NonDiscoverablePciDeviceDxe.inf {\n"
        "    <LibraryClasses>\n"
        "      IoMmuLib|begoniaPkg/Library/IdentityIoMmuLib/IdentityIoMmuLib.inf\n"
        "  }\n"
        "  MdeModulePkg/Bus/Pci/XhciDxe/XhciDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
        "  MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
        "  MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
        "  MdeModulePkg/Bus/Usb/UsbMouseDxe/UsbMouseDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
        "  MdeModulePkg/Bus/Usb/UsbMouseAbsolutePointerDxe/UsbMouseAbsolutePointerDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
    )
if "NvtTouchDxe.inf" not in d:
    d += (
        "\n[Components]\n"
        "  begoniaPkg/Drivers/NvtTouchDxe/NvtTouchDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
    )
if "RmxAcpiDxe.inf" not in d:
    d += (
        "\n[Components]\n"
        "  begoniaPkg/Drivers/RmxAcpiDxe/RmxAcpiDxe.inf {\n"
        "    <BuildOptions>\n"
        "      *_*_*_CC_FLAGS = -UMDEPKG_NDEBUG\n"
        "  }\n"
    )
if "RamoopsSerialPortLib.inf" not in d:
    d += (
        "\n[LibraryClasses]\n"
        "  SerialPortLib|begoniaPkg/Library/RamoopsSerialPortLib/RamoopsSerialPortLib.inf\n"
        "  DebugLib|MdePkg/Library/BaseDebugLibSerialPort/BaseDebugLibSerialPort.inf\n"
        "\n[PcdsFixedAtBuild]\n"
        "  gEfiMdePkgTokenSpaceGuid.PcdDebugPropertyMask|0x02\n"
        "  gEfiMdePkgTokenSpaceGuid.PcdDebugClearMemoryValue|0x00\n"
        "  gEfiMdePkgTokenSpaceGuid.PcdDebugPrintErrorLevel|0x80000043\n"
    )
if "PcdConInConnectOnDemand|FALSE" not in d:
    d += "\n[PcdsFixedAtBuild]\n  gEfiMdeModulePkgTokenSpaceGuid.PcdConInConnectOnDemand|FALSE\n"
dsc.write_text(d)
print("Patched begonia.dsc")

# 4. Patch Include/DXE.inc
dxe = Path("Platforms/Xiaomi/begoniaPkg/Include/DXE.inc")
x = dxe.read_text()
if marker not in x:
    usb_block = (
        "  INF begoniaPkg/Drivers/Mt6785XhciDxe/Mt6785XhciDxe.inf\n"
        "  INF MdeModulePkg/Bus/Pci/NonDiscoverablePciDeviceDxe/NonDiscoverablePciDeviceDxe.inf\n"
        "  INF MdeModulePkg/Bus/Pci/XhciDxe/XhciDxe.inf\n"
        "  INF MdeModulePkg/Bus/Usb/UsbBusDxe/UsbBusDxe.inf\n"
        "  INF MdeModulePkg/Bus/Usb/UsbMassStorageDxe/UsbMassStorageDxe.inf\n"
        "  INF MdeModulePkg/Bus/Usb/UsbKbDxe/UsbKbDxe.inf\n"
        "  INF MdeModulePkg/Bus/Usb/UsbMouseDxe/UsbMouseDxe.inf\n"
        "  INF MdeModulePkg/Bus/Usb/UsbMouseAbsolutePointerDxe/UsbMouseAbsolutePointerDxe.inf\n"
    )
    anchor = "  INF MdeModulePkg/Bus/Scsi/ScsiDiskDxe/ScsiDiskDxe.inf\n"
    assert anchor in x, "DXE.inc anchor missing"
    x = x.replace(anchor, anchor + "\n" + usb_block, 1)
if "NvtTouchDxe.inf" not in x:
    anchor3 = "  INF SiliciumPkg/Drivers/KeypadDxe/KeypadDxe.inf\n"
    assert anchor3 in x, "DXE.inc KeypadDxe anchor missing"
    x = x.replace(anchor3, anchor3 + "  INF begoniaPkg/Drivers/NvtTouchDxe/NvtTouchDxe.inf\n", 1)
if "RmxAcpiDxe.inf" not in x:
    anchor4 = "  INF begoniaPkg/Drivers/NvtTouchDxe/NvtTouchDxe.inf\n"
    assert anchor4 in x, "DXE.inc NvtTouchDxe anchor missing"
    x = x.replace(anchor4, anchor4 + "  INF begoniaPkg/Drivers/RmxAcpiDxe/RmxAcpiDxe.inf\n", 1)
dxe.write_text(x)
print("Patched DXE.inc")

# 5. Patch EfiLoader.inf + EfiLoader.c: log diagnostics + save \rmx2001-uefi.log BEFORE StartImage()
linf = Path("Platforms/Xiaomi/begoniaPkg/Applications/EfiLoader/EfiLoader.inf")
li = linf.read_text()
for lib in ("IoLib", "PrintLib", "CacheMaintenanceLib"):
    if f"  {lib}\n" not in li:
        li = li.replace("  BaseMemoryLib\n", f"  BaseMemoryLib\n  {lib}\n", 1)
if "gEfiUsb2HcProtocolGuid" not in li:
    li = li.replace(
        "  gEfiUnicodeCollation2ProtocolGuid\n",
        "  gEfiUnicodeCollation2ProtocolGuid\n"
        "  gEfiPciIoProtocolGuid\n"
        "  gEfiUsb2HcProtocolGuid\n"
        "  gEfiUsbIoProtocolGuid\n"
        "  gEfiSimpleTextInProtocolGuid\n"
        "  gEfiSimplePointerProtocolGuid\n"
        "  gEfiAbsolutePointerProtocolGuid\n",
        1,
    )
if "gEfiGlobalVariableGuid" not in li:
    li += "\n[Guids]\n  gEfiGlobalVariableGuid\n"
linf.write_text(li)

loader = Path("Platforms/Xiaomi/begoniaPkg/Applications/EfiLoader/EfiLoader.c")
l = loader.read_text()
if "RmX2001UsbStatus" not in l:
    incs = (
        "#include <Uefi.h>\n"
        "#include <Guid/GlobalVariable.h>\n"
        "#include <Library/CacheMaintenanceLib.h>\n"
        "#include <Library/IoLib.h>\n"
        "#include <Library/PrintLib.h>\n"
        "#include <Protocol/PciIo.h>\n"
        "#include <Protocol/Usb2HostController.h>\n"
        "#include <Protocol/UsbIo.h>\n"
        "#include <Protocol/SimpleTextIn.h>\n"
        "#include <Protocol/SimplePointer.h>\n"
        "#include <Protocol/AbsolutePointer.h>\n"
    )
    helpers = r"""
#define RMX_PLOG_BASE 0x4D09F000ULL
#define RMX_PLOG_TOT  0x00040000u
#define RMX_PLOG_SIG  0x43474244u
typedef struct { UINT32 Sig; UINT32 Start; UINT32 Size; } RMX_PLOG_HDR;
#define RMX_PLOG_CAP  (RMX_PLOG_TOT - (UINT32)sizeof (RMX_PLOG_HDR))
STATIC VOID RmxLogStr (CONST CHAR8 *S) {
  volatile RMX_PLOG_HDR *H = (volatile RMX_PLOG_HDR *)(UINTN)RMX_PLOG_BASE;
  volatile UINT8 *D = (volatile UINT8 *)(UINTN)(RMX_PLOG_BASE + sizeof (RMX_PLOG_HDR));
  if (H->Sig != RMX_PLOG_SIG || H->Start >= RMX_PLOG_CAP || H->Size > RMX_PLOG_CAP) { H->Sig = RMX_PLOG_SIG; H->Start = 0; H->Size = 0; }
  UINT32 At = H->Start, Sz = H->Size;
  while (S && *S) { D[At] = (UINT8)*S++; if (++At == RMX_PLOG_CAP) At = 0; if (Sz < RMX_PLOG_CAP) Sz++; }
  H->Start = At; H->Size = Sz;
  WriteBackDataCacheRange ((VOID *)(UINTN)RMX_PLOG_BASE, RMX_PLOG_TOT);
}
STATIC UINT32 RmxSaveLogToUsb (OUT BOOLEAN *SavedUsb, OUT EFI_STATUS *LastErr) {
  volatile RMX_PLOG_HDR *H = (volatile RMX_PLOG_HDR *)(UINTN)RMX_PLOG_BASE;
  volatile UINT8 *D = (volatile UINT8 *)(UINTN)(RMX_PLOG_BASE + sizeof (RMX_PLOG_HDR));
  UINT32 Sz = (H->Sig == RMX_PLOG_SIG && H->Start < RMX_PLOG_CAP && H->Size <= RMX_PLOG_CAP) ? H->Size : 0;
  *SavedUsb = FALSE;
  *LastErr = EFI_NOT_FOUND;
  if (Sz == 0) { *LastErr = EFI_NO_MEDIA; return 0; }
  UINT8 *Lin = AllocatePool (Sz);
  if (Lin == NULL) { *LastErr = EFI_OUT_OF_RESOURCES; return Sz; }
  UINT32 Begin = (H->Size < RMX_PLOG_CAP) ? 0 : H->Start;
  for (UINT32 I = 0; I < Sz; I++) { Lin[I] = D[(Begin + I) % RMX_PLOG_CAP]; }
  EFI_HANDLE *Fh = NULL; UINTN Fn = 0;
  EFI_STATUS St = gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL, &Fn, &Fh);
  if (!EFI_ERROR (St) && Fh) {
    for (UINTN I = 0; I < Fn; I++) {
      EFI_SIMPLE_FILE_SYSTEM_PROTOCOL *Fs = NULL; EFI_FILE_PROTOCOL *Rt = NULL; EFI_FILE_PROTOCOL *Lf = NULL;
      if (EFI_ERROR (gBS->HandleProtocol (Fh[I], &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs))) continue;
      if (EFI_ERROR (Fs->OpenVolume (Fs, &Rt))) continue;
      /* Delete any stale log so length always reflects the fresh boot */
      if (!EFI_ERROR (Rt->Open (Rt, &Lf, L"\\rmx2001-uefi.log", EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE, 0))) {
        Lf->Delete (Lf);
        Lf = NULL;
      }
      St = Rt->Open (Rt, &Lf, L"\\rmx2001-uefi.log", EFI_FILE_MODE_READ | EFI_FILE_MODE_WRITE | EFI_FILE_MODE_CREATE, 0);
      *LastErr = St;
      if (!EFI_ERROR (St) && Lf != NULL) {
        UINTN Ws = Sz;
        St = Lf->Write (Lf, &Ws, Lin);
        *LastErr = St;
        if (!EFI_ERROR (St)) { Lf->Flush (Lf); *SavedUsb = TRUE; }
        Lf->Close (Lf);
      }
      Rt->Close (Rt);
    }
    FreePool (Fh);
  }
  FreePool (Lin);
  return Sz;
}
STATIC BOOLEAN RmxWaitUsbConsent (VOID) {
  EFI_HANDLE *Kh = NULL, *Ph = NULL, *Ah = NULL;
  UINTN Kn = 0, Pn = 0, An = 0;
  UINT32 KeyEv = 0, PtrEv = 0, AbsEv = 0;
  CHAR8 Line[160];
  BOOLEAN SavedUsb = FALSE;
  EFI_STATUS Err = EFI_SUCCESS;
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleTextInProtocolGuid, NULL, &Kn, &Kh))) Kn = 0;
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimplePointerProtocolGuid, NULL, &Pn, &Ph))) Pn = 0;
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiAbsolutePointerProtocolGuid, NULL, &An, &Ah))) An = 0;
  Print (L"\r\n--- Live Input Test (no auto-boot) ---\r\n");
  Print (L"  Vol Up / 'y' = Boot USB loader\r\n");
  Print (L"  Power / Esc  = Save log & return\r\n");
  {
    CHAR8 CntLine[120];
    AsciiSPrint (CntLine, sizeof (CntLine), "INPUT HANDLES: Key=%u Ptr=%u Abs=%u\n", Kn, Pn, An);
    RmxLogStr (CntLine);
  }
  for (UINTN I = 0; I < Kn; I++) {
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL *Ti = NULL;
    if (!EFI_ERROR (gBS->HandleProtocol (Kh[I], &gEfiSimpleTextInProtocolGuid, (VOID **)&Ti)) && Ti != NULL) {
      Ti->Reset (Ti, FALSE);
    }
  }
  for (;;) {
    for (UINTN I = 0; I < Kn; I++) {
      EFI_SIMPLE_TEXT_INPUT_PROTOCOL *Ti = NULL;
      EFI_INPUT_KEY K;
      if (!EFI_ERROR (gBS->HandleProtocol (Kh[I], &gEfiSimpleTextInProtocolGuid, (VOID **)&Ti)) && Ti != NULL &&
          !EFI_ERROR (Ti->ReadKeyStroke (Ti, &K))) {
        KeyEv++;
        Print (L"  KEY#%u[%u] scan=%x uni=%x\r\n", KeyEv, I, K.ScanCode, K.UnicodeChar);
        AsciiSPrint (Line, sizeof (Line), "INPUT KEY#%u[%u] scan=%x uni=%x\n", KeyEv, I, K.ScanCode, K.UnicodeChar);
        RmxLogStr (Line);
        RmxSaveLogToUsb (&SavedUsb, &Err);
        if (K.ScanCode == SCAN_UP || K.UnicodeChar == L'y' || K.UnicodeChar == L'Y') {
          if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
          return TRUE;
        }
        if (K.ScanCode == SCAN_ESC || K.UnicodeChar == CHAR_CARRIAGE_RETURN) {
          if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
          return FALSE;
        }
      }
    }
    for (UINTN I = 0; I < Pn; I++) {
      EFI_SIMPLE_POINTER_PROTOCOL *Sp = NULL;
      EFI_SIMPLE_POINTER_STATE St;
      if (!EFI_ERROR (gBS->HandleProtocol (Ph[I], &gEfiSimplePointerProtocolGuid, (VOID **)&Sp)) && Sp != NULL &&
          !EFI_ERROR (Sp->GetState (Sp, &St))) {
        if (PtrEv < 10 && (St.RelativeMovementX || St.RelativeMovementY || St.LeftButton || St.RightButton)) {
          PtrEv++;
          Print (L"  PTR[%u] dx=%d dy=%d L=%u R=%u\r\n", I, St.RelativeMovementX, St.RelativeMovementY, St.LeftButton, St.RightButton);
          AsciiSPrint (Line, sizeof (Line), "INPUT PTR[%u] dx=%d dy=%d L=%u R=%u\n", I, St.RelativeMovementX, St.RelativeMovementY, St.LeftButton, St.RightButton);
          RmxLogStr (Line);
          if (PtrEv == 1) { RmxSaveLogToUsb (&SavedUsb, &Err); }
        }
      }
    }
    for (UINTN I = 0; I < An; I++) {
      EFI_ABSOLUTE_POINTER_PROTOCOL *Ap = NULL;
      EFI_ABSOLUTE_POINTER_STATE St;
      if (!EFI_ERROR (gBS->HandleProtocol (Ah[I], &gEfiAbsolutePointerProtocolGuid, (VOID **)&Ap)) && Ap != NULL &&
          !EFI_ERROR (Ap->GetState (Ap, &St))) {
        if (AbsEv < 10) {
          AbsEv++;
          Print (L"  ABS[%u] x=%lu y=%lu btn=%x\r\n", I, St.CurrentX, St.CurrentY, St.ActiveButtons);
          AsciiSPrint (Line, sizeof (Line), "INPUT ABS[%u] x=%lu y=%lu btn=%x\n", I, St.CurrentX, St.CurrentY, St.ActiveButtons);
          RmxLogStr (Line);
          if (AbsEv == 1) { RmxSaveLogToUsb (&SavedUsb, &Err); }
        }
      }
    }
    gBS->Stall (40000);
  }
}
"""
    diag_block = r"""  {
    CHAR16 UsbMsg[220];
    CHAR8 Line[280];
    UINTN UsbSz = sizeof (UsbMsg);
    EFI_HANDLE *Uh = NULL;
    UINTN PciCnt = 0, HcCnt = 0, IoCnt = 0, KeyCnt = 0, PtrCnt = 0, AbsCnt = 0;
    UINT32 Cap = MmioRead32 (0x11200000ULL);
    UINT32 CapLen = Cap & 0xFFu;
    UINT32 Hcs1 = MmioRead32 (0x11200004ULL);
    UINT32 DbOff = MmioRead32 (0x11200014ULL);
    UINT32 RtsOff = MmioRead32 (0x11200018ULL);
    UINT32 Cmd = MmioRead32 (0x11200000ULL + CapLen + 0x00u);
    UINT32 Sts = MmioRead32 (0x11200000ULL + CapLen + 0x04u);
    UINT32 P0 = MmioRead32 (0x11200000ULL + CapLen + 0x400u);
    UINT32 Dmon = MmioRead32 (0x11E40374ULL);
    BOOLEAN SavedUsb = FALSE;
    EFI_STATUS LogErr = EFI_SUCCESS;
    UINT32 LogSz = 0;
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiPciIoProtocolGuid, NULL, &PciCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsb2HcProtocolGuid, NULL, &HcCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsbIoProtocolGuid, NULL, &IoCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleTextInProtocolGuid, NULL, &KeyCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimplePointerProtocolGuid, NULL, &PtrCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiAbsolutePointerProtocolGuid, NULL, &AbsCnt, &Uh)) && Uh) { FreePool (Uh); Uh = NULL; }
    RmxLogStr ("\n=== EfiLoader v78 ===\n");
    if (!EFI_ERROR (gST->RuntimeServices->GetVariable (L"RmX2001UsbStatus", &gEfiGlobalVariableGuid, NULL, &UsbSz, UsbMsg))) {
      Print (L"USB: %s\r\n", UsbMsg);
      AsciiSPrint (Line, sizeof (Line), "USB: %s\n", UsbMsg); RmxLogStr (Line);
    }
    Print (L"xHCI: cap=%x hcs1=%x db=%x rts=%x cmd=%x sts=%x\r\n", CapLen, Hcs1, DbOff, RtsOff, Cmd, Sts);
    AsciiSPrint (Line, sizeof (Line), "xHCI: cap=%x hcs1=%x db=%x rts=%x cmd=%x sts=%x\n", CapLen, Hcs1, DbOff, RtsOff, Cmd, Sts); RmxLogStr (Line);
    Print (L"Port0=%x DMON1=%x | Pci=%u Hc=%u UsbIo=%u Key=%u Ptr=%u Abs=%u\r\n", P0, Dmon, PciCnt, HcCnt, IoCnt, KeyCnt, PtrCnt, AbsCnt);
    AsciiSPrint (Line, sizeof (Line), "Port0=%x DMON1=%x | Pci=%u Hc=%u UsbIo=%u Key=%u Ptr=%u Abs=%u\n", P0, Dmon, PciCnt, HcCnt, IoCnt, KeyCnt, PtrCnt, AbsCnt); RmxLogStr (Line);
    {
      EFI_HANDLE *Ih = NULL; UINTN In = 0, Ii;
      if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsbIoProtocolGuid, NULL, &In, &Ih)) && Ih) {
        for (Ii = 0; Ii < In && Ii < 8; Ii++) {
          EFI_USB_IO_PROTOCOL *Ui = NULL;
          EFI_USB_DEVICE_DESCRIPTOR Dd;
          EFI_USB_INTERFACE_DESCRIPTOR Id;
          if (!EFI_ERROR (gBS->HandleProtocol (Ih[Ii], &gEfiUsbIoProtocolGuid, (VOID **)&Ui)) &&
              !EFI_ERROR (Ui->UsbGetDeviceDescriptor (Ui, &Dd)) &&
              !EFI_ERROR (Ui->UsbGetInterfaceDescriptor (Ui, &Id))) {
            Print (L"  USB[%u]: %04x:%04x cls=%02x/%02x/%02x ep0=%u\r\n", Ii, Dd.IdVendor, Dd.IdProduct, Id.InterfaceClass, Id.InterfaceSubClass, Id.InterfaceProtocol, Dd.MaxPacketSize0);
            AsciiSPrint (Line, sizeof (Line), "  USB[%u]: %04x:%04x cls=%02x/%02x/%02x ep0=%u\n", Ii, Dd.IdVendor, Dd.IdProduct, Id.InterfaceClass, Id.InterfaceSubClass, Id.InterfaceProtocol, Dd.MaxPacketSize0); RmxLogStr (Line);
          }
        }
        FreePool (Ih);
      }
    }
    Print (L"PHY: DTM0=%x DTM1=%x ACR6=%x REFCK=%x\r\n", MmioRead32 (0x11E40368ULL), MmioRead32 (0x11E4036CULL), MmioRead32 (0x11E40318ULL), MmioRead32 (0x11203E8CULL));
    AsciiSPrint (Line, sizeof (Line), "PHY: DTM0=%x DTM1=%x ACR6=%x REFCK=%x\n", MmioRead32 (0x11E40368ULL), MmioRead32 (0x11E4036CULL), MmioRead32 (0x11E40318ULL), MmioRead32 (0x11203E8CULL)); RmxLogStr (Line);
    LogSz = RmxSaveLogToUsb (&SavedUsb, &LogErr);
    Print (L"Log: ramoops=%uB usb=%s (%r)\r\n", LogSz, SavedUsb ? L"SAVED (\\rmx2001-uefi.log)" : L"FAIL", LogErr);
    if (!RmxWaitUsbConsent ()) {
      RmxLogStr ("User declined USB boot; returning to menu.\n");
      RmxSaveLogToUsb (&SavedUsb, &LogErr);
      if (Handles != NULL) FreePool (Handles);
      return EFI_SUCCESS;
    }
    RmxLogStr ("User consented: booting USB loader.\n");
  }
"""
    l = l.replace("#include <Uefi.h>\n", incs, 1)
    l = l.replace('#include "StorageDiagnostics.h"\n', '#include "StorageDiagnostics.h"\n' + helpers, 1)
    pre_boot_anchor = '  if (EFI_ERROR (WatchdogStatus)) {\n    Print (L"Disable boot watchdog: %r\\r\\n", WatchdogStatus);\n  }\n'
    assert pre_boot_anchor in l, "WatchdogStatus anchor missing in EfiLoader.c"
    l = l.replace(pre_boot_anchor, pre_boot_anchor + diag_block, 1)
    l = l.replace('  Print (L"SD/UFS read-only; USB unsupported.\\r\\n");', '  Print (L"Diagnostics saved before loader launch.\\r\\n");', 1)
    old_start = '        Status = gBS->StartImage (Child, NULL, NULL);'
    if old_start in l:
        l = l.replace(old_start, '        RmxLogStr ("Launching EFI loader...\\n");\n        { BOOLEAN D2 = FALSE; EFI_STATUS E2 = EFI_SUCCESS; RmxSaveLogToUsb (&D2, &E2); }\n        Status = gBS->StartImage (Child, NULL, NULL);', 1)
    old_ret = "  return LastStatus;\n}"
    if old_ret in l:
        l = l.replace(old_ret, "  { BOOLEAN Dummy = FALSE; EFI_STATUS E3 = EFI_SUCCESS; RmxSaveLogToUsb (&Dummy, &E3); }\n  return LastStatus;\n}", 1)
    loader.write_text(l)
    print("Patched EfiLoader.c: diagnostics + USB FAT32 log save BEFORE StartImage()")

# 6. Patch XhciReg.c to assert PORTSC.PP (BIT9) after XhcRunHC()
xreg = Path("Mu_Basecore/MdeModulePkg/Bus/Pci/XhciDxe/XhciReg.c")
xr = xreg.read_text()
if "RMX2001_PORTSC_PP" not in xr:
    old_run = (
        "  XhcSetOpRegBit (Xhc, XHC_USBCMD_OFFSET, XHC_USBCMD_RUN);\n"
        "  Status = XhcWaitOpRegBit (Xhc, XHC_USBSTS_OFFSET, XHC_USBSTS_HALT, FALSE, Timeout);\n"
        "  return Status;"
    )
    new_run = (
        "  XhcSetOpRegBit (Xhc, XHC_USBCMD_OFFSET, XHC_USBCMD_RUN);\n"
        "  Status = XhcWaitOpRegBit (Xhc, XHC_USBSTS_OFFSET, XHC_USBSTS_HALT, FALSE, Timeout);\n"
        "  if (!EFI_ERROR (Status)) {\n"
        "    /* RMX2001_PORTSC_PP: assert Port Power (BIT9) without clearing W1C bits */\n"
        "    UINT8 PortIdx;\n"
        "    UINT8 MaxPorts = (UINT8)Xhc->HcSParams1.Data.MaxPorts;\n"
        "    BOOLEAN AnyPowered = FALSE;\n"
        "    for (PortIdx = 0; PortIdx < MaxPorts; PortIdx++) {\n"
        "      UINT32 PortSc = XhcReadOpReg (Xhc, XHC_PORTSC_OFFSET + (UINT32)PortIdx * 0x10u);\n"
        "      if ((PortSc & XHC_PORTSC_PP) == 0u) {\n"
        "        XhcWriteOpReg (Xhc, XHC_PORTSC_OFFSET + (UINT32)PortIdx * 0x10u, XHC_PORTSC_PP);\n"
        "        AnyPowered = TRUE;\n"
        "      }\n"
        "    }\n"
        "    if (AnyPowered) {\n"
        "      gBS->Stall (100000);\n"
        "    }\n"
        "  }\n"
        "  return Status;"
    )
    assert old_run in xr, "XhcRunHC anchor missing in XhciReg.c"
    xreg.write_text(xr.replace(old_run, new_run, 1))
    print("Patched XhciReg.c")

# 7. Patch UsbHub.c to synchronously enumerate external hub downstream ports with status logging
uhub = Path("Mu_Basecore/MdeModulePkg/Bus/Usb/UsbBusDxe/UsbHub.c")
uh = uhub.read_text()
if "RMX2001_HUB_SYNC_ENUM" not in uh:
    old_tail = '  DEBUG ((DEBUG_INFO, "UsbHubInit: hub %d initialized\\n", HubDev->Address));\n  return Status;'
    new_tail = (
        '  /* RMX2001_HUB_SYNC_ENUM: enumerate already-attached downstream hub ports synchronously */\n'
        '  {\n'
        '    EFI_STATUS  UsbEnumeratePort (IN USB_INTERFACE *HubIf, IN UINT8 Port);\n'
        '    UINT8       PortIdx;\n'
        '    DEBUG ((DEBUG_ERROR, "RMX2001 HUB addr=%u numPorts=%u\\n", HubDev->Address, HubIf->NumOfPort));\n'
        '    gBS->Stall (200000);\n'
        '    for (PortIdx = 0; PortIdx < HubIf->NumOfPort; PortIdx++) {\n'
        '      EFI_STATUS PortSt = UsbEnumeratePort (HubIf, PortIdx);\n'
        '      DEBUG ((DEBUG_ERROR, "RMX2001 HUB port=%u enum=%r\\n", PortIdx, PortSt));\n'
        '    }\n'
        '  }\n'
        '  DEBUG ((DEBUG_INFO, "UsbHubInit: hub %d initialized\\n", HubDev->Address));\n'
        '  return Status;'
    )
    assert old_tail in uh, "UsbHubInit tail anchor missing in UsbHub.c"
    uh = uh.replace(old_tail, new_tail, 1)
    uh = uh.replace(
        '    gBS->CloseEvent (HubIf->HubNotify);\n    HubIf->HubNotify = NULL;\n\n    return Status;',
        '    gBS->CloseEvent (HubIf->HubNotify);\n    HubIf->HubNotify = NULL;\n    Status = EFI_SUCCESS;',
        1,
    )
    uhub.write_text(uh)
    print("Patched UsbHub.c")

# 8. Patch XhciSched.c:
#    - Populate MediaTek xhci-mtk-sch vendor fields (RsvdZ5/RsvdZ6) required by MT6785T SSUSB
#      hardware to schedule ALL periodic Interrupt endpoints (HS hub, direct LS/FS, and TT behind hub)!
#    - Set AverageTRBLength=MaxESITPayload=EpDesc->MaxPacketSize on INT endpoints.
#    - Log HUB_CTX, EP RsvdZ5/RsvdZ6, async INT doorbell submissions, and completions.
xsch = Path("Mu_Basecore/MdeModulePkg/Bus/Pci/XhciDxe/XhciSched.c")
xs = xsch.read_text()
if "RMX2001_XHCI_MTK_SCH" not in xs:
    old_int = (
        "        InputContext->EP[Dci-1].AverageTRBLength = 0x1000;\n"
        "        InputContext->EP[Dci-1].MaxESITPayload   = EpDesc->MaxPacketSize;\n"
        "        InputContext->EP[Dci-1].Interval         = CalculateInterval (USB_ENDPOINT_INTERRUPT, DeviceSpeed, EpDesc->Interval);\n\n"
        "        if ((DeviceSpeed == EFI_USB_SPEED_HIGH) || (DeviceSpeed == EFI_USB_SPEED_SUPER)) {\n"
        "          InputContext->EP[Dci-1].AverageTRBLength = 0x1000;\n"
        "          InputContext->EP[Dci-1].MaxESITPayload   = 0x0002;\n"
        "          InputContext->EP[Dci-1].MaxBurstSize     = 0x0;\n"
        "          InputContext->EP[Dci-1].CErr             = 3;\n"
        "        }"
    )
    new_int = (
        "        /* RMX2001_XHCI_MTK_SCH: Linux drivers/usb/host/xhci-mtk-sch.c bitmasks */\n"
        "        InputContext->EP[Dci-1].AverageTRBLength = EpDesc->MaxPacketSize;\n"
        "        InputContext->EP[Dci-1].MaxESITPayload   = EpDesc->MaxPacketSize;\n"
        "        InputContext->EP[Dci-1].Interval         = CalculateInterval (USB_ENDPOINT_INTERRUPT, DeviceSpeed, EpDesc->Interval);\n"
        "        if ((DeviceSpeed == EFI_USB_SPEED_HIGH) || (DeviceSpeed == EFI_USB_SPEED_SUPER)) {\n"
        "          InputContext->EP[Dci-1].AverageTRBLength = EpDesc->MaxPacketSize;\n"
        "          InputContext->EP[Dci-1].MaxESITPayload   = EpDesc->MaxPacketSize;\n"
        "          InputContext->EP[Dci-1].MaxBurstSize     = 0x0;\n"
        "          InputContext->EP[Dci-1].CErr             = 3;\n"
        "        }\n"
        "        {\n"
        "          static UINT8 RmxTtNext[16];\n"
        "          UINT32 RmxEsit = (UINT32)(1u << (InputContext->EP[Dci-1].Interval & 0x1Fu));\n"
        "          UINT32 RmxPkts = 1u;\n"
        "          UINT32 RmxCs   = 0u;\n"
        "          UINT32 RmxOff  = 0u;\n"
        "          UINT32 RmxRpt  = 0u;\n"
        "          UINT32 RmxBm   = 0u;\n"
        "          if (DeviceSpeed == EFI_USB_SPEED_SUPER) {\n"
        "            RmxBm   = 1u;\n"
        "            RmxPkts = (UINT32)(InputContext->EP[Dci-1].MaxBurstSize + 1u);\n"
        "          } else if (DeviceSpeed == EFI_USB_SPEED_HIGH) {\n"
        "            RmxPkts = (UINT32)(InputContext->EP[Dci-1].MaxBurstSize + 1u);\n"
        "          } else if (InputContext->Slot.TTHubSlotId != 0) {\n"
        "            UINT32 BaseCs   = ((UINT32)EpDesc->MaxPacketSize + 187u) / 188u;\n"
        "            UINT32 Frames   = (RmxEsit >= 8u) ? (RmxEsit / 8u) : 1u;\n"
        "            UINT32 FrameIdx = RmxTtNext[InputContext->Slot.TTHubSlotId & 15u]++;\n"
        "            RmxOff = (RmxEsit >= 8u) ? ((FrameIdx % Frames) * 8u) : 0u;\n"
        "            RmxCs  = BaseCs + 2u;\n"
        "            if (RmxCs > 7u) {\n"
        "              RmxCs = 7u;\n"
        "            }\n"
        "          }\n"
        "          InputContext->EP[Dci-1].RsvdZ5 = (RmxPkts & 0x7Fu) | ((RmxCs & 0x7u) << 8) | (RmxBm << 11);\n"
        "          InputContext->EP[Dci-1].RsvdZ6 = (RmxOff & 0x3FFFu) | ((RmxRpt & 0x7FFFu) << 16);\n"
        "          DEBUG ((DEBUG_ERROR, \"RMX2001 EP slot=%u dci=%u spd=%u tt=%u:%u mp=%u ivl=%u avg=%u r5=%x r6=%x\\n\",\n"
        "                  SlotId, Dci, DeviceSpeed, InputContext->Slot.TTHubSlotId, InputContext->Slot.TTPortNum,\n"
        "                  EpDesc->MaxPacketSize, InputContext->EP[Dci-1].Interval, InputContext->EP[Dci-1].AverageTRBLength,\n"
        "                  InputContext->EP[Dci-1].RsvdZ5, InputContext->EP[Dci-1].RsvdZ6));\n"
        "        }"
    )
    cnt = xs.count(old_int)
    assert cnt >= 1, "XhciSched INT EP anchor missing"
    xs = xs.replace(old_int, new_int)

    old_hub = '  DEBUG ((DEBUG_INFO, "Configure Hub Slot Context\\n"));'
    new_hub = '  DEBUG ((DEBUG_ERROR, "RMX2001 HUB_CTX slot=%u ports=%u ttt=%u mtt=%u\\n", SlotId, PortNum, TTT, MTT));'
    if old_hub in xs:
        xs = xs.replace(old_hub, new_hub, 1)

    old_db = (
        "  SlotId = XhcBusDevAddrToSlotId (Xhc, Urb->Ep.BusAddr);\n"
        "  Dci    = XhcEndpointToDci (Urb->Ep.EpAddr, (UINT8)(Urb->Ep.Direction));\n"
        "  XhcRingDoorBell (Xhc, SlotId, Dci);"
    )
    new_db = (
        "  SlotId = XhcBusDevAddrToSlotId (Xhc, Urb->Ep.BusAddr);\n"
        "  Dci    = XhcEndpointToDci (Urb->Ep.EpAddr, (UINT8)(Urb->Ep.Direction));\n"
        "  {\n"
        "    static UINT32 RmxDbLogs = 0;\n"
        "    if (RmxDbLogs < 12) {\n"
        "      RmxDbLogs++;\n"
        "      DEBUG ((DEBUG_ERROR, \"RMX2001 DB#%u slot=%u dci=%u ep=%x len=%u mp=%u\\n\", RmxDbLogs, SlotId, Dci, Urb->Ep.EpAddr, (UINT32)Urb->DataLen, (UINT32)Urb->Ep.MaxPacket));\n"
        "    }\n"
        "  }\n"
        "  XhcRingDoorBell (Xhc, SlotId, Dci);"
    )
    assert old_db in xs, "RingIntTransferDoorBell anchor missing"
    xs = xs.replace(old_db, new_db, 1)

    old_mon = "  Xhc = (USB_XHCI_INSTANCE *)Context;\n\n  BASE_LIST_FOR_EACH_SAFE (Entry, Next, &Xhc->AsyncIntTransfers) {"
    new_mon = (
        "  static UINT32 RmxMonTicks = 0;\n"
        "  Xhc = (USB_XHCI_INSTANCE *)Context;\n"
        "  if (RmxMonTicks == 0) {\n"
        "    RmxMonTicks = 1;\n"
        "    DEBUG ((DEBUG_ERROR, \"RMX2001 XHC_POLL alive sts=%x\\n\", XhcReadOpReg (Xhc, XHC_USBSTS_OFFSET)));\n"
        "  }\n\n"
        "  BASE_LIST_FOR_EACH_SAFE (Entry, Next, &Xhc->AsyncIntTransfers) {"
    )
    assert old_mon in xs, "XhcMonitorAsyncRequests anchor missing"
    xs = xs.replace(old_mon, new_mon, 1)

    old_fin = "    if (!Urb->Finished) {\n      continue;\n    }"
    new_fin = (
        "    if (!Urb->Finished) {\n      continue;\n    }\n"
        "    {\n"
        "      static UINT32 RmxFinLogs = 0;\n"
        "      if (RmxFinLogs < 16) {\n"
        "        RmxFinLogs++;\n"
        "        DEBUG ((DEBUG_ERROR, \"RMX2001 INT#%u slot=%u ep=%x res=%x len=%u\\n\", RmxFinLogs, SlotId, Urb->Ep.EpAddr, Urb->Result, Urb->Completed));\n"
        "      }\n"
        "    }"
    )
    assert old_fin in xs, "XhcMonitorAsyncRequests Finished anchor missing"
    xs = xs.replace(old_fin, new_fin, 1)

    xsch.write_text(xs)
    print(f"Patched XhciSched.c ({cnt} INT EP sites + xhci-mtk-sch RsvdZ5/RsvdZ6 + hub ctx + db/poll/int logging)")

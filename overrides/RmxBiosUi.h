// SPDX-License-Identifier: BSD-2-Clause-Patent
// Classic Aptio-style Landscape UEFI Setup Utility for Realme 6 (RMX2001 / MT6785T).
// Renders a 2400x1080 landscape canvas rotated 90 deg onto the physical 1080x2400 GOP buffer.
// Supports USB Keyboard, Hardware Buttons, USB Mouse, and NT36672C Touchscreen simultaneously.
#ifndef RMX_BIOS_UI_H_
#define RMX_BIOS_UI_H_

#include <Guid/Acpi.h>
#include <IndustryStandard/Acpi63.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DevicePathLib.h>
#include <Protocol/GraphicsOutput.h>
#include <Protocol/SimpleFileSystem.h>
#include <Protocol/SimpleTextIn.h>
#include <Protocol/SimplePointer.h>
#include <Protocol/AbsolutePointer.h>
#include <Protocol/UsbIo.h>

#define RMX_UI_W  2400
#define RMX_UI_H  1080

#define RMX_C_NAVY     0x000000AAu
#define RMX_C_BLUE     0x00103888u
#define RMX_C_GRAY     0x00C8CCD0u
#define RMX_C_DGRAY    0x00606870u
#define RMX_C_BLACK    0x00101418u
#define RMX_C_WHITE    0x00FFFFFFu
#define RMX_C_YELLOW   0x00FFE066u
#define RMX_C_CYAN     0x0066E0FFu
#define RMX_C_GREEN    0x0022AA44u
#define RMX_C_RED      0x00CC3333u
#define RMX_C_HILITE   0x000055CCu

// Minimal compact 5x7 uppercase+lowercase+symbol bitmap font (printable ASCII 32..126),
// rendered at 3x scale = 15x21 cell (advance 18x28) for razor-sharp landscape readability.
STATIC CONST UINT8 mRmxFont5x7[95][7] = {
  {0x00,0x00,0x00,0x00,0x00,0x00,0x00}, // ' '
  {0x04,0x04,0x04,0x04,0x04,0x00,0x04}, // '!'
  {0x0A,0x0A,0x0A,0x00,0x00,0x00,0x00}, // '"'
  {0x0A,0x0A,0x1F,0x0A,0x1F,0x0A,0x0A}, // '#'
  {0x04,0x0F,0x14,0x0E,0x05,0x1E,0x04}, // '$'
  {0x18,0x19,0x02,0x04,0x08,0x13,0x03}, // '%'
  {0x08,0x14,0x14,0x08,0x15,0x12,0x0D}, // '&'
  {0x06,0x04,0x08,0x00,0x00,0x00,0x00}, // '''
  {0x02,0x04,0x08,0x08,0x08,0x04,0x02}, // '('
  {0x08,0x04,0x02,0x02,0x02,0x04,0x08}, // ')'
  {0x00,0x04,0x15,0x0E,0x15,0x04,0x00}, // '*'
  {0x00,0x04,0x04,0x1F,0x04,0x04,0x00}, // '+'
  {0x00,0x00,0x00,0x00,0x06,0x04,0x08}, // ','
  {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}, // '-'
  {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}, // '.'
  {0x00,0x01,0x02,0x04,0x08,0x10,0x00}, // '/'
  {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}, // '0'
  {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}, // '1'
  {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}, // '2'
  {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}, // '3'
  {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}, // '4'
  {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}, // '5'
  {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}, // '6'
  {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}, // '7'
  {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}, // '8'
  {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}, // '9'
  {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}, // ':'
  {0x00,0x06,0x06,0x00,0x06,0x04,0x08}, // ';'
  {0x02,0x04,0x08,0x10,0x08,0x04,0x02}, // '<'
  {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}, // '='
  {0x08,0x04,0x02,0x01,0x02,0x04,0x08}, // '>'
  {0x0E,0x11,0x01,0x02,0x04,0x00,0x04}, // '?'
  {0x0E,0x11,0x17,0x15,0x17,0x10,0x0E}, // '@'
  {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'A'
  {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}, // 'B'
  {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}, // 'C'
  {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}, // 'D'
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}, // 'E'
  {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}, // 'F'
  {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}, // 'G'
  {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}, // 'H'
  {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}, // 'I'
  {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}, // 'J'
  {0x11,0x12,0x14,0x18,0x14,0x12,0x11}, // 'K'
  {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}, // 'L'
  {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}, // 'M'
  {0x11,0x11,0x19,0x15,0x13,0x11,0x11}, // 'N'
  {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'O'
  {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}, // 'P'
  {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}, // 'Q'
  {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}, // 'R'
  {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}, // 'S'
  {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}, // 'T'
  {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}, // 'U'
  {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}, // 'V'
  {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}, // 'W'
  {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}, // 'X'
  {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}, // 'Y'
  {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}, // 'Z'
  {0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}, // '['
  {0x00,0x10,0x08,0x04,0x02,0x01,0x00}, // '\'
  {0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}, // ']'
  {0x04,0x0A,0x11,0x00,0x00,0x00,0x00}, // '^'
  {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}, // '_'
  {0x08,0x04,0x02,0x00,0x00,0x00,0x00}, // '`'
  {0x00,0x00,0x0E,0x01,0x0F,0x11,0x0F}, // 'a'
  {0x10,0x10,0x1E,0x11,0x11,0x11,0x1E}, // 'b'
  {0x00,0x00,0x0E,0x10,0x10,0x11,0x0E}, // 'c'
  {0x01,0x01,0x0F,0x11,0x11,0x11,0x0F}, // 'd'
  {0x00,0x00,0x0E,0x11,0x1F,0x10,0x0E}, // 'e'
  {0x06,0x09,0x08,0x1C,0x08,0x08,0x08}, // 'f'
  {0x00,0x0F,0x11,0x11,0x0F,0x01,0x0E}, // 'g'
  {0x10,0x10,0x16,0x19,0x11,0x11,0x11}, // 'h'
  {0x04,0x00,0x0C,0x04,0x04,0x04,0x0E}, // 'i'
  {0x02,0x00,0x06,0x02,0x02,0x12,0x0C}, // 'j'
  {0x10,0x10,0x12,0x14,0x18,0x14,0x12}, // 'k'
  {0x0C,0x04,0x04,0x04,0x04,0x04,0x0E}, // 'l'
  {0x00,0x00,0x1A,0x15,0x15,0x15,0x15}, // 'm'
  {0x00,0x00,0x16,0x19,0x11,0x11,0x11}, // 'n'
  {0x00,0x00,0x0E,0x11,0x11,0x11,0x0E}, // 'o'
  {0x00,0x00,0x1E,0x11,0x1E,0x10,0x10}, // 'p'
  {0x00,0x00,0x0F,0x11,0x0F,0x01,0x01}, // 'q'
  {0x00,0x00,0x16,0x19,0x10,0x10,0x10}, // 'r'
  {0x00,0x00,0x0F,0x10,0x0E,0x01,0x1E}, // 's'
  {0x08,0x08,0x1C,0x08,0x08,0x09,0x06}, // 't'
  {0x00,0x00,0x11,0x11,0x11,0x13,0x0D}, // 'u'
  {0x00,0x00,0x11,0x11,0x11,0x0A,0x04}, // 'v'
  {0x00,0x00,0x11,0x11,0x15,0x15,0x0A}, // 'w'
  {0x00,0x00,0x11,0x0A,0x04,0x0A,0x11}, // 'x'
  {0x00,0x00,0x11,0x11,0x0F,0x01,0x0E}, // 'y'
  {0x00,0x00,0x1F,0x02,0x04,0x08,0x1F}, // 'z'
  {0x02,0x04,0x04,0x08,0x04,0x04,0x02}, // '{'
  {0x04,0x04,0x04,0x04,0x04,0x04,0x04}, // '|'
  {0x08,0x04,0x04,0x02,0x04,0x04,0x08}, // '}'
  {0x00,0x08,0x15,0x02,0x00,0x00,0x00}  // '~'
};

typedef struct {
  UINT32  *Fb;
  UINT32  PhysW;
  UINT32  PhysH;
  UINT32  Stride;
  BOOLEAN IsRgb;
  BOOLEAN Flip180;
} RMX_UI_CTX;

STATIC UINT32
RmxPackColor (
  IN RMX_UI_CTX  *C,
  IN UINT32      Rgb
  )
{
  UINT32  R = (Rgb >> 16) & 0xFFu;
  UINT32  G = (Rgb >> 8) & 0xFFu;
  UINT32  B = Rgb & 0xFFu;
  if (C->IsRgb) {
    return (B << 16) | (G << 8) | R;
  }
  return (R << 16) | (G << 8) | B;
}

STATIC VOID
RmxPutPx (
  IN RMX_UI_CTX  *C,
  IN INT32       Lx,
  IN INT32       Ly,
  IN UINT32      Col
  )
{
  INT32  Px, Py;
  if (Lx < 0 || Ly < 0 || Lx >= RMX_UI_W || Ly >= RMX_UI_H) {
    return;
  }
  if (!C->Flip180) {
    // 90 deg CCW (earpiece on left, USB port on right)
    Px = (INT32)C->PhysW - 1 - Ly;
    Py = Lx;
  } else {
    // 90 deg CW (earpiece on right, USB port on left)
    Px = Ly;
    Py = (INT32)C->PhysH - 1 - Lx;
  }
  if (Px >= 0 && Py >= 0 && (UINT32)Px < C->PhysW && (UINT32)Py < C->PhysH) {
    C->Fb[(UINT32)Py * C->Stride + (UINT32)Px] = Col;
  }
}

STATIC VOID
RmxFillRect (
  IN RMX_UI_CTX  *C,
  IN INT32       X,
  IN INT32       Y,
  IN INT32       W,
  IN INT32       H,
  IN UINT32      Rgb
  )
{
  UINT32  Col = RmxPackColor (C, Rgb);
  INT32   Lx, Ly;
  INT32   X0 = (X < 0) ? 0 : X;
  INT32   Y0 = (Y < 0) ? 0 : Y;
  INT32   X1 = (X + W > RMX_UI_W) ? RMX_UI_W : (X + W);
  INT32   Y1 = (Y + H > RMX_UI_H) ? RMX_UI_H : (Y + H);
  for (Ly = Y0; Ly < Y1; Ly++) {
    for (Lx = X0; Lx < X1; Lx++) {
      RmxPutPx (C, Lx, Ly, Col);
    }
  }
}

STATIC VOID
RmxDrawChar (
  IN RMX_UI_CTX  *C,
  IN INT32       X,
  IN INT32       Y,
  IN CHAR8       Ch,
  IN UINT32      FgRgb,
  IN INT32       Scale
  )
{
  UINT32  Col = RmxPackColor (C, FgRgb);
  INT32   Row, Bit, Sx, Sy;
  if (Ch < 32 || Ch > 126) {
    Ch = '?';
  }
  for (Row = 0; Row < 7; Row++) {
    UINT8  Bits = mRmxFont5x7[Ch - 32][Row];
    for (Bit = 0; Bit < 5; Bit++) {
      if ((Bits & (1u << (4 - Bit))) != 0) {
        for (Sy = 0; Sy < Scale; Sy++) {
          for (Sx = 0; Sx < Scale; Sx++) {
            RmxPutPx (C, X + Bit * Scale + Sx, Y + Row * Scale + Sy, Col);
          }
        }
      }
    }
  }
}

STATIC VOID
RmxDrawStr (
  IN RMX_UI_CTX   *C,
  IN INT32        X,
  IN INT32        Y,
  IN CONST CHAR8  *Str,
  IN UINT32       FgRgb,
  IN INT32        Scale
  )
{
  INT32  Adv = 6 * Scale;
  while (Str && *Str) {
    RmxDrawChar (C, X, Y, *Str++, FgRgb, Scale);
    X += Adv;
    if (X + Adv > RMX_UI_W) {
      break;
    }
  }
}

STATIC VOID
RmxDrawBorder (
  IN RMX_UI_CTX  *C,
  IN INT32       X,
  IN INT32       Y,
  IN INT32       W,
  IN INT32       H,
  IN UINT32      Rgb
  )
{
  RmxFillRect (C, X, Y, W, 3, Rgb);
  RmxFillRect (C, X, Y + H - 3, W, 3, Rgb);
  RmxFillRect (C, X, Y, 3, H, Rgb);
  RmxFillRect (C, X + W - 3, Y, 3, H, Rgb);
}

typedef struct {
  EFI_HANDLE  FsHandle;
  CHAR16      Path[64];
  CHAR8       Label[96];
} RMX_BOOT_ITEM;

STATIC VOID
RmxMapTouchToLandscape (
  IN  RMX_UI_CTX  *C,
  IN  UINT64      RawX,
  IN  UINT64      RawY,
  IN  UINT64      MaxX,
  IN  UINT64      MaxY,
  OUT INT32       *OutLx,
  OUT INT32       *OutLy
  )
{
  INT32  Px = (MaxX > 0) ? (INT32)((RawX * (UINT64)(C->PhysW - 1)) / MaxX) : 0;
  INT32  Py = (MaxY > 0) ? (INT32)((RawY * (UINT64)(C->PhysH - 1)) / MaxY) : 0;
  if (!C->Flip180) {
    *OutLx = Py;
    *OutLy = (INT32)C->PhysW - 1 - Px;
  } else {
    *OutLx = (INT32)C->PhysH - 1 - Py;
    *OutLy = Px;
  }
}

STATIC UINTN
RmxCountAcpiTables (
  OUT CHAR8  *SigBuf,
  IN  UINTN  SigBufSize
  )
{
  UINTN  I;
  UINTN  Count = 0;
  UINTN  Pos   = 0;
  SigBuf[0] = '\0';
  for (I = 0; I < gST->NumberOfTableEntries; I++) {
    if (CompareGuid (&gST->ConfigurationTable[I].VendorGuid, &gEfiAcpi20TableGuid) ||
        CompareGuid (&gST->ConfigurationTable[I].VendorGuid, &gEfiAcpiTableGuid)) {
      EFI_ACPI_6_3_ROOT_SYSTEM_DESCRIPTION_POINTER  *Rsdp =
        (EFI_ACPI_6_3_ROOT_SYSTEM_DESCRIPTION_POINTER *)gST->ConfigurationTable[I].VendorTable;
      if (Rsdp != NULL && Rsdp->XsdtAddress != 0) {
        EFI_ACPI_DESCRIPTION_HEADER  *Xsdt = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)Rsdp->XsdtAddress;
        if (Xsdt->Length > sizeof (EFI_ACPI_DESCRIPTION_HEADER)) {
          UINTN   Entries = (Xsdt->Length - sizeof (EFI_ACPI_DESCRIPTION_HEADER)) / sizeof (UINT64);
          UINT64  *Ptrs   = (UINT64 *)((UINT8 *)Xsdt + sizeof (EFI_ACPI_DESCRIPTION_HEADER));
          UINTN   J;
          for (J = 0; J < Entries && J < 16; J++) {
            EFI_ACPI_DESCRIPTION_HEADER  *Tbl = (EFI_ACPI_DESCRIPTION_HEADER *)(UINTN)Ptrs[J];
            if (Tbl != NULL && Pos + 6 < SigBufSize) {
              CHAR8  *S = (CHAR8 *)&Tbl->Signature;
              if (Pos > 0) { SigBuf[Pos++] = ' '; }
              SigBuf[Pos++] = S[0]; SigBuf[Pos++] = S[1]; SigBuf[Pos++] = S[2]; SigBuf[Pos++] = S[3];
              SigBuf[Pos] = '\0';
              Count++;
            }
          }
        }
      }
      break;
    }
  }
  return Count;
}

STATIC UINTN
RmxScanBootItems (
  OUT RMX_BOOT_ITEM  *Items,
  IN  UINTN          MaxItems
  )
{
  CONST CHAR16  *Candidates[] = {
    L"\\EFI\\BOOT\\BOOTAA64.EFI",
    L"\\EFI\\debian\\grubaa64.efi",
    L"\\EFI\\begonia\\grubaa64.efi",
    L"\\EFI\\Microsoft\\Boot\\bootmgfw.efi"
  };
  EFI_HANDLE  *Fh = NULL;
  UINTN       Fn  = 0;
  UINTN       Cnt = 0;
  UINTN       I, CIdx;
  if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleFileSystemProtocolGuid, NULL, &Fn, &Fh)) && Fh) {
    for (I = 0; I < Fn && Cnt < MaxItems; I++) {
      EFI_SIMPLE_FILE_SYSTEM_PROTOCOL  *Fs = NULL;
      EFI_FILE_PROTOCOL                *Rt = NULL;
      if (EFI_ERROR (gBS->HandleProtocol (Fh[I], &gEfiSimpleFileSystemProtocolGuid, (VOID **)&Fs)) || Fs == NULL) {
        continue;
      }
      if (EFI_ERROR (Fs->OpenVolume (Fs, &Rt)) || Rt == NULL) {
        continue;
      }
      for (CIdx = 0; CIdx < 4 && Cnt < MaxItems; CIdx++) {
        EFI_FILE_PROTOCOL  *F = NULL;
        if (!EFI_ERROR (Rt->Open (Rt, &F, (CHAR16 *)Candidates[CIdx], EFI_FILE_MODE_READ, 0)) && F != NULL) {
          F->Close (F);
          Items[Cnt].FsHandle = Fh[I];
          StrCpyS (Items[Cnt].Path, 64, Candidates[CIdx]);
          AsciiSPrint (Items[Cnt].Label, 96, "FS%u: %s", (UINT32)I, Candidates[CIdx]);
          Cnt++;
        }
      }
      Rt->Close (Rt);
    }
    FreePool (Fh);
  }
  return Cnt;
}

STATIC VOID
RmxQueryRamMb (
  OUT UINT32  *TotalMb,
  OUT UINT32  *FreeMb
  )
{
  UINTN                  MapSz = 0, Key = 0, DescSz = 0;
  UINT32                 DescVer = 0;
  EFI_MEMORY_DESCRIPTOR  *Map = NULL;
  UINT64                 Tot = 0, Free = 0;
  gBS->GetMemoryMap (&MapSz, NULL, &Key, &DescSz, &DescVer);
  MapSz += DescSz * 16;
  Map = AllocatePool (MapSz);
  if (Map != NULL && !EFI_ERROR (gBS->GetMemoryMap (&MapSz, Map, &Key, &DescSz, &DescVer))) {
    UINTN  Off;
    for (Off = 0; Off < MapSz; Off += DescSz) {
      EFI_MEMORY_DESCRIPTOR  *D = (EFI_MEMORY_DESCRIPTOR *)((UINT8 *)Map + Off);
      Tot += D->NumberOfPages;
      if (D->Type == EfiConventionalMemory || D->Type == EfiBootServicesData || D->Type == EfiBootServicesCode) {
        Free += D->NumberOfPages;
      }
    }
  }
  if (Map != NULL) { FreePool (Map); }
  *TotalMb = (UINT32)((Tot * 4096ULL) / (1024ULL * 1024ULL));
  *FreeMb  = (UINT32)((Free * 4096ULL) / (1024ULL * 1024ULL));
}

// Returns TRUE if user selected to boot a USB/EFI loader (BootItemOut filled if Selected != NULL),
// FALSE if returning to Boot Manager.
STATIC BOOLEAN
RmxRunBiosSetup (
  OUT RMX_BOOT_ITEM  *SelectedBoot,
  OUT BOOLEAN        *HasSelectedBoot
  )
{
  EFI_GRAPHICS_OUTPUT_PROTOCOL  *Gop = NULL;
  RMX_UI_CTX                    Ctx;
  RMX_BOOT_ITEM                 BootItems[8];
  UINTN                         BootCnt = 0;
  CHAR8                         AcpiSigs[80];
  UINTN                         AcpiCnt = 0;
  UINT32                        TotalMb = 0, FreeMb = 0;
  INT32                         Tab = 0; // 0=Main 1=Advanced 2=Boot 3=Exit
  INT32                         Sel = 0;
  BOOLEAN                       Dirty = TRUE;
  UINT32                        KeyEv = 0, PtrEv = 0, AbsEv = 0;
  INT32                         CurX = 1200, CurY = 540;
  BOOLEAN                       WasTouchDown = FALSE;
  CHAR8                         Line[160];
  EFI_HANDLE                    *Kh = NULL, *Ph = NULL, *Ah = NULL;
  UINTN                         Kn = 0, Pn = 0, An = 0;
  CONST CHAR8                   *Tabs[4] = { "Main", "Advanced", "Boot", "Exit" };
  UINT32                        MaxSel[4];
  BOOLEAN                       SavedUsb = FALSE;
  EFI_STATUS                    Err = EFI_SUCCESS;
  UINT32                        LastLogSz = 0;
  CHAR16                        UsbStatus[180];
  UINTN                         UsbStSz = sizeof (UsbStatus);
  BOOLEAN                       HaveUsbSt = FALSE;

  *HasSelectedBoot = FALSE;
  if (EFI_ERROR (gBS->LocateProtocol (&gEfiGraphicsOutputProtocolGuid, NULL, (VOID **)&Gop)) ||
      Gop == NULL || Gop->Mode == NULL || Gop->Mode->FrameBufferBase == 0 ||
      Gop->Mode->Info->HorizontalResolution < 640) {
    return FALSE;
  }

  ZeroMem (&Ctx, sizeof (Ctx));
  Ctx.Fb      = (UINT32 *)(UINTN)Gop->Mode->FrameBufferBase;
  Ctx.PhysW   = Gop->Mode->Info->HorizontalResolution;
  Ctx.PhysH   = Gop->Mode->Info->VerticalResolution;
  Ctx.Stride  = Gop->Mode->Info->PixelsPerScanLine;
  Ctx.IsRgb   = (Gop->Mode->Info->PixelFormat == PixelRedGreenBlueReserved8BitPerColor);
  Ctx.Flip180 = FALSE;

  BootCnt = RmxScanBootItems (BootItems, 8);
  AcpiCnt = RmxCountAcpiTables (AcpiSigs, sizeof (AcpiSigs));
  RmxQueryRamMb (&TotalMb, &FreeMb);
  HaveUsbSt = !EFI_ERROR (gST->RuntimeServices->GetVariable (L"RmX2001UsbStatus", &gEfiGlobalVariableGuid, NULL, &UsbStSz, UsbStatus));

  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimpleTextInProtocolGuid, NULL, &Kn, &Kh))) Kn = 0;
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiSimplePointerProtocolGuid, NULL, &Pn, &Ph))) Pn = 0;
  if (EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiAbsolutePointerProtocolGuid, NULL, &An, &Ah))) An = 0;
  for (UINTN I = 0; I < Kn; I++) {
    EFI_SIMPLE_TEXT_INPUT_PROTOCOL  *Ti = NULL;
    if (!EFI_ERROR (gBS->HandleProtocol (Kh[I], &gEfiSimpleTextInProtocolGuid, (VOID **)&Ti)) && Ti != NULL) {
      Ti->Reset (Ti, FALSE);
    }
  }

  MaxSel[0] = 1;
  MaxSel[1] = 3; // Rotate, SaveLog, Rescan
  MaxSel[2] = (UINT32)(BootCnt + 1);
  MaxSel[3] = 3; // Return, Reboot, PowerOff

  for (;;) {
    if (Dirty) {
      INT32  T, Y;
      Dirty = FALSE;
      // Background & Header
      RmxFillRect (&Ctx, 0, 0, RMX_UI_W, RMX_UI_H, RMX_C_GRAY);
      RmxFillRect (&Ctx, 0, 0, RMX_UI_W, 82, RMX_C_NAVY);
      RmxDrawStr (&Ctx, 36, 22, "RMX2001 UEFI Setup Utility   |   DualCore v83   |   Landscape", RMX_C_WHITE, 4);

      // Tab bar
      RmxFillRect (&Ctx, 0, 82, RMX_UI_W, 66, RMX_C_BLUE);
      for (T = 0; T < 4; T++) {
        INT32  Tx = 36 + T * 300;
        if (T == Tab) {
          RmxFillRect (&Ctx, Tx, 90, 270, 58, RMX_C_GRAY);
          RmxDrawStr (&Ctx, Tx + 36, 106, Tabs[T], RMX_C_NAVY, 4);
        } else {
          RmxDrawStr (&Ctx, Tx + 36, 106, Tabs[T], RMX_C_WHITE, 4);
        }
      }

      // Main pane + Right help pane
      RmxFillRect (&Ctx, 28, 174, 1620, 796, RMX_C_WHITE);
      RmxDrawBorder (&Ctx, 28, 174, 1620, 796, RMX_C_NAVY);
      RmxFillRect (&Ctx, 1676, 174, 696, 796, RMX_C_GRAY);
      RmxDrawBorder (&Ctx, 1676, 174, 696, 796, RMX_C_NAVY);

      Y = 210;
      if (Tab == 0) {
        EFI_HANDLE  *Uh = NULL;
        UINTN       Un = 0;
        RmxDrawStr (&Ctx, 60, Y, "System & Hardware Information", RMX_C_NAVY, 4); Y += 58;
        RmxDrawStr (&Ctx, 60, Y, "Device:        Realme 6 (RMX2001)", RMX_C_BLACK, 3); Y += 42;
        RmxDrawStr (&Ctx, 60, Y, "Platform SoC:  MediaTek Helio G90T (MT6785T)", RMX_C_BLACK, 3); Y += 42;
        RmxDrawStr (&Ctx, 60, Y, "CPU Topology:  6x Cortex-A55 + 2x Cortex-A75 (PSCI v1.1)", RMX_C_BLACK, 3); Y += 42;
        AsciiSPrint (Line, sizeof (Line), "UEFI Memory:   %u MiB Free / %u MiB Mapped Window", FreeMb, TotalMb);
        RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_BLACK, 3); Y += 42;
        AsciiSPrint (Line, sizeof (Line), "ACPI 6.3:      %u Tables [%a]", (UINT32)AcpiCnt, AcpiSigs);
        RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_GREEN, 3); Y += 42;
        RmxDrawStr (&Ctx, 60, Y, "Display:       2400x1080 Landscape (Panel 1080x2400)", RMX_C_BLACK, 3); Y += 42;
        RmxDrawStr (&Ctx, 60, Y, "Touchscreen:   Novatek NT36672C (NvtTouchDxe Active)", RMX_C_GREEN, 3); Y += 52;
        RmxDrawStr (&Ctx, 60, Y, "Connected USB Devices:", RMX_C_NAVY, 3); Y += 40;
        if (!EFI_ERROR (gBS->LocateHandleBuffer (ByProtocol, &gEfiUsbIoProtocolGuid, NULL, &Un, &Uh)) && Uh) {
          UINTN  Ui;
          for (Ui = 0; Ui < Un && Ui < 6; Ui++) {
            EFI_USB_IO_PROTOCOL           *Io = NULL;
            EFI_USB_DEVICE_DESCRIPTOR     Dd;
            EFI_USB_INTERFACE_DESCRIPTOR  Id;
            if (!EFI_ERROR (gBS->HandleProtocol (Uh[Ui], &gEfiUsbIoProtocolGuid, (VOID **)&Io)) &&
                !EFI_ERROR (Io->UsbGetDeviceDescriptor (Io, &Dd)) &&
                !EFI_ERROR (Io->UsbGetInterfaceDescriptor (Io, &Id))) {
              AsciiSPrint (Line, sizeof (Line), "  USB[%u] %04X:%04X  cls=%02X/%02X/%02X  ep0=%u",
                           (UINT32)Ui, Dd.IdVendor, Dd.IdProduct,
                           Id.InterfaceClass, Id.InterfaceSubClass, Id.InterfaceProtocol, Dd.MaxPacketSize0);
              RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_BLACK, 3); Y += 36;
            }
          }
          FreePool (Uh);
        } else {
          RmxDrawStr (&Ctx, 60, Y, "  (No USB devices detected)", RMX_C_DGRAY, 3);
        }
      } else if (Tab == 1) {
        CONST CHAR8  *Items[3] = {
          Ctx.Flip180 ? "Display Orientation:  [ Landscape 90 CW  ]  (Enter/R to Flip)"
                      : "Display Orientation:  [ Landscape 90 CCW ]  (Enter/R to Flip)",
          "Save Full Diagnostic Log to USB (\\rmx2001-uefi.log)",
          "Rescan USB Boot Devices & Refresh Status"
        };
        UINT32  Idx;
        RmxDrawStr (&Ctx, 60, Y, "Advanced Platform Settings", RMX_C_NAVY, 4); Y += 64;
        for (Idx = 0; Idx < 3; Idx++) {
          if ((INT32)Idx == Sel) {
            RmxFillRect (&Ctx, 52, Y - 8, 1572, 48, RMX_C_HILITE);
            RmxDrawStr (&Ctx, 68, Y, Items[Idx], RMX_C_WHITE, 3);
          } else {
            RmxDrawStr (&Ctx, 68, Y, Items[Idx], RMX_C_BLACK, 3);
          }
          Y += 60;
        }
        Y += 28;
        AsciiSPrint (Line, sizeof (Line), "xHCI 0x11200000: HCS1=%X CMD=%X STS=%X P0=%X",
                     MmioRead32 (0x11200004ULL), MmioRead32 (0x11200020ULL),
                     MmioRead32 (0x11200024ULL), MmioRead32 (0x11200420ULL));
        RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_BLUE, 3); Y += 42;
        AsciiSPrint (Line, sizeof (Line), "U2PHY DMON1=%X  ACR6=%X  REFCK=%X",
                     MmioRead32 (0x11E40374ULL), MmioRead32 (0x11E40318ULL), MmioRead32 (0x11203E8CULL));
        RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_BLUE, 3); Y += 42;
        if (HaveUsbSt) {
          AsciiSPrint (Line, sizeof (Line), "MT6360: %s", UsbStatus);
          RmxDrawStr (&Ctx, 60, Y, Line, RMX_C_BLACK, 2); Y += 36;
        }
        AsciiSPrint (Line, sizeof (Line), "Last Log Save: %u B  (%a)", LastLogSz, SavedUsb ? "OK" : "Press Save");
        RmxDrawStr (&Ctx, 60, Y, Line, SavedUsb ? RMX_C_GREEN : RMX_C_DGRAY, 3);
      } else if (Tab == 2) {
        UINTN  Idx;
        RmxDrawStr (&Ctx, 60, Y, "Boot Device Override (No Auto-Boot)", RMX_C_NAVY, 4); Y += 64;
        for (Idx = 0; Idx < BootCnt; Idx++) {
          if ((INT32)Idx == Sel) {
            RmxFillRect (&Ctx, 52, Y - 8, 1572, 48, RMX_C_HILITE);
            RmxDrawStr (&Ctx, 68, Y, BootItems[Idx].Label, RMX_C_WHITE, 3);
          } else {
            RmxDrawStr (&Ctx, 68, Y, BootItems[Idx].Label, RMX_C_BLACK, 3);
          }
          Y += 56;
        }
        if ((INT32)BootCnt == Sel) {
          RmxFillRect (&Ctx, 52, Y - 8, 1572, 48, RMX_C_HILITE);
          RmxDrawStr (&Ctx, 68, Y, "Return to UEFI Boot Manager Menu", RMX_C_WHITE, 3);
        } else {
          RmxDrawStr (&Ctx, 68, Y, "Return to UEFI Boot Manager Menu", RMX_C_BLACK, 3);
        }
        if (BootCnt == 0) {
          Y += 72;
          RmxDrawStr (&Ctx, 68, Y, "No FAT32 EFI loaders detected on USB.", RMX_C_RED, 3);
        }
      } else if (Tab == 3) {
        CONST CHAR8  *Items[3] = {
          "Save Log & Return to Boot Manager",
          "Reboot System (Cold Reset)",
          "Power Off Device (Shutdown)"
        };
        UINT32  Idx;
        RmxDrawStr (&Ctx, 60, Y, "Save & Exit", RMX_C_NAVY, 4); Y += 64;
        for (Idx = 0; Idx < 3; Idx++) {
          if ((INT32)Idx == Sel) {
            RmxFillRect (&Ctx, 52, Y - 8, 1572, 48, RMX_C_HILITE);
            RmxDrawStr (&Ctx, 68, Y, Items[Idx], RMX_C_WHITE, 3);
          } else {
            RmxDrawStr (&Ctx, 68, Y, Items[Idx], RMX_C_BLACK, 3);
          }
          Y += 60;
        }
      }

      // Right Help Pane
      Y = 210;
      RmxDrawStr (&Ctx, 1710, Y, "Item Help & Controls", RMX_C_NAVY, 4); Y += 62;
      RmxDrawStr (&Ctx, 1710, Y, "Left/Right  Switch Tab", RMX_C_BLACK, 3); Y += 42;
      RmxDrawStr (&Ctx, 1710, Y, "Up/Down     Select Item", RMX_C_BLACK, 3); Y += 42;
      RmxDrawStr (&Ctx, 1710, Y, "Enter/Pwr   Activate", RMX_C_BLACK, 3); Y += 42;
      RmxDrawStr (&Ctx, 1710, Y, "R Key       Flip 180 deg", RMX_C_BLACK, 3); Y += 42;
      RmxDrawStr (&Ctx, 1710, Y, "Esc Key     Exit to Menu", RMX_C_BLACK, 3); Y += 58;
      RmxDrawStr (&Ctx, 1710, Y, "Live Input Status:", RMX_C_NAVY, 3); Y += 44;
      AsciiSPrint (Line, sizeof (Line), "Keyboard:  %u events", KeyEv);
      RmxDrawStr (&Ctx, 1710, Y, Line, RMX_C_BLACK, 3); Y += 38;
      AsciiSPrint (Line, sizeof (Line), "Mouse:     %u events", PtrEv);
      RmxDrawStr (&Ctx, 1710, Y, Line, RMX_C_BLACK, 3); Y += 38;
      AsciiSPrint (Line, sizeof (Line), "Touch:     %u events", AbsEv);
      RmxDrawStr (&Ctx, 1710, Y, Line, RMX_C_BLACK, 3); Y += 54;
      RmxDrawStr (&Ctx, 1710, Y, "Tap tabs or items directly", RMX_C_BLUE, 2); Y += 30;
      RmxDrawStr (&Ctx, 1710, Y, "with touchscreen or mouse.", RMX_C_BLUE, 2);

      // Bottom Status Bar
      RmxFillRect (&Ctx, 0, 996, RMX_UI_W, 84, RMX_C_NAVY);
      AsciiSPrint (Line, sizeof (Line), "1-4: Tabs  |  Arrows/Vol: Move  |  Enter/Pwr: Select  |  R: Rotate  |  K:%u M:%u T:%u",
                   KeyEv, PtrEv, AbsEv);
      RmxDrawStr (&Ctx, 36, 1024, Line, RMX_C_YELLOW, 3);

      // Mouse cursor marker
      RmxFillRect (&Ctx, CurX - 4, CurY - 4, 14, 14, RMX_C_RED);
      RmxDrawBorder (&Ctx, CurX - 5, CurY - 5, 16, 16, RMX_C_WHITE);
    }

    // Poll Keyboard / Buttons
    for (UINTN I = 0; I < Kn; I++) {
      EFI_SIMPLE_TEXT_INPUT_PROTOCOL  *Ti = NULL;
      EFI_INPUT_KEY                   K;
      if (!EFI_ERROR (gBS->HandleProtocol (Kh[I], &gEfiSimpleTextInProtocolGuid, (VOID **)&Ti)) && Ti != NULL &&
          !EFI_ERROR (Ti->ReadKeyStroke (Ti, &K))) {
        KeyEv++;
        Dirty = TRUE;
        if (K.ScanCode == SCAN_LEFT) { Tab = (Tab + 3) % 4; Sel = 0; }
        else if (K.ScanCode == SCAN_RIGHT || K.UnicodeChar == CHAR_TAB) { Tab = (Tab + 1) % 4; Sel = 0; }
        else if (K.UnicodeChar >= L'1' && K.UnicodeChar <= L'4') { Tab = (INT32)(K.UnicodeChar - L'1'); Sel = 0; }
        else if (K.ScanCode == SCAN_UP) { Sel = (Sel > 0) ? Sel - 1 : (INT32)MaxSel[Tab] - 1; }
        else if (K.ScanCode == SCAN_DOWN) { Sel = (Sel + 1) % (INT32)MaxSel[Tab]; }
        else if (K.UnicodeChar == L'r' || K.UnicodeChar == L'R') { Ctx.Flip180 = !Ctx.Flip180; }
        else if (K.ScanCode == SCAN_ESC) {
          RmxSaveLogToUsb (&SavedUsb, &Err);
          if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
          return FALSE;
        } else if (K.UnicodeChar == CHAR_CARRIAGE_RETURN) {
          if (Tab == 1 && Sel == 0) { Ctx.Flip180 = !Ctx.Flip180; }
          else if (Tab == 1 && Sel == 1) { LastLogSz = RmxSaveLogToUsb (&SavedUsb, &Err); }
          else if (Tab == 1 && Sel == 2) { BootCnt = RmxScanBootItems (BootItems, 8); MaxSel[2] = (UINT32)(BootCnt + 1); }
          else if (Tab == 2 && (UINTN)Sel < BootCnt) {
            *SelectedBoot = BootItems[Sel];
            *HasSelectedBoot = TRUE;
            RmxSaveLogToUsb (&SavedUsb, &Err);
            if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
            return TRUE;
          } else if (Tab == 2 && (UINTN)Sel == BootCnt) {
            RmxSaveLogToUsb (&SavedUsb, &Err);
            if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
            return FALSE;
          } else if (Tab == 3 && Sel == 0) {
            RmxSaveLogToUsb (&SavedUsb, &Err);
            if (Kh) FreePool (Kh); if (Ph) FreePool (Ph); if (Ah) FreePool (Ah);
            return FALSE;
          } else if (Tab == 3 && Sel == 1) {
            gST->RuntimeServices->ResetSystem (EfiResetCold, EFI_SUCCESS, 0, NULL);
          } else if (Tab == 3 && Sel == 2) {
            gST->RuntimeServices->ResetSystem (EfiResetShutdown, EFI_SUCCESS, 0, NULL);
          }
        }
      }
    }

    // Poll USB Mouse
    for (UINTN I = 0; I < Pn; I++) {
      EFI_SIMPLE_POINTER_PROTOCOL  *Sp = NULL;
      EFI_SIMPLE_POINTER_STATE     St;
      if (!EFI_ERROR (gBS->HandleProtocol (Ph[I], &gEfiSimplePointerProtocolGuid, (VOID **)&Sp)) && Sp != NULL &&
          !EFI_ERROR (Sp->GetState (Sp, &St))) {
        if (St.RelativeMovementX || St.RelativeMovementY || St.LeftButton) {
          INT32  Dx = St.RelativeMovementX / 16;
          INT32  Dy = St.RelativeMovementY / 16;
          if (Dx > 200 || Dx < -200) { Dx = St.RelativeMovementX / 65536; }
          if (Dy > 200 || Dy < -200) { Dy = St.RelativeMovementY / 65536; }
          CurX += Dx; CurY += Dy;
          if (CurX < 0) CurX = 0; if (CurX >= RMX_UI_W) CurX = RMX_UI_W - 1;
          if (CurY < 0) CurY = 0; if (CurY >= RMX_UI_H) CurY = RMX_UI_H - 1;
          PtrEv++; Dirty = TRUE;
          if (St.LeftButton && CurY >= 82 && CurY <= 150) {
            INT32  Hit = (CurX - 36) / 300;
            if (Hit >= 0 && Hit < 4) { Tab = Hit; Sel = 0; }
          }
        }
      }
    }

    // Poll NT36672C Touchscreen
    for (UINTN I = 0; I < An; I++) {
      EFI_ABSOLUTE_POINTER_PROTOCOL  *Ap = NULL;
      EFI_ABSOLUTE_POINTER_STATE     St;
      if (!EFI_ERROR (gBS->HandleProtocol (Ah[I], &gEfiAbsolutePointerProtocolGuid, (VOID **)&Ap)) && Ap != NULL &&
          !EFI_ERROR (Ap->GetState (Ap, &St))) {
        BOOLEAN  Down = (St.ActiveButtons != 0);
        if (Down && !WasTouchDown && Ap->Mode != NULL) {
          INT32  Tx = 0, Ty = 0;
          RmxMapTouchToLandscape (&Ctx, St.CurrentX, St.CurrentY,
                                  Ap->Mode->AbsoluteMaxX, Ap->Mode->AbsoluteMaxY, &Tx, &Ty);
          CurX = Tx; CurY = Ty;
          AbsEv++; Dirty = TRUE;
          if (Ty >= 82 && Ty <= 156) {
            INT32  Hit = (Tx - 36) / 300;
            if (Hit >= 0 && Hit < 4) { Tab = Hit; Sel = 0; }
          } else if (Tx >= 52 && Tx <= 1624 && Ty >= 266) {
            INT32  Row = (Ty - 266) / 58;
            if (Row >= 0 && (UINT32)Row < MaxSel[Tab]) {
              Sel = Row;
            }
          }
        }
        WasTouchDown = Down;
      }
    }

    gBS->Stall (30000);
  }
}

#endif

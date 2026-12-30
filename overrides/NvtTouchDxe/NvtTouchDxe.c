// SPDX-License-Identifier: BSD-2-Clause-Patent
// RMX2001 (MT6785T) Novatek NT36672C SPI3 touchscreen driver (EFI_ABSOLUTE_POINTER_PROTOCOL).
//
// Assumes the bootloader (DualCore mtkloader) has already uploaded NT36672C SRAM firmware
// locally before jumping to UEFI (zero vendor firmware blobs in this repository).
#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/IoLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AbsolutePointer.h>
#include <Protocol/DevicePath.h>

#define PANEL_WIDTH          1080u
#define PANEL_HEIGHT         2400u

#define TOP_BASE             0x10000000ULL
#define INFRA_BASE           0x10001000ULL
#define GPIO_BASE            0x10005000ULL
#define SPI3_BASE            0x11013000ULL
#define IOCFG_RT_BASE        0x11EA0000ULL
#define IOCFG_LT_BASE        0x11F20000ULL

#define NVT_EVENT_BUF        0x22D00u
#define NVT_PIN_IRQ          1u
#define NVT_PIN_RESET        2u
#define NVT_PIN_MO           150u
#define NVT_PIN_CS           153u
#define NVT_PIN_CLK          165u
#define NVT_PIN_MI           166u

#define SPI_CFG0             0x00u
#define SPI_CFG1             0x04u
#define SPI_TX_DATA          0x10u
#define SPI_RX_DATA          0x14u
#define SPI_CMD              0x18u
#define SPI_STATUS0          0x1Cu
#define SPI_STATUS1          0x20u
#define SPI_PAD_SEL          0x24u
#define SPI_CFG2             0x28u

#pragma pack (1)
typedef struct {
  VENDOR_DEVICE_PATH        Vendor;
  EFI_DEVICE_PATH_PROTOCOL  End;
} NVT_TOUCH_DP;
#pragma pack ()

STATIC NVT_TOUCH_DP  mTouchDp = {
  {
    {
      HARDWARE_DEVICE_PATH,
      HW_VENDOR_DP,
      { (UINT8)sizeof (VENDOR_DEVICE_PATH), (UINT8)(sizeof (VENDOR_DEVICE_PATH) >> 8) }
    },
    { 0x4C7A9E21, 0x3D58, 0x4B16, { 0xA9, 0x2F, 0x7E, 0x1D, 0x4C, 0x8B, 0x2A, 0x30 } }
  },
  {
    END_DEVICE_PATH_TYPE,
    END_ENTIRE_DEVICE_PATH_SUBTYPE,
    { (UINT8)sizeof (EFI_DEVICE_PATH_PROTOCOL), (UINT8)(sizeof (EFI_DEVICE_PATH_PROTOCOL) >> 8) }
  }
};

STATIC EFI_ABSOLUTE_POINTER_MODE  mMode = {
  0, 0, 0,
  PANEL_WIDTH, PANEL_HEIGHT, 0,
  EFI_ABSP_SupportsAltActive
};

STATIC EFI_ABSOLUTE_POINTER_STATE     mLastState;
STATIC BOOLEAN                        mHasUpdate   = FALSE;
STATIC EFI_EVENT                      mPollTimer   = NULL;
STATIC EFI_ABSOLUTE_POINTER_PROTOCOL  mAbsPtr;
STATIC UINT32                         mPollLogs    = 0;
STATIC UINT32                         mEventLogs   = 0;
STATIC UINT32                         mErrLogs     = 0;
STATIC UINT32                         mFfStreak    = 0;

STATIC BOOLEAN
NvtIsFwInfoEcho (CONST UINT8 *B)
{
  return B[0] == 0x0Au && B[1] == 0xF5u && B[2] == 0x10u &&
         B[3] == 0x24u && B[4] == 0x04u && B[5] == 0x38u;
}

STATIC BOOLEAN
NvtIsAllFf (CONST UINT8 *B)
{
  UINT32  I;
  for (I = 0; I < 6u; I++) {
    if (B[I] != 0xFFu) {
      return FALSE;
    }
  }
  return TRUE;
}

STATIC BOOLEAN
NvtChecksumOk (CONST UINT8 *B)
{
  UINT8   Sum = 0;
  UINT32  I;
  for (I = 0; I < 64u; I++) {
    Sum = (UINT8)(Sum + B[I]);
  }
  return ((UINT8)((~Sum) + 1u) == B[64]);
}

STATIC INT32 SpiXfer (CONST UINT8 *Tx, UINT8 *Rx, UINT32 Len);

STATIC VOID
NvtLatchEventBufAndFlush (VOID)
{
  UINT8  Pg[3]  = { 0xFFu, (UINT8)((NVT_EVENT_BUF >> 15) & 0xFFu), (UINT8)((NVT_EVENT_BUF >> 7) & 0xFFu) };
  UINT8  Tx[10];
  UINT8  Rx[10];
  ZeroMem (Tx, sizeof (Tx));
  ZeroMem (Rx, sizeof (Rx));
  (VOID)SpiXfer (Pg, NULL, 3u);
  (VOID)SpiXfer (Tx, Rx, 10u);
}

STATIC EFI_STATUS
MapMmio (EFI_PHYSICAL_ADDRESS Base, UINT64 Len)
{
  EFI_STATUS  Status;

  Status = gDS->AddMemorySpace (EfiGcdMemoryTypeMemoryMappedIo, Base, Len, EFI_MEMORY_UC | EFI_MEMORY_XP);
  if (EFI_ERROR (Status) && Status != EFI_ACCESS_DENIED && Status != EFI_ALREADY_STARTED) {
    return Status;
  }
  return gDS->SetMemorySpaceAttributes (Base, Len, EFI_MEMORY_UC | EFI_MEMORY_XP);
}

STATIC VOID
GpioMode (UINT32 Pin, UINT32 Func)
{
  UINT32  Off = 0x300u + (Pin / 8u) * 0x10u;
  UINT32  Sh  = (Pin % 8u) * 4u;
  UINT32  V   = MmioRead32 (GPIO_BASE + Off);
  MmioWrite32 (GPIO_BASE + Off, (V & ~(0xFu << Sh)) | ((Func & 0xFu) << Sh));
}

STATIC VOID
GpioDir (UINT32 Pin, BOOLEAN OutMode)
{
  UINT32  Off = (OutMode ? 0x04u : 0x08u) + (Pin / 32u) * 0x10u;
  MmioWrite32 (GPIO_BASE + Off, 1u << (Pin % 32u));
}

STATIC VOID
GpioSet (UINT32 Pin, BOOLEAN High)
{
  UINT32  Off = (High ? 0x104u : 0x108u) + (Pin / 32u) * 0x10u;
  MmioWrite32 (GPIO_BASE + Off, 1u << (Pin % 32u));
}

STATIC UINT32
GpioGet (UINT32 Pin)
{
  UINT32  Off = 0x200u + (Pin / 32u) * 0x10u;
  return (MmioRead32 (GPIO_BASE + Off) >> (Pin % 32u)) & 1u;
}

STATIC INT32
SpiXfer (CONST UINT8 *Tx, UINT8 *Rx, UINT32 Len)
{
  CONST UINT32  CmdBase = (1u << 12) | (1u << 13);
  UINT32        Done    = 0;
  BOOLEAN       Paused  = FALSE;

  if (Len == 0u || Len > 256u) {
    return -1;
  }
  MmioWrite32 (SPI3_BASE + SPI_CMD, CmdBase | 4u);
  MicroSecondDelay (1);
  MmioWrite32 (SPI3_BASE + SPI_CMD, CmdBase);
  (VOID)MmioRead32 (SPI3_BASE + SPI_STATUS0);

  while (Done < Len) {
    UINT32  Count = ((Len - Done) > 32u) ? 32u : (Len - Done);
    UINT32  Cmd   = CmdBase;
    UINT32  I, J, T;

    MmioWrite32 (SPI3_BASE + SPI_CFG1, ((Count - 1u) << 16) | 5u);
    for (I = 0; I < Count; I += 4u) {
      UINT32  Word = 0;
      for (J = 0; J < 4u && (I + J) < Count; J++) {
        Word |= (UINT32)(Tx != NULL ? Tx[Done + I + J] : 0u) << (8u * J);
      }
      MmioWrite32 (SPI3_BASE + SPI_TX_DATA, Word);
    }
    if ((Done + Count) < Len) {
      Cmd |= (1u << 4);
    }
    MmioWrite32 (SPI3_BASE + SPI_CMD, Cmd | (Paused ? 2u : 1u));
    MicroSecondDelay (Count * 8u + 14u);
    for (T = 0; T < 4000u; T++) {
      if ((MmioRead32 (SPI3_BASE + SPI_STATUS1) & 1u) != 0u) {
        break;
      }
      MicroSecondDelay (10);
    }
    if (T == 4000u) {
      MmioWrite32 (SPI3_BASE + SPI_CMD, CmdBase | 4u);
      MmioWrite32 (SPI3_BASE + SPI_CMD, CmdBase);
      return -1;
    }
    (VOID)MmioRead32 (SPI3_BASE + SPI_STATUS0);
    Paused = ((Done + Count) < Len);
    for (I = 0; I < Count; I += 4u) {
      UINT32  Word = MmioRead32 (SPI3_BASE + SPI_RX_DATA);
      for (J = 0; J < 4u && (I + J) < Count; J++) {
        if (Rx != NULL) {
          Rx[Done + I + J] = (UINT8)(Word >> (8u * J));
        }
      }
    }
    Done += Count;
  }
  MicroSecondDelay (6);
  return Paused ? -1 : 0;
}

STATIC VOID
NvtHwInit (VOID)
{
  // Input buffers + IRQ pull-up (keep RST HIGH to protect incell LCD).
  MmioWrite32 (IOCFG_RT_BASE + 0x60u, MmioRead32 (IOCFG_RT_BASE + 0x60u) | (1u << 5));
  MmioWrite32 (IOCFG_LT_BASE + 0x40u, MmioRead32 (IOCFG_LT_BASE + 0x40u) | (1u << 4));
  MmioWrite32 (IOCFG_LT_BASE + 0x60u, MmioRead32 (IOCFG_LT_BASE + 0x60u) & ~(1u << 4));
  MmioWrite32 (IOCFG_LT_BASE + 0x80u, MmioRead32 (IOCFG_LT_BASE + 0x80u) | (1u << 4));

  GpioMode (NVT_PIN_IRQ, 0);
  GpioDir (NVT_PIN_IRQ, FALSE);
  GpioMode (NVT_PIN_RESET, 0);
  GpioSet (NVT_PIN_RESET, TRUE);
  GpioDir (NVT_PIN_RESET, TRUE);

  GpioMode (NVT_PIN_MO, 1);
  GpioMode (NVT_PIN_CS, 1);
  GpioMode (NVT_PIN_CLK, 1);
  GpioMode (NVT_PIN_MI, 1);

  // 26 MHz spi_sel, ungate SPI3 (infra+0xa8 bit 10), configure 1 MHz mode 0.
  MmioWrite32 (TOP_BASE + 0x78u, (3u << 8) | (1u << 15));
  MmioWrite32 (TOP_BASE + 0x04u, 1u << 21);
  MmioWrite32 (INFRA_BASE + 0xA8u, 1u << 10);
  MmioWrite32 (SPI3_BASE + SPI_CMD, 4u);
  MmioWrite32 (SPI3_BASE + SPI_CMD, 0u);
  MmioWrite32 (SPI3_BASE + SPI_CFG2, 12u | (12u << 16));
  MmioWrite32 (SPI3_BASE + SPI_CFG0, 5u | (5u << 16));
  MmioWrite32 (SPI3_BASE + SPI_PAD_SEL, 0u);
}

STATIC VOID
EFIAPI
NvtPollCallback (IN EFI_EVENT Event, IN VOID *Context)
{
  UINT8        Tx[68];
  UINT8        Rx[68];
  CONST UINT8  *B;
  BOOLEAN      Down   = FALSE;
  UINT64       TouchX = mLastState.CurrentX;
  UINT64       TouchY = mLastState.CurrentY;
  UINT32       I;

  (VOID)Event;
  (VOID)Context;

  // Skip SPI read if IRQ is high and finger wasn't down (still probe first 2 ticks for diagnostics).
  if (GpioGet (NVT_PIN_IRQ) != 0u && mLastState.ActiveButtons == 0u && mPollLogs >= 2u) {
    return;
  }

  // Exact v21 redwood_nvt.c fix: read EVENT_BUF WITHOUT per-poll set_page (nvt_read_nopage)!
  ZeroMem (Tx, sizeof (Tx));
  ZeroMem (Rx, sizeof (Rx));
  Tx[0] = 0x00u;
  if (SpiXfer (Tx, Rx, 67u) != 0) {
    if (mErrLogs < 5u) {
      mErrLogs++;
      DEBUG ((DEBUG_ERROR, "NVT: SpiXfer FAIL irq=%u rst=%u\n", GpioGet (NVT_PIN_IRQ), GpioGet (NVT_PIN_RESET)));
    }
    return;
  }
  B = &Rx[2];

  if (mPollLogs < 2u) {
    mPollLogs++;
    DEBUG ((
      DEBUG_ERROR,
      "NVT: nopage#%u irq=%u cs=%u ev=%02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x b64=%02x\n",
      mPollLogs, GpioGet (NVT_PIN_IRQ), NvtChecksumOk (B) ? 1u : 0u,
      B[0], B[1], B[2], B[3], B[4], B[5], B[6], B[7], B[8], B[9], B[10], B[11], B[64]
      ));
  }

  if (NvtIsAllFf (B)) {
    mFfStreak++;
    if (mFfStreak >= 2u) {
      NvtLatchEventBufAndFlush ();
      mFfStreak = 0;
    }
    return;
  }
  mFfStreak = 0;

  if (NvtIsFwInfoEcho (B)) {
    // Flush once immediately so next poll gets live report.
    (VOID)SpiXfer (Tx, Rx, 67u);
    return;
  }

  if (!NvtChecksumOk (B)) {
    return;
  }

  // Exact redwood_nvt.c layout: slot 0 starts at B[0] (Rx[2]), 6 bytes per finger.
  for (I = 0; I < 10u; I++) {
    UINT32  Pos = 6u * I;
    UINT8   St  = B[Pos] & 0x07u;
    UINT8   Id  = (UINT8)(B[Pos] >> 3);
    if (Id == 0u || Id > 10u) {
      continue;
    }
    if (St == 0x01u || St == 0x02u) {
      UINT32  X = ((UINT32)B[Pos + 1] << 4) | ((UINT32)B[Pos + 3] >> 4);
      UINT32  Y = ((UINT32)B[Pos + 2] << 4) | ((UINT32)B[Pos + 3] & 0x0Fu);
      if (X < PANEL_WIDTH && Y < PANEL_HEIGHT) {
        TouchX = X;
        TouchY = Y;
        Down   = TRUE;
        break;
      }
    }
  }

  if (Down != ((mLastState.ActiveButtons & EFI_ABSP_TouchActive) != 0u) ||
      (Down && (TouchX != mLastState.CurrentX || TouchY != mLastState.CurrentY))) {
    mLastState.CurrentX      = TouchX;
    mLastState.CurrentY      = TouchY;
    mLastState.CurrentZ      = 0;
    mLastState.ActiveButtons = Down ? EFI_ABSP_TouchActive : 0u;
    mHasUpdate               = TRUE;
    if (mEventLogs < 8u) {
      mEventLogs++;
      DEBUG ((DEBUG_ERROR, "NVT: touch down=%u x=%lu y=%lu\n", Down ? 1u : 0u, TouchX, TouchY));
    }
    if (mAbsPtr.WaitForInput != NULL) {
      gBS->SignalEvent (mAbsPtr.WaitForInput);
    }
  }
}

STATIC VOID
EFIAPI
NvtWaitForInput (IN EFI_EVENT Event, IN VOID *Context)
{
  (VOID)Context;
  if (mHasUpdate) {
    gBS->SignalEvent (Event);
  }
}

STATIC EFI_STATUS
EFIAPI
NvtReset (IN EFI_ABSOLUTE_POINTER_PROTOCOL *This, IN BOOLEAN ExtendedVerification)
{
  (VOID)This;
  (VOID)ExtendedVerification;
  ZeroMem (&mLastState, sizeof (mLastState));
  mHasUpdate = FALSE;
  return EFI_SUCCESS;
}

STATIC EFI_STATUS
EFIAPI
NvtGetState (IN EFI_ABSOLUTE_POINTER_PROTOCOL *This, IN OUT EFI_ABSOLUTE_POINTER_STATE *State)
{
  (VOID)This;
  if (State == NULL) {
    return EFI_INVALID_PARAMETER;
  }
  NvtPollCallback (NULL, NULL);
  if (!mHasUpdate) {
    return EFI_NOT_READY;
  }
  *State     = mLastState;
  mHasUpdate = FALSE;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
NvtTouchEntry (IN EFI_HANDLE ImageHandle, IN EFI_SYSTEM_TABLE *SystemTable)
{
  EFI_STATUS  Status;
  EFI_HANDLE  Handle = NULL;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status = MapMmio (SPI3_BASE, 0x1000ULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = MapMmio (IOCFG_RT_BASE, 0x1000ULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = MapMmio (IOCFG_LT_BASE, 0x1000ULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  NvtHwInit ();
  ZeroMem (&mLastState, sizeof (mLastState));
  {
    UINT8  IdPg[3] = { 0xFFu, (UINT8)((0x1F64Eu >> 15) & 0xFFu), (UINT8)((0x1F64Eu >> 7) & 0xFFu) };
    UINT8  IdTx[8] = { 0x4Eu, 0, 0, 0, 0, 0, 0, 0 };
    UINT8  IdRx[8] = { 0 };
    UINT8  FwPg[3] = { 0xFFu, (UINT8)((NVT_EVENT_BUF >> 15) & 0xFFu), (UINT8)((NVT_EVENT_BUF >> 7) & 0xFFu) };
    UINT8  FwTx[10] = { 0x78u, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    UINT8  FwRx[10] = { 0 };
    INT32  R1 = (SpiXfer (IdPg, NULL, 3u) == 0) ? SpiXfer (IdTx, IdRx, 8u) : -1;
    INT32  R2 = (SpiXfer (FwPg, NULL, 3u) == 0) ? SpiXfer (FwTx, FwRx, 10u) : -1;
    DEBUG ((
      DEBUG_ERROR,
      "NVT: entry irq=%u rst=%u idR=%d id=%02x %02x %02x %02x %02x %02x fwR=%d fw=%02x %02x %02x %02x\n",
      GpioGet (NVT_PIN_IRQ), GpioGet (NVT_PIN_RESET),
      R1, IdRx[2], IdRx[3], IdRx[4], IdRx[5], IdRx[6], IdRx[7],
      R2, FwRx[2], FwRx[3], FwRx[4], FwRx[5]
      ));
    // Latch EVENT_BUF page once & flush stale echo so periodic nopage reads yield live touch frames.
    NvtLatchEventBufAndFlush ();
  }

  mAbsPtr.Reset = NvtReset;
  mAbsPtr.GetState = NvtGetState;
  mAbsPtr.Mode = &mMode;
  Status = gBS->CreateEvent (EVT_NOTIFY_WAIT, TPL_NOTIFY, NvtWaitForInput, NULL, &mAbsPtr.WaitForInput);
  if (EFI_ERROR (Status)) {
    return Status;
  }

  Status = gBS->CreateEvent (EVT_TIMER | EVT_NOTIFY_SIGNAL, TPL_CALLBACK, NvtPollCallback, NULL, &mPollTimer);
  if (!EFI_ERROR (Status)) {
    gBS->SetTimer (mPollTimer, TimerPeriodic, 160000ULL); // ~60 Hz (16 ms)
  }

  return gBS->InstallMultipleProtocolInterfaces (
                &Handle,
                &gEfiAbsolutePointerProtocolGuid,
                &mAbsPtr,
                &gEfiDevicePathProtocolGuid,
                &mTouchDp,
                NULL
                );
}

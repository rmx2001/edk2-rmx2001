// SPDX-License-Identifier: BSD-2-Clause-Patent
// RMX2001 persistent SerialPortLib sink writing into Android ramoops console (0x4D09F000, 256 KiB).
// Uses the exact "DBGC" ring-buffer header shared with mtkloader (mtkdbg.h) and Linux pstore,
// so logs survive warm resets into /sys/fs/pstore/console-ramoops-0 and can be dumped to USB FAT32.
#include <Base.h>
#include <Library/ArmLib.h>
#include <Library/CacheMaintenanceLib.h>
#include <Library/SerialPortLib.h>

#define RAMOOPS_CONSOLE       0x4D09F000ULL
#define RAMOOPS_CONSOLE_SIZE  0x00040000u
#define RAMOOPS_SIG           0x43474244u  // "DBGC"

typedef struct {
  UINT32  Sig;
  UINT32  Start;
  UINT32  Size;
} RAMOOPS_HDR;

#define PLOG_HDR   ((volatile RAMOOPS_HDR *)(UINTN)RAMOOPS_CONSOLE)
#define PLOG_DATA  ((volatile UINT8 *)(UINTN)(RAMOOPS_CONSOLE + sizeof (RAMOOPS_HDR)))
#define PLOG_CAP   (RAMOOPS_CONSOLE_SIZE - (UINT32)sizeof (RAMOOPS_HDR))

RETURN_STATUS
EFIAPI
SerialPortInitialize (
  VOID
  )
{
  if (PLOG_HDR->Sig != RAMOOPS_SIG || PLOG_HDR->Start >= PLOG_CAP || PLOG_HDR->Size > PLOG_CAP) {
    PLOG_HDR->Sig   = RAMOOPS_SIG;
    PLOG_HDR->Start = 0;
    PLOG_HDR->Size  = 0;
    WriteBackDataCacheRange ((VOID *)(UINTN)RAMOOPS_CONSOLE, sizeof (RAMOOPS_HDR));
  }
  return RETURN_SUCCESS;
}

UINTN
EFIAPI
SerialPortWrite (
  IN UINT8  *Buffer,
  IN UINTN  NumberOfBytes
  )
{
  UINTN    Index;
  UINT32   At;
  UINT32   Size;
  BOOLEAN  InterruptState;

  if (Buffer == NULL || NumberOfBytes == 0) {
    return 0;
  }

  InterruptState = ArmGetInterruptState ();
  ArmDisableInterrupts ();

  if (PLOG_HDR->Sig != RAMOOPS_SIG || PLOG_HDR->Start >= PLOG_CAP || PLOG_HDR->Size > PLOG_CAP) {
    PLOG_HDR->Sig   = RAMOOPS_SIG;
    PLOG_HDR->Start = 0;
    PLOG_HDR->Size  = 0;
  }

  At   = PLOG_HDR->Start;
  Size = PLOG_HDR->Size;

  for (Index = 0; Index < NumberOfBytes; Index++) {
    PLOG_DATA[At] = Buffer[Index];
    At++;
    if (At == PLOG_CAP) {
      At = 0;
    }
    if (Size < PLOG_CAP) {
      Size++;
    }
  }

  PLOG_HDR->Start = At;
  PLOG_HDR->Size  = Size;

  // Flush header and written ring contents to DRAM so warm resets preserve every byte.
  WriteBackDataCacheRange ((VOID *)(UINTN)RAMOOPS_CONSOLE, sizeof (RAMOOPS_HDR));
  if (NumberOfBytes < PLOG_CAP) {
    UINT32  StartOff = (At + PLOG_CAP - (UINT32)NumberOfBytes) % PLOG_CAP;
    if (StartOff + NumberOfBytes <= PLOG_CAP) {
      WriteBackDataCacheRange ((VOID *)(UINTN)(RAMOOPS_CONSOLE + sizeof (RAMOOPS_HDR) + StartOff), NumberOfBytes);
    } else {
      UINT32  Tail = PLOG_CAP - StartOff;
      WriteBackDataCacheRange ((VOID *)(UINTN)(RAMOOPS_CONSOLE + sizeof (RAMOOPS_HDR) + StartOff), Tail);
      WriteBackDataCacheRange ((VOID *)(UINTN)(RAMOOPS_CONSOLE + sizeof (RAMOOPS_HDR)), NumberOfBytes - Tail);
    }
  } else {
    WriteBackDataCacheRange ((VOID *)(UINTN)(RAMOOPS_CONSOLE + sizeof (RAMOOPS_HDR)), PLOG_CAP);
  }
  ArmDataSynchronizationBarrier ();

  if (InterruptState) {
    ArmEnableInterrupts ();
  }
  return NumberOfBytes;
}

UINTN
EFIAPI
SerialPortRead (
  OUT UINT8  *Buffer,
  IN  UINTN  NumberOfBytes
  )
{
  (VOID)Buffer;
  (VOID)NumberOfBytes;
  return 0;
}

BOOLEAN
EFIAPI
SerialPortPoll (
  VOID
  )
{
  return FALSE;
}

RETURN_STATUS
EFIAPI
SerialPortSetControl (
  IN UINT32  Control
  )
{
  (VOID)Control;
  return RETURN_UNSUPPORTED;
}

RETURN_STATUS
EFIAPI
SerialPortGetControl (
  OUT UINT32  *Control
  )
{
  (VOID)Control;
  return RETURN_UNSUPPORTED;
}

RETURN_STATUS
EFIAPI
SerialPortSetAttributes (
  IN OUT UINT64             *BaudRate,
  IN OUT UINT32             *ReceiveFifoDepth,
  IN OUT UINT32             *Timeout,
  IN OUT EFI_PARITY_TYPE    *Parity,
  IN OUT UINT8              *DataBits,
  IN OUT EFI_STOP_BITS_TYPE *StopBits
  )
{
  (VOID)BaudRate;
  (VOID)ReceiveFifoDepth;
  (VOID)Timeout;
  (VOID)Parity;
  (VOID)DataBits;
  (VOID)StopBits;
  return RETURN_UNSUPPORTED;
}

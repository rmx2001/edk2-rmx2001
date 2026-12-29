// SPDX-License-Identifier: BSD-2-Clause-Patent
// Realme 6 (RMX2001 / MT6785T / MT6359) verified hardware buttons:
//   - Power   : MT6359 TOPSTATUS (0x002a) bit 1 active-low (PWRKEY_DEB)
//   - Vol Up  : MT6359 TOPSTATUS (0x002a) bit 3 active-low (HOMEKEY_DEB)
//   - Vol Down: KP_MEM1 (0x10010004) bit 1 active-low
#include <Uefi.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/IoLib.h>
#include <Library/KeypadDeviceLib.h>

#define KPD_MEM1              0x10010004ULL
#define PWRAP_BASE            0x1000d000ULL
#define PWRAP_WACS2_CMD       0x0c20u
#define PWRAP_WACS2_RDATA     0x0c24u
#define PWRAP_WACS2_VLDCLR    0x0c28u
#define PWRAP_FSM(v)          (((v) >> 16) & 7u)

#define MT6359_TOPSTATUS      0x002au
#define PWRKEY_DEB            BIT1
#define HOMEKEY_DEB           BIT3

#define MS2NS(Ms)             ((UINT64)(Ms) * 1000000ULL)
#define KEY_UP                0
#define KEY_DOWN              1
#define KEY_POWER             2

typedef struct {
  BOOLEAN Candidate;
  BOOLEAN Pressed;
  BOOLEAN Armed;
  BOOLEAN Consumed;
  BOOLEAN Repeat;
  UINT64  DebounceTime;
  UINT64  HoldTime;
} RMX2001_KEY;

STATIC RMX2001_KEY mKeys[3];

STATIC BOOLEAN
PwrapWait (UINT32 State)
{
  UINT32 i;
  for (i = 0; i < 50000u; i++) {
    if (PWRAP_FSM (MmioRead32 (PWRAP_BASE + PWRAP_WACS2_RDATA)) == State) {
      return TRUE;
    }
  }
  return FALSE;
}

STATIC BOOLEAN
PmicReadTopStatus (UINT16 *Value)
{
  if (!PwrapWait (0u)) {
    return FALSE;
  }
  MmioWrite32 (PWRAP_BASE + PWRAP_WACS2_CMD, (MT6359_TOPSTATUS >> 1) << 16);
  if (!PwrapWait (6u)) {
    return FALSE;
  }
  *Value = (UINT16)MmioRead32 (PWRAP_BASE + PWRAP_WACS2_RDATA);
  MmioWrite32 (PWRAP_BASE + PWRAP_WACS2_VLDCLR, 1u);
  return TRUE;
}

STATIC VOID
EmitKey (KEYPAD_RETURN_API *Api, UINT16 Scan, CHAR16 Unicode)
{
  EFI_KEY_DATA Key;
  ZeroMem (&Key, sizeof (Key));
  Key.Key.ScanCode = Scan;
  Key.Key.UnicodeChar = Unicode;
  Api->PushEfikeyBufTail (Api, &Key);
}

RETURN_STATUS EFIAPI
KeypadDeviceConstructor (VOID)
{
  ZeroMem (mKeys, sizeof (mKeys));
  DEBUG ((DEBUG_INFO, "RMX2001 KeypadDeviceLib initialized (MT6359 + KP_MEM1)\n"));
  return RETURN_SUCCESS;
}

EFI_STATUS EFIAPI
KeypadDeviceReset (KEYPAD_DEVICE_PROTOCOL *This)
{
  (VOID)This;
  ZeroMem (mKeys, sizeof (mKeys));
  return EFI_SUCCESS;
}

EFI_STATUS
KeypadDeviceGetKeys (
  KEYPAD_DEVICE_PROTOCOL *This,
  KEYPAD_RETURN_API      *KeypadReturnApi,
  UINT64                  Delta
  )
{
  UINT16  Top = 0xFFFFu;
  UINT32  Kpd;
  BOOLEAN Raw[3] = { FALSE, FALSE, FALSE };
  BOOLEAN Released[3] = { FALSE, FALSE, FALSE };
  UINTN   Index;

  (VOID)This;
  if (KeypadReturnApi == NULL || KeypadReturnApi->PushEfikeyBufTail == NULL) {
    return EFI_INVALID_PARAMETER;
  }

  if (PmicReadTopStatus (&Top)) {
    Raw[KEY_UP]    = ((Top & HOMEKEY_DEB) == 0u);
    Raw[KEY_POWER] = ((Top & PWRKEY_DEB) == 0u);
  }
  Kpd = MmioRead32 (KPD_MEM1);
  Raw[KEY_DOWN] = ((Kpd & BIT1) == 0u);

  if (Delta > MS2NS (100)) {
    Delta = MS2NS (100);
  }

  for (Index = 0; Index < ARRAY_SIZE (mKeys); Index++) {
    RMX2001_KEY *Key = &mKeys[Index];
    if (Raw[Index] != Key->Candidate) {
      Key->Candidate = Raw[Index];
      Key->DebounceTime = 0;
    } else if (Key->DebounceTime < MS2NS (20)) {
      Key->DebounceTime += Delta;
    }
    if (Key->DebounceTime < MS2NS (20)) {
      continue;
    }
    if (!Key->Armed) {
      if (!Key->Candidate) {
        Key->Armed = TRUE;
      }
      continue;
    }
    if (Key->Pressed != Key->Candidate) {
      Released[Index] = Key->Pressed;
      Key->Pressed = Key->Candidate;
      if (Key->Pressed) {
        Key->HoldTime = 0;
        Key->Consumed = FALSE;
        Key->Repeat = FALSE;
      }
    } else if (Key->Pressed) {
      Key->HoldTime += Delta;
    }
  }

  if (mKeys[KEY_POWER].Pressed) {
    for (Index = KEY_UP; Index <= KEY_DOWN; Index++) {
      if (mKeys[Index].Pressed || Released[Index]) {
        mKeys[Index].Consumed = TRUE;
        mKeys[Index].Repeat = FALSE;
      }
    }
    if (!mKeys[KEY_POWER].Consumed && mKeys[KEY_POWER].HoldTime >= MS2NS (500)) {
      EmitKey (
        KeypadReturnApi,
        mKeys[KEY_DOWN].Pressed ? SCAN_RIGHT : (mKeys[KEY_UP].Pressed ? SCAN_LEFT : SCAN_ESC),
        0
        );
      mKeys[KEY_POWER].Consumed = TRUE;
    }
  }

  for (Index = 0; Index < ARRAY_SIZE (mKeys); Index++) {
    RMX2001_KEY *Key = &mKeys[Index];
    if (Released[Index]) {
      if (!Key->Consumed) {
        EmitKey (
          KeypadReturnApi,
          Index == KEY_UP ? SCAN_UP : (Index == KEY_DOWN ? SCAN_DOWN : SCAN_NULL),
          Index == KEY_POWER ? CHAR_CARRIAGE_RETURN : 0
          );
      }
      Key->HoldTime = 0;
      Key->Repeat = FALSE;
      Key->Consumed = FALSE;
    } else if (Index != KEY_POWER && Key->Pressed && !mKeys[KEY_POWER].Pressed &&
               (!Key->Consumed || Key->Repeat) &&
               Key->HoldTime >= MS2NS (Key->Repeat ? 100 : 500)) {
      EmitKey (KeypadReturnApi, Index == KEY_UP ? SCAN_UP : SCAN_DOWN, 0);
      Key->HoldTime = 0;
      Key->Consumed = TRUE;
      Key->Repeat = TRUE;
    }
  }
  return EFI_SUCCESS;
}

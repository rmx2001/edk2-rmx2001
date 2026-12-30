// SPDX-License-Identifier: BSD-2-Clause-Patent
// Native ACPI table publisher for Realme 6 (RMX2001 / MT6785T).
// v85: matches begonia-UEFI stock FACP/GTDT/APIC/DSDT byte semantics for Windows PE:
//   - FACP: rev 6, len 276, pm_profile=8, flags=0x00300000, minor=0, arm_boot_arch=1,
//           HypervisorVendorIdentity="MEDIATEK"
//   - GTDT: rev 2, len 96, sec=29/2 ns=30/2 virt=27/2 hyp=26/2
//   - APIC: rev 5, len 724, CPU0 enabled only, PMU=0, GICD=0x0C000000 v3, GICR=0x0C040000+0x200000
//   - DSDT: CPU0 only (_STA=0x0F), no USB0
#include <Uefi.h>
#include <IndustryStandard/Acpi63.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Protocol/AcpiTable.h>

#include "DsdtAml.h"

#define RMX_OEM_TABLE_ID  SIGNATURE_64 ('M', 'T', '6', '7', '8', '5', ' ', ' ')
#define RMX_CREATOR_ID    SIGNATURE_32 ('E', 'D', 'K', '2')
#define RMX_CREATOR_REV   0x00000001u

#define RMX_GICD_BASE     0x0C000000ULL
#define RMX_GICR_BASE     0x0C040000ULL
#define RMX_GICR_LEN      0x00200000u

#define RMX_TIMER_FLAGS   EFI_ACPI_6_3_GTDT_TIMER_FLAG_TIMER_INTERRUPT_POLARITY /* Level, Active Low */

#pragma pack (1)
typedef struct {
  EFI_ACPI_6_3_MULTIPLE_APIC_DESCRIPTION_TABLE_HEADER  Header;
  EFI_ACPI_6_3_GIC_STRUCTURE                           GicC[8];
  EFI_ACPI_6_3_GIC_DISTRIBUTOR_STRUCTURE               GicD;
  EFI_ACPI_6_3_GICR_STRUCTURE                          GicR;
} RMX_MADT;

typedef struct {
  EFI_ACPI_DESCRIPTION_HEADER  Header;
  UINT64                       CntControlBasePhysicalAddress;
  UINT32                       Reserved;
  UINT32                       SecurePL1TimerGSIV;
  UINT32                       SecurePL1TimerFlags;
  UINT32                       NonSecurePL1TimerGSIV;
  UINT32                       NonSecurePL1TimerFlags;
  UINT32                       VirtualTimerGSIV;
  UINT32                       VirtualTimerFlags;
  UINT32                       NonSecurePL2TimerGSIV;
  UINT32                       NonSecurePL2TimerFlags;
  UINT64                       CntReadBasePhysicalAddress;
  UINT32                       PlatformTimerCount;
  UINT32                       PlatformTimerOffset;
} RMX_GTDT_REV2;
#pragma pack ()

STATIC EFI_ACPI_6_3_FIXED_ACPI_DESCRIPTION_TABLE  mFadt;
STATIC RMX_GTDT_REV2                              mGtdt;
STATIC RMX_MADT                                   mMadt;

STATIC VOID
InitAcpiHeader (
  OUT EFI_ACPI_DESCRIPTION_HEADER  *Hdr,
  IN  UINT32                       Signature,
  IN  UINT32                       Length,
  IN  UINT8                        Revision
  )
{
  CONST UINT8  OemId[6] = { 'M', 'T', 'K', ' ', ' ', ' ' };

  Hdr->Signature       = Signature;
  Hdr->Length          = Length;
  Hdr->Revision        = Revision;
  Hdr->Checksum        = 0;
  CopyMem (Hdr->OemId, OemId, sizeof (OemId));
  Hdr->OemTableId      = RMX_OEM_TABLE_ID;
  Hdr->OemRevision     = 0x6785;
  Hdr->CreatorId       = RMX_CREATOR_ID;
  Hdr->CreatorRevision = RMX_CREATOR_REV;
}

EFI_STATUS
EFIAPI
RmxAcpiDxeEntryPoint (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_ACPI_TABLE_PROTOCOL  *Acpi;
  EFI_STATUS               StDsdt, StFadt, StMadt, StGtdt;
  UINTN                    Key;
  UINT32                   I;

  (VOID)ImageHandle;
  (VOID)SystemTable;

  StDsdt = gBS->LocateProtocol (&gEfiAcpiTableProtocolGuid, NULL, (VOID **)&Acpi);
  if (EFI_ERROR (StDsdt) || Acpi == NULL) {
    DEBUG ((DEBUG_ERROR, "RMX2001 ACPI: LocateProtocol failed: %r\n", StDsdt));
    return StDsdt;
  }

  /* FADT matching begonia-UEFI FACP.aml */
  ZeroMem (&mFadt, sizeof (mFadt));
  InitAcpiHeader (
    &mFadt.Header,
    EFI_ACPI_6_3_FIXED_ACPI_DESCRIPTION_TABLE_SIGNATURE,
    sizeof (mFadt),
    EFI_ACPI_6_3_FIXED_ACPI_DESCRIPTION_TABLE_REVISION
    );
  mFadt.PreferredPmProfile       = 8; /* Tablet (matches begonia FACP.aml) */
  mFadt.Flags                    = EFI_ACPI_6_3_HW_REDUCED_ACPI | EFI_ACPI_6_3_LOW_POWER_S0_IDLE_CAPABLE;
  mFadt.MinorVersion             = 0;
  mFadt.ArmBootArch              = EFI_ACPI_6_3_ARM_PSCI_COMPLIANT;
  mFadt.HypervisorVendorIdentity = SIGNATURE_64 ('M', 'E', 'D', 'I', 'A', 'T', 'E', 'K');

  /* MADT matching begonia-UEFI APIC.aml (724 B, CPU0 only, PMU=0, GICv3) */
  ZeroMem (&mMadt, sizeof (mMadt));
  InitAcpiHeader (
    &mMadt.Header.Header,
    EFI_ACPI_6_3_MULTIPLE_APIC_DESCRIPTION_TABLE_SIGNATURE,
    sizeof (mMadt),
    EFI_ACPI_6_3_MULTIPLE_APIC_DESCRIPTION_TABLE_REVISION
    );
  for (I = 0; I < 8; I++) {
    mMadt.GicC[I].Type                     = EFI_ACPI_6_3_GIC;
    mMadt.GicC[I].Length                   = sizeof (EFI_ACPI_6_3_GIC_STRUCTURE);
    mMadt.GicC[I].CPUInterfaceNumber       = I;
    mMadt.GicC[I].AcpiProcessorUid         = I;
    mMadt.GicC[I].Flags                    = (I == 0) ? EFI_ACPI_6_3_GIC_ENABLED : 0;
    mMadt.GicC[I].PerformanceInterruptGsiv = 0;
    mMadt.GicC[I].MPIDR                    = (UINT64)I << 8; /* 0x000..0x700 */
  }
  mMadt.GicD.Type                = EFI_ACPI_6_3_GICD;
  mMadt.GicD.Length              = sizeof (EFI_ACPI_6_3_GIC_DISTRIBUTOR_STRUCTURE);
  mMadt.GicD.PhysicalBaseAddress = RMX_GICD_BASE;
  mMadt.GicD.GicVersion          = EFI_ACPI_6_3_GIC_V3;

  mMadt.GicR.Type                      = EFI_ACPI_6_3_GICR;
  mMadt.GicR.Length                    = sizeof (EFI_ACPI_6_3_GICR_STRUCTURE);
  mMadt.GicR.DiscoveryRangeBaseAddress = RMX_GICR_BASE;
  mMadt.GicR.DiscoveryRangeLength      = RMX_GICR_LEN;

  /* GTDT rev 2 (96 B) matching begonia-UEFI GTDT.aml */
  ZeroMem (&mGtdt, sizeof (mGtdt));
  InitAcpiHeader (
    &mGtdt.Header,
    EFI_ACPI_6_3_GENERIC_TIMER_DESCRIPTION_TABLE_SIGNATURE,
    sizeof (mGtdt),
    2
    );
  mGtdt.CntControlBasePhysicalAddress = 0xFFFFFFFFFFFFFFFFULL;
  mGtdt.SecurePL1TimerGSIV            = 29; /* PPI 13 */
  mGtdt.SecurePL1TimerFlags           = RMX_TIMER_FLAGS;
  mGtdt.NonSecurePL1TimerGSIV         = 30; /* PPI 14 */
  mGtdt.NonSecurePL1TimerFlags        = RMX_TIMER_FLAGS;
  mGtdt.VirtualTimerGSIV              = 27; /* PPI 11 */
  mGtdt.VirtualTimerFlags             = RMX_TIMER_FLAGS;
  mGtdt.NonSecurePL2TimerGSIV         = 26; /* PPI 10 */
  mGtdt.NonSecurePL2TimerFlags        = RMX_TIMER_FLAGS;
  mGtdt.CntReadBasePhysicalAddress    = 0xFFFFFFFFFFFFFFFFULL;

  Key    = 0;
  StDsdt = Acpi->InstallAcpiTable (Acpi, (VOID *)RMX_DSDT_AML, RMX_DSDT_AML_SIZE, &Key);
  Key    = 0;
  StFadt = Acpi->InstallAcpiTable (Acpi, &mFadt, sizeof (mFadt), &Key);
  Key    = 0;
  StMadt = Acpi->InstallAcpiTable (Acpi, &mMadt, sizeof (mMadt), &Key);
  Key    = 0;
  StGtdt = Acpi->InstallAcpiTable (Acpi, &mGtdt, sizeof (mGtdt), &Key);

  DEBUG ((
    DEBUG_ERROR,
    "RMX2001 ACPI: DSDT=%r (%uB) FADT=%r (%uB) MADT=%r (%uB) GTDT=%r (%uB)\n",
    StDsdt,
    (UINT32)RMX_DSDT_AML_SIZE,
    StFadt,
    (UINT32)sizeof (mFadt),
    StMadt,
    (UINT32)sizeof (mMadt),
    StGtdt,
    (UINT32)sizeof (mGtdt)
    ));
  return EFI_SUCCESS;
}

// SPDX-License-Identifier: BSD-2-Clause-Patent
// Identity-mapping IoMmuLib for NonDiscoverablePciDeviceDxe on MT6785 (no SMMU).
// Cache coherency is handled by NonCoherentPciIoMap via CpuArch->FlushDataCache.
#include <Uefi.h>
#include <Library/BaseLib.h>
#include <Library/IoMmuLib.h>
#include <Library/UefiBootServicesTableLib.h>

BOOLEAN
EFIAPI
IoMmuIsPresent (
  VOID
  )
{
  return FALSE;
}

EFI_STATUS
EFIAPI
IoMmuMap (
  IN     EDKII_IOMMU_OPERATION  Operation,
  IN     VOID                   *HostAddress,
  IN OUT UINTN                  *NumberOfBytes,
  OUT    EFI_PHYSICAL_ADDRESS   *DeviceAddress,
  OUT    VOID                   **Mapping
  )
{
  (VOID)Operation;
  (VOID)NumberOfBytes;
  if (HostAddress == NULL || DeviceAddress == NULL || Mapping == NULL) {
    return EFI_INVALID_PARAMETER;
  }
  *DeviceAddress = (EFI_PHYSICAL_ADDRESS)(UINTN)HostAddress;
  *Mapping       = NULL;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
IoMmuUnmap (
  IN  VOID  *Mapping
  )
{
  (VOID)Mapping;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
IoMmuAllocateBuffer (
  IN     EFI_ALLOCATE_TYPE  Type,
  IN     EFI_MEMORY_TYPE    MemoryType,
  IN     UINTN              Pages,
  IN OUT VOID               **HostAddress,
  IN     UINT64             Attributes
  )
{
  EFI_PHYSICAL_ADDRESS  Addr;
  EFI_STATUS            Status;

  (VOID)Attributes;
  if (HostAddress == NULL) {
    return EFI_INVALID_PARAMETER;
  }
  Addr   = (EFI_PHYSICAL_ADDRESS)(UINTN)(*HostAddress);
  if (Type == AllocateAnyPages) {
    /* Keep xHCI rings/contexts strictly < 4 GiB when full 6 GiB RAM is enabled */
    Type = AllocateMaxAddress;
    Addr = 0xFFFFFFFFULL;
  }
  Status = gBS->AllocatePages (Type, MemoryType, Pages, &Addr);
  if (!EFI_ERROR (Status)) {
    *HostAddress = (VOID *)(UINTN)Addr;
  }
  return Status;
}

EFI_STATUS
EFIAPI
IoMmuFreeBuffer (
  IN  UINTN  Pages,
  IN  VOID   *HostAddress
  )
{
  if (HostAddress == NULL) {
    return EFI_INVALID_PARAMETER;
  }
  return gBS->FreePages ((EFI_PHYSICAL_ADDRESS)(UINTN)HostAddress, Pages);
}

EFI_STATUS
EFIAPI
IoMmuSetAttribute (
  IN EFI_HANDLE  DeviceHandle,
  IN VOID        *Mapping,
  IN UINT64      IoMmuAccess
  )
{
  (VOID)DeviceHandle;
  (VOID)Mapping;
  (VOID)IoMmuAccess;
  return EFI_SUCCESS;
}

EFI_STATUS
EFIAPI
IoMmuSetAttributeById (
  IN UINT64  IommuBase,
  IN UINT32  DmaId,
  IN VOID    *Mapping,
  IN UINT64  IoMmuAccess
  )
{
  (VOID)IommuBase;
  (VOID)DmaId;
  (VOID)Mapping;
  (VOID)IoMmuAccess;
  return EFI_SUCCESS;
}

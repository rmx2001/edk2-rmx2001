// SPDX-License-Identifier: BSD-2-Clause-Patent
// Minimal DSDT matching begonia-UEFI (MT6785) for Windows PE bring-up.
DefinitionBlock ("dsdt.aml", "DSDT", 2, "MTK   ", "MT6785  ", 0x00006785)
{
  Scope (\_SB)
  {
    Device (CPU0)
    {
      Name (_HID, "ACPI0007")
      Name (_UID, Zero)
      Name (_STA, 0x0F)
    }
  }
}

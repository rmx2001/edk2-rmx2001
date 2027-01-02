// SPDX-License-Identifier: BSD-2-Clause-Patent
// Minimal DSDT matching begonia-UEFI (MT6785) for Windows PE bring-up,
// plus RMX2001 NT36672C SPI3 touch (NVTT) and corrected SSUSB xHCI (USB0).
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

    Device (NVTT)
    {
      Name (_HID, "NVT36672")
      Name (_UID, Zero)
      Name (_STA, 0x0F)
      Name (_CRS, ResourceTemplate ()
      {
        Memory32Fixed (ReadWrite, 0x11013000, 0x00001000) // SPI3
        Memory32Fixed (ReadWrite, 0x10005000, 0x00001000) // GPIO
        Memory32Fixed (ReadWrite, 0x10000000, 0x00001000) // TOPCKGEN
        Memory32Fixed (ReadWrite, 0x10001000, 0x00001000) // INFRACFG
        Memory32Fixed (ReadWrite, 0x11EA0000, 0x00001000) // IOCFG_RT
        Memory32Fixed (ReadWrite, 0x11F20000, 0x00001000) // IOCFG_LT
      })
    }

    // MT6785T UFSHCI (0x11270000, GIC_SPI 104 -> GSIV 136). _CLS 01/09/01
    // binds the inbox storufs.sys (ACPI\CC_010901). INTPOL 0x0C53A65C bit 8.
    Device (UFS0)
    {
      Name (_HID, "RMXU0001")
      Name (_CLS, Package () { 0x01, 0x09, 0x01 })
      Name (_UID, Zero)
      Name (_CCA, Zero)
      Name (_STA, 0x0F)
      Name (_CRS, ResourceTemplate ()
      {
        Memory32Fixed (ReadWrite, 0x11270000, 0x00002300)
        Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 136 }
      })
    }

    // MT6785T SSUSB xHCI host controller (0x11200000, GIC_SPI 97 -> GSIV 129)
    // INTPOL (0x0C53A65C bit 1) inverts active-low to ActiveHigh for GIC-500.
    Device (USB0)
    {
      Name (_HID, "PNP0D10")
      Name (_UID, Zero)
      Name (_CCA, Zero)
      Name (_STA, 0x0F)
      Name (_CRS, ResourceTemplate ()
      {
        Memory32Fixed (ReadWrite, 0x11200000, 0x00001000)
        Interrupt (ResourceConsumer, Level, ActiveHigh, Shared) { 129 }
      })
    }
  }
}
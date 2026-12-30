// Minimal ACPI 6.3 DSDT for Realme 6 (RMX2001 / MT6785T).
// Compiled with iasl -tc into DsdtAml.h (array: AmlCode).
DefinitionBlock ("dsdt.aml", "DSDT", 2, "RMX   ", "RMX2001 ", 0x00000001)
{
  Scope (\_SB)
  {
    // v83: CPU0 only (_STA=0x0F), matching begonia-UEFI APIC.aml/DSDT.asl baseline
    Device (CPU0) { Name (_HID, "ACPI0007") Name (_UID, 0) Name (_STA, 0x0F) }
    Device (CPU1) { Name (_HID, "ACPI0007") Name (_UID, 1) Name (_STA, 0x00) }
    Device (CPU2) { Name (_HID, "ACPI0007") Name (_UID, 2) Name (_STA, 0x00) }
    Device (CPU3) { Name (_HID, "ACPI0007") Name (_UID, 3) Name (_STA, 0x00) }
    Device (CPU4) { Name (_HID, "ACPI0007") Name (_UID, 4) Name (_STA, 0x00) }
    Device (CPU5) { Name (_HID, "ACPI0007") Name (_UID, 5) Name (_STA, 0x00) }
    Device (CPU6) { Name (_HID, "ACPI0007") Name (_UID, 6) Name (_STA, 0x00) }
    Device (CPU7) { Name (_HID, "ACPI0007") Name (_UID, 7) Name (_STA, 0x00) }

    // v82 diagnostic: hide PNP0D10 (_STA = 0) so USBXHCI.SYS does not HCRST 0x11200000
    // or stall waiting on GSIV 129 without MT6785T sysirq polarity / xhci-mtk drivers.
    Device (USB0)
    {
      Name (_HID, "PNP0D10")
      Name (_UID, 0)
      Name (_STA, 0x00)
      Name (_CCA, 0)
      Name (_CRS, ResourceTemplate ()
      {
        Memory32Fixed (ReadWrite, 0x11200000, 0x00001000)
        Memory32Fixed (ReadWrite, 0x11203E00, 0x00000100)
        Interrupt (ResourceConsumer, Level, ActiveHigh, Exclusive) { 129 }
      })
    }
  }
}

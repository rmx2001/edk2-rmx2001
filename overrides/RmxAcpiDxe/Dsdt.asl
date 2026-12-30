// Minimal ACPI 6.3 DSDT for Realme 6 (RMX2001 / MT6785T).
// Compiled with iasl -tc into DsdtAml.h (array: AmlCode).
DefinitionBlock ("dsdt.aml", "DSDT", 2, "RMX   ", "RMX2001 ", 0x00000001)
{
  Scope (\_SB)
  {
    // 6x Cortex-A55 (0..5) + 2x Cortex-A75 (6..7) matching MADT GICC UIDs
    Device (CPU0) { Name (_HID, "ACPI0007") Name (_UID, 0) }
    Device (CPU1) { Name (_HID, "ACPI0007") Name (_UID, 1) }
    Device (CPU2) { Name (_HID, "ACPI0007") Name (_UID, 2) }
    Device (CPU3) { Name (_HID, "ACPI0007") Name (_UID, 3) }
    Device (CPU4) { Name (_HID, "ACPI0007") Name (_UID, 4) }
    Device (CPU5) { Name (_HID, "ACPI0007") Name (_UID, 5) }
    Device (CPU6) { Name (_HID, "ACPI0007") Name (_UID, 6) }
    Device (CPU7) { Name (_HID, "ACPI0007") Name (_UID, 7) }

    // MT6785T SSUSB xHCI host controller (MAC 0x11200000, IPPC 0x11203E00, SPI 97 -> GSIV 129)
    // Exposes PNP0D10 (generic xHCI) for Windows/Linux ACPI discovery.
    Device (USB0)
    {
      Name (_HID, "PNP0D10")
      Name (_UID, 0)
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

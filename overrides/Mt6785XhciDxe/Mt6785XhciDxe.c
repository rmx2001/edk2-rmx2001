// SPDX-License-Identifier: BSD-2-Clause-Patent
// RMX2001 (MT6785T) SSUSB/MTU3 xHCI Host + MT6360 5V OTG VBUS DXE driver.
//
// Hardware addresses verified from live RMX2001 DT and kernel source:
//   - INFRACFG_AO   : 0x10001000 (CG0_CLR +0x84, CG1_CLR +0x8c, CG2_CLR +0xa8)
//   - I2C5 (V2)     : 0x11016000 (MT6360 PMU @ 0x34, TCPC @ 0x4e)
//   - SSUSB / xHCI  : 0x11200000 (xHCI 0x1000 B, IPPC 0x11203e00)
//   - U2PHY         : 0x11e40000 (COM_BASE +0x300)
#include <Uefi.h>
#include <Guid/GlobalVariable.h>
#include <Library/BaseLib.h>
#include <Library/BaseMemoryLib.h>
#include <Library/DebugLib.h>
#include <Library/DxeServicesTableLib.h>
#include <Library/IoLib.h>
#include <Library/MemoryAllocationLib.h>
#include <Library/PrintLib.h>
#include <Library/TimerLib.h>
#include <Library/UefiBootServicesTableLib.h>
#include <Library/UefiRuntimeServicesTableLib.h>
#include <Protocol/DevicePath.h>
#include <Protocol/NonDiscoverableDevice.h>

// TOPCKGEN clock muxes (CK_CFG_8: usb_top_sel @ [9:8] PDN=15, ssusb_top_xhci_sel @ [17:16] PDN=23)
#define TOPCKGEN_BASE               0x10000000ULL
#define TOP_CK_CFG_UPDATE1          (TOPCKGEN_BASE + 0x008u)
#define TOP_CK_CFG_8                (TOPCKGEN_BASE + 0x0a0u)
#define TOP_CK_CFG_8_CLR            (TOPCKGEN_BASE + 0x0a8u)
#define CK8_USB_TOP_PDN             BIT15
#define CK8_XHCI_TOP_PDN            BIT23
#define CK_UPD1_USB_TOP             BIT2
#define CK_UPD1_XHCI_TOP            BIT3

// INFRACFG_AO clock gate clear registers (write-1-to-clear)
#define INFRACFG_AO_BASE            0x10001000ULL
#define INFRA_CG0_CLR               (INFRACFG_AO_BASE + 0x84u)
#define INFRA_CG1_CLR               (INFRACFG_AO_BASE + 0x8cu)
#define INFRA_CG2_CLR               (INFRACFG_AO_BASE + 0xa8u)
#define INFRA_I2C0_BIT              BIT11 // CG0: parent gate used by i2c5 in live DT
#define INFRA_APDMA_BIT             BIT18 // CG1
#define INFRA_USB_BIT               BIT1  // CG2
#define INFRA_I2C5_BIT              BIT18 // CG2
#define INFRA_I2C5_ARB_BIT          BIT19 // CG2
#define INFRA_I2C5_IMM_BIT          BIT20 // CG2
#define INFRA_SSUSB_XHCI_BIT        BIT31 // CG2

// MT6785 I2C5 controller (I2C_REGS_OFFSET_V2)
#define I2C5_BASE                   0x11016000ULL
#define I2C_DATA_PORT               0x00u
#define I2C_SLAVE_ADDR              0x04u
#define I2C_INTR_MASK               0x08u
#define I2C_INTR_STAT               0x0cu
#define I2C_CONTROL                 0x10u
#define I2C_TRANSFER_LEN            0x14u
#define I2C_TRANSAC_LEN             0x18u
#define I2C_DELAY_LEN               0x1cu
#define I2C_START                   0x24u
#define I2C_FIFO_ADDR_CLR           0x38u
#define I2C_TRANSFER_LEN_AUX        0x44u
#define I2C_SOFTRESET               0x50u

#define I2C_INTR_COMP               BIT0
#define I2C_INTR_ACKERR             BIT1
#define I2C_INTR_HS_NACKERR         BIT2
#define I2C_INTR_ARB_LOST           BIT3
#define I2C_INTR_ALL                0x1FFu

#define I2C_CTRL_RS                 BIT1
#define I2C_CTRL_CLK_EXT_EN         BIT3
#define I2C_CTRL_DIR_CHANGE         BIT4
#define I2C_CTRL_ACKERR_DET_EN      BIT5

// MT6360 sub-PMIC & TCPC (7-bit I2C addresses on I2C5)
#define MT6360_PMU_ADDR             0x34u
#define MT6360_REG_DEV_INFO         0x00u
#define MT6360_REG_CHG_CTRL1        0x11u
#define MT6360_REG_CHG_CTRL10       0x1Au
#define MT6360_REG_CHG_CTRL13       0x1Du
#define MT6360_REG_DEVICE_TYPE      0x22u
#define MT6360_OPA_MODE             BIT0
#define MT6360_FORCE_SLEEP          BIT3
#define MT6360_OTG_OC_MASK          0x07u
#define MT6360_OTG_OC_1800MA        0x04u // 0=0.5A 1=0.7A 2=1.1A 3=1.3A 4=1.8A 5=2.1A 6=2.4A 7=3.0A
#define MT6360_CHG_WDT_EN           BIT7
#define MT6360_USBCHGEN             BIT7

#define MT6360_TCPC_ADDR            0x4Eu
#define TCPC_REG_CC_STATUS          0x1Du
#define TCPC_REG_POWER_STATUS       0x1Eu
#define TCPC_PWR_VBUS_PRESENT       BIT2

// SSUSB / MTU3 / xHCI
#define SSUSB_BASE                  0x11200000ULL
#define SSUSB_XHCI_SIZE             0x00001000ULL
#define SSUSB_MMIO_SIZE             0x00004000ULL
#define SSUSB_IPPC_BASE             0x11203E00ULL

#define U3D_SSUSB_IP_PW_CTRL0       (SSUSB_IPPC_BASE + 0x00u)
#define U3D_SSUSB_IP_PW_CTRL1       (SSUSB_IPPC_BASE + 0x04u)
#define U3D_SSUSB_IP_PW_CTRL2       (SSUSB_IPPC_BASE + 0x08u)
#define U3D_SSUSB_IP_PW_STS1        (SSUSB_IPPC_BASE + 0x10u)
#define U3D_SSUSB_IP_PW_STS2        (SSUSB_IPPC_BASE + 0x14u)
#define U3D_SSUSB_IP_XHCI_CAP       (SSUSB_IPPC_BASE + 0x24u)
#define U3D_SSUSB_U3_CTRL(p)        (SSUSB_IPPC_BASE + 0x30u + (UINT32)(p) * 4u)
#define U3D_SSUSB_U2_CTRL(p)        (SSUSB_IPPC_BASE + 0x50u + (UINT32)(p) * 4u)

#define SSUSB_IP_SW_RST             BIT0
#define SSUSB_IP_HOST_PDN           BIT0
#define SSUSB_IP_DEV_PDN            BIT0
#define SSUSB_U3_MAC_RST_B_STS      BIT16
#define SSUSB_XHCI_RST_B_STS        BIT11
#define SSUSB_SYS125_RST_B_STS      BIT10
#define SSUSB_SYS60_RST_B_STS       BIT9
#define SSUSB_U2_MAC_RST_B_STS      BIT24
#define SSUSB_U2_MAC_SYS_RST_B_STS  BIT0
#define SSUSB_PORT_DIS              BIT0
#define SSUSB_PORT_PDN              BIT1
#define SSUSB_PORT_HOST_SEL         BIT2
#define SSUSB_U2_PORT_OTG_SEL       BIT7
#define SSUSB_U2_PORT_U2_CG_EN      BIT3
#define SSUSB_U2_PORT_PLL_STABLE    BIT6
#define SSUSB_U2_PORT_OTG_MAC_AUTO  BIT8
#define SSUSB_U2_PORT_VBUSV_SEL     BIT9

// MT6785 sysirq INTPOL (0x0C53A650): inverts peripheral LEVEL_LOW to GIC-500 ActiveHigh.
#define MT6785_INTPOL_PAGE_BASE     0x0C53A000ULL
#define MT6785_INTPOL_XHCI_REG      0x0C53A65Cu /* SPI 97: 0x0C53A650 + (97/32)*4 */
#define MT6785_INTPOL_XHCI_BIT      BIT1        /* 97 % 32 = 1 */
#define MT6785_INTPOL_UFS_BIT       BIT8        /* UFS SPI 104, same register */

// MT6785 U2PHY (0x11e40000 + 0x300)
#define U2PHY_MMIO_BASE             0x11E40000ULL
#define U2PHY_MMIO_SIZE             0x00001000ULL
#define U2PHY_BASE                  (U2PHY_MMIO_BASE + 0x300u)
#define U2PHY_ACR0                  (U2PHY_BASE + 0x00u)
#define U2PHY_ACR5                  (U2PHY_BASE + 0x14u)
#define U2PHY_ACR6                  (U2PHY_BASE + 0x18u)
#define U2PHY_ACR3                  (U2PHY_BASE + 0x1cu)
#define U2PHY_ACR4                  (U2PHY_BASE + 0x20u)
#define U2PHY_DCR0                  (U2PHY_BASE + 0x60u)
#define U2PHY_DCR1                  (U2PHY_BASE + 0x64u)
#define U2PHY_DTM0                  (U2PHY_BASE + 0x68u)
#define U2PHY_DTM1                  (U2PHY_BASE + 0x6cu)

#define ACR0_INTR_EN                BIT5
#define ACR6_BC11_SW_EN             BIT23
#define ACR6_OTG_VBUSCMP_EN         BIT20
#define ACR6_PHY_REV_MASK           (0x2u << 24)
#define ACR6_DISCTH_MASK            (0xFu << 4)
#define ACR6_DISCTH_VAL             (0x7u << 4)
#define ACR4_GPIO_CTL               BIT9
#define ACR4_GPIO_MODE              BIT8

#define DTM0_FORCE_UART_EN          BIT26
#define DTM0_FORCE_USB_CLKEN        BIT25
#define DTM0_FORCE_DRVVBUS          BIT24
#define DTM0_FORCE_DATAIN           BIT23
#define DTM0_FORCE_DM_PULLDOWN      BIT21
#define DTM0_FORCE_DP_PULLDOWN      BIT20
#define DTM0_FORCE_XCVRSEL          BIT19
#define DTM0_FORCE_SUSPENDM         BIT18
#define DTM0_FORCE_TERMSEL          BIT17
#define DTM0_FORCE_OPMODE           BIT16
#define DTM0_UTMI_MUXSEL            BIT15
#define DTM0_RG_RESET               BIT14
#define DTM0_RG_DATAIN_MASK         (0xFu << 10)
#define DTM0_RG_DMPULLDOWN          BIT7
#define DTM0_RG_DPPULLDOWN          BIT6
#define DTM0_RG_XCVRSEL_MASK        (0x3u << 4)
#define DTM0_RG_SUSPENDM            BIT3
#define DTM0_RG_TERMSEL             BIT2
#define DTM0_RG_OPMODE_MASK         (0x3u << 0)

#define DTM1_RG_UART_EN             BIT16
#define DTM1_RG_IP_U2_PORT_POWER    BIT15
#define DTM1_FORCE_IP_U2_PORT_POWER BIT14
#define DTM1_FORCE_VBUSVALID        BIT13
#define DTM1_FORCE_SESSEND          BIT12
#define DTM1_FORCE_BVALID           BIT11
#define DTM1_FORCE_AVALID           BIT10
#define DTM1_FORCE_IDDIG            BIT9
#define DTM1_FORCE_IDPULLUP         BIT8
#define DTM1_RG_VBUSVALID           BIT5
#define DTM1_RG_SESSEND             BIT4
#define DTM1_RG_BVALID              BIT3
#define DTM1_RG_AVALID              BIT2
#define DTM1_RG_IDDIG               BIT1
#define DTM1_RG_IDPULLUP            BIT0

#pragma pack (1)
typedef struct {
  EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR  Desc;
  UINT8                              EndTag;
} XHCI_RESOURCE_DESC;

typedef struct {
  VENDOR_DEVICE_PATH        Vendor;
  EFI_DEVICE_PATH_PROTOCOL  End;
} XHCI_DEVICE_PATH;
#pragma pack ()

STATIC XHCI_RESOURCE_DESC  mXhciRes = {
  {
    ACPI_ADDRESS_SPACE_DESCRIPTOR,
    sizeof (EFI_ACPI_ADDRESS_SPACE_DESCRIPTOR) - 3,
    ACPI_ADDRESS_SPACE_TYPE_MEM,
    0,
    0,
    32,
    SSUSB_BASE,
    SSUSB_BASE + SSUSB_XHCI_SIZE - 1,
    0,
    SSUSB_XHCI_SIZE
  },
  ACPI_END_TAG_DESCRIPTOR
};

STATIC NON_DISCOVERABLE_DEVICE  mXhciDevice = {
  &gEdkiiNonDiscoverableXhciDeviceGuid,
  NonDiscoverableDeviceDmaTypeNonCoherent,
  NULL,
  &mXhciRes.Desc
};

STATIC XHCI_DEVICE_PATH  mXhciDevicePath = {
  {
    {
      HARDWARE_DEVICE_PATH,
      HW_VENDOR_DP,
      {
        (UINT8)(sizeof (VENDOR_DEVICE_PATH)),
        (UINT8)(sizeof (VENDOR_DEVICE_PATH) >> 8)
      }
    },
    { 0x8B2E4C91, 0x5A3D, 0x4F12, { 0xB6, 0xE7, 0x2D, 0x90, 0xA1, 0xC3, 0xE5, 0xF7 } }
  },
  {
    END_DEVICE_PATH_TYPE,
    END_ENTIRE_DEVICE_PATH_SUBTYPE,
    {
      (UINT8)(sizeof (EFI_DEVICE_PATH_PROTOCOL)),
      (UINT8)(sizeof (EFI_DEVICE_PATH_PROTOCOL) >> 8)
    }
  }
};

STATIC EFI_STATUS
MapMmioRegion (
  IN EFI_PHYSICAL_ADDRESS  Base,
  IN UINT64                Length
  )
{
  EFI_STATUS  Status;

  Status = gDS->AddMemorySpace (
                  EfiGcdMemoryTypeMemoryMappedIo,
                  Base,
                  Length,
                  EFI_MEMORY_UC | EFI_MEMORY_XP
                  );
  if (EFI_ERROR (Status) && Status != EFI_ACCESS_DENIED && Status != EFI_ALREADY_STARTED) {
    return Status;
  }
  return gDS->SetMemorySpaceAttributes (Base, Length, EFI_MEMORY_UC | EFI_MEMORY_XP);
}

STATIC VOID
I2c5Reset (
  VOID
  )
{
  MmioWrite32 (I2C5_BASE + I2C_SOFTRESET, 1u);
  MicroSecondDelay (50);
  MmioWrite32 (I2C5_BASE + I2C_SOFTRESET, 0u);
  MmioWrite32 (I2C5_BASE + I2C_INTR_MASK, 0u);
  MmioWrite32 (I2C5_BASE + I2C_INTR_STAT, I2C_INTR_ALL);
  MmioWrite32 (I2C5_BASE + I2C_FIFO_ADDR_CLR, 1u);
}

STATIC BOOLEAN
I2c5WaitDone (
  VOID
  )
{
  UINT32  I;
  UINT32  Stat;

  for (I = 0; I < 20000u; I++) {
    Stat = MmioRead32 (I2C5_BASE + I2C_INTR_STAT);
    if ((Stat & I2C_INTR_COMP) != 0u || (Stat & (I2C_INTR_ACKERR | I2C_INTR_HS_NACKERR | I2C_INTR_ARB_LOST)) != 0u) {
      MmioWrite32 (I2C5_BASE + I2C_INTR_STAT, Stat);
      return ((Stat & I2C_INTR_COMP) != 0u &&
              (Stat & (I2C_INTR_ACKERR | I2C_INTR_HS_NACKERR | I2C_INTR_ARB_LOST)) == 0u);
    }
    MicroSecondDelay (5);
  }
  I2c5Reset ();
  return FALSE;
}

STATIC BOOLEAN
I2c5ReadReg (
  IN  UINT8  Addr7,
  IN  UINT8  Reg,
  OUT UINT8  *Val
  )
{
  MmioWrite32 (I2C5_BASE + I2C_INTR_MASK, 0u);
  MmioWrite32 (I2C5_BASE + I2C_INTR_STAT, I2C_INTR_ALL);
  MmioWrite32 (I2C5_BASE + I2C_FIFO_ADDR_CLR, 1u);
  MmioWrite32 (I2C5_BASE + I2C_SLAVE_ADDR, ((UINT32)Addr7 << 1));
  MmioWrite32 (I2C5_BASE + I2C_CONTROL, I2C_CTRL_RS | I2C_CTRL_DIR_CHANGE | I2C_CTRL_ACKERR_DET_EN | I2C_CTRL_CLK_EXT_EN);
  MmioWrite32 (I2C5_BASE + I2C_TRANSFER_LEN, 1u);
  MmioWrite32 (I2C5_BASE + I2C_TRANSFER_LEN_AUX, 1u);
  MmioWrite32 (I2C5_BASE + I2C_TRANSAC_LEN, 2u);
  MmioWrite32 (I2C5_BASE + I2C_DELAY_LEN, 2u);
  MmioWrite32 (I2C5_BASE + I2C_DATA_PORT, Reg);
  MmioWrite32 (I2C5_BASE + I2C_START, 1u);
  if (!I2c5WaitDone ()) {
    return FALSE;
  }
  *Val = (UINT8)MmioRead32 (I2C5_BASE + I2C_DATA_PORT);
  return TRUE;
}

STATIC BOOLEAN
I2c5WriteReg (
  IN UINT8  Addr7,
  IN UINT8  Reg,
  IN UINT8  Val
  )
{
  MmioWrite32 (I2C5_BASE + I2C_INTR_MASK, 0u);
  MmioWrite32 (I2C5_BASE + I2C_INTR_STAT, I2C_INTR_ALL);
  MmioWrite32 (I2C5_BASE + I2C_FIFO_ADDR_CLR, 1u);
  MmioWrite32 (I2C5_BASE + I2C_SLAVE_ADDR, ((UINT32)Addr7 << 1));
  MmioWrite32 (I2C5_BASE + I2C_CONTROL, I2C_CTRL_ACKERR_DET_EN | I2C_CTRL_CLK_EXT_EN);
  MmioWrite32 (I2C5_BASE + I2C_TRANSFER_LEN, 2u);
  MmioWrite32 (I2C5_BASE + I2C_TRANSFER_LEN_AUX, 1u);
  MmioWrite32 (I2C5_BASE + I2C_TRANSAC_LEN, 1u);
  MmioWrite32 (I2C5_BASE + I2C_DELAY_LEN, 2u);
  MmioWrite32 (I2C5_BASE + I2C_DATA_PORT, Reg);
  MmioWrite32 (I2C5_BASE + I2C_DATA_PORT, Val);
  MmioWrite32 (I2C5_BASE + I2C_START, 1u);
  return I2c5WaitDone ();
}

STATIC VOID
EnableMt6360OtgVbus (
  OUT UINT8        *DevInfo,
  OUT UINT8        *CcStatus,
  OUT UINT8        *PwrStatus,
  OUT CONST CHAR16 **VbusState
  )
{
  UINT8  Ctrl1   = 0;
  UINT8  Ctrl10  = 0;
  UINT8  Ctrl13  = 0;
  UINT8  DevType = 0;

  *DevInfo   = 0xFFu;
  *CcStatus  = 0xFFu;
  *PwrStatus = 0xFFu;
  *VbusState = L"ERR";

  if (!I2c5ReadReg (MT6360_PMU_ADDR, MT6360_REG_DEV_INFO, DevInfo)) {
    *VbusState = L"I2C_FAIL";
    return;
  }
  if (((*DevInfo) & 0xF0u) != 0x50u) {
    *VbusState = L"BAD_ID";
    return;
  }

  I2c5ReadReg (MT6360_TCPC_ADDR, TCPC_REG_CC_STATUS, CcStatus);
  I2c5ReadReg (MT6360_TCPC_ADDR, TCPC_REG_POWER_STATUS, PwrStatus);
  I2c5ReadReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL1, &Ctrl1);

  // Never back-drive an external PC/charger if VBUS is already present and OTG boost is off.
  if ((*PwrStatus != 0xFFu) && ((*PwrStatus & TCPC_PWR_VBUS_PRESENT) != 0u) && ((Ctrl1 & MT6360_OPA_MODE) == 0u)) {
    *VbusState = L"EXT_VBUS";
    return;
  }

  // Disable BC1.2 charger detection so D+/D- lines belong strictly to xHCI host.
  if (I2c5ReadReg (MT6360_PMU_ADDR, MT6360_REG_DEVICE_TYPE, &DevType)) {
    DevType &= (UINT8)(~MT6360_USBCHGEN);
    I2c5WriteReg (MT6360_PMU_ADDR, MT6360_REG_DEVICE_TYPE, DevType);
  }

  // Disable charger watchdog so 5V OTG boost does not shut down after timeout.
  if (I2c5ReadReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL13, &Ctrl13)) {
    Ctrl13 &= (UINT8)(~MT6360_CHG_WDT_EN);
    I2c5WriteReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL13, Ctrl13);
  }

  // Raise OTG boost over-current limit to 1.8 A so multi-port USB hubs + HID + flash drives stay powered.
  if (I2c5ReadReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL10, &Ctrl10)) {
    Ctrl10 = (UINT8)((Ctrl10 & ~MT6360_OTG_OC_MASK) | MT6360_OTG_OC_1800MA);
    I2c5WriteReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL10, Ctrl10);
  }

  // Live Android hub+kb+mouse+pendrive value is 0x01 (OPA_MODE=1, FORCE_SLEEP=0).
  Ctrl1 = (UINT8)((Ctrl1 & ~MT6360_FORCE_SLEEP) | MT6360_OPA_MODE);
  if (I2c5WriteReg (MT6360_PMU_ADDR, MT6360_REG_CHG_CTRL1, Ctrl1)) {
    *VbusState = L"ON";
    MicroSecondDelay (50000);
  } else {
    *VbusState = L"WR_FAIL";
  }
}

STATIC VOID
ConfigureU2PhyHost (
  VOID
  )
{
  // Exact live-verified RMX2001 Android host register snapshot (usb 1-1: Kingston DT 100 G2).
  MmioWrite32 (U2PHY_ACR4, 0x0004001Au);
  MmioWrite32 (U2PHY_ACR0, 0x00463C6Eu);
  MmioWrite32 (U2PHY_ACR5, 0x00804000u);
  MmioWrite32 (U2PHY_ACR6, 0x80000472u);
  MmioWrite32 (U2PHY_ACR3, 0xC0040000u);
  MmioWrite32 (U2PHY_DCR0, 0x00000402u);
  MmioWrite32 (U2PHY_DCR1, 0x00000001u);
  MmioWrite32 (U2PHY_DTM0, 0x02000000u);
  MicroSecondDelay (800);
  MmioWrite32 (U2PHY_DTM1, 0x00003E2Eu);
  MicroSecondDelay (800);
}

EFI_STATUS
EFIAPI
Mt6785XhciEntry (
  IN EFI_HANDLE        ImageHandle,
  IN EFI_SYSTEM_TABLE  *SystemTable
  )
{
  EFI_STATUS     Status;
  EFI_HANDLE     Handle = NULL;
  UINT8          DevInfo;
  UINT8          CcStatus;
  UINT8          PwrStatus;
  CONST CHAR16   *VbusState;
  UINT32         Cap;
  UINT32         NumU3;
  UINT32         NumU2;
  UINT32         I;
  UINT32         Val;
  UINT32         NeedSts1;
  UINT32         Sts1 = 0;
  UINT32         Sts2 = 0;
  UINT32         Ck8Before;
  UINT32         Ck8After;
  UINT32         U2Ctl = 0;
  BOOLEAN        ClkOk = FALSE;
  UINT32         Hcs1;
  CHAR16         Msg[220];

  (VOID)ImageHandle;
  (VOID)SystemTable;

  Status = MapMmioRegion (I2C5_BASE, 0x1000ULL);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = MapMmioRegion (SSUSB_BASE, SSUSB_MMIO_SIZE);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  Status = MapMmioRegion (U2PHY_MMIO_BASE, U2PHY_MMIO_SIZE);
  if (EFI_ERROR (Status)) {
    return Status;
  }
  // Invert SSUSB xHCI SPI 97 (LEVEL_LOW) -> ActiveHigh for GIC-500 / Windows USBXHCI.SYS.
  if (!EFI_ERROR (MapMmioRegion (MT6785_INTPOL_PAGE_BASE, 0x1000ULL))) {
    MmioOr32 (MT6785_INTPOL_XHCI_REG, MT6785_INTPOL_XHCI_BIT | MT6785_INTPOL_UFS_BIT);
  }

  // Un-gate TOPCKGEN CK_CFG_8 USB/xHCI top-level muxes before touching SSUSB/xHCI.
  Ck8Before = MmioRead32 (TOP_CK_CFG_8);
  MmioWrite32 (TOP_CK_CFG_8_CLR, CK8_USB_TOP_PDN | CK8_XHCI_TOP_PDN);
  MmioWrite32 (TOP_CK_CFG_UPDATE1, CK_UPD1_USB_TOP | CK_UPD1_XHCI_TOP);
  MicroSecondDelay (50);
  Ck8After = MmioRead32 (TOP_CK_CFG_8);

  // Enable INFRACFG_AO clock gates for I2C5, AP_DMA, USB, and xHCI.
  MmioWrite32 (INFRA_CG0_CLR, INFRA_I2C0_BIT);
  MmioWrite32 (INFRA_CG1_CLR, INFRA_APDMA_BIT);
  MmioWrite32 (
    INFRA_CG2_CLR,
    INFRA_USB_BIT | INFRA_I2C5_BIT | INFRA_I2C5_ARB_BIT | INFRA_I2C5_IMM_BIT | INFRA_SSUSB_XHCI_BIT
    );
  MicroSecondDelay (200);

  EnableMt6360OtgVbus (&DevInfo, &CcStatus, &PwrStatus, &VbusState);
  ConfigureU2PhyHost ();

  // Reset entire SSUSB IP (device + host), then power down device and enable xHCI host.
  MmioWrite32 (U3D_SSUSB_IP_PW_CTRL0, MmioRead32 (U3D_SSUSB_IP_PW_CTRL0) | SSUSB_IP_SW_RST);
  MicroSecondDelay (100);
  MmioWrite32 (U3D_SSUSB_IP_PW_CTRL0, MmioRead32 (U3D_SSUSB_IP_PW_CTRL0) & ~SSUSB_IP_SW_RST);
  MicroSecondDelay (100);

  MmioWrite32 (U3D_SSUSB_IP_PW_CTRL2, MmioRead32 (U3D_SSUSB_IP_PW_CTRL2) | SSUSB_IP_DEV_PDN);
  MmioWrite32 (U3D_SSUSB_IP_PW_CTRL1, MmioRead32 (U3D_SSUSB_IP_PW_CTRL1) & ~SSUSB_IP_HOST_PDN);

  Cap   = MmioRead32 (U3D_SSUSB_IP_XHCI_CAP);
  NumU3 = Cap & 0xFFu;
  NumU2 = (Cap >> 8) & 0xFFu;
  if (NumU3 > 4u) {
    NumU3 = 0u;
  }
  if (NumU2 > 4u) {
    NumU2 = 1u;
  }

  for (I = 0; I < NumU3; I++) {
    Val = MmioRead32 (U3D_SSUSB_U3_CTRL (I));
    Val &= ~(SSUSB_PORT_PDN | SSUSB_PORT_DIS);
    Val |= SSUSB_PORT_HOST_SEL;
    MmioWrite32 (U3D_SSUSB_U3_CTRL (I), Val);
  }
  for (I = 0; I < NumU2; I++) {
    Val = MmioRead32 (U3D_SSUSB_U2_CTRL (I));
    Val &= ~(SSUSB_PORT_PDN | SSUSB_PORT_DIS | SSUSB_U2_PORT_OTG_SEL | SSUSB_U2_PORT_OTG_MAC_AUTO | SSUSB_U2_PORT_VBUSV_SEL);
    Val |= (SSUSB_PORT_HOST_SEL | SSUSB_U2_PORT_U2_CG_EN | SSUSB_U2_PORT_PLL_STABLE);
    MmioWrite32 (U3D_SSUSB_U2_CTRL (I), Val);
  }
  U2Ctl = MmioRead32 (U3D_SSUSB_U2_CTRL (0));

  // Android PW_STS1 = 0x01003F0F: requires SYS60_RST_B_STS (BIT9) + U2_MAC_RST_B_STS (BIT24).
  NeedSts1 = SSUSB_XHCI_RST_B_STS | SSUSB_SYS125_RST_B_STS | SSUSB_SYS60_RST_B_STS | SSUSB_U2_MAC_RST_B_STS | BIT8 | BIT0;
  if (NumU3 > 0u) {
    NeedSts1 |= SSUSB_U3_MAC_RST_B_STS;
  }
  for (I = 0; I < 500u; I++) {
    Sts1 = MmioRead32 (U3D_SSUSB_IP_PW_STS1);
    Sts2 = MmioRead32 (U3D_SSUSB_IP_PW_STS2);
    if (((Sts1 & NeedSts1) == NeedSts1) && ((Sts2 & SSUSB_U2_MAC_SYS_RST_B_STS) != 0u)) {
      ClkOk = TRUE;
      break;
    }
    MicroSecondDelay (100);
  }

  // Allow newly powered USB hubs, keyboards, mice, and flash drives to stabilize before XhciDxe probes ports.
  if (StrCmp (VbusState, L"ON") == 0) {
    MicroSecondDelay (300000);
  }

  Hcs1 = MmioRead32 (SSUSB_BASE + 0x04u);

  // Also log U2PHY[0x6c]/ACR6/U2_CTRL/IPPC[0x10] so we verify exact match to live Android (0x1003F0F / 0x3E2E / 0x80000472 / 0x4C)
  UnicodeSPrint (
    Msg,
    sizeof (Msg),
    L"MT=%02x CC=%02x PW=%02x V=%s CK=%x->%x U=%u/%u C=%d S=%x/%x U2=%x H=%x",
    DevInfo,
    CcStatus,
    PwrStatus,
    VbusState,
    Ck8Before,
    Ck8After,
    NumU2,
    NumU3,
    ClkOk ? 1 : 0,
    Sts1,
    Sts2,
    U2Ctl,
    Hcs1
    );
  DEBUG ((DEBUG_ERROR, "RMX2001 USB: %s\n", Msg));
  gRT->SetVariable (
         L"RmX2001UsbStatus",
         &gEfiGlobalVariableGuid,
         EFI_VARIABLE_BOOTSERVICE_ACCESS,
         StrSize (Msg),
         Msg
         );

  return gBS->InstallMultipleProtocolInterfaces (
                &Handle,
                &gEdkiiNonDiscoverableDeviceProtocolGuid,
                &mXhciDevice,
                &gEfiDevicePathProtocolGuid,
                &mXhciDevicePath,
                NULL
                );
}

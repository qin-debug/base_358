#include "rtl8211.h"
#include "Eth_43_GMAC.h"

#include "Gmac_Ip_Types.h"
#include "Gmac_Ip_Cfg.h"
/* 声明生成的 GMAC 配置数组 */
GMAC_CONFIG_EXT
volatile uint16 rtl8211_id1[32];
volatile uint16 rtl8211_id2[32];
volatile Std_ReturnType rtl8211_status1[32];
volatile Std_ReturnType rtl8211_status2[32];


#define RTL8211_CTRL_IDX  0U
#define RTL8211_PHY_ADDR  1U

volatile Std_ReturnType rtl8211_config_status = E_NOT_OK;

void Rtl8211_Scan(void)
{
    for (uint8 addr = 0U; addr < 32U; addr++)
    {
        uint16 id1 = 0xFFFFU;
        uint16 id2 = 0xFFFFU;

        rtl8211_status1[addr] =
            Eth_43_GMAC_ReadMii(0U, addr, 2U, &id1);

        rtl8211_status2[addr] =
            Eth_43_GMAC_ReadMii(0U, addr, 3U, &id2);

        rtl8211_id1[addr] = id1;
        rtl8211_id2[addr] = id2;
    }
}
Std_ReturnType Rtl8211_ConfigureFromMac(void)
{
    const Gmac_Ip_ConfigType *mac_config =
        Gmac_aCtrlConfigPB_VS_0[RTL8211_CTRL_IDX].Gmac_pCtrlConfig;

    uint16 advertise;
    uint16 gigabit_control;
    uint16 basic_control;

    /* 当前先支持百兆全双工 */
    if ((mac_config->Speed != GMAC_SPEED_100M) ||
        (mac_config->Duplex != GMAC_FULL_DUPLEX))
    {
        return E_NOT_OK;
    }

    /* 先切换到标准寄存器页 */
    if (Eth_43_GMAC_WriteMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            31U, 0U) != E_OK)
    {
        return E_NOT_OK;
    }

    /* 读取10/100M通告能力 */
    if (Eth_43_GMAC_ReadMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            4U, &advertise) != E_OK)
    {
        return E_NOT_OK;
    }

    /* 清除bits[9:5]，再设置bit8，仅通告100M全双工 */
    advertise = (uint16)((advertise & 0xFC1FU) | 0x0100U);

    if (Eth_43_GMAC_WriteMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            4U, advertise) != E_OK)
    {
        return E_NOT_OK;
    }

    /* 读取千兆通告配置 */
    if (Eth_43_GMAC_ReadMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            9U, &gigabit_control) != E_OK)
    {
        return E_NOT_OK;
    }

    /* 清除bit9，取消千兆全双工通告 */
    gigabit_control = (uint16)(gigabit_control & 0xFDFFU);

    if (Eth_43_GMAC_WriteMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            9U, gigabit_control) != E_OK)
    {
        return E_NOT_OK;
    }

    /* 读取基本控制寄存器 */
    if (Eth_43_GMAC_ReadMii(
            RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
            0U, &basic_control) != E_OK)
    {
        return E_NOT_OK;
    }

    /* bit12启用自动协商，bit9重新启动协商 */
    basic_control = (uint16)(basic_control | 0x1200U);

    return Eth_43_GMAC_WriteMii(
        RTL8211_CTRL_IDX, RTL8211_PHY_ADDR,
        0U, basic_control);
}

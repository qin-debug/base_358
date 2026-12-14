#ifndef RTL8211_H
#define RTL8211_H

#include "Std_Types.h"

/* 调试时查看各个 PHY 地址的读取结果 */
extern volatile uint16 rtl8211_id1[32];
extern volatile uint16 rtl8211_id2[32];
extern volatile Std_ReturnType rtl8211_status1[32];
extern volatile Std_ReturnType rtl8211_status2[32];

Std_ReturnType Rtl8211_ConfigureFromMac(void);

extern volatile Std_ReturnType rtl8211_config_status;

void Rtl8211_Scan(void);
void Rtl8211_ReadLinkStatus(void);

#endif

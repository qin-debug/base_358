#ifndef AUV_CAN_H
#define AUV_CAN_H

#include "ComStack_Types.h"

void AuvCan_RxIndication(PduIdType rx_pdu_id,
                         const PduInfoType *pdu_info);

Std_ReturnType AuvCan_Init(void);

Std_ReturnType AuvCan_QuerySpeed(uint8 device_id);

/* data 由调用者提供，容量至少为8字节 */
Std_ReturnType AuvCan_ReadFrame(uint8 device_id,
                                uint8 *data,
                                uint8 *length);

/* control_percent：控制百分比，范围 -100～100 */
Std_ReturnType AuvCan_SetControl(uint8 device_id,
                                sint32 control_percent);

#endif

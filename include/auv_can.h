#ifndef AUV_CAN_H
#define AUV_CAN_H

#include "ComStack_Types.h"

void AuvCan_RxIndication(PduIdType rx_pdu_id,
                         const PduInfoType *pdu_info);

Std_ReturnType AuvCan_Init(void);

Std_ReturnType AuvCan_QuerySpeed(uint8 device_id);


#endif

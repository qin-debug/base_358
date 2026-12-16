#ifndef AUV_UDP_H
#define AUV_UDP_H

#include "lwip/err.h"
#include "lwip/arch.h"

err_t AuvUdp_Init(void);


err_t AuvUdp_ReportCan(u8_t device_id,
                      const u8_t *data,
                      u8_t length);

#endif

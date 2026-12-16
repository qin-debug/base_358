#include "thruster.h"
#include "auv_can.h"
#include "auv_udp.h"

#define THRUSTER_COUNT  2U



/* 各设备最近一次 UDP 上报的结果 */
static volatile err_t thruster_report_status[THRUSTER_COUNT];

/* 各设备成功提交 UDP 发送的次数 */
static volatile uint32 thruster_report_count[THRUSTER_COUNT] = {0};
Std_ReturnType Thruster_ParseSpeed(const uint8 *data,
                                   uint8 length,
                                   sint32 *speed_rpm)
{
	if ((data == NULL_PTR) || (speed_rpm == NULL_PTR))
	{
		return E_NOT_OK;
	}

	if (length != 8U)
	{
		return E_NOT_OK;
	}
	/* QV 命令、保留字节为 0、数据类型为 32 位整数 */
	if ((data[0] != 0x51U) ||
		(data[1] != 0x56U) ||
		(data[2] != 0x00U) ||
		(data[3] != 0x00U))
	{
		return E_NOT_OK;
	}
	/* 按高字节在前的顺序，拼成 32 位数 */
	uint32 raw = ((uint32)data[4] << 24U) |
				 ((uint32)data[5] << 16U) |
				 ((uint32)data[6] << 8U)  |
				 (uint32)data[7];
	if (raw <= 0x7FFFFFFFU)
	{
		*speed_rpm = (sint32)raw;
	}
	else
	{
		/* 将负数的二进制补码转换成有符号值 */
		*speed_rpm = -(sint32)(0xFFFFFFFFU - raw) - 1;
	}

	return E_OK;

}
//主循环取出新的 CAN 帧，解析成实际转速，并保存下来
void Thruster_Process(void)
{
    uint8 frame[8];
    uint8 length;

    for (uint8 device_id = 1U;
         device_id <= THRUSTER_COUNT;
         device_id++)
    {
        /* 取出该设备尚未处理的新 CAN 数据 */
        if (AuvCan_ReadFrame(device_id, frame, &length) != E_OK)
        {
            continue;
        }

        uint8 index = device_id - 1U;

        /* 不换算数值，直接上传原始 CAN 字节 */
        err_t status = AuvUdp_ReportCan(
            device_id, frame, length);

        thruster_report_status[index] = status;

        if (status == ERR_OK)
        {
            thruster_report_count[index]++;
        }
    }
}

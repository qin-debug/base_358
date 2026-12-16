#include "auv_can.h"
#include "Can_43_FLEXCAN.h"
#include "CanIf.h"

#define AUV_CAN_DEVICE_COUNT  2U
#define AUV_CAN_DATA_SIZE     8U
#define AUV_CAN_CONTROLLER_ID  0U

#define AUV_CAN_TX_PDU_A  0U
#define AUV_CAN_TX_PDU_B  1U

static volatile uint32 auv_can_rx_count[AUV_CAN_DEVICE_COUNT];
static volatile uint8 auv_can_rx_length[AUV_CAN_DEVICE_COUNT];
static volatile uint8 auv_can_rx_data[AUV_CAN_DEVICE_COUNT][AUV_CAN_DATA_SIZE];
/* 记录主循环已经读取到哪一帧 */
static uint32 auv_can_read_count[AUV_CAN_DEVICE_COUNT];

void AuvCan_RxIndication(PduIdType rx_pdu_id,
                         const PduInfoType *pdu_info)
{
	if ((rx_pdu_id >= AUV_CAN_DEVICE_COUNT) ||
	        (pdu_info == NULL_PTR))
	{
		return;
	}

	if ((pdu_info->SduDataPtr == NULL_PTR) ||
	        (pdu_info->SduLength > AUV_CAN_DATA_SIZE))
	{
		return;
	}
    /* 清空这台设备上一帧的数据 */
    for (uint8 i = 0U; i < AUV_CAN_DATA_SIZE; i++)
    {
        auv_can_rx_data[rx_pdu_id][i] = 0U;
    }

    /* 按本次实际长度复制数据 */
    for (uint8 i = 0U; i < pdu_info->SduLength; i++)
    {
        auv_can_rx_data[rx_pdu_id][i] = pdu_info->SduDataPtr[i];
    }

    auv_can_rx_length[rx_pdu_id] = (uint8)pdu_info->SduLength;
    auv_can_rx_count[rx_pdu_id]++;

}

Std_ReturnType AuvCan_Init(void)
{
    /* 让 CanIf 使用当前工程生成的接收、发送配置 */
    CanIf_Init(NULL_PTR);

    /* 初始化 CAN 驱动及其控制器 */
    Can_43_FLEXCAN_Init(&Can_43_FLEXCAN_Config_VS_0);

    /* 从初始化后的停止状态，切换到启动状态 */
    return Can_43_FLEXCAN_SetControllerMode(
        AUV_CAN_CONTROLLER_ID, CAN_CS_STARTED);
}

Std_ReturnType AuvCan_QuerySpeed(uint8 device_id)
{
    PduIdType tx_pdu_id;
    uint8 query_data[4] = {0x51U, 0x56U, 0x00U, 0x00U};

    if (device_id == 1U)
    {
        tx_pdu_id = AUV_CAN_TX_PDU_A;
    }
    else if (device_id == 2U)
    {
        tx_pdu_id = AUV_CAN_TX_PDU_B;
    }
    else
    {
        return E_NOT_OK;
    }

    PduInfoType pdu_info = {0};
    pdu_info.SduDataPtr = query_data;
    pdu_info.SduLength = sizeof(query_data);

    return CanIf_Transmit(tx_pdu_id, &pdu_info);
}

Std_ReturnType AuvCan_ReadFrame(uint8 device_id,
                                uint8 *data,
                                uint8 *length)
{
    if ((device_id < 1U) ||
        (device_id > AUV_CAN_DEVICE_COUNT) ||
        (data == NULL_PTR) ||
        (length == NULL_PTR))
    {
        return E_NOT_OK;
    }

    uint8 index = device_id - 1U;
    //判断有没有新的一帧
    uint32 count = auv_can_rx_count[index];

    if (count == auv_can_read_count[index])
    {
        return E_NOT_OK;
    }
    //复制这帧的有效字节
    uint8 received_length = auv_can_rx_length[index];

    for (uint8 i = 0U; i < received_length; i++)
    {
        data[i] = auv_can_rx_data[index][i];
    }

    /* 复制期间若又收到新帧，留给下次重新读取 */
    if (count != auv_can_rx_count[index])
    {
        return E_NOT_OK;
    }

    *length = received_length;
    auv_can_read_count[index] = count;

    return E_OK;
}

Std_ReturnType AuvCan_SetControl(uint8 device_id,
                                sint32 control_percent)
{
    PduIdType tx_pdu_id;

    /* 检查控制百分比 */
    if ((control_percent < -100) || (control_percent > 100))
    {
        return E_NOT_OK;
    }

    /* 根据设备编号选择对应的发送 PDU */
    if (device_id == 1U)
    {
        tx_pdu_id = AUV_CAN_TX_PDU_A;
    }
    else if (device_id == 2U)
    {
        tx_pdu_id = AUV_CAN_TX_PDU_B;
    }
    else
    {
        return E_NOT_OK;
    }

    /*
     * 将有符号数转换为无符号表示后拆字节。
     * 例如 -5 转换后为 0xFFFFFFFB。
     */
    uint32 raw = (uint32)control_percent;

    uint8 control_data[8] = {
        0x54U, 0x43U, 0x00U, 0x00U,
        (uint8)(raw >> 24U),
        (uint8)(raw >> 16U),
        (uint8)(raw >> 8U),
        (uint8)raw
    };

    PduInfoType pdu_info = {0};

    pdu_info.SduDataPtr = control_data;
    pdu_info.SduLength = sizeof(control_data);

    return CanIf_Transmit(tx_pdu_id, &pdu_info);
}








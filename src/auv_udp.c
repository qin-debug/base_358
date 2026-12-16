#include "auv_udp.h"
#include "lwip/udp.h"
#include "protocol.h"
#include "auv_can.h"

static volatile Std_ReturnType auv_udp_can_query_status = E_NOT_OK;
static volatile u32_t auv_udp_rx_count = 0U;
#define AUV_HEADER_SIZE  7U
#define AUV_RX_BUFFER_SIZE  2048U


static volatile u16_t auv_udp_last_length = 0U;
static volatile u16_t auv_udp_saved_length = 0U;
static u8_t auv_udp_last_data[AUV_RX_BUFFER_SIZE];

static volatile u32_t auv_udp_request_count = 0U;
static volatile err_t auv_udp_ack_status = ERR_INPROGRESS;
static volatile err_t auv_udp_pc_ack_status = ERR_INPROGRESS;

static volatile u8_t auv_udp_last_device_id = 0U;
static volatile u8_t auv_udp_last_command = 0U;
/* 最近一次 TC 控制请求提交给 CAN 的结果 */
static volatile Std_ReturnType auv_udp_can_control_status = E_NOT_OK;

/* 保存本模块的 UDP 接口，供后续发送 CAN 反馈使用 */
static struct udp_pcb *auv_udp_pcb = NULL;
/* 实际执行 TC 发送调用的次数 */
static volatile u32_t auv_udp_control_count = 0U;

/* 电脑接收反馈的地址，按当前实际有线 IP 设置 */
#define AUV_PC_IP_A  192U
#define AUV_PC_IP_B  168U
#define AUV_PC_IP_C  31U
#define AUV_PC_IP_D  131U
#define AUV_PC_PORT  8899U

err_t AuvUdp_ReportCan(u8_t device_id,
                      const u8_t *data,
                      u8_t length)
{
    /* UDP 接口尚未初始化成功 */
    if (auv_udp_pcb == NULL)
    {
        return ERR_CONN;
    }

    /* 当前只支持两台设备、经典 CAN 的 1～8 字节数据 */
    if ((device_id < 1U) ||
        (device_id > 2U) ||
        (data == NULL) ||
        (length == 0U) ||
        (length > 8U))
    {
        return ERR_ARG;
    }
    /* 7 字节应用协议固定字段 + 最多 8 字节 CAN 数据 */
    uint8_t frame[AUV_FRAME_FIXED_SIZE + 8U];
    auv_message_t message = {
            .msg_type    = AUV_MSG_REPORT,
            .device_type = AUV_DEVICE_THRUSTER,
            .device_id   = device_id,
            .command     = AUV_THRUSTER_CAN_RAW,
            .data_len    = length,
            .data        = data
    };


    int frame_length = auv_protocol_pack(
        &message, frame, sizeof(frame));

    if (frame_length < 0)
    {
        return ERR_VAL;
    }
    struct pbuf *packet = pbuf_alloc(
           PBUF_TRANSPORT, (u16_t)frame_length, PBUF_RAM);

    if (packet == NULL)
    {
	   return ERR_MEM;
    }

    err_t status = pbuf_take(
	   packet, frame, (u16_t)frame_length);

    if (status == ERR_OK)
    {
	   ip_addr_t pc_ip;

	   IP_ADDR4(&pc_ip,
				AUV_PC_IP_A, AUV_PC_IP_B,
				AUV_PC_IP_C, AUV_PC_IP_D);

	   status = udp_sendto(
		   auv_udp_pcb, packet, &pc_ip, AUV_PC_PORT);
    }

    pbuf_free(packet);

    return status;

}

static err_t AuvUdp_SendAck(struct udp_pcb *pcb,
                            const ip_addr_t *peer_ip,
                            u16_t peer_port,
                            const auv_message_t *request)
{
	uint8_t result_code = AUV_RESULT_OK;
	uint8_t frame[AUV_FRAME_FIXED_SIZE + 1U];

	auv_message_t response = {
	    .msg_type    = AUV_MSG_RESPONSE,
	    .device_type = request->device_type,
	    .device_id   = request->device_id,
	    .command     = request->command,
	    .data_len    = 1U,
	    .data        = &result_code
	};
	int frame_len = auv_protocol_pack(&response, frame, sizeof(frame));
	if (frame_len < 0)
	{
	    return ERR_VAL;
	}
	struct pbuf *reply = pbuf_alloc(PBUF_TRANSPORT, (u16_t)frame_len, PBUF_RAM);
	if (reply == NULL)
	{
	    return ERR_MEM;
	}
	err_t status = pbuf_take(reply, frame, (u16_t)frame_len);
	if (status == ERR_OK)
	{
	    status = udp_sendto(pcb, reply, peer_ip, peer_port);
	}
	pbuf_free(reply);
	return status;

}

static void AuvUdp_Receive(void *arg, struct udp_pcb *pcb,
                           struct pbuf *packet, const ip_addr_t *sender_ip,
                           u16_t sender_port)
{
    u16_t copy_length = packet->tot_len;
    ip_addr_t peer_ip = *sender_ip;

    (void)arg;
    /* 记录整个 UDP 数据报的长度 */
    auv_udp_last_length = packet->tot_len;

    if (copy_length > sizeof(auv_udp_last_data))
	{
		copy_length = sizeof(auv_udp_last_data);
	}

	auv_udp_saved_length = pbuf_copy_partial(
		packet, auv_udp_last_data, copy_length, 0U);
    pbuf_free(packet);

    auv_udp_rx_count++;

    /* 缓冲区最多保存 2048 字节，只解析完整保存的数据报 */
   if (auv_udp_saved_length != auv_udp_last_length)
   {
	   return;
   }

   auv_message_t request = {0};

   if (auv_protocol_parse(auv_udp_last_data,
                          auv_udp_saved_length,
                          &request) != 0)
   {
       return;
   }
   if (request.msg_type != AUV_MSG_REQUEST)
   {
       return;
   }
   if ((request.device_type == AUV_DEVICE_THRUSTER) &&
       (request.command == AUV_THRUSTER_GET_SPEED) &&
       (request.data_len == 0U))
   {
       auv_udp_can_query_status = AuvCan_QuerySpeed(request.device_id);
   }
   /* TC 控制请求：DATA 为高字节在前的 32 位有符号整数 */
   if ((request.device_type == AUV_DEVICE_THRUSTER) &&
       (request.command == AUV_THRUSTER_SET_CONTROL) &&
       (request.data_len == 4U))
   {
       uint32 raw = ((uint32)request.data[0] << 24U) |
                    ((uint32)request.data[1] << 16U) |
                    ((uint32)request.data[2] << 8U)  |
                    (uint32)request.data[3];

       sint32 control_percent;

       if (raw <= 0x7FFFFFFFU)
       {
           control_percent = (sint32)raw;
       }
       else
       {
           control_percent = -(sint32)(0xFFFFFFFFU - raw) - 1;
       }

       auv_udp_can_control_status =
           AuvCan_SetControl(request.device_id, control_percent);
   }
   auv_udp_control_count++;
   auv_udp_last_device_id = request.device_id;
   auv_udp_last_command = request.command;
   auv_udp_request_count++;

   auv_udp_ack_status = AuvUdp_SendAck(pcb, &peer_ip, sender_port, &request);

   ip_addr_t pc_ip;
   IP_ADDR4(&pc_ip,
            AUV_PC_IP_A, AUV_PC_IP_B,
            AUV_PC_IP_C, AUV_PC_IP_D);

   auv_udp_pc_ack_status = AuvUdp_SendAck(
       pcb, &pc_ip, AUV_PC_PORT, &request);
}

err_t AuvUdp_Init(void)
{
    struct udp_pcb *pcb = udp_new();

    if (pcb == NULL)
    {
        return ERR_MEM;
    }

    /* 下一步在这里绑定本地端口 8088 */
    err_t result = udp_bind(pcb, IP_ADDR_ANY, 8088U);
    if (result != ERR_OK)
        {
            udp_remove(pcb);
            return result;
        }


    udp_recv(pcb, AuvUdp_Receive, NULL);
    /* 初始化成功，保存接口供后续发送使用 */
    auv_udp_pcb = pcb;

    return ERR_OK;
}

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
   auv_udp_last_device_id = request.device_id;
   auv_udp_last_command = request.command;
   auv_udp_request_count++;

   auv_udp_ack_status = AuvUdp_SendAck(pcb, &peer_ip, sender_port, &request);

   ip_addr_t pc_ip;
   IP_ADDR4(&pc_ip, 192, 168, 31, 132);
   auv_udp_pc_ack_status = AuvUdp_SendAck(pcb, &pc_ip, 8899U, &request);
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

    return ERR_OK;
}

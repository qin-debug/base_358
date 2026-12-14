#include "protocol.h"
#include <string.h>  /* 提供 memcpy() */

int auv_protocol_pack(const auv_message_t *msg, uint8_t *buffer, size_t capacity)
{
     /* 1. 必须提供消息和输出缓冲区 */
    if (msg == NULL || buffer == NULL) {
        return -1;
    }
    /* 2. 有参数时，必须提供参数数据 */
    if (msg->data_len > 0 && msg->data == NULL) {
        return -1;
    }
    /* 3. 计算整条报文需要的空间 */
    size_t frame_len = AUV_FRAME_FIXED_SIZE + (size_t)msg->data_len;
    /* 4. 检查输出缓冲区是否放得下 */
    if (capacity < frame_len) {
        return -1;
    }
    /* 按协议顺序填写固定字段 */
    buffer[0] = AUV_FRAME_HEADER;
    buffer[1] = msg->msg_type;
    buffer[2] = msg->device_type;
    buffer[3] = msg->device_id;
    buffer[4] = msg->command;
    /* 两字节长度：高字节在前，低字节在后 */
    buffer[5] = (uint8_t)(msg->data_len >> 8);
    buffer[6] = (uint8_t)(msg->data_len & 0xFF);
    /* 将参数数据复制到固定字段后面 */
    if (msg->data_len > 0) {
        memcpy(&buffer[AUV_FRAME_FIXED_SIZE], msg->data, msg->data_len);
    }
    /* 返回组包后的总字节数 */
    return (int)frame_len;
}
int auv_protocol_parse(const uint8_t *buffer, size_t length, auv_message_t *msg)
{
    /* 1. 输入数组和输出结构体必须存在 */
    if (buffer == NULL || msg == NULL) {
        return -1;
    }
    /* 2. 至少要能放下固定字段 */
    if (length < AUV_FRAME_FIXED_SIZE) {
        return -1;
    }
     /* 3. 检查帧头 */
    if (buffer[0] != AUV_FRAME_HEADER) {
        return -1;
    }
     /* 4. 将两个长度字节合并为一个整数 */
    uint16_t data_len = (uint16_t)(
        ((uint16_t)buffer[5] << 8) | buffer[6]
    );
    /* 5. 实际收到的长度必须符合报文中的长度声明 */
    if (length != AUV_FRAME_FIXED_SIZE + (size_t)data_len) {
        return -1;
    }
    /* 读取固定字段 */
    msg->msg_type = buffer[1];
    msg->device_type = buffer[2];
    msg->device_id = buffer[3];
    msg->command = buffer[4];
    msg->data_len = data_len;

    /* 有 DATA 时，指向它在接收数组中的起始位置 */
    if (data_len > 0) {
        msg->data = &buffer[AUV_FRAME_FIXED_SIZE];
    } else {
        msg->data = NULL;
    }

    return 0;
}

#ifndef AUV_PROTOCOL_H
#define AUV_PROTOCOL_H
/* 协议帧格式 */
/* AA | 消息类型 | 设备类型 | 设备编号 | 命令 | 数据长度 | DATA */

#include <stdint.h>//提供明确位数的整数类型;表示协议规定的两字节数据长度
#include <stddef.h>//提供 size_t 类型;表示程序中缓冲区的大小

/* 协议帧头，固定为十六进制 AA */
#define AUV_FRAME_HEADER 0xAA
/* 消息类型 */
#define AUV_MSG_REQUEST 0x01 /* 请求 */
#define AUV_MSG_RESPONSE 0x02 /* 响应 */
#define AUV_MSG_REPORT 0x03 /* 上报 */
/* 设备类型 */
#define AUV_DEVICE_THRUSTER 0x01  /* 推进器 */
/* 推进器命令 */
#define AUV_THRUSTER_SET_SPEED 0x01  /* 设置转速 */
#define AUV_THRUSTER_GET_SPEED 0x02  /* 查询转速 */
#define AUV_THRUSTER_STOP      0x03  /* 停止 */

/* 应答结果码 */
#define AUV_RESULT_OK              0x00  /* 成功 */
#define AUV_RESULT_UNSUPPORTED_CMD 0x01  /* 不支持的命令 */
#define AUV_RESULT_INVALID_PARAM   0x02  /* 参数错误 */
#define AUV_RESULT_CAN_SEND_FAILED 0x03  /* CAN 发送失败 */
#define AUV_RESULT_DEVICE_TIMEOUT  0x04  /* 等待设备反馈超时 */

/* 固定字段长度，不包含 DATA，单位：字节 */
#define AUV_FRAME_FIXED_SIZE 7

/* 原始 CAN 数据上报，自定义应用协议命令 */
#define AUV_THRUSTER_CAN_RAW  0x80U

/* 设置 TC 控制百分比 */
#define AUV_THRUSTER_SET_CONTROL  0x04U

/* 一条协议消息在程序中的表示 */
typedef struct {
    uint8_t msg_type;       /* 消息类型 */
    uint8_t device_type;    /* 设备类型 */
    uint8_t device_id;      /* 设备编号 */
    uint8_t command;        /* 命令 */
    uint16_t data_len;      /* DATA 的长度，单位：字节 */
    const uint8_t *data;    /* 指向 DATA 的第一个字节 */
}auv_message_t;
/*
 * 组包：
 * 成功返回报文字节数，失败返回 -1。
 */
//pack 通过 msg 读取消息字段，按协议顺序写入 buffer 指向的数组
int auv_protocol_pack(const auv_message_t *msg, uint8_t *buffer, size_t capacity);
/*
 * 解析：
 * 成功返回 0，失败返回 -1。
 * msg->data 指向 buffer 中的 DATA，不复制数据。
 */
//通过 buffer 读取收到的报文字节，解析后填写到 msg 指向的结构体里
int auv_protocol_parse(const uint8_t *buffer, size_t length, auv_message_t *msg);

#endif // AUV_PROTOCOL_H

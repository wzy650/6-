/**
 * @file protocol.h
 * @brief 自定义通信协议定义 — C/S 架构核心
 *
 * 协议格式：定长包头 + 可变长包体
 *   ┌────────────────────────────────────────────┐
 *   │ 包头 (16 bytes)                            │
 *   │   - magic:     2 bytes  (0xAA55)           │
 *   │   - version:   1 byte   (协议版本号)        │
 *   │   - msg_type:  1 byte   (消息类型枚举)       │
 *   │   - body_len:  4 bytes  (包体长度，网络字节序)│
 *   │   - checksum:  4 bytes  (从version开始的校验和)│
 *   │   - reserved:  4 bytes  (保留)              │
 *   ├────────────────────────────────────────────┤
 *   │ 包体 (body_len bytes)                      │
 *   │   - 序列化后的具体消息数据                    │
 *   └────────────────────────────────────────────┘
 *
 * === 知识点 ===
 * 1. 网络字节序 (htons/htonl) — 大端 vs 小端
 * 2. 内存对齐与 #pragma pack
 * 3. 缓冲区指针操作：指针算术、memcpy 序列化
 * 4. 校验和计算
 * 5. 粘包/半包处理：基于包长的接收逻辑
 */

#ifndef PROTOCOL_H
#define PROTOCOL_H

#include <stdint.h>

/* ======================== 协议常量 ======================== */

#define PROTOCOL_MAGIC      0xAA55
#define PROTOCOL_VERSION    0x01

/** 包头长度（注意：受 pack 影响，实测以 sizeof 为准） */
#define HEADER_SIZE         16

/** 最大包体长度（64KB） */
#define MAX_BODY_SIZE       65536

/** 接收缓冲区大小 */
#define RECV_BUF_SIZE       (HEADER_SIZE + MAX_BODY_SIZE)

/* ======================== 消息类型枚举 ======================== */

typedef enum {
    /* ---- 系统类 ---- */
    MSG_HEARTBEAT       = 0x01,   /* 心跳 */
    MSG_HEARTBEAT_ACK   = 0x02,   /* 心跳应答 */

    /* ---- 命令类：Server → Client ---- */
    MSG_SET_SIGNAL      = 0x10,   /* 设置信号机显示 */
    MSG_SET_ROUTE       = 0x11,   /* 设置进路 */
    MSG_CANCEL_ROUTE    = 0x12,   /* 取消进路 */
    MSG_EMERGENCY_STOP  = 0x13,   /* 紧急停车 */

    /* ---- 状态类：Client → Server ---- */
    MSG_SIGNAL_STATUS   = 0x20,   /* 信号机状态上报 */
    MSG_SECTION_OCCUPY  = 0x21,   /* 区段占用上报 */
    MSG_ALARM           = 0x22,   /* 告警信息 */

    /* ---- 配置类 ---- */
    MSG_CONFIG_SYNC     = 0x30,   /* 配置同步请求 */
    MSG_CONFIG_SYNC_ACK = 0x31,   /* 配置同步应答 */
} MsgType;

/* ======================== 协议包头结构 ======================== */

/**
 * 使用 #pragma pack(1) 取消内存对齐优化，确保结构体在内存中
 * 紧密排列，与网络传输的字节流完全一致。
 *
 * === 知识点：内存对齐 ===
 * 默认情况下，编译器会在结构体成员间插入填充字节（padding）
 * 以满足对齐要求。对于网络协议，必须取消对齐。
 */
#pragma pack(1)
typedef struct {
    uint16_t magic;         /* 魔数 0xAA55 */
    uint8_t  version;       /* 协议版本 */
    uint8_t  msg_type;      /* 消息类型 */
    uint32_t body_len;      /* 包体长度（网络字节序） */
    uint32_t checksum;      /* 校验和 */
    uint32_t reserved;      /* 保留 */
} ProtocolHeader;
#pragma pack()

/* ======================== 协议操作 API ======================== */

/**
 * @brief 组装一个完整的数据包到缓冲区
 * @param buf      输出缓冲区（需 >= HEADER_SIZE + body_len）
 * @param msg_type 消息类型
 * @param body     包体数据指针
 * @param body_len 包体长度
 * @return 总包长度（HEADER_SIZE + body_len），失败返回 -1
 *
 * === 核心知识点：指针操作 ===
 * 用指针算术顺序写入缓冲区各个字段：
 *   buf[0..1]   = magic
 *   buf[2]      = version
 *   buf[3]      = msg_type
 *   buf[4..7]   = body_len (htonl)
 *   buf[8..11]  = checksum
 *   buf[12..15] = reserved
 *   buf[16..]   = body (memcpy)
 */
int protocol_pack(uint8_t* buf, uint8_t msg_type,
                  const uint8_t* body, uint32_t body_len);

/**
 * @brief 解析接收到的数据，提取一个完整包
 * @param data      接收缓冲区
 * @param data_len  接收到的数据长度
 * @param out_msg   输出：消息类型
 * @param out_body  输出：指向包体起始位置（在 data 内，不拷贝）
 * @param out_body_len 输出：包体长度
 * @return 消耗的字节数（用于粘包处理），0 表示数据不足，-1 协议错误
 *
 * === 核心知识点：粘包/半包 ===
 * TCP 是流式协议，没有消息边界。一次 recv 可能收到：
 *   - 半个包（返回 0，等下次 recv）
 *   - 一个完整包
 *   - 多个包（粘包）：返回值 < data_len，剩余数据在下轮处理
 *
 * out_body 直接指向 data 内的位置，不拷贝。
 * 这是零拷贝的典型手法。
 */
int protocol_parse(const uint8_t* data, int data_len,
                    uint8_t* out_msg,
                    const uint8_t** out_body, uint32_t* out_body_len);

/**
 * @brief 计算校验和（从 version 字段开始到包体末尾）
 */
uint32_t protocol_checksum(const uint8_t* data, int len);

/**
 * @brief 简单的信号机状态消息体构造
 */
typedef struct {
    int      signal_id;
    uint8_t  display;       /* SignalDisplay 枚举值 */
    uint32_t timestamp;     /* 时间戳 */
} SignalStatusMsg;

/**
 * @brief 序列化/反序列化辅助函数
 *
 * === 知识点：结构体与字节流的转换 ===
 * 网络传输必须把结构体"拍平"成字节流，
 * 接收端再还原。这是序列化的基本形式。
 */
int protocol_pack_signal_status(uint8_t* body_buf, const SignalStatusMsg* msg);
int protocol_unpack_signal_status(const uint8_t* body_buf, SignalStatusMsg* msg);

#endif /* PROTOCOL_H */

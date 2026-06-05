/**
 * @file protocol.c
 * @brief 通信协议实现 — 指针算术 + 网络字节序 + 校验和
 */

#include "protocol.h"
#include "logger.h"
#include "platform.h"
#include <string.h>

int protocol_pack(uint8_t* buf, uint8_t msg_type,
                  const uint8_t* body, uint32_t body_len) {
    if (buf == NULL) return -1;
    if (body_len > MAX_BODY_SIZE) {
        LOG_ERROR("包体过大: %u > %u", body_len, MAX_BODY_SIZE);
        return -1;
    }

    /* === 知识点：指针算术顺序写入 === */
    /* 用一个可移动的指针逐一写入各字段 */

    uint8_t* p = buf;

    /* magic (2 bytes) */
    *(uint16_t*)p = htons(PROTOCOL_MAGIC);
    p += 2;

    /* version (1 byte) */
    *p = PROTOCOL_VERSION;
    p += 1;

    /* msg_type (1 byte) */
    *p = msg_type;
    p += 1;

    /* body_len (4 bytes) — 网络字节序 */
    *(uint32_t*)p = htonl(body_len);
    p += 4;

    /* checksum 暂时填0，算完再填 */
    *(uint32_t*)p = 0;
    p += 4;

    /* reserved (4 bytes) */
    *(uint32_t*)p = 0;
    p += 4;

    /* === 知识点：memcpy 拷贝包体 === */
    if (body != NULL && body_len > 0) {
        memcpy(p, body, body_len);
    }

    /* 计算校验和（从 version 到包体末尾） */
    uint32_t cksum = protocol_checksum(buf + 2,  /* 跳过 magic */
                                       1 + 1 + 4 + 4 + 4 + body_len);
    /* 回填 checksum */
    *(uint32_t*)(buf + 8) = htonl(cksum);

    return HEADER_SIZE + (int)body_len;
}

int protocol_parse(const uint8_t* data, int data_len,
                    uint8_t* out_msg,
                    const uint8_t** out_body, uint32_t* out_body_len) {
    if (data == NULL || out_msg == NULL ||
        out_body == NULL || out_body_len == NULL) return -1;

    /* 数据太少，连包头都不够 */
    if (data_len < HEADER_SIZE) return 0;

    /* 读取包头字段 */
    const uint8_t* p = data;

    uint16_t magic = ntohs(*(const uint16_t*)p);
    p += 2;

    if (magic != PROTOCOL_MAGIC) {
        LOG_ERROR("协议魔数错误: 0x%04X (期望 0x%04X)", magic, PROTOCOL_MAGIC);
        return -1;
    }

    uint8_t version = *p++;
    (void)version;  /* 当前版本检查略 */

    *out_msg = *p++;
    uint32_t body_len = ntohl(*(const uint32_t*)p);
    p += 4;

    /* 校验和 */
    uint32_t checksum_recv = ntohl(*(const uint32_t*)p);
    p += 4;

    /* 跳过 reserved */
    p += 4;

    /* 检查 body_len 合法性 */
    if (body_len > MAX_BODY_SIZE) {
        LOG_ERROR("包体长度异常: %u", body_len);
        return -1;
    }

    /* 数据不够一个完整包 */
    if (data_len < HEADER_SIZE + (int)body_len) {
        LOG_DEBUG("数据不足: 已有 %d, 需要 %d", data_len, HEADER_SIZE + (int)body_len);
        return 0;
    }

    /* 校验校验和 */
    uint32_t cksum_calc = protocol_checksum(data + 2,
                                            1 + 1 + 4 + 4 + 4 + body_len);
    if (cksum_calc != checksum_recv) {
        LOG_ERROR("校验和错误: 收到 0x%08X, 计算 0x%08X",
                  checksum_recv, cksum_calc);
        return -1;
    }

    /* === 知识点：零拷贝输出 === */
    /* out_body 指向 data 内的包体起始位置，不额外分配内存。
       调用者必须在 data 失效前使用 out_body 中的数据。 */
    *out_body = p;                /* p 此时跳过包头，指向包体 */
    *out_body_len = body_len;

    LOG_DEBUG("收到消息 type=0x%02X, body_len=%u", *out_msg, body_len);
    return HEADER_SIZE + (int)body_len;
}

/**
 * 校验和算法：简单累加和（实际产品会用 CRC32）
 * 从 version 字段开始（跳过 magic）
 */
uint32_t protocol_checksum(const uint8_t* data, int len) {
    uint32_t sum = 0;
    for (int i = 0; i < len; i++) {
        sum += data[i];
    }
    return sum;
}

/* ==================== 序列化辅助函数 ==================== */

int protocol_pack_signal_status(uint8_t* body_buf, const SignalStatusMsg* msg) {
    if (body_buf == NULL || msg == NULL) return -1;

    /* === 知识点：memcpy 序列化 === */
    /* 把结构体字段逐个拷贝到字节流中 */
    uint8_t* p = body_buf;

    /* signal_id (4 bytes) */
    memcpy(p, &msg->signal_id, sizeof(msg->signal_id));
    p += sizeof(msg->signal_id);

    /* display (1 byte) */
    *p = msg->display;
    p += 1;

    /* timestamp (4 bytes) */
    uint32_t ts_net = htonl(msg->timestamp);
    memcpy(p, &ts_net, sizeof(ts_net));
    p += sizeof(ts_net);

    return (int)(p - body_buf);
}

int protocol_unpack_signal_status(const uint8_t* body_buf, SignalStatusMsg* msg) {
    if (body_buf == NULL || msg == NULL) return -1;

    const uint8_t* p = body_buf;

    memcpy(&msg->signal_id, p, sizeof(msg->signal_id));
    p += sizeof(msg->signal_id);

    msg->display = *p;
    p += 1;

    uint32_t ts_net;
    memcpy(&ts_net, p, sizeof(ts_net));
    msg->timestamp = ntohl(ts_net);
    p += sizeof(ts_net);

    return (int)(p - body_buf);
}

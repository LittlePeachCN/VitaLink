#pragma once
#include <stdint.h>
#include <string.h>
// 16-byte base, 24-byte combined input, little-endian wire format. Only one command is outstanding.
enum
{
    VL_HELLO = 1,
    VL_PING = 2,
    VL_DOWN = 3,
    VL_BYE = 4,
    VL_DOWN_DIAG = 5,
    VL_KEYS = 6,
    VL_GAL = 12,
    VL_PAD = 13,
    VL_FIX = 14,
    VL_LEFT_SEEN = 2,
    VL_RIGHT_SEEN = 4,
    VL_TOUCH_READ = 8,
    VL_TOUCH_WRITTEN = 16,
    VL_TOUCH_MISSING = 32,
    VL_TOUCH_PHYSICAL = 64,
    VL_TOUCH_COPY = 128,
    VL_EXT = 7,
    VL_DOCK = 8,
    VL_SAMPLE = 9,
    VL_SAMPLE_CAP = 0x54,
    VL_DIRECT = 10,
    VL_AXIS_VALID = 1,
    VL_AXIS_WRITTEN = 2,
    VL_AXIS_FAILED = 4,
    VL_BETA2 = 15,
    VL_AWAKE = 1,
    VL_DARK = 2,
    VL_PS = 4,
    VL_PANEL_ERROR = 8,
    VL_POWER_ERROR = 16,
    VL_PS_ERROR = 32,
    VL_EXTERNAL_DARK = 64,
    VL_DOCK_TIMEOUT = 800,
    VL_LONG = 24,
    VL_ALLOWED = 0xf3f9,
    VL_LEASE = 110,
    VL_ACK = 128,
    VL_PATCH = 11,
    VL_API_ERROR = 1,
    VL_SEEN = 2,
    VL_UNSEEN = 3,
    VL_NO_SAMPLE = 4,
    VL_BYTES = 16,
    VL_TIMEOUT = 600
};
typedef struct
{
    uint8_t raw[VL_LONG];
} VLPacket;
typedef struct
{
    VLPacket candidate;
    unsigned used;
} VLParser;
typedef struct
{
    uint32_t session, seq, last;
} VLState;
static inline void vl_write(uint8_t *p, uint32_t n)
{
    for (unsigned i = 0; i < 4; i++)
        p[i] = (uint8_t)(n >> (8 * i));
}
static inline uint32_t vl_read(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint16_t vl_crc_n(const uint8_t *p, unsigned len)
{
    uint16_t c = 0xffff;
    for (unsigned i = 0; i < len; i++)
    {
        c ^= (uint16_t)(p[i] << 8);
        for (int j = 0; j < 8; j++)
            c = (uint16_t)((c << 1) ^ ((c & 0x8000) ? 0x1021 : 0));
    }
    return c;
}
#define VL_CENTER 0x80808080u
static inline uint16_t vl_crc(const uint8_t *p)
{
    return vl_crc_n(p, 14);
}
static inline int vl_axes_op(unsigned op)
{
    return op == VL_EXT || op == VL_DIRECT;
}
static inline unsigned vl_size(const VLPacket *v)
{
    return (vl_axes_op(v->raw[3]) || v->raw[3] == (VL_SAMPLE | VL_ACK)) ? VL_LONG : VL_BYTES;
}
static inline VLPacket vl_packet(uint8_t op, uint32_t session, uint32_t seq, uint8_t status)
{
    VLPacket v = {{'V', 'L', 1, op}};
    vl_write(v.raw + 4, session);
    vl_write(v.raw + 8, seq);
    v.raw[12] = status;
    uint16_t c = vl_crc(v.raw);
    v.raw[14] = (uint8_t)c;
    v.raw[15] = (uint8_t)(c >> 8);
    return v;
}
static inline VLPacket vl_keys(uint32_t session, uint32_t seq, uint16_t buttons)
{
    VLPacket packet = vl_packet(VL_KEYS, session, seq, (uint8_t)buttons);
    packet.raw[13] = (uint8_t)(buttons >> 8);
    uint16_t crc = vl_crc(packet.raw);
    packet.raw[14] = (uint8_t)crc;
    packet.raw[15] = (uint8_t)(crc >> 8);
    return packet;
}
// point is zero for release, otherwise 1 + (y << 11 | x).
static inline VLPacket vl_axes_packet(uint8_t op, uint32_t session, uint32_t seq, uint16_t mask, uint32_t axes,
                                      uint32_t point)
{
    VLPacket v = vl_keys(session, seq, mask);
    v.raw[3] = op;
    vl_write(v.raw + 14, axes);
    vl_write(v.raw + 18, point);
    uint16_t crc = vl_crc_n(v.raw, 22);
    v.raw[22] = (uint8_t)crc;
    v.raw[23] = (uint8_t)(crc >> 8);
    return v;
}
static inline VLPacket vl_ext(uint32_t session, uint32_t seq, uint16_t mask, uint32_t axes, uint32_t point)
{
    return vl_axes_packet(VL_EXT, session, seq, mask, axes, point);
}
// Only a client that saw the PING capability asks for this extended reply.
static inline VLPacket vl_sample_reply(uint32_t session, uint32_t seq, uint8_t flags, uint32_t commanded,
                                       uint32_t sampled)
{
    VLPacket v = vl_packet(VL_SAMPLE | VL_ACK, session, seq, flags);
    vl_write(v.raw + 14, commanded);
    vl_write(v.raw + 18, sampled);
    uint16_t crc = vl_crc_n(v.raw, 22);
    v.raw[22] = (uint8_t)crc;
    v.raw[23] = (uint8_t)(crc >> 8);
    return v;
}
static inline uint16_t vl_mask(const VLPacket *req)
{
    return (uint16_t)(req->raw[12] | (req->raw[13] << 8));
}
// Preserve the protocol's L/R bits and mirror them for Ext2 readers on Vita.
static inline uint16_t vl_emulated(uint16_t buttons)
{
    return (uint16_t)(buttons | ((buttons & 0x300u) << 2));
}
static inline int vl_valid(uint16_t mask)
{
    return !(mask & ~VL_ALLOWED) && (mask & 0x50) != 0x50 && (mask & 0xa0) != 0xa0;
}
static inline int vl_feed(VLParser *p, uint8_t byte, VLPacket *out)
{
    uint8_t *b = p->candidate.raw;
    b[p->used++] = byte;
    while (p->used >= VL_BYTES)
    {
        if (b[0] == 'V' && b[1] == 'L' && b[2] == 1)
        {
            unsigned n = vl_size(&p->candidate);
            if (p->used < n)
                return 0;
            if ((b[3] == VL_KEYS || vl_axes_op(b[3]) || !b[13]) && vl_crc_n(b, n - 2) == (b[n - 2] | (b[n - 1] << 8)))
            {
                *out = p->candidate;
                p->used -= n;
                memmove(b, b + n, p->used);
                return 1;
            }
        }
        --p->used;
        memmove(b, b + 1, p->used);
    }
    return 0;
}
static inline int vl_expire(VLState *s, uint32_t now)
{
    if (!s->session || now - s->last < VL_TIMEOUT)
        return 0;
    memset(s, 0, sizeof(*s));
    return 1;
}
typedef int (*VLPress)(void);
static inline int vl_accept(VLState *s, const VLPacket *req, uint32_t now, VLPress press, VLPacket *reply)
{
    uint8_t op = req->raw[3], status = 0;
    uint32_t session = vl_read(req->raw + 4), seq = vl_read(req->raw + 8);
    vl_expire(s, now);
    if (!session || !seq || op < VL_HELLO || op > VL_DIRECT ||
        (op == VL_DOCK                       ? (vl_mask(req) > 7 || ((vl_mask(req) & 3) == VL_DARK))
         : (op == VL_KEYS || vl_axes_op(op)) ? !vl_valid(vl_mask(req))
                                             : vl_mask(req) != 0))
        return 0;
    if (vl_axes_op(op))
    {
        uint32_t t = vl_read(req->raw + 18);
        if (t && (((t - 1) & 2047) >= 1920 || ((t - 1) >> 11) >= 1088))
            return 0;
    }
    if (op == VL_HELLO)
    {
        if (seq != 1 || session == s->session)
            return 0;
        s->session = session;
    }
    else if (session != s->session || seq != s->seq + 1)
        return 0;
    s->seq = seq;
    s->last = now;
    if (op == VL_DOWN || op == VL_DOWN_DIAG)
    {
        int result = press();
        status = (uint8_t)(result < 0 ? VL_API_ERROR : result);
        if (op == VL_DOWN)
            status = (uint8_t)(status == VL_API_ERROR);
    }
    if (op == VL_HELLO)
        status = VL_BETA2;
    if (op == VL_BYE)
        memset(s, 0, sizeof(*s));
    *reply = vl_packet((uint8_t)(op | VL_ACK), session, seq, status);
    return 1;
}
static inline int vl_matches(const VLPacket *req, const VLPacket *reply)
{
    return reply->raw[3] == (req->raw[3] | VL_ACK) && memcmp(reply->raw + 4, req->raw + 4, 8) == 0;
}
/* PicoCalc controller update, version 1. No device I/O. Wire integers are little endian. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

enum {
    BASE = 0x08000000, RAM = 0x20000000, RAM_SIZE = 20 * 1024,
    CAPACITY = 64 * 1024, PAGE = 1024, FIRST = 16 * PAGE,
    META = CAPACITY - PAGE, SLOT = META - FIRST, HEADER = 24,
    SEAL = META + HEADER, VALID = 0x31c7, PROTOCOL = 1, BOARD = 0x41,
    FRAME = 32, DATA = 16, STATUS = 16, LIMIT = 4,
    FIFO_REG = 9, PROBE_REG = 0x10, STATE_REG = 0x11, VERSION_REG = 0x12, CONTROL = 0x93, WRITE_REG = 0x90,
    F1 = 0x81, F3 = 0x83, F4 = 0x84, ESC = 0xb1, ENTER = 10
};
enum commands { ENTER_LOADER=0x6d, CANCEL=0xc3, RESTART=0xb4 };
enum action { OFFER = WRITE_REG, BLOCK, FINISH };
enum phase { IDLE, ASK, READY, BUSY, DONE, FAULT };
_Static_assert(FIRST % PAGE == 0 && PAGE % DATA == 0 && META % PAGE == 0,
               "layout must be page aligned");
_Static_assert(SLOT / DATA + 2 < 65535, "sequence numbers must not wrap");
static inline uint16_t get16(const uint8_t *s) { return s[0] | s[1] << 8; }
static inline uint32_t get32(const uint8_t *s) { return get16(s) | ((uint32_t)get16(s+2) << 16); }
static inline void put16(uint8_t *s, uint16_t v) { s[0] = v; s[1] = v >> 8; }
static inline void put32(uint8_t *s, uint32_t v) { put16(s,v); put16(s+2,v >> 16); }
static inline bool equal(const uint8_t *a, const uint8_t *b, size_t n) {
    for (size_t i=0; i<n; i++) if (a[i]!=b[i]) return false;
    return true;
}
static inline void copy(uint8_t *to, const uint8_t *from, size_t n) {
    for (size_t i=0;i<n;i++) to[i]=from[i];
}
static inline void clear(uint8_t *p, size_t n) { while (n--) *p++=0; }
/* CRC-32/ISO-HDLC protects against errors. No claim of image authenticity. */
static inline uint32_t crc32(const uint8_t *p, size_t n) {
    uint32_t v=~0u;
    while (n--) {
        v ^= *p++;
        for (unsigned i=0;i<8;i++) v=(v>>1) ^ (0xedb88320u & (0u-(v&1u)));
    }
    return ~v;
}
static inline bool header_ok(const uint8_t *p) {
    uint32_t len=get32(p+12);
    return get32(p)==0x31524350u && p[4]==BOARD && p[5]==PROTOCOL && get16(p+6)
        && get32(p+8)==BASE+FIRST && len>=256 && len<=SLOT && !(len&1)
        && get32(p+20)==crc32(p,20);
}
static inline bool vectors_ok(const uint8_t *image, uint32_t len) {
    uint32_t sp=get32(image), reset=get32(image+4);
    return sp>RAM && sp<=RAM+RAM_SIZE && !(sp&7) && (reset&1)
        && reset>=BASE+FIRST+256 && reset<BASE+FIRST+len;
}
/* The F103R8 startup file has 16 core slots + 43 peripherals, then padding and BootRAM. */
static inline bool table_ok(const uint8_t *image, uint32_t len) {
    if (len < 268 || !vectors_ok(image,len)) return false;
    for (unsigned i=1;i<59;i++) {
        uint32_t handler=get32(image+4*i);
        if (!handler && i!=1 && i!=15 && i!=39 && i!=47 && i!=48) continue;
        if (!(handler&1) || handler<BASE+FIRST+268 || handler>=BASE+FIRST+len) return false;
    }
    return true;
}
static inline bool image_ok(const uint8_t *h, const uint8_t *image) {
    return header_ok(h) && table_ok(image,get32(h+12))
        && crc32(image,get32(h+12))==get32(h+16);
}
static inline bool package_ok(const uint8_t *p, size_t n) {
    return n>=HEADER && n<=SLOT+HEADER && n-HEADER==get32(p+12) && image_ok(p,p+HEADER);
}

/* V4 backup extension, independent of the PCR image format. */
enum { SNAP_MODE=0x1f, SNAP_RESULT=0x20, SNAP_REQUEST=0x98,
       SNAP_REPLY=64, SNAP_DATA=SNAP_REPLY-8 };

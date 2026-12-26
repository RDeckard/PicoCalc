/* Shared between the M3 resident and the host fault-injection tests. */
#include "wire.h"
#ifdef NATIVE
extern uint8_t flash[];
#else
#define flash ((const uint8_t *)BASE)
#endif
/* All offsets are relative to the 64 KiB array. */
extern bool erase_page(unsigned offset);
extern bool program_half(unsigned offset, uint16_t value);

struct session {
    uint8_t manifest[HEADER], pending[FRAME], last[FRAME];
    uint16_t next;
    uint8_t state, physical, hotkey, rescue, last_error;
    uint16_t version;
    bool accepted, queued, released, bus_ready;
    uint32_t elapsed;
};
static struct session c;

/* Decision after any reset. Never trust RAM, SD or a flag alone. */
uint32_t installed(void) {
    if (get16(flash+SEAL)!=VALID || !image_ok(flash+META,flash+FIRST)) return 0;
    return get16(flash+META+6);
}
void forget(void) {
    c.state=IDLE; c.queued=false; c.next=0; c.accepted=false;
    c.elapsed=0; c.released=false;
    clear(c.manifest,HEADER);
}
/* All key and power inputs are platform events, not I2C host commands.
*/
unsigned cold_start(unsigned key, bool force, bool rail_ok) {
    clear((uint8_t*)&c,sizeof c);
    if (!rail_ok) return 0;
    c.version=installed();
    c.rescue = force || !c.version;
    c.hotkey = key==F3 ? F3 : (c.rescue ? F1 : key);
    c.bus_ready=true;
    return c.rescue ? 2 : 1;
}
void step_time(unsigned ms) {
    if (c.state==ASK || c.state==READY || c.queued) {
        unsigned ttl=c.state==ASK?15000u:2500u;
        if (ms>=ttl-c.elapsed) { c.last_error=6; forget(); }
        else c.elapsed+=ms;
    }
}
void button(unsigned key) {
    /* Latch edges until a FIFO read. A short physical press must survive
       release between two host polls. Once erasing, Esc is no longer safe. */
    if (c.state==READY && c.next>1) return;
    if (key) c.physical=key;
    if (key==F3 && c.hotkey) { c.hotkey=F3; c.physical=0; }
    if (key==ESC && (c.state==ASK || c.state==READY)) { forget(); return; }
    if (c.state!=ASK) return;
    if (!key) c.released=true;
    if (key==ENTER && !c.released) c.physical=0;
    if (key==ENTER && c.released) {
        c.state=READY; c.elapsed=0;
    }
}
/* Commit FIFO consumption at the end of the read. */
unsigned read_reg(unsigned reg, uint8_t *out, unsigned n, bool completed) {
    if (!c.bus_ready) return 0;
    if (reg==STATE_REG && n==STATUS) {
        out[0]=0xc1; out[1]=c.queued ? BUSY : c.state;
        put16(out+2,c.next); put32(out+4,get32(c.manifest+20));
        put32(out+8,c.accepted ? get32(c.last+28) : 0);
        put32(out+12,crc32(out,12));
        return n;
    }
    if (n!=2) return 0;
    clear(out,n);
    if (reg==VERSION_REG) put16(out,c.version);
    if (reg==PROBE_REG) { out[0]=0xc1; out[1]=PROTOCOL | (c.rescue<<7); }
    if (reg==FIFO_REG) {
        out[1]=c.hotkey ? c.hotkey : c.physical;
        out[0]=out[1]!=0;
        if (completed) {
            if (c.hotkey) c.hotkey=0;
            else c.physical=0;
        }
    }
    return n;
}
static bool erase_checked(unsigned offset) {
    if (offset<FIRST || offset>META || offset%PAGE || !erase_page(offset)) return false;
    for (unsigned i=0;i<PAGE;i++) if (flash[offset+i]!=0xff) return false;
    return true;
}
static bool program(unsigned off, const uint8_t *data, unsigned len, unsigned end) {
    if (off<FIRST || end>SEAL+2 || off>end || len>end-off || ((off|len)&1)) return false;
    for (unsigned i=0;i<len;i+=2) {
        uint16_t v=get16(data+i);
        if (get16(flash+off+i)!=0xffff) return false;
        if (v!=0xffff && !program_half(off+i,v)) return false;
        if (get16(flash+off+i)!=v) return false;
    }
    return true;
}
static bool store_data(const uint8_t *p) {
    unsigned consumed=(c.next-1u)*DATA, len=get32(c.manifest+12);
    if (consumed>=len) return false;
    unsigned count=len-consumed;
    if (count>DATA) count=DATA;
    if (p[1]!=count || !vectors_ok(consumed?flash+FIRST:p+8,len)) return false;
    /* Invalidate the previous installation BEFORE touching the first byte.
       A reset before that erase can still boot the previous image. */
    if (!consumed) {
        c.version=0;
        if (!erase_checked(META)) { c.last_error=2; return false; }
    }
    if (!(consumed%PAGE) && !erase_checked(FIRST+consumed)) { c.last_error=2; return false; }
    return program(FIRST+consumed,p+8,count,META);
}
static bool commit(void) {
    uint8_t seal[2];
    put16(seal,VALID);
    return image_ok(c.manifest,flash+FIRST)
        && program(META,c.manifest,HEADER,SEAL)
        && equal(flash+META,c.manifest,HEADER)
        && program(SEAL,seal,2,SEAL+2)
        && installed()==get16(c.manifest+6);
}
/* A complete 32-byte I2C write. No flash operation in the receive callback. */
bool receive(const uint8_t *p, unsigned n) {
    if (!c.bus_ready || n!=FRAME || get32(p+28)!=crc32(p,28)) return false;
    if (c.queued) return equal(p,c.pending,FRAME);
    if (c.accepted && equal(p,c.last,FRAME)) return true;
    if (get16(p+2)!=c.next) return false;
    if (c.state==IDLE) {
        if (p[0]!=OFFER || p[1]!=HEADER || !header_ok(p+4)) return false;
    } else {
        if (c.state!=READY || get32(p+4)!=get32(c.manifest+20)) return false;
        unsigned pos=(c.next-1u)*DATA, length=get32(c.manifest+12);
        if (pos>=length) {
            if (p[0]!=FINISH || p[1]!=0) return false;
        } else if (p[0]!=BLOCK || p[1]!=(length-pos<DATA ? length-pos : DATA)) return false;
    }
    copy(c.pending,p,FRAME); c.queued=true;
    return true;
}
void service(void) {
    if (!c.queued) return;
    uint8_t *p=c.pending;
    if (p[0]==OFFER) {
        copy(c.manifest,p+4,HEADER);
        c.last_error=0; c.state=ASK; c.released=false;
    } else {
        c.last_error=p[0]==BLOCK ? 3 : 4;
        bool ok=p[0]==BLOCK ? store_data(p) : commit();
        if (!ok) { c.queued=false; c.state=FAULT; return; }
        c.last_error=0;
        c.state=p[0]==BLOCK ? READY : DONE;
        if (c.state==DONE) c.version=get16(c.manifest+6);
    }
    copy(c.last,p,FRAME); c.accepted=true; c.next++; c.elapsed=0; c.queued=false;
}

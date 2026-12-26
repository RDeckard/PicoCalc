/* State at every erase and halfword boundary, including torn operations.
 * These are invariants, not a physical outage or a reboot at each offset. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define NATIVE
#include "resident.c"
uint8_t flash[2*CAPACITY];
static unsigned size_kib=128, phase, complete[4], torn[4];
static uint8_t source[CAPACITY], protected[FIRST], gap[FIRST];
static uint8_t pkg[HEADER+SLOT], newer[HEADER+SLOT];
static bool high_device(void) { return size_kib==128; }
static bool device_ok(void) { return high_device() || size_kib==64; }
static bool cold_recovery;
static void watchdog_refresh(void) {}
enum { TRIED=SEAL+2, GOOD=SEAL+4, ATTEMPT=0x5ca3, ACCEPTED=0x36d2 };
static bool opt_in(void) {
    unsigned n=get32(flash+META+12);
    return n>=16 && n<=SLOT && !memcmp(flash+FIRST+n-16,"PCM3",4);
}
static uint8_t trial_state(void) {
    if (!opt_in()) return 0;
    unsigned a=get16(flash+TRIED),b=get16(flash+GOOD);
    if (a==0xffff && b==0xffff) return 1;
    return a==ATTEMPT && b==ACCEPTED ? 3 : 2;
}
static bool erase_raw(unsigned off);
static bool write_word(unsigned off,uint16_t v);
static bool mark_trial(unsigned pos) { return write_word(pos,pos==GOOD?ACCEPTED:ATTEMPT); }
#include "snapshot.h"
#include "backup.h"

static void invariant(unsigned off,bool partial) {
    assert(!memcmp(flash,protected,FIRST));
    assert(!memcmp(flash+HI,gap,FIRST));
    if (phase==1) {
        assert(off>=SHADOW && off<=LOCKED);
        assert(!memcmp(flash,source,CAPACITY));
    } else {
        assert(phase==2 || phase==3);
        assert(off>=FIRST && off<=GOOD);
        assert(!memcmp(flash+HI,source,CAPACITY));
        /* Only a completely written primary may have an intact seal.
         * During the partial erase the old seal can still be valid. */
        if (get16(flash+SEAL)==VALID && installed()) {
            const uint8_t *base=installed()==get16(pkg+6)?pkg:newer;
            assert(!memcmp(flash+META,base,HEADER));
            assert(!memcmp(flash+FIRST,base+HEADER,get32(base+12)));
            if (phase==3 && !memcmp(flash+META,pkg,HEADER))assert(trial_state()==3);
        }
    }
    if (partial) torn[phase]++; else complete[phase]++;
}
static bool erase_raw(unsigned off) {
    assert(off%PAGE==0);
    uint8_t orig[PAGE];
    memcpy(orig,flash+off,PAGE);
    for (unsigned side=0;side<2;side++) {
        memset(flash+off+side*PAGE/2,255,PAGE/2);
        invariant(off,true);
        memcpy(flash+off,orig,PAGE);
    }
    memset(flash+off,255,PAGE); invariant(off,false);return true;
}
bool erase_page(unsigned off) { assert(off>=FIRST && off<=META);return erase_raw(off); }
static bool write_word(unsigned off,uint16_t v) {
    assert(!(off&1) && get16(flash+off)==65535);
    put16(flash+off,v|0xf0f0);invariant(off,true);
    put16(flash+off,v|0x0f0f);invariant(off,true);
    put16(flash+off,v);invariant(off,false);
    return true;
}
bool program_half(unsigned off,uint16_t v) { assert(off>=FIRST && off<=SEAL);return write_word(off,v); }
static void load(const char *name,uint8_t *p) {
    FILE *f=fopen(name,"rb");assert(f);
    unsigned n=fread(p,1,SLOT+HEADER,f);
    assert(fgetc(f)==EOF && package_ok(p,n));
    fclose(f);
}
int main(int argc,char **argv) {
    assert(argc==3);
    memset(flash,0xff,sizeof flash);
    memset(flash,0x33,FIRST);memset(flash+HI,0x69,FIRST);
    memcpy(protected,flash,FIRST);memcpy(gap,flash+HI,FIRST);
    load(argv[1],pkg);load(argv[2],newer);
    memcpy(flash+FIRST,pkg+HEADER,get32(pkg+12));
    memcpy(flash+META,pkg,HEADER);
    put16(flash+SEAL,VALID);put16(flash+TRIED,ATTEMPT);put16(flash+GOOD,ACCEPTED);
    assert(cold_start(0,true,true)==2 && c.version && trial_state()==3);
    memcpy(c.manifest,newer,HEADER);
    size_kib=64;
    assert(!recoverable() && !restore_copy() && !high_clear(INDEX) && !high_store(SHADOW,pkg,2));
    configure_backup();assert(safety.mode==NEED_CARD);
    size_kib=128;
    assert(!high_clear(HI) && !high_clear(0x20000) && !high_clear(INDEX+1));
    assert(!high_store(FIRST,pkg,2) && !high_store(LOCKED,pkg,4) && !high_store(0xfffffffe,pkg,2));
    configure_backup();assert(safety.mode==NEED_SHADOW);
    /* A mirrored chip must be refused without an erase. */
    memcpy(flash+HI,flash,CAPACITY);
    uint8_t reply[SNAP_REPLY]={0};
    assert(!snapshot_step(0,reply,0));
    memset(flash+HI,255,CAPACITY);memcpy(flash+HI,gap,FIRST);
    phase=1;memcpy(source,flash,CAPACITY);
    c.state=READY;c.next=1;
    for (unsigned i=0;!safety.complete;i++) {
        uint8_t cmd[FRAME]={SNAP_REQUEST,NEED_SHADOW};
        put16(cmd+2,i);put32(cmd+4,get32(newer+20));put32(cmd+28,crc32(cmd,28));
        snapshot_request(cmd);
        assert(i<=48 && safety.step==i+1 && safety.reply[0]==SNAP_REQUEST);
        unsigned writes=complete[1];
        snapshot_request(cmd);assert(complete[1]==writes);
    }
    assert(recoverable() && matches_active());
    memcpy(source,flash+HI,CAPACITY);
    phase=2;
    uint8_t p[FRAME]={0};
    for (unsigned i=0;i<get32(newer+12);i+=DATA) {
        unsigned n=get32(newer+12)-i;
        p[1]=n>DATA?DATA:n;
        memcpy(p+8,newer+HEADER+i,p[1]);
        c.next=i/DATA+1;
        assert(store_data(p));
    }
    assert(commit() && installed()==get16(newer+6) && trial_state()==1);
    assert(mark_trial(TRIED) && trial_state()==2);
    phase=3;
    assert(restore_copy() && matches_active() && trial_state()==3 && recoverable());
    for (unsigned i=1;i<=3;i++)
        printf("PASS %s, %u full operations and %u partial states, intact source and excluded regions\n",
               i==1?"backup":i==2?"update + attempt":"restore",complete[i],torn[i]);
    puts("PASS 64 KiB high-bank rejection, alias detection, address bounds, byte-identical rollback");
}

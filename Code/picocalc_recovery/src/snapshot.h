/*
 * The PCR write path never accepts a physical address. This is the only
 * owner of pages 80..127 on a verified 128 KiB controller. Pages 64..79
 * are reserved. Both images always execute from page 16.
 */
enum { HI = 0x10000, SHADOW = HI+FIRST, INDEX = HI+META,
       STAMP = INDEX+HEADER, LOCKED = STAMP+8, SNAP_TAG = 0x344b4250 };
_Static_assert(SHADOW==0x14000 && INDEX==0x1fc00 && LOCKED+2<=0x20000, "shadow layout");

static bool recoverable(void) {
    return high_device() && get16(flash+LOCKED)==VALID &&
           get32(flash+STAMP)==SNAP_TAG && get32(flash+STAMP+4)==~(uint32_t)SNAP_TAG &&
           image_ok(flash+INDEX,flash+SHADOW);
}
static bool high_store(unsigned off,const uint8_t *p,unsigned n) {
    if (!high_device() || off<SHADOW || off>LOCKED || n>LOCKED+2-off ||
        ((off|n)&1)) return false;
    for (unsigned i=0;i<n;i+=2) {
        uint16_t val=get16(p+i);
        if (get16(flash+off+i)!=0xffff ||
            (val!=0xffff && !write_word(off+i,val)) ||
            get16(flash+off+i)!=val) return false;
    }
    return true;
}
static bool high_clear(unsigned off) {
    if (off<SHADOW || off>INDEX || off%PAGE || !high_device() ||
        !erase_raw(off)) return false;
    for (unsigned i=0;i<PAGE;i++) if (flash[off+i]!=0xff) return false;
    return true;
}
static bool matches_active(void) {
    return equal(flash+INDEX,flash+META,HEADER) &&
           equal(flash+SHADOW,flash+FIRST,get32(flash+META+12));
}
static bool seal_copy(void) {
    uint8_t tag[10];
    put32(tag,SNAP_TAG);
    put32(tag+4,~(uint32_t)SNAP_TAG);
    put16(tag+8,VALID);
    return high_store(INDEX,flash+META,HEADER) && matches_active() &&
           high_store(STAMP,tag,8) && high_store(LOCKED,tag+8,2) && recoverable();
}
/* A reset during restore leaves the source sealed. Always restore the
 * trial markers BEFORE the low seal. Do not retry a stalled trial. */
static bool restore_copy(void) {
    if (!recoverable()) return false;
    unsigned len=get32(flash+INDEX+12);
    if (!erase_checked(META)) return false;
    for (unsigned i=0;i<len;i+=PAGE) {
        watchdog_refresh();
        unsigned n=len-i<PAGE?len-i:PAGE;
        if (!erase_checked(FIRST+i) || !program(FIRST+i,flash+SHADOW+i,n,META))
            return false;
    }
    if (!program(META,flash+INDEX,HEADER,SEAL) || !matches_active() ||
        !image_ok(flash+META,flash+FIRST)) return false;
    if (opt_in() && (!mark_trial(TRIED) || !mark_trial(GOOD))) return false;
    uint8_t seal[2];
    put16(seal,VALID);
    return program(SEAL,seal,2,SEAL+2) && installed() && trial_state()!=2;
}

/* Each step belongs to one physical confirmation and one candidate.
 * Only the next sequence is accepted. A lost reply can be read again.
 * Neither mode accepts an address, a length or executable bytes. */
enum { NEED_NONE, NEED_SHADOW, NEED_CARD };
enum { MORE=1, SAVED, EXPORT, END_EXPORT };
static struct {
    uint8_t mode, reply[SNAP_REPLY];
    uint16_t step;
    bool complete;
} safety;
static void configure_backup(void) {
    clear((uint8_t*)&safety,sizeof safety);
    /* Only a running BIOS can request a warm maintenance session. A
     * rescue must never rotate a broken or unconfirmed image in. */
    if (!cold_recovery && c.version && (trial_state()==0 || trial_state()==3))
        safety.mode=high_device()?NEED_SHADOW:NEED_CARD;
}
static bool snapshot_step(unsigned step, uint8_t *reply, unsigned proof) {
    if (!c.version || !header_ok(flash+META)) return false;
    unsigned len=get32(flash+META+12);
    if (safety.mode==NEED_SHADOW) {
        if (!high_device()) return false;
        if (step==0) {
            /* Reject a mirrored high bank before the first erase. */
            if (equal(flash,flash+HI,FIRST) || !installed()) return false;
            /* Keep an existing rollback on an exact reinstall, and
             * reuse an already verified copy after a lost connection. */
            if (recoverable() && (matches_active() || equal(c.manifest,flash+META,HEADER)))
                safety.complete=true;
            else if (!high_clear(INDEX)) return false;
        } else {
            unsigned i=(step-1u)*PAGE;
            if (i<len) {
                unsigned n=len-i<PAGE?len-i:PAGE;
                if (!high_clear(SHADOW+i) || !high_store(SHADOW+i,flash+FIRST+i,n))
                    return false;
            } else {
                if (!seal_copy()) return false;
                safety.complete=true;
            }
        }
        reply[1]=safety.complete?SAVED:MORE;
        reply[4]=1+(len+PAGE-1)/PAGE;
    } else if (safety.mode==NEED_CARD && device_ok() && !high_device()) {
        unsigned i=step*SNAP_DATA;
        if (i<len+HEADER) {
            for (unsigned j=0;j<SNAP_DATA && i+j<len+HEADER;j++) {
                unsigned off=i+j;
                reply[4+j]=flash[off<HEADER ? META+off : FIRST+off-HEADER];
            }
            reply[1]=(i+SNAP_DATA>=len+HEADER)?END_EXPORT:EXPORT;
        } else {
            /* The Pico reports the header CRC only after sync, close
             * and readback. The resident cannot inspect the SD itself. */
            if (proof!=get32(flash+META+20)) return false;
            safety.complete=true;
            reply[1]=SAVED;
        }
    } else return false;
    return true;
}
static void snapshot_request(const uint8_t *p) {
    if (c.state!=READY || c.next!=1 || c.queued || !safety.mode ||
        p[1]!=safety.mode || get32(p+4)!=get32(c.manifest+20) ||
        get32(p+28)!=crc32(p,28)) return;
    unsigned step=get16(p+2);
    if (step!=safety.step || safety.complete) return;
    c.elapsed=0;
    uint8_t *r=safety.reply;
    clear(r,SNAP_REPLY);
    if (!snapshot_step(step,r,get32(p+8))) {
        c.state=FAULT; c.last_error=9;
        return;
    }
    r[0]=SNAP_REQUEST;
    put16(r+2,step);
    put32(r+SNAP_REPLY-4,crc32(r,SNAP_REPLY-4));
    safety.step++;
}

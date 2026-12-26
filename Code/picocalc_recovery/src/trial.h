/* Two private write-once markers in the same page as the signed-off
 * manifest. A new OFFER, a reset or an I2C command cannot acknowledge a
 * boot. A partial write is treated as an interrupted boot. */
enum { TRIED=SEAL+2, GOOD=SEAL+4, ATTEMPT=0x5ca3, ACCEPTED=0x36d2 };
static bool opt_in(void) {
    unsigned len=get32(flash+META+12);
    if (len<16 || !supports_session()) return false;
    const uint8_t *p=flash+FIRST+len-16;
    return get32(p)==TRIAL_TAG && get32(p+4)==~TRIAL_TAG;
}
static uint8_t trial_state(void) {
    if (!opt_in()) return 0;
    unsigned a=get16(flash+TRIED), b=get16(flash+GOOD);
    if (a==0xffff && b==0xffff) return 1;
    return a==ATTEMPT && b==ACCEPTED ? 3 : 2;
}
static bool mark_trial(unsigned pos) {
    if ((pos!=TRIED && pos!=GOOD) || get16(flash+pos)!=0xffff) return false;
    uint16_t value=pos==TRIED ? ATTEMPT : ACCEPTED;
    uint32_t previous=RCC->CR & RCC_CR_HSION;
    RCC->CR|=RCC_CR_HSION;
    unsigned n=100000;
    while (!(RCC->CR & RCC_CR_HSIRDY) && --n) {}
    bool ok=n && write_word(pos,value) && get16(flash+pos)==value;
    if (!previous) RCC->CR&=~RCC_CR_HSION;
    return ok;
}
/* Third ABI call runs on the BIOS stack. No resident RAM is available. */
static uint32_t accept_boot(void) {
    if (get16(flash+SEAL)!=VALID || !header_ok(flash+META) || !opt_in() ||
        get16(flash+TRIED)!=ATTEMPT) return 0;
    if (get16(flash+GOOD)!=ACCEPTED && !mark_trial(GOOD)) return 0;
    IWDG->KR=0xaaaa;
    return 0x334f4b00u;
}
/* Called only AFTER installed() on the two paths into the application. */
static bool prepare_trial(void) {
    switch (trial_state()) {
    case 0: case 3: return true;
    case 1: break;
    default: return false;
    }
    if (!mark_trial(TRIED)) return false;
    IWDG->KR=0xcccc;
    IWDG->KR=0x5555;
    IWDG->PR=5;
    IWDG->RLR=4095;
    for (unsigned n=100000;IWDG->SR;n--) if (!n) return false;
    IWDG->KR=0xaaaa;
    return true;
}

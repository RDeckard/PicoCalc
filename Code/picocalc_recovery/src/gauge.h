/* AXP2101 on the controller's private PB10/11 bus. Only configure these
 * pins in cold rescue, never while the application owns the PMIC.
 * Only a register index is sent, followed by a repeated START and read. */
#define SCL (1u<<10)
#define SDA (1u<<11)
enum { EXTERNAL=254, UNKNOWN=255, LOW_PERCENT=20 };
static void pause_line(void) { for (volatile unsigned i=0;i<8;i++) __NOP(); }
static void drive(unsigned mask,bool release) {
    if (release) GPIOB->BSRR=mask;
    else GPIOB->BRR=mask;
    pause_line();
}
static bool raise_clock(void) {
    drive(SCL,true);
    for (unsigned n=0;n<128;n++) if (GPIOB->IDR&SCL) return true;
    return false;
}
static bool start_i2c(void) {
    drive(SDA,true);
    if (!raise_clock() || !(GPIOB->IDR&SDA)) return false;
    drive(SDA,false); drive(SCL,false);
    return true;
}
static int bit_io(bool high) {
    drive(SDA,high);
    if (!raise_clock()) return -1;
    int sample=(GPIOB->IDR&SDA)!=0;
    drive(SCL,false);
    return sample;
}
static bool send_byte(unsigned x) {
    for (unsigned mask=128;mask;mask>>=1)
        if (bit_io(x&mask)!=(int)!!(x&mask)) return false;
    return bit_io(true)==0;
}
static BOUNDARY int pmu_read(unsigned reg) {
    int value=-1;
    if (start_i2c() && send_byte(0x68) && send_byte(reg) &&
        start_i2c() && send_byte(0x69)) {
        value=0;
        for (int i=0;i<8;i++) {
            int b=bit_io(true);
            if (b<0) { value=-1; break; }
            value=value*2+b;
        }
        if (bit_io(true)!=1) value=-1;
    }
    drive(SCL,false); drive(SDA,false);
    if (!raise_clock()) value=-1;
    drive(SDA,true);
    return value;
}
static BOUNDARY unsigned pmu_level(void) {
    if (pmu_read(3)!=0x4a) return UNKNOWN;
    int s=pmu_read(0);
    if (s<0) return UNKNOWN;
    if (s&8) {
        int p=pmu_read(0xa4);
        return (unsigned)p<=100 ? (unsigned)p : UNKNOWN;
    }
    int t=pmu_read(1);
    return (s&32) && t>=0 && !(t&8) ? EXTERNAL : UNKNOWN;
}
static bool cold_recovery, hold_required;
static uint8_t reason, power_level;
static unsigned hold_ms;
static void check_power(void) {
    if (cold_recovery) power_level=pmu_level();
}
static void gauge_init(void) {
    drive(SCL|SDA,true);
    gpio_mode(GPIOB,10,6); gpio_mode(GPIOB,11,6);
    check_power();
}

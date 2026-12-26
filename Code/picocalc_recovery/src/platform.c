/* PicoCalc F103 medium density, polling recovery on I2C1 (PB8/9 remap).
 * Never requests a mass erase or modifies option bytes. No PMIC writes.
 * Entry from RD3 is in thread mode with IRQs masked and PA13 already high. */
#include "stm32f1xx.h"
#include "resident.c"

#define NORETURN __attribute__((noreturn))
#define BOUNDARY __attribute__((noinline,noipa))
extern uint32_t _zero, _end;
static NORETURN void restart(void) { NVIC_SystemReset(); }
static NORETURN void fatal(void) { for (;;) __WFI(); }
NORETURN void reset_handler(void);
static NORETURN void warm_handler(void);
static NORETURN void session_handler(uint32_t levels);
static bool session, fresh_scan;
#define TRIAL_TAG 0x334d4350u
static uint32_t accept_boot(void);
static uint32_t lighting, idle_ms;
#define WARM_TAG 0x324d4350u
#define ACTIVE_SESSION 0x17
#define RETURN_MENU 0xb5

__attribute__((section(".vectors"),used))
const uintptr_t vectors[59] = {
    RAM+RAM_SIZE, (uintptr_t)reset_handler, [2 ... 58]=(uintptr_t)fatal
};
__attribute__((section(".gate"),used))
const uintptr_t gate[] = {0x314d4350, (uintptr_t)warm_handler,
                          WARM_TAG, (uintptr_t)session_handler,
                          TRIAL_TAG, (uintptr_t)accept_boot};

static NORETURN __attribute__((naked)) void enter_rd3(uint32_t address) {
    __asm__("ldr r1,=0xe000ed08\nstr r0,[r1]\ndsb\nisb\n"
            "ldr r1,[r0]\nldr r2,[r0,#4]\nmsr msp,r1\ncpsie i\nbx r2");
}

/* PCR always targets the low application slot. */
_Static_assert(CAPACITY==0x10000u && FIRST==0x4000u && PAGE==1024u &&
               META==0xfc00u && SEAL==0xfc18u, "Unexpected F4 flash layout");
static bool device_ok(void) {
    /* Check ROM PID 0x0410 on each board before installing this resident.
       ST ES096, 2.2.2: IDCODE can be zero without a debugger. The full
       value zero means unavailable. A conflicting ID is always refused. */
    const uint32_t core_mask = SCB_CPUID_IMPLEMENTER_Msk |
                               SCB_CPUID_ARCHITECTURE_Msk | SCB_CPUID_PARTNO_Msk;
    if ((SCB->CPUID & core_mask) != 0x410fc230u) return false;
    const uint16_t physical_kib = *(volatile const uint16_t *)FLASHSIZE_BASE;
    if (physical_kib!=64u && physical_kib!=128u) return false;
    const uint32_t id = DBGMCU->IDCODE;
    return id == 0 || (id & 0xfffu) == 0x410u;
}
static bool high_device(void) {
    return device_ok() && *(volatile const uint16_t *)FLASHSIZE_BASE==128;
}
static void watchdog_refresh(void) { IWDG->KR=0xaaaa; }
static bool begin_write(void) {
    if (!device_ok() || !(RCC->CR & RCC_CR_HSIRDY) || (FLASH->SR & FLASH_SR_BSY)) return false;
    if (FLASH->CR & FLASH_CR_LOCK) {
        FLASH->KEYR=0x45670123;
        FLASH->KEYR=0xcdef89ab;
    }
    if (FLASH->CR & FLASH_CR_LOCK) return false;
    FLASH->SR=FLASH_SR_EOP|FLASH_SR_PGERR|FLASH_SR_WRPRTERR;
    return true;
}
static bool end_write(void) {
    unsigned guard=1000000;
    while (FLASH->SR & FLASH_SR_BSY) if (!--guard) restart();
    uint32_t result=FLASH->SR;
    FLASH->CR=0;
    FLASH->CR=FLASH_CR_LOCK;
    return (result & (FLASH_SR_EOP|FLASH_SR_PGERR|FLASH_SR_WRPRTERR))==FLASH_SR_EOP;
}
static bool erase_raw(unsigned off) {
    if (off%PAGE || off<FIRST ||
        (off>META && (off<0x14000 || off>0x1fc00 || !high_device())) ||
        !begin_write()) return false;
    FLASH->CR=FLASH_CR_PER;
    FLASH->AR=BASE+off;
    FLASH->CR=FLASH_CR_PER|FLASH_CR_STRT;
    return end_write();
}
BOUNDARY bool erase_page(unsigned off) {
    return off<=META && erase_raw(off);
}
static bool write_word(unsigned off,uint16_t value) {
    if (off<FIRST || (off&1) ||
        (off>SEAL+4 && (off<0x14000 || off>0x1fc20 || !high_device())) ||
        !begin_write()) return false;
    FLASH->CR=FLASH_CR_PG;
    *(volatile uint16_t *)(BASE+off)=value;
    return end_write();
}

BOUNDARY bool program_half(unsigned off,uint16_t value) {
    if (off<FIRST || off>SEAL || (off&1)) return false;
    return write_word(off,value);
}

/* PA0..6 inputs with pull-ups. PC0..7 released open drain between samples.
 * Only these five physical keys are meaningful in recovery. */
static void gpio_mode(GPIO_TypeDef *bank, unsigned pin, unsigned bits) {
    volatile uint32_t *r=pin<8 ? &bank->CRL : &bank->CRH;
    unsigned n=(pin%8)*4;
    *r=(*r & ~(15u<<n)) | (bits<<n);
}
static unsigned rows(unsigned col) {
    GPIOC->BRR=1u<<col;
    for (volatile int i=0;i<32;i++) __NOP();
    unsigned active=~GPIOA->IDR & 0x7f;
    GPIOC->BSRR=1u<<col;
    return active;
}
static BOUNDARY unsigned scan(void) {
    unsigned a=rows(0), b=rows(1), d=rows(2), e=rows(4);
    if (d&1) return F3;
    if (e&2) return ESC;
    if ((e&1) && (b&1)) return (F1<<8)|F4;
    if (e&1) return F1;
    if (b&1) return F4;
    if (a&8) return ENTER;
    return 0;
}
static void pins(void) {
    RCC->APB2ENR|=RCC_APB2ENR_AFIOEN|RCC_APB2ENR_IOPAEN|RCC_APB2ENR_IOPBEN|RCC_APB2ENR_IOPCEN;
    (void)RCC->APB2ENR;
    GPIOA->BSRR=0x7f;
    GPIOA->CRL=(GPIOA->CRL&0xf0000000)|0x08888888;
    GPIOC->BSRR=0xff;
    GPIOC->CRL=0x66666666;
}

static uint8_t rx[FRAME],tx[SNAP_REPLY],selected;
static unsigned received, sent, size;
static bool reading, active;
static void bus_init(void) {
    /* Keep the BIOS timer mappings, including TIM3 on PC8. */
    const uint32_t routes=session ? AFIO->MAPR & ~AFIO_MAPR_SWJ_CFG : 0;
    AFIO->MAPR=routes | AFIO_MAPR_SWJ_CFG_DISABLE | AFIO_MAPR_I2C1_REMAP;
    RCC->APB1ENR|=RCC_APB1ENR_I2C1EN;
    RCC->APB1RSTR|=RCC_APB1RSTR_I2C1RST;
    RCC->APB1RSTR&=~RCC_APB1RSTR_I2C1RST;
    gpio_mode(GPIOB,8,15);
    gpio_mode(GPIOB,9,15);
    I2C1->CR2=8; // HSI, APB1 at 8 MHz
    I2C1->OAR1=(1u<<14)|(0x1fu<<1);
    I2C1->CR1=I2C_CR1_PE;
    I2C1->CR1=I2C_CR1_PE|I2C_CR1_ACK;
    active=false; reading=false; selected=0;
}
/* A checked image opts in to the warm-start ABI with its eight-byte
 * trailer, included in the application size and CRC. Do not warm-start an
 * older image. Never infer the validity of the image from this trailer. */
static bool supports_session(void) {
    uint32_t len=get32(flash+META+12);
    if (len<8 || len>SLOT) return false;
    const uint8_t *p=flash+FIRST+len-8;
    return get32(p)==WARM_TAG && get32(p+4)==~WARM_TAG;
}

#include "trial.h"
#include "gauge.h"
#include "snapshot.h"
#include "backup.h"

/* Taken from the main polling loop, after STOP. No interrupted handler or
 * stack from the old BIOS can be resumed. The Pico stays in its RAM menu.
 * Keep PA13, both output timers and the AF mux live across the handoff. */
static void return_menu(void) {
    if (!prepare_trial()) {
        // A failed attempt is not eligible for another warm handoff.
        // On failed marker programming keep recovery available.
        session=false; reason=3; cold_recovery=true; gauge_init();
        c.hotkey=F1; c.last_error=7;
        return;
    }
    SysTick->CTRL=0;
    SCB->ICSR=SCB_ICSR_PENDSTCLR_Msk|SCB_ICSR_PENDSVCLR_Msk;
    for (unsigned i=0;i<2;i++) {
        NVIC->ICER[i]=~0u; NVIC->ICPR[i]=~0u;
    }
    RCC->APB1RSTR=RCC_APB1RSTR_I2C1RST|RCC_APB1RSTR_I2C2RST;
    RCC->APB2RSTR=RCC_APB2RSTR_USART1RST;
    RCC->APB1RSTR=0; RCC->APB2RSTR=0;
    /* Already on HSI. Let the application's startup configure the PLL. */
    RCC->CR &= ~RCC_CR_PLLON;
    for (unsigned n=100000;RCC->CR & RCC_CR_PLLRDY;n--) if (!n) restart();
    volatile uint32_t *handoff=(volatile uint32_t *)(RAM+0xc00u);
    handoff[0]=0xfa020000u|lighting;
    handoff[1]=~handoff[0];
    __DSB();
    enter_rd3(BASE+FIRST);
}

/* A lost request to leave the page must not strand a valid BIOS in
 * maintenance. A partial update always stays in recovery. */
static BOUNDARY void idle_poll(uint32_t delta) {
    if (!session || active || c.queued || !c.version) return;
    if (delta < 20000u-idle_ms) { idle_ms+=delta; return; }
    idle_ms=0;
    if ((c.state==IDLE || c.state==DONE) && installed() && supports_session())
        return_menu();
}
static BOUNDARY void transaction(const uint8_t *p, unsigned n) {
    idle_ms=0;
    selected=0;
    if (n==1 && !(p[0]&0x80)) {
        selected=p[0];
        if (selected==0x1e && c.state==IDLE) check_power();
        return;
    }
    if (n==2 && p[0]==CONTROL) {
        if (p[1]==CANCEL) forget();
        if (p[1]==RETURN_MENU && session && !c.queued &&
            (c.state==IDLE || c.state==DONE) && installed() && supports_session())
            return_menu();
        if (p[1]==RESTART && !c.queued && installed()) restart();
        return;
    }
    if (n!=FRAME) return;
    if (p[0]==SNAP_REQUEST) { snapshot_request(p); return; }
    if (!receive(p,n)) { if (!c.last_error) c.last_error=1; return; }
    if (c.queued && p[0]==OFFER) {
        configure_backup();
        c.physical=0;
        fresh_scan=true;
        hold_ms=0;
        check_power();
        hold_required=(power_level==UNKNOWN);
    }
    if (c.queued && p[0]==BLOCK && c.next==1 && safety.mode && !safety.complete) {
        c.queued=false; c.state=FAULT; c.last_error=9; return;
    }
    if (cold_recovery && c.queued && p[0]==BLOCK && c.next==1 && power_level<=LOW_PERCENT) {
        c.queued=false; c.state=FAULT; c.last_error=5; return;
    }
    service();
}
static BOUNDARY unsigned response(uint8_t *out, bool completed) {
    if (selected==SNAP_MODE) {
        out[0]=selected; out[1]=c.state==READY && c.next==1 ? safety.mode : 255;
        return 2;
    }
    if (selected==SNAP_RESULT) {
        if (c.state==READY && c.next==1) copy(out,safety.reply,SNAP_REPLY);
        else clear(out,SNAP_REPLY);
        return SNAP_REPLY;
    }
    if (selected>=0x18 && selected<=0x1e) {
        out[0]=selected;
        switch (selected) {
        case 0x18: out[1]=4; break;
        case 0x19: out[1]=31; break; // bit 4: backup handshake
        case 0x1a: out[1]=device_ok()?*(volatile const uint16_t *)FLASHSIZE_BASE:0; break;
        case 0x1b: out[1]=reason; break;
        case 0x1c: out[1]=c.last_error; break;
        case 0x1d: out[1]=c.version?trial_state():4; break;
        default: out[1]=power_level;
        }
        return 2;
    }
    if (selected==ACTIVE_SESSION && session) {
        out[0]=ACTIVE_SESSION; out[1]=2; return 2;
    }
    if (selected==0x14) { put16(out,device_ok()?0x1041:0); return 2; }
    return read_reg(selected,out,selected==STATE_REG?STATUS:2,completed);
}
/* Selector/write followed by STOP, just like RD3. Never change flash at
 * ADDR or on partial frames. Do not lose a pending boot key on a short read. */
static BOUNDARY void poll_bus(void) {
    uint32_t s=I2C1->SR1;
    if (s & (I2C_SR1_BERR|I2C_SR1_OVR|I2C_SR1_ARLO)) { bus_init(); return; }
    if (s&I2C_SR1_AF) {
        I2C1->SR1=(uint16_t)~I2C_SR1_AF;
        if (reading && sent>=size && selected==FIFO_REG) response(tx,true);
        reading=active=false;
        return;
    }
    if (s&I2C_SR1_ADDR) {
        reading=(I2C1->SR2&I2C_SR2_TRA)!=0;
        active=true; received=sent=0;
        if (reading) size=response(tx,false);
        return;
    }
    if (active && reading && (s&I2C_SR1_TXE)) {
        I2C1->DR=sent<size ? tx[sent] : 0;
        sent++;
    }
    if (active && !reading && (s&I2C_SR1_RXNE)) {
        uint8_t x=I2C1->DR;
        if (received<FRAME) rx[received]=x;
        if (received<=FRAME) received++;
        if (s&I2C_SR1_BTF) return;
    }
    if (s&I2C_SR1_STOPF) {
        I2C1->CR1=I2C_CR1_PE|I2C_CR1_ACK;
        if (active && !reading) transaction(rx,received);
        active=reading=false;
    }
}

static BOUNDARY void sample_keys(void) {
    static unsigned last, candidate, stable;
    unsigned k=scan();
    if (k!=ENTER || c.state!=ASK) hold_ms=0;
    if (fresh_scan || candidate!=k) { fresh_scan=false; candidate=k; stable=0; }
    else if (stable<12) stable++;
    else if (cold_recovery && k==ENTER && c.state==ASK && c.released && last!=k) {
        if (!hold_ms) check_power();
        if (power_level<=LOW_PERCENT) { c.last_error=5; last=k; return; }
        if (!hold_required && power_level==UNKNOWN) { c.last_error=8; last=k; return; }
        if (hold_required && ++hold_ms<2000) return;
        if (hold_ms) check_power();
        last=k;
        if (power_level<=LOW_PERCENT) { c.last_error=5; return; }
        button(k);
    }
    else if (last!=k || (!k && c.state==ASK && !c.released)) {
        last=k;
        if (k<=255) button(k);
    }
}
static BOUNDARY NORETURN void listen(void) {
    unsigned age=0;
    for (;;) {
        IWDG->KR=0xaaaa;
        poll_bus();
        if (!(SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk)) continue;
        step_time(1);
        idle_poll(1);
        if (!active) age=0;
        else if (++age>=150) { bus_init(); age=0; }
        sample_keys();
    }
}

NORETURN __attribute__((used)) void boot(unsigned warm, uint32_t levels) {
    for (uint32_t *p=&_zero;p<&_end;p++) *p=0;
    session=(warm==2);
    lighting=levels & 0xffffu;
    SysTick->CTRL=0;
    for (unsigned i=0;i<2;i++) {
        NVIC->ICER[i]=~0u; NVIC->ICPR[i]=~0u;
    }
    SCB->ICSR=SCB_ICSR_PENDSTCLR_Msk|SCB_ICSR_PENDSVCLR_Msk;
    SCB->VTOR=BASE;
    __DSB(); __ISB();
    if (warm) {
        /* Release the previous slave before the next probe. */
        RCC->APB1RSTR|=RCC_APB1RSTR_I2C1RST;
        RCC->APB1RSTR&=~RCC_APB1RSTR_I2C1RST;
    }
    RCC->CR|=RCC_CR_HSION;
    while (!(RCC->CR&RCC_CR_HSIRDY)) {}
    RCC->CFGR&=~RCC_CFGR_SW;
    while (RCC->CFGR&RCC_CFGR_SWS) {}
    RCC->CFGR=0;
    pins();
    if (!warm) {
        /* Hold PICO_EN low during cold validation. RD3 will raise it
           in setup(), or we will after enabling the recovery slave. */
        GPIOA->BRR=1u<<13;
        gpio_mode(GPIOA,13,2);
        AFIO->MAPR=AFIO_MAPR_SWJ_CFG_DISABLE;
    }
    unsigned k=scan();
    bool force=k==((F1<<8)|F4);
    unsigned route=cold_start(k==F3?F3:0,warm||force,true);
    cold_recovery=!warm;
    power_level=UNKNOWN;
    reason=warm?0:(!c.version?2:force?1:0);
    /* PICO_EN stays low while the resident restores the last good
     * BIOS. Cold F1+F4 deliberately enters manual recovery instead. */
    if (!warm && !force && (!c.version || trial_state()==2) && high_device() &&
        get16(flash+LOCKED)==VALID) {
        gauge_init();
        if (power_level>LOW_PERCENT && power_level!=UNKNOWN) {
            if (restore_copy()) enter_rd3(BASE+FIRST);
            c.version=installed();
            c.last_error=10;
        } else c.last_error=power_level==UNKNOWN ? 8 : 5;
        route=2; c.rescue=true; c.hotkey=k==F3?F3:F1;
    }
    if (route==1) {
        if (prepare_trial()) enter_rd3(BASE+FIRST);
        c.rescue=true; c.hotkey=k==F3?F3:F1;
        reason=3;
    }
    if (c.version && trial_state()==2) reason=3;
    if (cold_recovery) gauge_init();
    if (warm) c.hotkey=0;
    GPIOA->BRR=(1u<<14);
    gpio_mode(GPIOA,14,2); // mute
    gpio_mode(GPIOC,10,4); // leave GP9 floating
    /* In-session, the hardware PWM continues with its original duty cycle.
     * Cold rescue must be readable even with a completely invalid BIOS. */
    if (!session) {
        GPIOC->BRR=1u<<8;
        gpio_mode(GPIOC,8,2);
        GPIOA->BSRR=1u<<8;
        gpio_mode(GPIOA,8,2);
    }
    bus_init();
    SysTick->LOAD=7999;
    SysTick->VAL=0;
    SysTick->CTRL=SysTick_CTRL_ENABLE_Msk|SysTick_CTRL_CLKSOURCE_Msk;
    GPIOA->BSRR=1u<<13;
    gpio_mode(GPIOA,13,2);
    listen();
}
#define ENTRY(mode) __asm__("cpsid i\nldr r1,=0x20005000\nmsr msp,r1\nmovs r0,#" #mode "\nb boot")
__attribute__((naked)) void reset_handler(void) { ENTRY(0); }
__attribute__((naked)) static void warm_handler(void) { ENTRY(1); }

__attribute__((naked)) static void session_handler(uint32_t levels) {
    __asm__("cpsid i\nmov r1,r0\nldr r2,=0x20005000\nmsr msp,r2\nmovs r0,#2\nb boot");
}

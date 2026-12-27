// The BREADS status LED: one WS2812B, GRB order, 800 kHz. StatusLed is the LED on
// D5, StatusLedOn<12> one on D12. Each drives its pin as an output, so use StatusLed
// only on a board that has the LED on D5: on some boards D5 is another signal
// (Slice_DCMT gen1 uses it for motor 1's direction).
//
// The pin is a template argument, not a run-time one, since the bit loop writes
// the port with out, which takes a fixed address.
//
// The bit loop is cycle-counted at 16 MHz, 62.5 ns a cycle. The boards carry two
// parts, the side-emitting WS2812B-4020 and, on older boards, the WS2812B in a
// 5050 package. In ns, with the limits of the 4020's data sheet and of the two
// WS2812B sheets, whose editions differ, and of the SK6812SIDE-A's:
//
//             cycles     ns  WS2812B-4020   WS2812B, 5050         SK6812SIDE-A
//   0, high        5    312       220-380   220-380   250-550     250-400
//   0, low        15    937      580-1000  750-1600  700-1000     800 or more
//   1, high       13    812      580-1000  750-1600   650-950     700-1000
//   1, low        10    625      580-1000   220-420   300-600     250 or more
//
// The SK6812SIDE-A, a second source, also asks for 1200 ns or more for a whole
// bit: 1250 and 1437 here. Only the low of a 1 cannot meet all of them. It meets
// the 4020's: too long is the harmless side, since a low ends a frame only after
// 50 us (280 us on the 4020). For the same reason the longer low between two
// bytes does no harm.
//
// out, nop, sbrs, lsl, brcc, rjmp, dec and brne take the same cycles on the
// ATmega328P (AVRe) and the ATmega4809 (AVRxt), so one loop serves both; st
// would not, which is why the port is written with out.
//
// No test in this repository measures these times: the host tests replace the
// loop, and CI only compiles it. After a change here, count the cycles in the
// disassembly or run the firmware in a simulator.
//
// Interrupts are off for a frame, 32 to 37 us by its colour: less than a
// character at 115200 baud (87 us). StatusLed writes only when the
// state changes.
#ifndef BSC_STATUS_LED_H
#define BSC_STATUS_LED_H

#include <stdint.h>

#if defined(BSC_HOST_TEST)
// Host tests: frames are recorded instead of sent.
inline uint8_t bsc_host_led_frame[3];
inline int bsc_host_led_writes;
inline int bsc_host_led_pin = -1; // that begin() has made an output
#else
#include <Arduino.h>

#if F_CPU != 16000000L
#error "bsc_status_led.h is cycle-counted for 16 MHz"
#endif

// D0 to A5: the I/O address of the pin's output register, times 8, plus its bit.
// The direction register is one address below it on both.
#if defined(__AVR_ATmega4809__)
constexpr uint8_t bsc_status_led_pins[] = { // the Nano Every
    0x09 << 3 | 5, 0x09 << 3 | 4, 0x01 << 3 | 0, 0x15 << 3 | 5, 0x09 << 3 | 6, // PC5 PC4 PA0 PF5 PC6
    0x05 << 3 | 2, 0x15 << 3 | 4, 0x01 << 3 | 1, 0x11 << 3 | 3, 0x05 << 3 | 0, // PB2 PF4 PA1 PE3 PB0
    0x05 << 3 | 1, 0x11 << 3 | 0, 0x11 << 3 | 1, 0x11 << 3 | 2, 0x0D << 3 | 3, // PB1 PE0 PE1 PE2 PD3
    0x0D << 3 | 2, 0x0D << 3 | 1, 0x0D << 3 | 0, 0x15 << 3 | 2, 0x15 << 3 | 3, // PD2 PD1 PD0 PF2 PF3
};
#elif defined(__AVR_ATmega328P__)
constexpr uint8_t bsc_status_led_pins[] = { // the Nano
    0x0B << 3 | 0, 0x0B << 3 | 1, 0x0B << 3 | 2, 0x0B << 3 | 3, 0x0B << 3 | 4, // PD0 to PD4
    0x0B << 3 | 5, 0x0B << 3 | 6, 0x0B << 3 | 7, 0x05 << 3 | 0, 0x05 << 3 | 1, // PD5 to PD7, PB0, PB1
    0x05 << 3 | 2, 0x05 << 3 | 3, 0x05 << 3 | 4, 0x05 << 3 | 5, 0x08 << 3 | 0, // PB2 to PB5, PC0
    0x08 << 3 | 1, 0x08 << 3 | 2, 0x08 << 3 | 3, 0x08 << 3 | 4, 0x08 << 3 | 5, // PC1 to PC5
};
#else
#error "bsc_status_led.h supports the ATmega328P and ATmega4809 only"
#endif
#endif

namespace bsc
{

// The LED on Pin: 3 to 13 for D3 to D13, 14 to 19 for A0 to A5.
template <uint8_t Pin>
class StatusLedOn
{
    static_assert(Pin >= 3, "D0 and D1 are the serial port, D2 is the e-stop input");
    static_assert(Pin <= 19, "the status LED takes D3 to D13 and A0 to A5");

public:
    enum State : uint8_t
    {
        Boot,    // blue, through the boot wait
        Running, // green
        EStop,   // red, while the e-stop is held
        Hold,    // amber, a firmware hold: a command-watchdog trip or a
                 // latched fault
    };

    // The main loop's state: red while the e-stop is held, amber while the
    // Slice holds on its own, green otherwise. Red wins over amber.
    static State stateFor(bool estopHeld, bool hold)
    {
        if (estopHeld)
            return EStop;
        return hold ? Hold : Running;
    }

    // Drives the pin low as an output.
    void begin()
    {
#if defined(BSC_HOST_TEST)
        bsc_host_led_pin = Pin;
#else
        _SFR_IO8(Out) &= (uint8_t)~Mask;
        _SFR_IO8(Out - 1) |= Mask;
#endif
    }

    // Shows the state's colour, if it differs from the last one shown.
    void set(State s)
    {
        if (s == last_)
            return;
        last_ = s;
        switch (s)
        {
        case Boot:
            show(0, 0, 50);
            break;
        case Running:
            show(0, 25, 0);
            break;
        case EStop:
            show(50, 0, 0);
            break;
        case Hold:
            // The WS2812B's green die is about twice as bright as its red
            // (datasheet typicals), so about 3:1 red to green in drive mixes
            // near 590 nm. Worked from the datasheet, not seen on a board.
            show(50, 16, 0);
            break;
        }
    }

    // Sends one colour, unconditionally.
    static void show(uint8_t r, uint8_t g, uint8_t b)
    {
        const uint8_t frame[3] = {g, r, b};
#if defined(BSC_HOST_TEST)
        for (uint8_t i = 0; i < 3; i++)
            bsc_host_led_frame[i] = frame[i];
        bsc_host_led_writes++;
#else
        const uint8_t sreg = SREG;
        cli();
        // Read the port with interrupts off, so the frame rewrites the other
        // pins on it with the values they already hold.
        const uint8_t hi = _SFR_IO8(Out) | Mask;
        const uint8_t lo = _SFR_IO8(Out) & (uint8_t)~Mask;
        for (uint8_t i = 0; i < 3; i++)
        {
            uint8_t v = frame[i];
            uint8_t n;
            asm volatile(
                "ldi  %[n], 8\n"
                "1:\n\t"
                "out  %[port], %[hi]\n\t" // 0: high
                "nop\n\tnop\n\tnop\n\t"
                "sbrs %[v], 7\n\t"
                "out  %[port], %[lo]\n\t" // 5: low for a 0 bit
                "lsl  %[v]\n\t"
                "brcc 2f\n\t" // a 0 bit is low already
                "nop\n\tnop\n\tnop\n\tnop\n\tnop\n\t"
                "out  %[port], %[lo]\n\t" // 13: low for a 1 bit
                "rjmp 3f\n"
                "2:\n\t"
                "nop\n\tnop\n\tnop\n\tnop\n"
                "3:\n\t"
                "nop\n\tnop\n\tnop\n\tnop\n\t"
                "dec  %[n]\n\t"
                "brne 1b\n\t" // next bit: 20 after a 0, 23 after a 1
                : [v] "+r"(v), [n] "=&d"(n)
                : [port] "I"(Out), [hi] "r"(hi), [lo] "r"(lo));
        }
        SREG = sreg;
#endif
    }

private:
#if !defined(BSC_HOST_TEST)
    static constexpr uint8_t Out = bsc_status_led_pins[Pin] >> 3;
    static constexpr uint8_t Mask = 1 << (bsc_status_led_pins[Pin] & 7);
#endif
    uint8_t last_ = 0xFF;
};

using StatusLed = StatusLedOn<5>;

} // namespace bsc

#endif

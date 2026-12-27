// The core's calls in the order a Slice makes them. The safe-state actions
// are placeholders: what a stop or a trip does is each Slice's own.
#include <avr/wdt.h>
#include <bread_slice_core.h>
#include <bsc_status_led.h>

static bsc::EStop estop(2);
static bsc::CommandWatchdog watchdog;
static bsc::StatusLed led; // on D5; bsc::StatusLedOn<12> for one on D12

static void driveOutputsSafe() {}

static void onEStop(bsc::EStop::Event e)
{
    if (e == bsc::EStop::Pressed)
        driveOutputsSafe();
    // Released: nothing resumes until the controller sends new commands.
}

void setup()
{
    wdt_disable();
    estop.begin();
    led.begin();
    led.set(bsc::StatusLed::Boot);
    Serial.begin(115200);
    // A bus receive handler would call watchdog.stamp(millis()) per frame,
    // and SET_WATCHDOG would call watchdog.arm(ms, millis()).
    bsc::bootWait(estop, 1000, onEStop, &watchdog);
    wdt_enable(WDTO_1S);
}

void loop()
{
    wdt_reset();
    onEStop(estop.poll(millis()));
    // A Slice with latched faults ORs them into the hold.
    led.set(bsc::StatusLed::stateFor(estop.asserted(), watchdog.tripped()));
    if (watchdog.check(millis()))
        driveOutputsSafe();

    static char line[16];
    static uint8_t n;
    while (Serial.available())
    {
        const char c = (char)Serial.read();
        if (c != '\n' && n < sizeof line - 1)
        {
            line[n++] = c;
            continue;
        }
        line[n] = '\0';
        n = 0;
        long ms;
        if (bsc::parseLong(line, 0, 65535, &ms))
            watchdog.arm((uint16_t)ms, millis());
        else
            Serial.println(F("Ignored: not a number in 0..65535"));
        break; // one line per loop pass
    }
}

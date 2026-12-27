# Changelog

Format: [Keep a Changelog](https://keepachangelog.com/). Versions follow
[semver](https://semver.org/); 0.x minors may break, and say so here.

## [Unreleased]

## [0.2.2] - 2026-12-27

Measured in the compiled code, in a simulated ATmega328P and by counting the
cycles for the ATmega4809. Not seen on a board.

### Added
- `bsc::StatusLedOn<Pin>`: the status LED on D3 to D13 or A0 to A5, chosen when
  the sketch is compiled. `bsc::StatusLed` is still the LED on D5.
  A forward declaration `class StatusLed;` no longer compiles: include the
  header.
- Host tests: `begin()` records its pin in `bsc_host_led_pin`.

### Fixed
- `bsc::StatusLed` keeps the line low for 625 ns after a 1 bit, not 500. The
  WS2812B-4020 data sheet asks for 580 ns to 1 us. The high of a 1 is now
  812 ns, before 750: that was the very minimum of one WS2812B sheet. A 0 bit
  is as before.

## [0.2.1] - 2026-12-02

Host-tested: `test_watchdog` covers a stamp 1 ms after the check's time, and
the same across the millis() wrap.

### Fixed
- `CommandWatchdog::check()` no longer trips a watchdog that is being fed
  (#6). The caller reads `nowMs` before `check()` masks interrupts, so an
  ISR's stamp could land 1 ms after it, and the unsigned elapsed time then
  read as 4294967295 ms. Elapsed is now signed, so a stamp newer than `nowMs`
  is fresh. That still holds across the millis() wrap.

## [0.2.0] - 2026-10-31

Host-tested only: the amber has not been seen on a board, and no Slice uses
either addition yet.

### Added
- `bsc::StatusLed`: a `Hold` state, amber (red 50, green 16), for a firmware
  hold: a command-watchdog trip or a latched fault. `StatusLed::stateFor()`
  picks the main loop's state, with red winning over amber. The amber value is
  worked from the WS2812B datasheet and has not been seen on a board.
- `bsc::EStop`: an input mode, `EStop(pin, EStop::NoPullUp)`, that asserts on
  LOW without the internal pull-up, for a Loaf that pulls an open line LOW.
  The existing constructor, with the pull-up, is unchanged and stays the
  default: today's Loafs need it.

## [0.1.0] - 2026-10-23

Host-tested only: no Slice uses it yet, and it has not run on a board.

### Added
- Repository skeleton: README, scope rules (linked to the BREADS spec), MPL-2.0
  licence, and the PlatformIO manifest.
- `bsc::EStop`: e-stop sampling with assert on one active sample, a
  25 ms release debounce, a press count, and `bsc::bootWait()`, which samples
  through the boot wait and restamps the command watchdog when it ends.
  Taken from Slice_DCMT and Slice_RLHT, which share the same logic; the
  restamp is new.
- `bsc::CommandWatchdog`: the timer and trip latch from both Slices. The
  timeout comparison now runs in the same interrupt-masked window as the
  latch.
- `bsc::StatusLed`: the single-pixel WS2812B driver from
  feastorg/Slice_DCMT#55, benched on a gen2 Nano and Nano Every on
  2026-10-20.
- `bsc::parseLong()` and `bsc::parseFloat()`: strict whole-token parsing for
  serial consoles.
- Host tests for every module, and CI that runs them and builds the example
  for the Nano and the Nano Every.

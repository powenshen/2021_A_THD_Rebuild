# MSPM0 display output plan

Branch: `feature/mspm0-display-output`

## Current state

- Core measurement path is running on MSPM0G3507.
- Serial command/log path uses `UART0` at 115200.
- `UART1` is already reserved in SysConfig at 38400 and can be used later for
  Bluetooth, serial screen, or another output module.
- Output formatting is centralized in `firmware_mspm0/user/output`, so display
  support should be added there instead of mixing display code into `app`.

## Candidate 1: OLED_M154_4P

Interface:

```text
GND
VCC
SCL
SDA
```

Confirmed display:

- Controller: SSD1309
- Resolution: 128x64
- Labelled I2C address: `0x78`

`0x78` is usually the 8-bit write address. The firmware uses the 7-bit I2C
address `0x3C`.

### Advantages

- Hardware wiring is simple.
- Does not depend on mobile phone software or Bluetooth pairing.
- Good enough for on-device validation and contest demonstration.
- Works even if Bluetooth module integration is delayed.

### Risks

- SSD1309 initialization may still need minor tuning if the module has a
  different charge-pump or COM pin configuration.
- `thd_measure.syscfg` now includes I2C1 on PB2/PB3; generated files will be
  refreshed by the normal makefile SysConfig step.
- Small OLED area may not fit every result at once. The UI should be compact.

### Recommended first display content

Use a compact static layout.

Top:

```text
THD38.7% F98.9K
```

Middle:

```text
one-cycle reconstructed waveform
```

Bottom:

```text
H1 1.00 H2 0.01
H3 0.33 H4 0.01
H5 0.20
```

The waveform is reconstructed from H1-H5 normalized amplitudes. The current
algorithm result does not include harmonic phase, so the displayed waveform is
an amplitude-based reconstruction rather than a phase-accurate raw waveform.

### Software structure

```text
user/
  drivers/
    ssd1309_i2c/
      ssd1309_i2c.c
      ssd1309_i2c.h
  output/
    thd_display.c
    thd_display.h
```

Layering:

- `platform/mspm0g3507`: I2C write primitive.
- `drivers/oled_i2c`: OLED command/data protocol and framebuffer.
- `output/thd_display`: converts `thd_algorithm_result_t` to display text.
- `app`: no OLED-specific code.

### SysConfig requirement

Add one I2C peripheral.

Selected pins follow common LP-MSPM0G3507 I2C examples:

- I2C peripheral: `I2C1`
- SCL: `PB2`, LaunchPad `J1_9`
- SDA: `PB3`, LaunchPad `J1_10`
- Speed: 400 kHz

Connection:

```text
OLED GND -> LaunchPad GND
OLED VCC -> LaunchPad 3V3 first; use 5V only if the module requires it
OLED SCL -> PB2 / J1_9
OLED SDA -> PB3 / J1_10
```

I2C requires pull-up resistors. LP-MSPM0G3507 documentation notes that PB2/PB3
on-board pull-ups are not soldered by default. Many OLED modules already include
pull-ups. If the screen does not respond, add external pull-ups such as 4.7 kOhm
to 3.3 V or populate the board pull-up resistors.

## Candidate 2: mobile app / Bluetooth

Likely implementation:

- External Bluetooth serial module connected to `UART1`.
- MSPM0 sends a text or framed result packet after each measurement.
- Phone app parses THD, frequency and harmonic ratios.

### Advantages

- Larger display area.
- Easy to show waveform, history, and detailed values.
- `UART1` is already present in the current SysConfig.

### Risks

- Hardware module type and voltage level are not confirmed.
- Connection method is not confirmed: HC-05/HC-06 classic Bluetooth, BLE UART,
  or another module.
- Phone-side software is an extra project and may take more time than OLED.
- Pairing and serial permissions can cause demonstration risk.

### Recommended protocol

Keep it line-oriented and compatible with the existing serial monitor:

```text
THD_RESULT,f=98891.59,thd=38.75,h2=0.013,h3=0.332,h4=0.013,h5=0.199
```

Later, waveform can be sent as a separate frame:

```text
THD_WAVE,n=64,v=...
```

## Recommendation

Use OLED first.

Reason:

- It is the shortest path to an independent display output.
- The current Bluetooth hardware details are not ready.
- The code can still keep `UART1` output as a parallel phone/Bluetooth-ready
  protocol.

Implementation order:

1. Add I2C1 PB2/PB3 to SysConfig.
2. Add minimal platform I2C write API.
3. Add SSD1309 init, clear, text draw, line draw and flush.
4. Call display output from `thd_output_ready()` and `thd_output_final()`.
5. Add optional UART1 result packet for future Bluetooth.

## Open questions

- Is OLED VCC tolerant of 3.3 V?
- What Bluetooth module will the hardware teammate use?
- Is the phone target classic Bluetooth SPP or BLE?

# THD Monitor Android App

Minimal Android Classic Bluetooth SPP client for the STM32 21A-1 rebuild.

## Use

1. Pair HC-05 in Android system Bluetooth settings.
2. Open this project with Android Studio.
3. Build and install `app`.
4. Select the paired HC-05 device.
5. Press `Connect`.
6. Press `Measure`.

The app sends ASCII `X` and parses firmware lines in this format:

```text
$A21,f,fs,amp,h2,h3,h4,h5,thd_percent
```

The parser ignores other UART traffic, including debug logs and LCD binary frames.

## Notes

- The project does not include a Gradle wrapper.
- Android 12 and newer require the `BLUETOOTH_CONNECT` runtime permission.
- HC-05 should be configured for `115200 8N1` to match the current firmware baseline.

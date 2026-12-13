# Magic reference: every odd constant in the C3 firmware

Scope: `src/*.c`, `src/*.h`, `sdkconfig.defaults`, `CMakeLists.txt`.
The radar CLI commands use the TI mmWave SDK 3.x out-of-box demo syntax (`xwr18xx_mmw_aop_demo`).
Derived numbers (range, velocity) are calculated from the values below. They are not measured.

---

## 1. Radar chirp configuration (`RADAR_CFG[]` in `awr1843_drv.c`)

`awr1843_config()` first sends `sensorStop`, then `flushCfg`, then each line in order. The radar must answer every line with `Done`.

### Control commands (sent outside the list)

- `sensorStop`: stops the chirping and frame output. It is sent first, because after a C3 reboot the radar may still be streaming.
- `flushCfg`: deletes the radar's stored configuration so the list below starts from a clean state.
- `sensorStart`: applies the configuration, runs RF calibration and starts sending frames. This takes up to 3 s, hence `START_TIMEOUT`.
- `\r\n` (empty line): used as a probe. The CLI answers any line with its prompt, whatever state it is in.

### `dfeDataOutputMode 1`
Sets how the front end groups chirps.
- `1`: frame-based chirps (normal mode). `2` would be continuous wave and `3` the advanced frame config.

### `channelCfg 15 7 0`
Selects which antennas are switched on.
- `15` (0b1111): RX antennas 1–4 all enabled.
- `7` (0b111): TX antennas 1–3 all enabled. With 3 TX × 4 RX the radar gets 12 virtual antennas, which gives both azimuth and elevation.
- `0`: no cascading (single chip).

### `adcCfg 2 1`
Sets the ADC output format.
- `2`: 16-bit samples.
- `1`: complex 1x output (I and Q, image band filtered out). `0` would be real-only and `2` complex 2x.

### `adcbufCfg -1 0 1 1 1`
Sets how samples are stored in the ADC buffer.
- `-1`: apply to all subframes (the only valid value in legacy frame mode).
- `0`: complex samples (must match `adcCfg`).
- `1`: sample swap, with Q in the LSB and I in the MSB.
- `1`: non-interleaved channels (each RX in its own block).
- `1`: chirp threshold. The buffer hands over data after every single chirp (ping-pong).

### `profileCfg 0 77 8 7 18.64 0 0 100 1 133 12499 0 0 30`
Defines the shape of one chirp. This is the most important line.
- `0`: profile ID (referenced by `chirpCfg`).
- `77`: start frequency in GHz.
- `8`: idle time between chirps in µs.
- `7`: ADC start time in µs after the ramp starts (lets the synthesiser settle).
- `18.64`: ramp end time in µs (the length of the frequency sweep).
- `0`: TX output power back-off code (0 = full power).
- `0`: TX phase shifter (not used).
- `100`: frequency slope in MHz/µs. It was raised on purpose from TI's 30. At 30 MHz/µs a target at 0.5 m gives a 100 kHz beat, which is below the 175/350 kHz high-pass, so anything closer than ~1.75 m disappeared. At 100 MHz/µs, 0.5 m gives 333 kHz.
- `1`: TX start time in µs.
- `133`: ADC samples per chirp. The demo zero-pads this to a 256-point range FFT.
- `12499`: ADC sample rate in ksps (≈12.5 Msps).
- `0`: high-pass filter 1 corner, where 0 = 175 kHz.
- `0`: high-pass filter 2 corner, where 0 = 350 kHz.
- `30`: RX gain in dB.

Derived values:
- Sampling window: 133 / 12.499 Msps = 10.64 µs, so the sampled bandwidth is 1.064 GHz.
- Range resolution: c / 2B = 0.141 m.
- Maximum range: fs·c / (2·slope) = 18.75 m.
- RF sweep: 77.00–78.86 GHz.

### `chirpCfg 0 0 0 0 0 0 0 1` / `chirpCfg 1 1 0 0 0 0 0 2` / `chirpCfg 2 2 0 0 0 0 0 4`
Defines three chirps, one per TX antenna. This is TDM-MIMO: the TX antennas take turns.
- First two values: chirp start and end index (each line defines one chirp: 0, 1, 2).
- 3rd value `0`: uses profile 0.
- 4th–7th values `0 0 0 0`: per-chirp variation of start frequency, slope, idle time and ADC start time (none).
- Last value: TX enable mask. `1` = TX1, `2` = TX2, `4` = TX3.

### `frameCfg 0 2 32 0 100 1 0`
Groups the chirps into frames. The `100` is inserted from `AWR1843_FRAME_PERIOD_MS` with the `AWR1843_STR()` macro.
- `0`: first chirp index in the loop.
- `2`: last chirp index in the loop (so chirps 0, 1, 2 form one loop).
- `32`: number of loops per frame, which gives 96 chirps per frame and 32 Doppler bins.
- `0`: number of frames, where 0 = run forever.
- `100`: frame period in ms (10 frames per second).
- `1`: trigger select, where 1 = software trigger (`sensorStart`).
- `0`: frame trigger delay in ms.

Derived values:
- Chirp period: 8 + 18.64 = 26.64 µs.
- One TDM loop: 3 × 26.64 = 79.92 µs.
- Maximum unambiguous velocity: λ / (4·79.92 µs) = ±12.18 m/s.
- Velocity resolution: 24.36 / 32 = 0.76 m/s.
- Active chirping time per frame: 96 × 26.64 µs = 2.56 ms out of 100 ms.

### `lowPower 0 0`
Sets the ADC power mode.
- `0`: unused (must be 0).
- `0`: regular ADC mode. `1` would be low-power ADC mode.

### `guiMonitor -1 1 0 0 0 0 0`
Selects which data the radar puts in each output frame (as TLVs).
- `-1`: all subframes.
- `1`: detected points plus side info (SNR/noise). This is the TLV type 1 point list the firmware forwards.
- `0`: no log-magnitude range profile.
- `0`: no noise profile.
- `0`: no range-azimuth heatmap.
- `0`: no range-Doppler heatmap.
- `0`: no statistics/timing TLV.

These large outputs are switched off so a frame stays at 224–352 B.

### `cfarCfg -1 0 2 8 4 3 0 15 1` (range direction)
Sets the CFAR detector that decides which range bins hold a target.
- `-1`: all subframes.
- `0`: processing direction, where 0 = range.
- `2`: CFAR mode, where 2 = CASO (smallest-of cell averaging).
- `8`: noise window length in cells.
- `4`: guard length in cells next to the cell under test.
- `3`: divide shift (2³ = 8, the averaging divisor).
- `0`: cyclic/wrap-around off (range does not wrap).
- `15`: detection threshold in dB above the noise estimate.
- `1`: peak grouping on (adjacent detections merge into one).

### `cfarCfg -1 1 0 4 2 3 1 15 1` (Doppler direction)
The same detector, run on the velocity axis.
- `-1`: all subframes.
- `1`: processing direction, where 1 = Doppler.
- `0`: CFAR mode, where 0 = CA (cell averaging).
- `4`: noise window length.
- `2`: guard length.
- `3`: divide shift (2³ = 8 = 2 × 4 noise cells).
- `1`: cyclic on, because velocity wraps around.
- `15`: threshold in dB.
- `1`: peak grouping on.

### `multiObjBeamForming -1 1 0.5`
Allows two objects at the same range and speed but different angles.
- `-1`: all subframes.
- `1`: enabled.
- `0.5`: a second angle peak is reported if it is at least 0.5 × the strongest peak.

### `clutterRemoval -1 0`
Static clutter removal (subtracts zero-velocity returns).
- `-1`: all subframes.
- `0`: disabled, so stationary objects stay visible.

### `calibDcRangeSig -1 0 -5 8 256`
Compensation for the DC/antenna-coupling spike near range 0.
- `-1`: all subframes.
- `0`: disabled (the remaining values are ignored).
- `-5`: first (negative) range bin to compensate.
- `8`: last (positive) range bin to compensate.
- `256`: number of chirps averaged to estimate the spike.

### `extendedMaxVelocity -1 0`
Velocity disambiguation beyond ±vmax.
- `-1`: all subframes.
- `0`: disabled.

### `lvdsStreamCfg -1 0 0 0`
Raw data streaming over the LVDS high-speed port.
- `-1`: all subframes.
- `0`: no HSI header.
- `0`: no data format (no ADC streaming).
- `0`: no software (user) data streaming.

### `compRangeBiasAndRxChanPhase 0.0 1 0 1 0 … (12 pairs)`
Static calibration corrections applied to every frame.
- `0.0`: range bias in metres, subtracted from every range.
- Then 12 pairs of `re im`, one per virtual antenna (3 TX × 4 RX). Each pair is `1 0` = 1 + 0j, so no phase or gain correction is applied.

### `measureRangeBiasAndRxChanPhase 0 1.5 0.2`
Calibration mode that measures the values above using a reflector.
- `0`: disabled.
- `1.5`: expected reflector distance in m.
- `0.2`: search window in m around that distance.

### `CQRxSatMonitor 0 3 4 31 0`
Chirp-quality monitor that detects RX saturation.
- `0`: profile 0.
- `3`: saturation monitor mode select.
- `4`: primary slice duration.
- `31`: number of slices across the chirp.
- `0`: RX channel mask (0 = none excluded).

It is required by the CLI, but it is switched off by `analogMonitor`.

### `CQSigImgMonitor 0 65 4`
Chirp-quality monitor for signal and image band energy.
- `0`: profile 0.
- `65`: number of slices.
- `4`: samples per slice.

It is required by the CLI, but it is switched off by `analogMonitor`.

### `analogMonitor 0 0`
Turns the two monitors above on or off.
- `0`: RX saturation monitor off.
- `0`: signal/image band monitor off.

### `aoaFovCfg -1 -90 90 -90 90`
Angle field-of-view filter on detected points.
- `-1`: all subframes.
- `-90 90`: minimum and maximum azimuth in degrees.
- `-90 90`: minimum and maximum elevation in degrees.

These values cover the full view, so nothing is filtered by angle.

### `cfarFovCfg -1 0 0 18`
Range filter on detected points.
- `-1`: all subframes.
- `0`: direction, where 0 = range.
- `0 18`: only points between 0 and 18 m are reported (just under the 18.75 m maximum).

### `cfarFovCfg -1 1 -12.18 12.18`
Velocity filter on detected points.
- `-1`: all subframes.
- `1`: direction, where 1 = Doppler.
- `-12.18 12.18`: minimum and maximum velocity in m/s. This is exactly the ±vmax calculated above, so nothing is filtered.

### `calibData 0 0 0`
Stores RF boot calibration in the radar's flash.
- `0`: do not save calibration.
- `0`: do not restore calibration (the radar calibrates fresh on every `sensorStart`).
- `0`: flash offset (unused).

---

## 2. Radar UART driver (`awr1843_drv.c` / `.h`)

- `AWR1843_MAX_FRAME_LEN 1024`: largest frame accepted. Real frames are 224–352 B; the TI PC tool allows 64 KiB.
- `AWR1843_FRAME_PERIOD_MS 100`: frame period. One number feeds both `frameCfg` and the C3's wake-up timing.
- `AWR1843_STR` / `AWR1843_STR2`: two-step preprocessor trick that turns the number `100` into the string `"100"` inside `frameCfg`.
- `MAGIC = 02 01 04 03 06 05 08 07`: the TI frame sync word (the 16-bit values 0x0102, 0x0304, 0x0506, 0x0708 sent little-endian). The parser hunts for it to find where a frame starts. All 8 bytes are different, so a mismatch can only restart at byte 0.
- `PROMPT "mmwDemo:/>"`: the radar CLI prompt. Seeing it means a command finished.
- `"Done"`: the radar's success reply to a CLI command.
- `HEADER_LEN 40`: TI frame header size: magic(8), version(4), totalPacketLen(4), platform(4), frameNumber(4), timeCpuCycles(4), numDetectedObj(4), numTLVs(4), subFrameNumber(4).
- `TOTAL_LEN_OFF 12`: byte offset of `totalPacketLen` (little-endian uint32) in the header.
- `BAUD 892857`: the radar's real baud rate. Its UART divides 200 MHz by an integer (200 MHz / (16 × 14)), so "921600" actually comes out as 892857 (−3.1 %). The C3 matches it exactly.
- `alt_bauds {921600, 115200}`: fallback speeds tried if 892857 gets no answer. 921600 is the nominal rate. 115200 means the radar still runs TI's stock firmware.
- `RADAR_UART UART_NUM_1`: the C3's second UART is used for the radar. UART0's default pins are reused, because the console is moved to USB.
- `UART_SCLK_XTAL`: the UART is clocked from the 40 MHz crystal. With the APB clock, the baud rate would drift when power management changes CPU frequency.
- `uart_driver_install(…, 4 * 1024, 0, …)`: RX buffer of 4 KiB (≈4 max frames); TX buffer 0 means writes block until sent.
- `s_rx[4 * 1024]`: reply buffer for CLI commands. It is large because `sensorStop`'s reply can arrive behind 1–2 frames still in flight.
- `CLI_TIMEOUT 1000 ms`: how long to wait for `Done` after a normal command.
- `CMD_RETRIES 2`: each CLI command is tried twice before failing.
- `START_TIMEOUT 3000 ms`: longer wait for `sensorStart`, which runs RF calibration first. It is tried once only.
- `"\r\n"` after each command: the radar CLI only executes a command on CR+LF; a bare `\n` only gets echoed.
- `memmem` instead of `strstr`: frames around `sensorStop` put 0x00 bytes in the reply, which would end a string search early.
- `cli_probe(500 ms, 3 tries)`: initial connect probe. Each try sends an empty line and waits 500 ms for the prompt.
- `cli_probe(300 ms, 2 tries)`: shorter probe per fallback baud rate.
- `vTaskDelay(50 ms)` + flush in `cli_probe`: CR and LF can each trigger a prompt, so it waits for the second one and throws it away.
- `sensorStop` + `vTaskDelay(200 ms)` in `connect`: stops a radar still streaming from before the reboot, then drains the leftover bytes.
- `len < 48 ? len : 48`: hexdumps in error logs are capped at the first 48 bytes.
- `cli_lock` mutex: commands and frames share one UART, so only one of them may use it at a time.
- `enabled = true` before `sensorStart`: the flag is set first, because the radar may have started even if its reply was lost.
- Switches `S1.1 ON, S1.2 OFF, S2.3 OFF, SW2`: EVM DIP switches that route the radar UART to header J7 instead of the on-board USB chip. SW2 is the reset button and must be pressed after any change.
- `J7 pin 1 / pin 2 / pin 3`: pin 1 = radar TX, pin 2 = radar RX, pin 3 = Bluetooth chip reset. Pin 3 is tied to GND so the BT chip doesn't drive the UART lines.
- `SINGLEUART` firmware: custom TI demo build that sends both CLI and frame data on one UART (stock uses two).

---

## 3. Board support (`bsp.h` / `bsp.c`)

### Pins
- `BSP_LED_GPIO GPIO_NUM_8`: the Super Mini's on-board blue LED.
- `BSP_LED_ACTIVE_LEVEL 0`: the LED is active-low (on when the pin is 0).
- `BSP_UART_RX GPIO_NUM_21`: C3 receives from radar TX (J7 pin 1), verified on hardware 2026-12-04.
- `BSP_UART_TX GPIO_NUM_20`: C3 transmits to radar RX (J7 pin 2).
- `BSP_pin_0…10` (no 8): free GPIOs. 8 is the LED. 11–17 are the internal SPI flash, 18/19 are USB, and 20/21 are the radar UART.

### Scheduler and tasks
- `BSP_SCHED_MAX_JOBS 8`: maximum number of periodic jobs at once.
- `BSP_SCHED_TASK_STACK 3072`: scheduler task stack in bytes.
- `BSP_SCHED_TASK_PRIO 5`: scheduler task priority (same as the other app tasks).
- `BSP_RADAR_TASK_STACK 4096`: radar stream task stack in bytes.
- `BSP_RADAR_TASK_PRIO 5`: radar stream task priority.
- `(int32_t)(now - next) >= 0`: tick comparison that stays correct when the tick counter wraps around.
- `j->next = now + period` when behind: if the scheduler fell behind, missed runs are skipped rather than run in a burst.
- Timing resolution: one FreeRTOS tick = 10 ms (`CONFIG_FREERTOS_HZ=100`).

### Radar stream timing
- `GUARD_MS 15`: the task wakes 15 ms before the next frame is expected (rounded down to whole ticks, so 15–25 ms early).
- `READ_TIMEOUT_MS 50`: once in sync, wait at most 50 ms for a frame.
- `pdMS_TO_TICKS(200)`: wait used when not in sync. It is longer than one frame period, so a frame is guaranteed to arrive within it.
- Rounding down when converting µs to ticks: waking early only costs a bit of awake time; waking late misses the frame.

### Power management
- `max_freq_mhz 160`: CPU runs at most at 160 MHz (the C3 maximum).
- `min_freq_mhz 40`: CPU drops to 40 MHz (the crystal speed) when idle.
- `light_sleep_enable false`: light sleep is temporarily off, because it kills the USB log. It must be restored to `true`.
- `ESP_PM_NO_LIGHT_SLEEP` lock `"bsp_no_sleep"`: while held, the chip cannot enter light sleep. It is held during every UART exchange, because UART RX stops in light sleep.
- `gpio_sleep_sel_en` / `GPIO_MODE_DISABLE` / `GPIO_PULLDOWN_ONLY` on GPIO20: during light sleep only, the TX pin to the radar is disconnected and pulled low. In active mode the UART drives it normally. The reason for pulling it low (rather than high) is not written down in the code or docs.
- The order (after `uart_set_pin`) matters: `uart_set_pin` resets the pin's sleep pull, so this must run after it.

### Memory
- `MALLOC_CAP_8BIT`: heap stats and allocations cover byte-addressable RAM only (normal `malloc` memory).

---

## 4. ESP-NOW link layer (`espnow_ll.c` / `.h`)

- `LL_MAX_FRAME 1024`: largest frame the link accepts (matches `AWR1843_MAX_FRAME_LEN`).
- `ESPNOW_CHANNEL 6`: Wi-Fi channel 6 (2437 MHz). All boards must use the same channel.
- `ESP_NOW_MAX_DATA_LEN` (250): maximum ESP-NOW payload per packet (v1 protocol).
- `LL_HDR_LEN 3`: per-packet header: `[0]` frame sequence number (wraps at 255), `[1]` packet index in the frame, `[2]` total packets in the frame.
- `LL_PAYLOAD_MAX` (247): radar bytes per packet, so a 352 B frame becomes 2 packets.
- `LL_QUEUE_DEPTH 4`: up to 4 frames can wait to be sent. Further frames are dropped with `ESP_ERR_NO_MEM`.
- `LL_SEND_TIMEOUT_MS 100`: wait at most 100 ms for the send-done callback, then drop the frame.
- `LL_TX_DEFAULT_QDBM 34`: TX power in 0.25 dBm units, so 34 = 8.5 dBm requested.
- `8 … 84` in `set_tx_power`: allowed TX power range in 0.25 dBm units (2–21 dBm).
- `LL_WAKE_INTERVAL_MS 100`: in connectionless power save the radio wakes every 100 ms, matching the radar frame period.
- `LL_WAKE_WINDOW_MS 5`: the radio stays awake 5 ms per wake-up to receive.
- `peer_mac 84:CC:A8:2B:E8:A0`: the NINA-W102 STA MAC on the MKR receiver. Every packet is unicast to it, so the radio gets a MAC-layer ACK and retries. Broadcast lost about 3% of frames. Change it if the receiver board is swapped.
- `WIFI_MODE_STA`: Wi-Fi in station mode, which ESP-NOW needs; it never connects to an access point.
- `WIFI_PROTOCOL_LR`: Espressif's proprietary Long Range mode (≈256–512 kbps, longer reach). The receiver must also enable LR, so normal Wi-Fi devices cannot hear it.
- `WIFI_SECOND_CHAN_NONE`: 20 MHz channel, no bonded second channel.
- `encrypt = false`: packets are sent in clear text.
- `xSemaphoreTake(s_send_sem, 0)` before each send: clears a late callback from an earlier timed-out packet so it isn't mistaken for the current one.
- TX task `"espnow_ll_tx"`, stack `4096`, priority `5`: the task that splits frames into packets and sends them.

---

## 5. App entry (`main.c`)

- `HEALTH_PERIOD_MS 10000`: the heap statistics are logged every 10 s.
- `RESTART_AFTER_FAIL_S 15`: after a fatal stage failure, the LED blinks for 15 s, then the board reboots.
- Stage numbers `1–7`: bring-up steps (BSP, NVS, radar UART, radar connect, radar config, link, stream). The number is also the LED blink count on failure.
- Blink timing `150 ms on, 250 ms off, 1500 ms pause`: one blink-code cycle.
- Retries:
  - Radar connect: 8 tries, 1000 ms apart (the radar may still be booting).
  - Radar config: 3 tries, 500 ms apart.
  - Link: 3 tries, 500 ms apart.
  - All other stages: 1 try.
- `stage_radar_uart` is not retried: `uart_driver_install` fails when called a second time.
- `ESP_ERR_NVS_NO_FREE_PAGES` / `ESP_ERR_NVS_NEW_VERSION_FOUND`: the NVS partition is full or has an old format. It is erased and re-initialised.
- LED solid on: streaming is running.

---

## 6. Build config (`sdkconfig.defaults`, `CMakeLists.txt`)

- `CONFIG_IDF_TARGET="esp32c3"`: build for the ESP32-C3.
- `CONFIG_PM_ENABLE=y`: enables dynamic frequency scaling and the power management locks.
- `CONFIG_FREERTOS_USE_TICKLESS_IDLE=y`: the chip can enter light sleep automatically when all tasks are idle.
- `CONFIG_FREERTOS_IDLE_TIME_BEFORE_SLEEP=3`: only sleep if idle for at least 3 ticks (30 ms).
- `CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG=y`: logs go over the built-in USB, which frees GPIO20/21 for the radar.
- `CONFIG_ESP_CONSOLE_SECONDARY_NONE=y`: no second log output on UART0.
- `CONFIG_UART_ISR_IN_IRAM=y`: the UART interrupt keeps running while flash cache is off (Wi-Fi start, NVS writes), so the RX FIFO doesn't overflow at 892857 baud.
- `CONFIG_ESP_MAIN_TASK_STACK_SIZE=4096`: larger `app_main` stack, because Wi-Fi init runs inside it.
- `CONFIG_FREERTOS_HZ=100` (IDF default, in `sdkconfig`): 100 ticks per second, so 1 tick = 10 ms.
- `cmake_policy(SET CMP0225 OLD)`: silences a harmless warning from ESP-IDF's bootloader build on newer CMake.
- `EXTRA_COMPONENT_DIRS src`: tells ESP-IDF that `src/` is a component (instead of the default `main/`).

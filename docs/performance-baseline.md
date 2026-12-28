# Cat and Ant performance baseline

Scope is the existing LCD-2 firmware on the Epic 0 branch. The benchmark uses synthetic pixels and the production scanline and formation code. It does not change firmware, saves or device settings. King and browser Camp are excluded.

## Source inspection

* The ST7789 profile sets a 240 × 320 panel, BGR order and 40 MHz SPI. Local Camp sets rotation 1 and uses a 320 × 240 coordinate space. Confirm orientation, color and touch on each physical panel.
* The camp renderer builds a 320-pixel RGB565 row (640 bytes). The previous-row comparison buffer is allocated in PSRAM with `ps_calloc` for 320 × 196 × 2 = 125,440 bytes. Allocation failure falls back to sending complete rows. The action area is drawn separately. Camp animation is scheduled by idle clip timing or a 120 ms fallback interval.
* The card dungeon renderer schedules draws no more often than every 66 ms. Its 160 × 84 RGB332 scene occupies 13,440 bytes inside the 15,120-byte scene array and expands to 320 × 168 RGB565. It uses two 640-byte rows while drawing scouts. The heap-allocated card clips contain 27,456 bytes of pixel arrays, excluding allocator overhead. Formation storage scales to 65 scouts.
* The optional animation cache is allocated in PSRAM and rejects lengths above 2 MiB. The older alternate attack loader also allocates up to 2 MiB in PSRAM. Check actual loaded sizes and fallback behavior on each device. The source prints `ESP.getPsramSize()` at startup, but compile-time flags do not establish installed capacity or available heap.
* At 40 Mbit/s, a full 153,600-byte RGB565 transfer has a theoretical payload floor of 30.72 ms. Sending 196 full rows takes at least 25.088 ms and sending the 168 dungeon rows takes at least 21.504 ms. These exclude commands, CPU work, bus contention and transfer gaps. Changed-row camp rendering can send less. The 66 ms and 120 ms gates are scheduling limits and do not establish delivered frame rate.

## Host benchmark

Compile `tests/frame_baseline.cpp` with C++17 and optimization from the repository root:

    g++ -O2 -std=c++17 -I firmware/cyd/include tests/frame_baseline.cpp -o frame-baseline
    ./frame-baseline

The run warms up for 10 frames and measures 120 frames per case using a steady clock. It reports median, 95th percentile and maximum milliseconds. Camp uses the real landscape, scout preparation and scanline painting at 320 × 192. The camp displays at most four roaming scouts even with 65 in the roster. Dungeon cases exercise formation motion and walking or attack scanline composition at 320 × 180. Synthetic sprites and blank background rows are used for dungeon. Counts cover 0, 4, 24 and 65 scouts.

This is a host CPU comparison aid. It excludes the full firmware's leader composition, overlays, LCD transfers, SD, Wi-Fi and scheduler. The dungeon benchmark also excludes the room and hero composition. Host timings cannot predict ESP32 frame times. Record machine, compiler, flags and repeat runs when comparing changes.

### 2026-12-28 host sample

Windows x64, Intel family 6 model 165, Zig C++ 0.13, `-O2`. Values are median / p95 in milliseconds from one run. The synthetic 192-row camp and 180-row dungeon workloads differ from the firmware's 196-row camp and 168-row card region.

| Scouts | Camp | Dungeon walk | Dungeon battle |
| ---: | ---: | ---: | ---: |
| 0 | 0.275 / 0.390 | 0.002 / 0.002 | 0.002 / 0.002 |
| 4 | 0.326 / 0.482 | 0.027 / 0.027 | 0.216 / 0.241 |
| 24 | 0.348 / 0.555 | 0.164 / 0.187 | 1.284 / 1.965 |
| 65 | 0.363 / 0.586 | 0.356 / 0.500 | 2.487 / 2.796 |

The synthetic attack fixture uses one frame and omits alternate and special art. These timings exercise representative scanline loops, and are not a worst-case bound.

## Private compilation

Local PlatformIO 6.1.19 / espressif32 6.9.0 build of firmware at `d8c03e8`, using the existing private workspace inputs. The subsequent PR revision adds a host-only migration header without changing the firmware entry point. The private inputs were not checked against the M920 manifest, so this is local compilation evidence and does not replace the authorized runner's release validation.

| Target | Application image | PlatformIO flash usage | Static RAM |
| --- | ---: | ---: | ---: |
| Ant | 1,222,848 bytes | 1,222,481 / 1,966,080 bytes (62.2%) | 127,036 / 327,680 bytes (38.8%) |
| Cat | 1,226,336 bytes | 1,225,973 / 1,966,080 bytes (62.4%) | 127,036 / 327,680 bytes (38.8%) |

PlatformIO static RAM includes linked data and does not measure runtime free heap or PSRAM. Its generic board description reports an 8 MB/no-PSRAM DevKit; the project enables PSRAM and configures a 16 MB flash upload size. Verify installed capacity on hardware. The application partition is 1,966,080 bytes per OTA slot.

## Physical acceptance

For each device, record firmware revision, panel rotation/color, PSRAM detected and free/largest internal and PSRAM blocks at boot and during camp, maximum roster, dungeon battle and rescue. Verify no allocation failure or reset, working touch and responsive menus. Measure frame completion intervals and render/transfer time separately over at least 30 seconds per scene, reporting median, p95 and dropped or stalled frames. Include Wi-Fi/OTA idle operation, card present/absent and return travel. Capture observations per board and compare against the baseline before accepting later epics. Instrumentation or flashing requires separate authorization.

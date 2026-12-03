# Pre-build fix for esp_dmx 4.1.0.
#
# hal/uart.c and hal/gpio.c guard the DMX_NUM_2 table entry with
#   #if DMX_NUM_MAX > 2
# but DMX_NUM_MAX is an enum constant, which the preprocessor evaluates as 0.
# The entry for UART2 is therefore never initialised and using DMX_NUM_2
# crashes with a null UART pointer. Replace the guard with the SoC macro.
import os

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

BROKEN = "#if DMX_NUM_MAX > 2"
FIXED = "#if SOC_UART_NUM > 2"

hal_dir = os.path.join(env.subst("$PROJECT_LIBDEPS_DIR"), env.subst("$PIOENV"),  # noqa: F821
                       "esp_dmx", "src", "dmx", "hal")
for name in ("uart.c", "gpio.c"):
    path = os.path.join(hal_dir, name)
    if not os.path.isfile(path):
        continue
    with open(path, "r", encoding="utf-8") as f:
        src = f.read()
    if BROKEN in src:
        with open(path, "w", encoding="utf-8") as f:
            f.write(src.replace(BROKEN, FIXED))
        print("patch_esp_dmx: fixed DMX_NUM_2 guard in " + name)

# Pico 2 W Wi-Fi provisioning — Satchel/OS 7.0

Wi-Fi, NTP, Internet Radio, Navigator, Depot and wireless HB Link require Pico 2 W. The main-only 7.0 release UF2 does not bundle the separately licensed CYW43 WLAN/CLM firmware. Existing correctly provisioned boards normally retain that partition when updating; do not repeat provisioning or erase flash unnecessarily. For a fresh board or one missing the partition, use the pinned upstream SDK and the project helper below. Back up data and keep the known-good release UF2.

Install the build prerequisites from [installation guide](INSTALL.md) and picotool. From the source root run `make picocalc-sdk` (without an externally set PICO_SDK_PATH) to obtain the pinned SDK and apply the project patch. Then:

```sh
export PICO_SDK_PATH="$PWD/picocalc/pico-sdk"
cmake -S tools/wifi-provision -B build/wifi-provision -DPICO_BOARD=pico2_w -DPICO_PLATFORM=rp2350-arm-s
cmake --build build/wifi-provision
```

Flash the released main-only Pico 2 W UF2 via BOOTSEL first. Re-enter BOOTSEL and use the data-capable USB connection and picotool to provision the generated separate image:

```sh
picotool load -u -v -x build/wifi-provision/qa_wifi_firmware.uf2
```

Do not flash the helper executable itself; use only the separate `qa_wifi_firmware.uf2` output. Preserve existing data during normal updates. On the PicoCalc run `version`, `wifi scan`, `wifi once` (or `wifi connect` to save a network), `wifi status`, `ifconfig`, `ntp` and `date`. If HTTPS fails, check the device clock and trusted PEM CA at `/CA.CRT`; Gemini may use `/GEMINI.CRT`, Remote Console uses its dedicated `/RCON.CRT`. Obtain certificates through a trusted channel, not from an unverified endpoint. Never bypass verification. See [7.0 workflows](WORKFLOWS.md). This partition-generation method was used for the physically verified Pico 2 W. Upstream SDK: https://github.com/raspberrypi/pico-sdk/tree/055ec2725b7ccdd0c648294d9abe7e48b17fafdc

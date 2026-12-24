# Pico 2 W Wi-Fi provisioning

Wi-Fi, NTP and Internet Radio are enabled in the tested Satchel/OS 5.0.0 Pico 2 W main UF2. If the separate Wi-Fi partition is already provisioned, updating the main UF2 preserves it. For a fresh Pico 2 W, use the upstream Raspberry Pi SDK to generate the separate firmware. The vendor firmware is obtained from its original upstream distribution, not embedded in the Satchel/OS download.

Install the build prerequisites from docs/INSTALL.md and picotool. From the source root run `make picocalc-sdk` (without an externally set PICO_SDK_PATH) to obtain the pinned SDK and apply the project patch. Then:

```sh
export PICO_SDK_PATH="$PWD/picocalc/pico-sdk"
cmake -S tools/wifi-provision -B build/wifi-provision -DPICO_BOARD=pico2_w -DPICO_PLATFORM=rp2350-arm-s
cmake --build build/wifi-provision
```

Flash the released main-only Pico 2 W UF2 via BOOTSEL first. Re-enter BOOTSEL and use the data-capable USB connection and picotool to provision the generated separate image:

```sh
picotool load -u -v -x build/wifi-provision/qa_wifi_firmware.uf2
```

Do not flash the helper executable itself; use only the separate `qa_wifi_firmware.uf2` output. Never erase the entire flash during a normal update. On PicoCalc, use Setup to scan Wi-Fi, connect and then launch Radio. This partition-generation method was used for the physically verified Pico 2 W. Upstream SDK: https://github.com/raspberrypi/pico-sdk/tree/055ec2725b7ccdd0c648294d9abe7e48b17fafdc

# Firmware Size Baseline

Generated: 2026-12-15T22:38:20Z
Tool: arm-none-eabi-size
Mode: current build only; committed baselines unchanged

| Target | text | data | bss | dec | hex |
| --- | ---: | ---: | ---: | ---: | --- |
| pico | 444708 | 0 | 185832 | 630540 | 99f0c |
| pico2 | 451116 | 0 | 248956 | 700072 | aaea8 |
| pico2w | 1104980 | 0 | 336716 | 1441696 | 15ffa0 |

## Satchel/OS 6 branch baseline refresh — 2026-12-26

The prior committed gate baselines were from Pico/OS 3.2, rather than the
5.0.0 release from which 6.0 branches. Preserve their history below.
On 6.0 only, use verified v5.0.0 release commit
16673531bb6a6815b95122e2cb255d21b45afad8 (not a 6.0 measurement) as the
comparison baseline. Rebuilt from a read-only git archive using SDK
055ec2725b7ccdd0c648294d9abe7e48b17fafdc and Arm GNU 14.3.Rel1,
CMake Release, with identical SDK/toolchain for the 6.0 comparison.
The existing 5% + 2 KiB regression limits, absolute flash/RAM limits,
and 32 KiB stack reserve are unchanged.

| Target | 3.2 baseline text/BSS | 5.0.0 text/BSS | 6.0 editor text/BSS | 6.0 after game front-end -Os text/BSS |
| --- | ---: | ---: | ---: | ---: |
| pico | 427908/181072 | 445012/192136 | 473308/192572 | 448860/192564 |
| pico2 | 432692/244700 | 454852/255296 | 482668/255732 | 460180/255724 |
| pico2w | 1063460/332440 | 878872/343188 | 910520/343628 | 888032/343616 |

The game front ends use size-oriented optimization in Release builds only;
no source or gameplay behavior changes, hot graphics, audio, LCD, storage
and SDK compiler flags unchanged. This saved 24,448 / 22,488 / 22,488 text
bytes respectively. Physical game responsiveness/regression smoke remains
required. 5.x source, tags and release assets were not modified.

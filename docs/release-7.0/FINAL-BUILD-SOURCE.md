# Satchel/OS 7.0.0 build source

The three UF2s are unchanged CI outputs of firmware source commit
`33dd7cc5882aee9c7ac73b20a512335657c403fb`. The final release source adds only
documentation, host-only supplemental regression and manual-release workflow
changes. VERSION remains 7.0.0; the intended final tag is v7.0.0. The UF2s
are byte-for-byte identical to v7.0.0-beta.1.
See [qualification](FINAL-QUALIFICATION.md) and the
[exact build run](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52146509217).

## Build and install

Use CMake, Make, Python 3, Git and the ARM embedded GNU toolchain. The CI
runner (Ubuntu resolute) used gcc-arm-none-eabi 15:14.2.rel1-1 (GCC 14.2.1),
libnewlib-arm-none-eabi and libnewlib-dev 4.6.0.20260123-1, and
libstdc++-arm-none-eabi-dev/newlib 15:14.2.rel1-1+29.

```sh
make all-targets BUILD_JOBS=2
make size-gate
```

The Makefile fetches Pico SDK commit 055ec2725b7ccdd0c648294d9abe7e48b17fafdc
and its pinned recursive submodules; it applies the checked-in SDK migration
patch. See [SDK preparation](../../picocalc/sdk-patches/README.md).
The [installation guide](../INSTALL.md) covers board selection and BOOTSEL;
the separately supplied CYW43 WLAN/CLM firmware is not bundled. See
[Wi-Fi provisioning](../release-5.0/WIFI.md). Build scripts, patches, SDK
interfaces and optional BITE application sources are in the source ZIP.
A new build is not asserted byte-identical to the staged CI outputs.

## Corresponding sources and notices

The release includes the complete tagged project source and a separate
toolchain source ZIP. The latter contains the exact Ubuntu source packages
(including original source, distribution packaging and signed .dsc metadata)
for the compiler and linked runtimes used in the CI build. The component
archives were verified against their published .dsc SHA-256 values:

- [gcc-arm-none-eabi 15:14.2.rel1-1](https://launchpad.net/ubuntu/+source/gcc-arm-none-eabi/15:14.2.rel1-1)
- [newlib 4.6.0.20260123-1](https://launchpad.net/ubuntu/+source/newlib/4.6.0.20260123-1)
- [libstdc++-arm-none-eabi 29](https://launchpad.net/ubuntu/+source/libstdc++-arm-none-eabi/29) (packaging for the above GCC version).

The older linked-runtime inventory and source subset in the repository
document 6.0, not this newer CI toolchain. The full corresponding Ubuntu
source packages supersede that subset for 7.0.0. See [third-party
notices](../../licenses/README.md), [licensing policy](../LICENSING-POLICY.md)
and [GPL-3.0](../../LICENSE); earlier grants and component terms remain intact.

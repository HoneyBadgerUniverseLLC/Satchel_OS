# Satchel/OS 5.0.0 build source

Build the Pico, Pico 2 and Pico 2 W firmware from the release source using
Arm GNU Toolchain 14.3.Rel1 (arm-none-eabi-gcc 14.3.1, 20250623), CMake,
Make, Python 3 and Git. From the source root:

```sh
make all-targets BUILD_JOBS=2
make size-gate
```

The Makefile fetches the exact Pico SDK revision and recursive submodules and
applies the checked-in migration patch. See [SDK setup](../../picocalc/sdk-patches/README.md)
for an external SDK checkout.

| Component | Revision |
|---|---|
| [Pico SDK](https://github.com/raspberrypi/pico-sdk) | 055ec2725b7ccdd0c648294d9abe7e48b17fafdc |
| [TinyUSB](https://github.com/hathach/tinyusb) | 86ad6e56c1700e85f1c5678607a762cfe3aa2f47 |
| [lwIP](https://github.com/lwip-tcpip/lwip) | 77dcd25a72509eb83f72b033d219b1d40cd8eb95 |
| [mbed TLS](https://github.com/Mbed-TLS/mbedtls) | 0bebf8b8c7f07abe3571ded48a11aa907a1ffb20 |
| [CYW43 host driver](https://github.com/georgerobotics/cyw43-driver) | bed438f119cfba03f75957fceb6a5623ef95e6d9 |

The toolchain's [exact upstream source snapshot](https://developer.arm.com/-/media/Files/downloads/gnu/14.3.rel1/srcrel/arm-gnu-toolchain-src-snapshot-14.3.rel1.tar.xz)
has SHA-256
`d8676291e48029ba8814037a8c5daa30728e406d0a1ba89f1081470af9175d69`.

The [linked runtime object inventory](../../licenses/LINKED-RUNTIME-OBJECTS.tsv)
records each selected archive member, object hash and matching source location
(109 Pico, 111 Pico 2, 115 Pico 2 W). Where stripped objects admit multiple
source candidates, both are included. The [runtime source archive](linked-runtime-sources.zip)
contains the identified source files and upstream COPYING texts. See
[original file notices](../../licenses/LINKED-RUNTIME-NOTICES.txt) and the
[third-party notice index](../../licenses/README.md).

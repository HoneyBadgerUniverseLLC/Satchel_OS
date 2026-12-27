# RADIX 1.0.0

First-party BITE application from Honey Badger Universe LLC. Converts unsigned
32-bit values in decimal, hexadecimal and binary. GPL-3.0-only; corresponding
source and license: [standalone-apps at v7.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/tree/v7.0.0/standalone-apps).
The exact source commit is 4a43fd0e946e2dfa150a6cbb87d3bf940f4c151a.
Build: from that checkout, `make -C tools/sdk APP=RADIX APP_SRC="$PWD/standalone-apps/collection.c" BUILD_DIR=/path/to/build APP_CFLAGS="-DAPP_KIND=1" bite`.
Compiler: arm-none-eabi-gcc 16.2.0. Size 884 bytes; SHA-256
`08cbe3caf0c821f05bb02e67f535a85a240e9b1f835db6af7da19ae9f38cc631`.

December 27, 2026: ASan/UBSan host boundary and overflow tests passed, BITE
header/ABI and 720-byte arena requirement verified. Pico 2W PicoCalc on final
7.0.0: exact artifact tested under a temporary alternate FAT filename
(RADX7Q.bite) because an existing unmanaged RADIX was present. USB transfers
and installed artifact independently read back and verified by SHA-256,
offline package install/verify, native launch, decimal maximum, binary to
decimal/hex, overflow rejection, clean exit, removal and scratch-only cleanup
passed. The original unmanaged RADIX was not modified. Other boards were not
physically tested for this exact build. The native BITE is not sandboxed.
James explicitly authorized publication of this candidate after qualification.

# Satchel/OS 5.0.0 SDK preparation

From the repository root, `make picocalc-sdk` fetches the pinned Pico SDK and
applies `pico-sdk-cyw43-v2-picoos.patch`. For a dedicated external checkout:

```sh
git clone https://github.com/raspberrypi/pico-sdk.git pico-sdk-picoos
git -C pico-sdk-picoos checkout 055ec2725b7ccdd0c648294d9abe7e48b17fafdc
git -C pico-sdk-picoos submodule update --init --recursive
git -C pico-sdk-picoos apply /absolute/path/to/Satchel_OS/picocalc/sdk-patches/pico-sdk-cyw43-v2-picoos.patch
export PICO_SDK_PATH="$(pwd)/pico-sdk-picoos"
```

With Arm GNU Toolchain 14.3.Rel1 on PATH, run `make all-targets BUILD_JOBS=2`
and `make size-gate` from the Satchel/OS repository root. See
[build source](../../docs/release-5.0/BUILD-SOURCE.md) for exact source revisions.

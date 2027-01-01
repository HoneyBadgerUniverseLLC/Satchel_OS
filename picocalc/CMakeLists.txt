cmake_minimum_required(VERSION 3.13)

# Expect PICO_SDK_PATH in environment or cache.
include(pico_sdk_import.cmake)

project(PicoOS C CXX ASM)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../VERSION" PICOOS_VERSION LIMIT_COUNT 1)
file(STRINGS "${CMAKE_CURRENT_LIST_DIR}/../REPOSITORY" PICOOS_REPOSITORY LIMIT_COUNT 1)
if (NOT PICOOS_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR "VERSION must contain a semantic version (for example 2.5.0)")
endif()
string(REPLACE "." ";" PICOOS_VERSION_PARTS "${PICOOS_VERSION}")
list(GET PICOOS_VERSION_PARTS 0 PICOOS_VERSION_MAJOR)
list(GET PICOOS_VERSION_PARTS 1 PICOOS_VERSION_MINOR)
list(GET PICOOS_VERSION_PARTS 2 PICOOS_VERSION_PATCH)
if (NOT PICOOS_REPOSITORY MATCHES "^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$")
    message(FATAL_ERROR "REPOSITORY must contain an owner/repository slug")
endif()

pico_sdk_init()

# Optional CYW43 PIO SPI clock divider override (integer part; SDK default 2).
# Raising it slows the bus, which is useful when RP2350 SPI transfers are
# marginal on a given board (slow joins, DMA aborts wedging the watchdog).
if (PICO_CYW43_SPI_CLOCK_DIV_INT AND TARGET cyw43_driver_picow)
    target_compile_definitions(cyw43_driver_picow INTERFACE
        CYW43_PIO_CLOCK_DIV_INT=${PICO_CYW43_SPI_CLOCK_DIV_INT})
endif()

option(PICOOS_WERROR "Treat compiler warnings as errors" ON)

set(PICOOS_SOURCES
    src/main.c
    src/lcd.c
    src/kbd.c
    src/sd.c
    src/fat.c
    src/syscall.c
    src/core1.c
    src/ramdisk.c
    src/metrics.c
    src/console.c
    src/audio.c
    src/pipe.c
    src/apps.c
    src/mapp.c
    src/ui/ui.c
    src/apps/app_shared.c
    src/apps/app_util.c
    src/apps/app_settings.c
    src/apps/app_documents.c
    src/apps/app_editor.c
    src/apps/app_screen_edit.c
    src/apps/app_langs.c
    src/apps/app_pilot.c
    src/apps/app_productivity.c
    src/apps/app_games.c
    src/apps/app_system.c
    src/apps/app_workstation.c
    src/apps/app_builtins.c
    src/apps/app_tools.c
    src/apps/app_mpkg.c
    src/apps/app_hw.c
    src/apps/app_gfxbench.c
    src/apps/app_setup.c
    src/apps/text.c
    src/apps/hex.c
    src/apps/fs.c
    src/core/expr.c
    src/core/shell_parse.c
    src/core/shell_vars.c
    src/core/shell_alias.c
    src/core/shell_config.c
    src/core/shell_config_save.c
    src/core/dmesg_ring.c
    src/core/redir_capture.c
    src/core/tab_render.c
    src/core/path_util.c
    src/core/fatname.c
    src/core/simple_re.c
    src/core/glob.c
    src/core/textutil.c
    src/core/history.c
    src/core/datetime.c
    src/core/clockface.c
    src/core/organizer.c
    src/core/sprite.c
    src/core/source_split.c
    src/core/lfn.c
    src/core/json.c
    src/core/sha256.c
    src/core/hb_life.c
    src/core/hb_capture.c
    src/core/lcd_text.c
    src/core/mpkg.c
    src/core/mpkg_install.c
    src/core/theme_file.c
    src/core/mapp_image.c
    src/core/filehash.c
    src/core/gfx.c
    src/core/mixer.c
    src/core/launcher.c
    src/core/onboarding.c
    src/gfx_lcd.c
    src/core/pinmap.c
    src/core/vt100.c
    src/core/xmodem.c
    src/core/i2cdetect.c
    src/core/kbd_core.c
    src/core/sd_core.c
    src/core/volume.c
    src/core/workbench.c
    src/core/runstats.c
    src/core/jobs.c
    src/net.c
    src/netapps.c
    src/credential_vault.c
    src/hal/hal_pico.c
    src/hal/hw_pico.c
)

add_executable(PicoOS ${PICOOS_SOURCES})
target_sources(PicoOS PRIVATE src/core/zip_small.c src/core/zip_stream.c
    ../standalone-apps/commander.c ../standalone-apps/zipdesk.c)
option(SATCHEL_FILEQA "Include the 6.0 on-device file qualification command" OFF)
if(SATCHEL_FILEQA)
    target_sources(PicoOS PRIVATE src/apps/fileqa.c)
    target_compile_definitions(PicoOS PRIVATE SATCHEL_FILEQA=1)
    set_property(SOURCE src/apps/fileqa.c APPEND PROPERTY COMPILE_OPTIONS -Os -Wall -Wextra -Wshadow)
endif()
set_source_files_properties(../standalone-apps/commander.c ../standalone-apps/zipdesk.c
    PROPERTIES COMPILE_DEFINITIONS SATCHEL_NATIVE_FILE_APPS=1)
if (NOT PICO_PLATFORM STREQUAL "rp2040")
    target_sources(PicoOS PRIVATE src/media/player.c src/media/tjpgd.c)
    target_compile_definitions(PicoOS PRIVATE SATCHEL_MEDIA=1)
    set_property(SOURCE src/media/player.c src/media/tjpgd.c APPEND PROPERTY COMPILE_OPTIONS -Os -fstack-usage)
endif()

target_include_directories(PicoOS PRIVATE src)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    # Scope the strict flags to Mellivora sources: the Pico SDK is not
    # warning-clean under -Wundef/-Werror.
    set(PICOOS_WARNINGS -Wall -Wextra -Wshadow -Wundef -Wno-unused-parameter)
    if (PICOOS_WERROR)
        list(APPEND PICOOS_WARNINGS -Werror)
    endif()
    set_source_files_properties(${PICOOS_SOURCES} src/core/zip_small.c src/core/zip_stream.c
        ../standalone-apps/commander.c ../standalone-apps/zipdesk.c
        PROPERTIES COMPILE_OPTIONS "${PICOOS_WARNINGS}")
    set_property(SOURCE src/core/zip_small.c src/core/zip_stream.c ../standalone-apps/commander.c
        ../standalone-apps/zipdesk.c APPEND PROPERTY COMPILE_OPTIONS -Os)
    # File browser and storage commands favor size on all boards.
    set_property(SOURCE src/apps/fs.c APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    # The portable text-cell helpers sit on the LCD path but add little work
    # per byte; size optimization keeps the RP2040 image inside its baseline.
    set_property(SOURCE src/core/lcd_text.c APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    # The shell dispatcher is predominantly cold control flow; use the same
    # size optimization on wireless and non-wireless targets. Keep hot media,
    # LCD and network transport settings unchanged.
    set_property(SOURCE src/main.c
        APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    if (NOT PICO_CYW43_SUPPORTED)
        set_property(SOURCE src/core/volume.c
            APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    endif()
    # Game front ends are predominantly key/timer-driven; reduce code size
    # while leaving the graphics primitives, LCD and audio drivers unchanged.
    set_property(SOURCE src/apps/app_games.c APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    # Leave room for the RP2350 media decoders as well.
    # Optimize cold shell tools for size, without changing the SDK or hot paths.
    if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        set_property(SOURCE
            src/apps/app_tools.c src/apps/app_mpkg.c src/apps/app_setup.c
            src/apps/app_util.c src/apps/app_documents.c src/apps/app_settings.c src/apps/app_editor.c
            src/apps/app_langs.c src/apps/app_productivity.c src/apps/app_system.c src/apps/app_workstation.c
            src/apps/app_builtins.c src/apps/app_hw.c src/apps/text.c src/apps/hex.c
            src/core/mpkg.c src/core/mpkg_install.c
            src/ui/ui.c src/core/launcher.c src/core/json.c src/core/theme_file.c
            src/core/organizer.c src/core/datetime.c src/apps/app_screen_edit.c
            src/core/history.c src/core/shell_parse.c src/core/expr.c
            APPEND PROPERTY COMPILE_OPTIONS "$<$<CONFIG:Release>:-Os>")
    endif()
endif()

pico_add_linker_script_override_path(PicoOS ${CMAKE_CURRENT_LIST_DIR}/linker-stack
    FILES memory_ram.incl memory_scratch.incl)

option(PICOOS_SD_READ_ONLY "Disable SD writes for recovery builds" OFF)
if (PICOOS_SD_READ_ONLY)
    target_compile_definitions(PicoOS PRIVATE PICOOS_SD_READ_ONLY=1)
endif()

target_compile_definitions(PicoOS PRIVATE
    PICO_STACK_SIZE=0x4000
    PICO_CORE1_STACK_SIZE=0x1000
    PICO_MALLOC_PANIC=0
    PICO_DEFAULT_UART_BAUD_RATE=115200
    PICOOS_VERSION="${PICOOS_VERSION}"
    PICOOS_REPOSITORY="${PICOOS_REPOSITORY}"
    MAPP_FW_MAJOR=${PICOOS_VERSION_MAJOR}
    MAPP_FW_MINOR=${PICOOS_VERSION_MINOR}
    MAPP_FW_PATCH=${PICOOS_VERSION_PATCH}
)

target_link_libraries(PicoOS
    pico_stdlib
    pico_multicore
    hardware_spi
    hardware_i2c
    hardware_gpio
    hardware_clocks
    hardware_timer
    hardware_pwm
    hardware_watchdog
    hardware_dma
)

# Pico 2W WiFi support — add CYW43 and lwIP when board supports it
option(PICOOS_CYW43_BACKGROUND "Use the threadsafe_background CYW43 driver" OFF)
if (PICO_CYW43_SUPPORTED)
    pico_add_linker_script_override_path(PicoOS ${CMAKE_CURRENT_LIST_DIR}/linker-vault FILES pico_flash_region.ld)
    target_compile_definitions(PicoOS PRIVATE PICO_FLASH_ASSUME_CORE1_SAFE=1)
    target_link_libraries(PicoOS hardware_flash pico_flash pico_rand)
    target_compile_definitions(PicoOS PRIVATE
        PICO_CYW43_SUPPORTED=1
    )
    if (PICOOS_CYW43_BACKGROUND)
        target_link_libraries(PicoOS
            pico_cyw43_arch_lwip_threadsafe_background
            pico_mbedtls
        )
    else()
        target_link_libraries(PicoOS
            pico_cyw43_arch_lwip_poll
            pico_mbedtls
        )
    endif()
endif()

# Enable both USB CDC and UART console
pico_enable_stdio_usb(PicoOS 1)
pico_enable_stdio_uart(PicoOS 1)

# Build the OS alone: chip firmware must already be installed separately.
if (PICO_BOARD STREQUAL "pico2_w")
    target_compile_definitions(PicoOS PRIVATE CYW43_USE_FIRMWARE_PARTITION=1)
    pico_embed_pt_in_binary(PicoOS "${PICO_SDK_PATH}/src/rp2_common/pico_cyw43_driver/wifi_pt.json")
endif()
pico_add_extra_outputs(PicoOS)

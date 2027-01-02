/* SPDX-License-Identifier: MIT
 * SPDX-FileCopyrightText: YOUR NAME */
#include "mapp.h"

int32_t mapp_main(const mapp_api_t *api, int32_t argc, char **argv) {
    (void)argc;
    (void)argv;
    if (!api || api->version < MAPP_API_VERSION_MIN ||
        api->size < offsetof(mapp_api_t, capabilities) ||
        !api->display_clear || !api->display_print || !api->keyboard_read)
        return -1;
    api->display_clear();
    api->display_print("Hello from Satchel!\n\nPress any key to exit.\n");
    (void)api->keyboard_read();
    return 0;
}

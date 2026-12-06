#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "solar_os_native_elf.h"

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : "build/solaros_native_flux.app.elf";
    FILE *file = fopen(path, "rb");
    assert(file != NULL);
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    assert(size > 0);
    uint8_t *data = malloc((size_t)size);
    assert(data != NULL && fread(data, 1, (size_t)size, file) == (size_t)size);
    fclose(file);
    solar_os_native_elf_info_t info;
    char detail[160] = {0};
    const esp_err_t err = solar_os_native_elf_validate(data, (size_t)size, 94U, &info,
                                                       detail, sizeof(detail));
    if (err != ESP_OK) {
        fprintf(stderr, "rejected: %s\n", detail);
        free(data);
        return 1;
    }
    assert(info.foreground);
    assert(info.machine == 94U);
    assert(strcmp(info.app.id, "flux") == 0);
    assert(info.app.app_class == SOLAR_OS_NATIVE_APP_CLASS_GUI);
    assert((info.app.flags & SOLAR_OS_NATIVE_APP_POINTER_EVENTS) != 0U);
    assert((info.app.flags & SOLAR_OS_NATIVE_APP_RESUMABLE) != 0U);
    printf("loader accepted flux: entry=0x%08x sections=%u programs=%u\n",
           (unsigned)info.entry, (unsigned)info.section_count,
           (unsigned)info.program_count);
    free(data);
    return 0;
}

#include "settings.h"
#include "spif.h"
extern spif_t flash;
static bool settings_read(void *ctx, uint32_t a, uint8_t *p, uint32_t len)
{
    (void)ctx;
    return spif_read(&flash, a, p, len) == SPIF_ERR_NONE;
}

static bool settings_program(void *ctx, uint32_t a, const uint8_t *p, uint32_t n)
{
    (void)ctx;
    return spif_write(&flash, a, p, n) == SPIF_ERR_NONE;
}

static bool settings_erase(void *ctx, uint32_t a)
{
    (void)ctx;
    if (flash.info.sector_size != WQ_SECTOR)
        return false;
    return spif_erase_sector(&flash, SPIF_ADDRESS_TO_SECTOR(&flash, a)) == SPIF_ERR_NONE;
}

const SettingsIo_t settings_io = {
    .ctx = NULL,
    .erase = settings_erase,
    .program = settings_program,
    .read = settings_read,
};

static bool settings_read_start(void *ctx, uint32_t a, uint8_t *p, uint32_t len)
{
    return spif_read_nb((spif_t *)ctx, a, p, len) == SPIF_ERR_NONE;
}

static bool settings_program_start(void *ctx, uint32_t a, const uint8_t *p, uint32_t n)
{
    return spif_write_nb((spif_t *)ctx, a, p, n) == SPIF_ERR_NONE;
}

static bool settings_erase_start(void *ctx, uint32_t a)
{
    spif_t *flash_handle = (spif_t *)ctx;
    if (flash_handle->info.sector_size != WQ_SECTOR)
        return false;
    return spif_erase_sector_nb(flash_handle,
                                SPIF_ADDRESS_TO_SECTOR(flash_handle, a)) == SPIF_ERR_NONE;
}

static SettingsIoPoll_e settings_spif_process(void *ctx)
{
    spif_err_t result = spif_process((spif_t *)ctx);

    if (result == SPIF_ERR_BUSY)
        return SETTINGS_IO_BUSY;
    return result == SPIF_ERR_NONE ? SETTINGS_IO_DONE : SETTINGS_IO_ERROR;
}

const SettingsAsyncIo_t settings_async_io = {
    .ctx = &flash,
    .erase_start = settings_erase_start,
    .program_start = settings_program_start,
    .read_start = settings_read_start,
    .process = settings_spif_process,
};

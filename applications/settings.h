#ifndef __SETTINGS_H__
#define __SETTINGS_H__

#include <stdint.h>
#include <stdbool.h>

enum { WQ_PAGE = 256, WQ_SECTOR = 4096 };
typedef struct {
    uint32_t revision;
    uint16_t sample_ms;
    uint16_t alarm_limit;
} Settings_t;

typedef struct {
    void *ctx;
    bool (*read)(void *, uint32_t, uint8_t *, uint32_t);
    bool (*erase)(void *, uint32_t);
    bool (*program)(void *, uint32_t, const uint8_t *, uint32_t);
} SettingsIo_t;

typedef enum {
    SETTINGS_IO_DONE,
    SETTINGS_IO_BUSY,
    SETTINGS_IO_ERROR
} SettingsIoPoll_e;

typedef struct {
    void *ctx;
    bool (*read_start)(void *, uint32_t, uint8_t *, uint32_t);
    bool (*erase_start)(void *, uint32_t);
    bool (*program_start)(void *, uint32_t, const uint8_t *, uint32_t);
    SettingsIoPoll_e (*process)(void *);
} SettingsAsyncIo_t;

typedef enum {
    SETTINGS_OK, SETTINGS_EMPTY, SETTINGS_IO, SETTINGS_CONFLICT, SETTINGS_BUSY, SETTINGS_IDLE
} SettingsResult_e;

typedef struct {
    const SettingsAsyncIo_t *io;
    uint32_t base;
    uint16_t sample_ms;
    uint16_t alarm_limit;
    uint32_t target_address;
    uint8_t raw[2][24];
    uint8_t image[24];
    uint8_t actual[24];
    uint8_t state;
    uint8_t commit[2];
    bool saving;
    Settings_t loaded;
    uint16_t loaded_slot;
    SettingsResult_e result;
} SettingsJob_t;

SettingsResult_e settings_load(const SettingsIo_t *io, uint32_t base, 
                                Settings_t *out, uint16_t *slot);
SettingsResult_e settings_save(const SettingsIo_t *io, uint32_t base, 
                                uint16_t sample_ms, uint16_t alarm_limit);

/* Zero-initialize before first use. Keep the job in DMA-accessible RAM and
   keep io alive. Use one job at a time per flash, start and process it from
   the same task, and serialize other operations on that flash until it ends.
   Start returns SETTINGS_OK when accepted, or SETTINGS_BUSY if the job
   already runs. Process returns SETTINGS_BUSY until completion.
   A successful load fills loaded and loaded_slot. */
SettingsResult_e settings_load_nb(const SettingsAsyncIo_t *io, uint32_t base,
                                  SettingsJob_t *job);
SettingsResult_e settings_save_nb(const SettingsAsyncIo_t *io, uint32_t base,
                                  uint16_t sample_ms, uint16_t alarm_limit,
                                  SettingsJob_t *job);
SettingsResult_e settings_process(SettingsJob_t *job);

extern const SettingsIo_t settings_io;
extern const SettingsAsyncIo_t settings_async_io;
#endif

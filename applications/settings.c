#include "settings.h"
#include <string.h>
static uint16_t get16(const uint8_t *p)
{
    return (uint16_t)(p[0] | (uint16_t)p[1] << 8);
}

static uint32_t get32(const uint8_t *p)
{
    return get16(p) | (uint32_t)get16(p + 2) << 16;
}

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put32(uint8_t *p, uint32_t v)
{
    put16(p, (uint16_t)v);
    put16(p + 2, (uint16_t)(v >> 16));
}

static uint32_t crc32(const uint8_t *p, uint16_t length)
{
    uint32_t crc = UINT32_MAX;
    uint8_t bit;
    while (length --)
    {
        crc ^= *p++;
        for (bit = 0; bit < 8; bit++)
            crc = (crc >> 1U) ^ ((crc & 1U) ? 0xED88320U : 0U);
    }
    return ~crc;
}

static void encode(uint8_t raw[24], const Settings_t *s)
{
    memcpy(raw, "WQv1", 4);
    put16(raw + 4, 8);
    put16(raw + 6, UINT16_MAX);
    put32(raw + 8, s->revision);
    put32(raw + 16, s->revision);
    put16(raw + 20, s->sample_ms);
    put16(raw + 22, s->alarm_limit);
    put32(raw + 12, crc32(raw + 16, 8));
}


static bool decode(const uint8_t raw[24], Settings_t *s)
{
    if (memcmp(raw, "WQv1", 4) || get16(raw + 4) != 8 ||
        get16(raw + 6) != 0x5a5a || get32(raw + 8) != get32(raw + 16) ||
        get32(raw + 12) != crc32(raw + 16, 8))
        return false;
    s->revision = get32(raw + 16);
    s->sample_ms = get16(raw + 20);
    s->alarm_limit = get16(raw + 22);
    return s->sample_ms != 0;
}

static SettingsResult_e select_slot(uint8_t raw[2][24], Settings_t *out, uint16_t *slot)
{
    Settings_t current, candidate;
    bool found = false;
    uint16_t index, selected = 0;
    for (index = 0; index < 2; index++)
    {
        uint32_t distance;
        if (!decode(raw[index], &candidate))
            continue;
        if (found)
        {
            distance = candidate.revision - current.revision;
            if (distance == 0x80000000U ||
                (!distance && (candidate.sample_ms != current.sample_ms ||
                                candidate.alarm_limit != current.alarm_limit)))
                return SETTINGS_CONFLICT;
            if (!distance || distance > 0x80000000U)
                continue;
        }
        current = candidate;
        selected = index;
        found = true;
    }
    if (!found)
        return SETTINGS_EMPTY;

    *out = current;
    *slot = selected;
    return SETTINGS_OK;
}

SettingsResult_e settings_load(const SettingsIo_t *io, uint32_t base,
                                Settings_t *out, uint16_t *slot)
{
    uint8_t raw[2][24];
    if (base % WQ_SECTOR || base > UINT32_MAX - (2 * WQ_SECTOR - 1U))
        return SETTINGS_IO;
    if (!io || !io->read || !out || !slot)
        return SETTINGS_IO;
    if (!io->read(io->ctx, base, raw[0], sizeof(raw[0])) ||
        !io->read(io->ctx, base + WQ_SECTOR, raw[1], sizeof(raw[1])))
        return SETTINGS_IO;
    return select_slot(raw, out, slot);
}

SettingsResult_e settings_save(const SettingsIo_t *io, uint32_t base,
                                uint16_t sample_ms, uint16_t alarm_limit)
{
    uint8_t image[24], actual[24];
    const uint8_t commit[2] = {0x5A, 0x5A};
    Settings_t s = {0, 0, 0};
    uint16_t previous = 1;
    SettingsResult_e result;
    uint32_t address;
    if (!io || !io->erase || !io->program)
        return SETTINGS_IO;
    if (!sample_ms)
        return SETTINGS_CONFLICT;
    result = settings_load(io, base, &s, &previous);
    if (result != SETTINGS_OK && result != SETTINGS_EMPTY)
        return result;
    address = base + (1U - previous) * WQ_SECTOR;
    ++s.revision;
    s.sample_ms = sample_ms;
    s.alarm_limit = alarm_limit;
    encode(image, &s);
    if (!io->erase(io->ctx, address) ||
        !io->program(io->ctx, address, image, sizeof(image)) ||
        !io->read(io->ctx, address, actual, sizeof(actual)) ||
        memcmp(image, actual, sizeof(image)))
        return SETTINGS_IO;

    if (!io->program(io->ctx, address + 6, commit, sizeof(commit)) ||
        !io->read(io->ctx, address, actual, sizeof(actual)))
        return SETTINGS_IO;
    memcpy(image + 6, commit, sizeof(commit));
    return memcmp(image, actual, sizeof(image)) ? SETTINGS_IO : SETTINGS_OK;
}

/* Each state describes the operation already submitted to the driver. */
enum {
    SETTINGS_JOB_IDLE, READ_FIRST, READ_SECOND, ERASE_TARGET, WRITE_IMAGE,
    VERIFY_IMAGE, WRITE_COMMIT, VERIFY_COMMIT
};

static SettingsResult_e finish_job(SettingsJob_t *job, SettingsResult_e result)
{
    job->state = SETTINGS_JOB_IDLE;
    return result;
}

static SettingsResult_e start_job(const SettingsAsyncIo_t *io, uint32_t base,
                                   SettingsJob_t *job, bool saving,
                                   uint16_t sample_ms, uint16_t alarm_limit)
{
    if (!job)
        return SETTINGS_IO;
    if (job->state != SETTINGS_JOB_IDLE)
        return SETTINGS_BUSY;
    if (saving && !sample_ms)
        return finish_job(job, SETTINGS_CONFLICT);
    if (!io || !io->read_start || !io->process ||
        (saving && (!io->erase_start || !io->program_start)) ||
        base % WQ_SECTOR || base > UINT32_MAX - (2 * WQ_SECTOR - 1U))
        return finish_job(job, SETTINGS_IO);

    job->io = io;
    job->base = base;
    job->saving = saving;
    job->sample_ms = sample_ms;
    job->alarm_limit = alarm_limit;
    if (!io->read_start(io->ctx, base, job->raw[0], sizeof(job->raw[0])))
        return finish_job(job, SETTINGS_IO);
    job->state = READ_FIRST;
    return SETTINGS_OK;
}

SettingsResult_e settings_load_nb(const SettingsAsyncIo_t *io, uint32_t base,
                                  SettingsJob_t *job)
{
    return start_job(io, base, job, false, 0, 0);
}

SettingsResult_e settings_save_nb(const SettingsAsyncIo_t *io, uint32_t base,
                                  uint16_t sample_ms, uint16_t alarm_limit,
                                  SettingsJob_t *job)
{
    return start_job(io, base, job, true, sample_ms, alarm_limit);
}

SettingsResult_e settings_process(SettingsJob_t *job)
{
    const SettingsAsyncIo_t *io;
    SettingsIoPoll_e status;
    Settings_t next = {0, 0, 0};
    uint16_t previous = 1;
    SettingsResult_e result;
    bool started;

    if (!job)
        return SETTINGS_IO;
    if (job->state == SETTINGS_JOB_IDLE)
        return SETTINGS_IDLE;

    io = job->io;
    status = io->process(io->ctx);
    if (status == SETTINGS_IO_BUSY)
        return SETTINGS_BUSY;
    if (status != SETTINGS_IO_DONE)
        return finish_job(job, SETTINGS_IO);

    switch (job->state)
    {
    case READ_FIRST:
        started = io->read_start(io->ctx, job->base + WQ_SECTOR,
                                 job->raw[1], sizeof(job->raw[1]));
        job->state = READ_SECOND;
        break;
    case READ_SECOND:
        result = select_slot(job->raw, &next, &previous);
        if (!job->saving)
        {
            if (result == SETTINGS_OK)
            {
                job->loaded = next;
                job->loaded_slot = previous;
            }
            return finish_job(job, result);
        }
        if (result != SETTINGS_OK && result != SETTINGS_EMPTY)
            return finish_job(job, result);
        next.revision++;
        next.sample_ms = job->sample_ms;
        next.alarm_limit = job->alarm_limit;
        encode(job->image, &next);
        job->target_address = job->base + (1U - previous) * WQ_SECTOR;
        started = io->erase_start(io->ctx, job->target_address);
        job->state = ERASE_TARGET;
        break;
    case ERASE_TARGET:
        started = io->program_start(io->ctx, job->target_address,
                                    job->image, sizeof(job->image));
        job->state = WRITE_IMAGE;
        break;
    case WRITE_IMAGE:
    case WRITE_COMMIT:
        started = io->read_start(io->ctx, job->target_address,
                                 job->actual, sizeof(job->actual));
        job->state = job->state == WRITE_IMAGE ? VERIFY_IMAGE : VERIFY_COMMIT;
        break;
    case VERIFY_IMAGE:
        if (memcmp(job->image, job->actual, sizeof(job->image)))
            return finish_job(job, SETTINGS_IO);
        put16(job->commit, 0x5A5AU);
        started = io->program_start(io->ctx, job->target_address + 6U,
                                    job->commit, sizeof(job->commit));
        job->state = WRITE_COMMIT;
        break;
    case VERIFY_COMMIT:
        memcpy(job->image + 6, job->commit, sizeof(job->commit));
        return finish_job(job, memcmp(job->image, job->actual, sizeof(job->image))
                                ? SETTINGS_IO : SETTINGS_OK);
    default:
        return finish_job(job, SETTINGS_IO);
    }
    return started ? SETTINGS_BUSY : finish_job(job, SETTINGS_IO);
}

// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define JOB_CAPACITY 8
#define JOB_MESSAGE 48
typedef struct {
    uint32_t id, due;
    char message[JOB_MESSAGE];
} reminder_t;
typedef struct {
    reminder_t slots[JOB_CAPACITY];
    uint32_t next_id;
    unsigned cursor;
} job_queue_t;

uint32_t job_remind(job_queue_t *q, uint32_t now, uint32_t seconds, const char *message);
bool job_cancel(job_queue_t *q, uint32_t id);
bool job_take_due(job_queue_t *q, uint32_t now, reminder_t *out);

#include "../fat.h"
#define COPY_LIMIT 16384u
typedef struct {
    fat_file_t file;
    uint8_t *data;
    uint32_t generation, offset;
    char dest[256];
    bool paused;
} copy_job_t;
fat_result_t copy_begin(copy_job_t *job, const char *src, const char *dest);
fat_result_t copy_tick(copy_job_t *job);
void copy_cancel(copy_job_t *job);

/* Satchel 7 scheduler. Separate from the compatible legacy reminder/copy
 * commands. Volatile, bounded, single-threaded; no shell callbacks or writes. */
#include "core/sha256.h"
#define TASK_CAPACITY 6
#define TASK_TEXT 96
#define TASK_HASH_LIMIT 65536u
#define TASK_REPEAT_LIMIT 64u

typedef enum {
    TASK_EMPTY = 0,
    TASK_WAITING,
    TASK_RUNNING,
    TASK_PAUSED,
    TASK_DONE,
    TASK_FAILED,
    TASK_CANCELLED
} task_state_t;
typedef enum { TASK_REMINDER, TASK_HASH } task_kind_t;
typedef struct {
    uint32_t id, due, period, remaining, pause_ms;
    task_state_t state, before_pause;
    task_kind_t kind;
    char text[TASK_TEXT];
    uint32_t generation, offset;
    fat_file_t file;
    sha256_ctx_t hash;
    uint8_t digest[SHA256_DIGEST_SIZE];
    fat_result_t error;
} task_t;
typedef struct {
    task_t slots[TASK_CAPACITY];
    uint32_t next_id;
    unsigned cursor;
} task_queue_t;

task_queue_t *task_system_queue(void);
uint32_t task_reminder(task_queue_t *q, uint32_t now, uint32_t seconds, uint32_t count,
                       const char *message);
fat_result_t task_hash(task_queue_t *q, uint32_t now, uint32_t seconds, const char *path,
                       uint32_t *id);
task_t *task_find(task_queue_t *q, uint32_t id);
bool task_pause(task_t *task, uint32_t now);
bool task_resume(task_t *task, uint32_t now);
bool task_cancel(task_t *task);
unsigned task_clear_finished(task_queue_t *q);
uint32_t task_left_ms(const task_t *task, uint32_t now);
const char *task_state_name(task_state_t state);
/* Advance at most one eligible task. A hash tick reads at most one sector.
 * Returned slot is valid until the next mutation; a reminder is delivered
 * exactly once per returned reminder slot. No catch-up bursts. */
task_t *task_poll(task_queue_t *q, uint32_t now, bool allow_reminder);

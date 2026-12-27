// SPDX-License-Identifier: GPL-3.0-only
#include "core/jobs.h"
#include <string.h>

static reminder_t *find_job(job_queue_t *q, uint32_t id) {
    for (unsigned i = 0; i < JOB_CAPACITY; i++)
        if (q->slots[i].id == id) return &q->slots[i];
    return NULL;
}

uint32_t job_remind(job_queue_t *q, uint32_t now, uint32_t seconds, const char *message) {
    if (!q || !seconds || seconds > 86400 || !message || !*message ||
        strlen(message) >= JOB_MESSAGE)
        return 0;
    reminder_t *slot = find_job(q, 0);
    if (!slot) return 0;
    do {
        ++q->next_id;
    } while (!q->next_id || find_job(q, q->next_id));
    slot->id = q->next_id;
    slot->due = now + seconds * 1000u;
    memcpy(slot->message, message, strlen(message) + 1);
    return slot->id;
}

bool job_cancel(job_queue_t *q, uint32_t id) {
    if (!q || !id) return false;
    reminder_t *slot = find_job(q, id);
    if (!slot) return false;
    *slot = (reminder_t){0};
    return true;
}

// One event per poll. Rotate the starting slot so reuse cannot starve older jobs.
bool job_take_due(job_queue_t *q, uint32_t now, reminder_t *out) {
    if (!q || !out) return false;
    for (unsigned i = 0; i < JOB_CAPACITY; i++) {
        unsigned n = (q->cursor + i) % JOB_CAPACITY;
        reminder_t *slot = &q->slots[n];
        if (!slot->id || now - slot->due > INT32_MAX) continue;
        *out = *slot;
        *slot = (reminder_t){0};
        q->cursor = (n + 1) % JOB_CAPACITY;
        return true;
    }
    return false;
}

#include <stdlib.h>
void copy_cancel(copy_job_t *job) {
    free(job->data);
    *job = (copy_job_t){0};
}
fat_result_t copy_begin(copy_job_t *job, const char *src, const char *dest) {
    if (job->data) return FAT_ERR_EXISTS;
    if (!*dest || strlen(dest) >= sizeof job->dest) return FAT_ERR_NAMETOOLONG;
    fat_file_t f;
    fat_result_t r = fat_open(dest, &f);
    if (r != FAT_ERR_NOTFOUND) return r == FAT_OK ? FAT_ERR_EXISTS : r;
    r = fat_open(src, &f);
    if (r != FAT_OK) return r;
    if (f.size > COPY_LIMIT) return FAT_ERR_UNSUPPORTED;
    uint8_t *buf = malloc(f.size ? f.size : 1);
    if (!buf) return FAT_ERR_NOSPC;
    *job = (copy_job_t){.data = buf, .file = f, .generation = fat_generation()};
    memcpy(job->dest, dest, strlen(dest) + 1);
    return FAT_OK;
}
// One sector per shell turn. Never leave a partial destination on cancellation.
// The final new-file create is synchronous and refuses replacements.
fat_result_t copy_tick(copy_job_t *job) {
    if (!job->data) return FAT_ERR_NOTFOUND;
    if (job->paused) return FAT_OK;
    fat_result_t r = FAT_ERR_IO;
    if (job->generation == fat_generation()) {
        uint32_t n = job->file.size - job->offset;
        if (n) {
            if (n > 512) n = 512;
            if (fat_read(&job->file, job->data + job->offset, n) == (int32_t)n) {
                job->offset += n;
                return FAT_OK;
            }
        } else {
            r = fat_create(job->dest, job->data, job->offset);
        }
    }
    copy_cancel(job);
    return r;
}

/* The system owns one RAM-only queue; tests can use isolated local queues. */
task_queue_t *task_system_queue(void) {
    static task_queue_t queue;
    return &queue;
}

static bool task_text_ok(const char *s, size_t cap) {
    if (!s || !*s || strlen(s) >= cap) return false;
    for (; *s; ++s)
        if ((unsigned char)*s < 32 || (unsigned char)*s > 126) return false;
    return true;
}

static bool task_delay_ok(uint32_t seconds) {
    return seconds > 0 && seconds <= 86400u;
}

task_t *task_find(task_queue_t *q, uint32_t id) {
    if (!q || !id) return NULL;
    for (unsigned i = 0; i < TASK_CAPACITY; ++i)
        if (q->slots[i].id == id) return &q->slots[i];
    return NULL;
}

static task_t *task_allocate(task_queue_t *q) {
    if (!q) return NULL;
    for (unsigned i = 0; i < TASK_CAPACITY; ++i) {
        task_t *t = &q->slots[i];
        if (t->state != TASK_EMPTY) continue;
        do {
            ++q->next_id;
        } while (!q->next_id || task_find(q, q->next_id));
        *t = (task_t){.id = q->next_id, .state = TASK_WAITING};
        return t;
    }
    return NULL;
}

uint32_t task_reminder(task_queue_t *q, uint32_t now, uint32_t seconds, uint32_t count,
                       const char *message) {
    if (!task_delay_ok(seconds) || !count || count > TASK_REPEAT_LIMIT ||
        !task_text_ok(message, JOB_MESSAGE))
        return 0;
    task_t *t = task_allocate(q);
    if (!t) return 0;
    t->kind = TASK_REMINDER;
    t->period = seconds * 1000u;
    t->due = now + t->period;
    t->remaining = count;
    memcpy(t->text, message, strlen(message) + 1);
    return t->id;
}

fat_result_t task_hash(task_queue_t *q, uint32_t now, uint32_t seconds, const char *path,
                       uint32_t *id) {
    if (id) *id = 0;
    if (!q || !id || !task_delay_ok(seconds) || !task_text_ok(path, TASK_TEXT) || path[0] != '/')
        return FAT_ERR_UNSUPPORTED;
    fat_file_t f;
    fat_result_t r = fat_open(path, &f);
    if (r != FAT_OK) return r;
    if (f.size > TASK_HASH_LIMIT) return FAT_ERR_UNSUPPORTED;
    task_t *t = task_allocate(q);
    if (!t) return FAT_ERR_NOSPC;
    t->kind = TASK_HASH;
    t->due = now + seconds * 1000u;
    t->file = f;
    t->generation = fat_generation();
    memcpy(t->text, path, strlen(path) + 1);
    sha256_init(&t->hash);
    *id = t->id;
    return FAT_OK;
}

uint32_t task_left_ms(const task_t *t, uint32_t now) {
    if (!t) return 0;
    if (t->state == TASK_PAUSED) return t->pause_ms;
    if (t->state != TASK_WAITING) return 0;
    uint32_t left = t->due - now;
    return left <= INT32_MAX ? left : 0;
}

bool task_pause(task_t *t, uint32_t now) {
    if (!t || (t->state != TASK_WAITING && t->state != TASK_RUNNING)) return false;
    t->pause_ms = task_left_ms(t, now);
    t->before_pause = t->state;
    t->state = TASK_PAUSED;
    return true;
}

bool task_resume(task_t *t, uint32_t now) {
    if (!t || t->state != TASK_PAUSED) return false;
    t->state = t->before_pause;
    t->due = now + t->pause_ms;
    t->pause_ms = 0;
    return true;
}

bool task_cancel(task_t *t) {
    if (!t || (t->state != TASK_WAITING && t->state != TASK_RUNNING && t->state != TASK_PAUSED))
        return false;
    t->state = TASK_CANCELLED;
    return true;
}

unsigned task_clear_finished(task_queue_t *q) {
    unsigned cleared = 0;
    if (!q) return 0;
    for (unsigned i = 0; i < TASK_CAPACITY; ++i) {
        task_t *t = &q->slots[i];
        if (t->state == TASK_DONE || t->state == TASK_FAILED || t->state == TASK_CANCELLED) {
            *t = (task_t){0};
            ++cleared;
        }
    }
    return cleared;
}

const char *task_state_name(task_state_t state) {
    switch (state) {
    case TASK_WAITING:
        return "waiting";
    case TASK_RUNNING:
        return "running";
    case TASK_PAUSED:
        return "paused";
    case TASK_DONE:
        return "done";
    case TASK_FAILED:
        return "failed";
    case TASK_CANCELLED:
        return "cancelled";
    default:
        return "empty";
    }
}

static void task_hash_tick(task_t *t) {
    /* Any FAT mutation/remount invalidates the previously opened file.
       Never retry or read a changed source as though it were the original. */
    if (t->generation != fat_generation()) {
        t->error = FAT_ERR_IO;
        t->state = TASK_FAILED;
        return;
    }
    t->state = TASK_RUNNING;
    uint32_t n = t->file.size - t->offset;
    if (n) {
        uint8_t buf[512];
        if (n > sizeof buf) n = sizeof buf;
        if (fat_read(&t->file, buf, n) != (int32_t)n) {
            t->error = FAT_ERR_IO;
            t->state = TASK_FAILED;
            return;
        }
        sha256_update(&t->hash, buf, n);
        t->offset += n;
    }
    if (t->offset == t->file.size) {
        sha256_final(&t->hash, t->digest);
        t->state = TASK_DONE;
    }
}

task_t *task_poll(task_queue_t *q, uint32_t now, bool allow_reminder) {
    if (!q) return NULL;
    for (unsigned i = 0; i < TASK_CAPACITY; ++i) {
        unsigned slot = (q->cursor + i) % TASK_CAPACITY;
        task_t *t = &q->slots[slot];
        if (t->state != TASK_RUNNING && (t->state != TASK_WAITING || task_left_ms(t, now)))
            continue;
        if (t->kind == TASK_REMINDER && !allow_reminder) continue;
        q->cursor = (slot + 1u) % TASK_CAPACITY;
        if (t->kind == TASK_REMINDER) {
            if (--t->remaining == 0) t->state = TASK_DONE;
            else
                t->due = now + t->period;
        } else {
            task_hash_tick(t);
        }
        return t;
    }
    return NULL;
}

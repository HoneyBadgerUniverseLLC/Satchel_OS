// SPDX-License-Identifier: GPL-3.0-only
#include "core/jobs.h"
#include "test_util.h"
#include <string.h>
static void test_scheduler(void) {
    task_queue_t q = {0};
    CHECK(!task_reminder(&q, 0, 0, 1, "bad"));
    CHECK(!task_reminder(&q, 0, 86401, 1, "bad"));
    CHECK(!task_reminder(&q, 0, 1, 0, "bad"));
    CHECK(!task_reminder(&q, 0, 1, 65, "bad"));
    CHECK(!task_reminder(&q, 0, 1, 1, ""));
    CHECK(!task_reminder(&q, 0, 1, 1, "bad\nmessage"));
    CHECK(!task_reminder(NULL, 0, 1, 1, "bad"));
    uint32_t one = task_reminder(&q, UINT32_MAX - 499u, 1, 3, "repeat");
    CHECK_EQ(one, 1);
    task_t *a = task_find(&q, one);
    CHECK(a != NULL);
    CHECK_EQ(task_left_ms(a, 499), 1);
    CHECK(task_poll(&q, 499, true) == NULL);
    CHECK(task_poll(&q, 500, false) == NULL);
    CHECK(task_poll(&q, 500, true) == a);
    CHECK_EQ(a->remaining, 2);
    CHECK_EQ(task_left_ms(a, 500), 1000);
    /* Delayed service emits one reminder, not a burst of missed intervals. */
    CHECK(task_poll(&q, 12000, true) == a);
    CHECK_EQ(a->remaining, 1);
    CHECK(task_poll(&q, 12000, true) == NULL);
    CHECK(task_pause(a, 12300));
    CHECK_EQ(a->state, TASK_PAUSED);
    CHECK_EQ(task_left_ms(a, 20000), 700);
    CHECK(task_poll(&q, 20000, true) == NULL);
    CHECK(task_resume(a, 20000));
    CHECK(task_poll(&q, 20699, true) == NULL);
    CHECK(task_poll(&q, 20700, true) == a);
    CHECK_EQ(a->state, TASK_DONE);
    CHECK(!task_pause(a, 20700));
    CHECK(!task_resume(a, 20700));
    CHECK(!task_cancel(a));
    CHECK_EQ(task_clear_finished(&q), 1);
    CHECK(task_find(&q, one) == NULL);

    q = (task_queue_t){0};
    for (unsigned i = 1; i <= TASK_CAPACITY; ++i)
        CHECK_EQ(task_reminder(&q, 0, 1, 2, "queued"), i);
    CHECK(!task_reminder(&q, 0, 1, 1, "full"));
    CHECK_EQ(task_clear_finished(&q), 0);
    for (unsigned i = 1; i <= TASK_CAPACITY; ++i) {
        task_t *t = task_poll(&q, 1000, true);
        CHECK(t != NULL);
        if (t) CHECK_EQ(t->id, i);
    }
    CHECK(task_poll(&q, 1000, true) == NULL);
    CHECK(task_cancel(task_find(&q, 1)));
    CHECK(!task_cancel(task_find(&q, 1)));
    CHECK_EQ(task_clear_finished(&q), 1);
    q.next_id = UINT32_MAX;
    CHECK_EQ(task_reminder(&q, 1000, 1, 1, "reuse"), 1);
    CHECK(task_poll(&q, 2000, true) == task_find(&q, 1));
    for (unsigned i = 2; i <= TASK_CAPACITY; ++i) {
        task_t *t = task_poll(&q, 2000, true);
        CHECK(t != NULL);
        if (t) CHECK_EQ(t->id, i);
    }
    CHECK_EQ(task_clear_finished(&q), TASK_CAPACITY);
    CHECK(task_poll(&q, 2000, true) == NULL);
}

void test_jobs(void) {
    test_scheduler();
    job_queue_t q = {0};
    reminder_t out;
    CHECK(!job_remind(&q, 0, 0, "x"));
    CHECK(!job_remind(&q, 0, 86401, "x"));
    CHECK(!job_remind(&q, 0, 1, ""));
    char msg[JOB_MESSAGE + 1];
    memset(msg, 'a', JOB_MESSAGE);
    msg[JOB_MESSAGE] = 0;
    CHECK(!job_remind(&q, 0, 1, msg));
    CHECK_EQ(job_remind(&q, UINT32_MAX - 499, 1, "wrap"), 1);
    CHECK(!job_take_due(&q, 499, &out));
    CHECK(job_take_due(&q, 500, &out));
    CHECK_EQ(strcmp(out.message, "wrap"), 0);
    CHECK(!job_take_due(&q, 500, &out));
    q = (job_queue_t){0};
    for (unsigned i = 1; i <= JOB_CAPACITY; i++)
        CHECK_EQ(job_remind(&q, 0, 1, "old"), i);
    CHECK(!job_remind(&q, 0, 1, "overflow"));
    CHECK(job_take_due(&q, 1000, &out));
    CHECK_EQ(out.id, 1);
    q.next_id = UINT32_MAX;
    CHECK_EQ(job_remind(&q, 1000, 1, "new"), 1);
    CHECK(job_take_due(&q, 2000, &out));
    CHECK_EQ(out.id, 2);
    CHECK(job_cancel(&q, 1));
    CHECK(!job_cancel(&q, 1));
    CHECK(!job_cancel(&q, 0));
    for (unsigned i = 3; i <= JOB_CAPACITY; i++) {
        CHECK(job_take_due(&q, 2000, &out));
        CHECK_EQ(out.id, i);
    }
    CHECK(!job_take_due(&q, 2000, &out));
}

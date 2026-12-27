#include "trigger.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    struct trigger t = {0};
    assert(evaluate(&t, PRESENT, false, 2, 1000) == START);
    assert(evaluate(&t, PRESENT, false, 2, 2000) == NONE);
    t.in_start_call = true;
    recording_starting(&t, 2000);
    t.in_start_call = false;
    recording_started(&t);
    assert(t.owned);
    assert(evaluate(&t, ABSENT, true, 2, 3000) == NONE);
    assert(evaluate(&t, UNKNOWN, true, 2, 5000) == NONE);
    assert(evaluate(&t, ABSENT, true, 2, 6000) == NONE);
    assert(evaluate(&t, PRESENT, true, 2, 7000) == NONE);
    assert(evaluate(&t, ABSENT, true, 2, 8000) == NONE);
    assert(evaluate(&t, ABSENT, true, 2, 9999) == NONE);
    assert(evaluate(&t, ABSENT, true, 2, 10000) == STOP);
    assert(evaluate(&t, ABSENT, true, 2, 11000) == NONE);
    recording_stopping(&t);
    assert(evaluate(&t, PRESENT, false, 2, 12000) == NONE);
    recording_stopped(&t);
    assert(evaluate(&t, PRESENT, false, 2, 13000) == START);

    // A failed request must not cause periodic retries or give ownership of
    // an independent recording that starts later.
    t.in_start_call = true;
    recording_starting(&t, 13000);
    t.in_start_call = false;
    assert(evaluate(&t, PRESENT, false, 2, 29000) == NONE);
    assert(!t.pending_ours);
    recording_starting(&t, 30000);
    recording_started(&t);
    assert(!t.owned);
    assert(evaluate(&t, ABSENT, true, 2, 31000) == NONE);
    assert(evaluate(&t, ABSENT, true, 2, 41000) == NONE);
    assert(evaluate(&t, PRESENT, true, 2, 42000) == NONE);
    recording_stopped(&t);
    assert(evaluate(&t, PRESENT, false, 2, 43000) == NONE);
    puts("PASS  trigger state, error handling, ownership, re-arm and timing");
}

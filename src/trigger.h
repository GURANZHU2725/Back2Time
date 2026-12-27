#pragma once

#include <stdbool.h>
#include <stdint.h>

enum match_result { UNKNOWN, ABSENT, PRESENT };
enum action { NONE, START, STOP };

struct trigger {
    bool consumed;         // At most one attempt per continuous match.
    bool in_start_call;    // STARTING is synchronous in OBS 32 on the UI thread.
    bool pending_ours;
    bool owned;
    bool stopping;
    uint64_t starting_until;
    uint64_t missing_since;
};

enum action evaluate(struct trigger *s, enum match_result match, bool recording,
                     unsigned stop_seconds, uint64_t now);
void recording_starting(struct trigger *s, uint64_t now);
void recording_started(struct trigger *s);
void recording_stopping(struct trigger *s);
void recording_stopped(struct trigger *s);

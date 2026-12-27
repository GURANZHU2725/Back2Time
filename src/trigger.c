#include "trigger.h"

void recording_starting(struct trigger *s, uint64_t now)
{
    // A later external start supersedes a failed plugin request.
    s->owned = false;
    s->pending_ours = s->in_start_call;
    s->starting_until = now + 15000;
    s->stopping = false;
}

void recording_started(struct trigger *s)
{
    s->owned = s->pending_ours;
    s->pending_ours = false;
    s->starting_until = 0;
    s->stopping = false;
}

void recording_stopping(struct trigger *s)
{
    s->owned = s->pending_ours = false;
    s->starting_until = 0;
    s->stopping = true;
}

void recording_stopped(struct trigger *s)
{
    recording_stopping(s);
    s->stopping = false;
    // Keep consumed set if the target is still present. Respect a manual stop.
}

enum action evaluate(struct trigger *s, enum match_result match, bool recording,
                     unsigned stop_seconds, uint64_t now)
{
    if (s->starting_until && now >= s->starting_until) {
        s->pending_ours = false;
        s->starting_until = 0;
    }
    if (match == UNKNOWN) {
        s->missing_since = 0; // A failed scan is not evidence of an exit.
        return NONE;
    }
    if (match == PRESENT) {
        s->missing_since = 0;
        if (s->consumed || s->stopping)
            return NONE;
        s->consumed = true;
        if (!recording && !s->owned && !s->starting_until && !s->in_start_call)
            return START;
        return NONE;
    }
    if (!s->missing_since) {
        s->missing_since = now;
        return NONE;
    }
    uint64_t elapsed = now - s->missing_since;
    if (elapsed >= 1000)
        s->consumed = false;
    if (stop_seconds && s->owned && recording && !s->stopping &&
        elapsed >= (uint64_t)stop_seconds * 1000) {
        s->stopping = true;
        return STOP;
    }
    return NONE;
}

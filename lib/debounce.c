#include "debounce.h"

void debounce_init(debounce_t *db, uint8_t threshold, bool initial_state)
{
    db->threshold = (threshold == 0u) ? 1u : threshold;
    db->counter   = 0u;
    db->state     = initial_state;
}

debounce_event_t debounce_update(debounce_t *db, bool raw_active)
{
    if (raw_active == db->state) {
        db->counter = 0u;
        return DEBOUNCE_NO_EVENT;
    }

    db->counter++;
    if (db->counter < db->threshold) {
        return DEBOUNCE_NO_EVENT;
    }

    db->counter = 0u;
    db->state   = raw_active;
    return raw_active ? DEBOUNCE_ASSERTED : DEBOUNCE_RELEASED;
}

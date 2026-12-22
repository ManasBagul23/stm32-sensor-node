/*
 * debounce.h - Counter-based input debouncer.
 *
 * Call debounce_update() at a fixed rate with the raw input level. The
 * debounced state only changes after the raw input has disagreed with it
 * for `threshold` consecutive samples; any bounce resets the count.
 * Example: 5 ms sampling with threshold 4 gives a 20 ms debounce window.
 */
#ifndef DEBOUNCE_H
#define DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DEBOUNCE_NO_EVENT = 0,
    DEBOUNCE_ASSERTED,   /* stable transition to active (e.g. pressed)  */
    DEBOUNCE_RELEASED,   /* stable transition to inactive (released)    */
} debounce_event_t;

typedef struct {
    uint8_t threshold;
    uint8_t counter;
    bool    state;
} debounce_t;

void debounce_init(debounce_t *db, uint8_t threshold, bool initial_state);
debounce_event_t debounce_update(debounce_t *db, bool raw_active);

static inline bool debounce_state(const debounce_t *db)
{
    return db->state;
}

#endif /* DEBOUNCE_H */

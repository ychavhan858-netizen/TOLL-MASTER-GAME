#include "game.h"
#include <string.h>

void stack_init(UndoStack *s) {
    if (!s) return;
    memset(s, 0, sizeof(UndoStack));
    s->top = -1;
}

int stack_is_empty(const UndoStack *s) {
    return (!s || s->top < 0);
}

int stack_is_full(const UndoStack *s) {
    return (!s || s->top >= MAX_STACK_CAPACITY - 1);
}

int stack_size(const UndoStack *s) {
    return s ? (s->top + 1) : 0;
}

int stack_push(UndoStack *s, const GameSnapshot *state) {
    if (!s || !state) return 0;

    /* If stack is full, shift older entries down so most recent undo stays available */
    if (stack_is_full(s)) {
        for (int i = 0; i < MAX_STACK_CAPACITY - 1; i++) {
            s->states[i] = s->states[i + 1];
        }
        s->states[MAX_STACK_CAPACITY - 1] = *state;
        return 1;
    }

    s->top++;
    s->states[s->top] = *state;
    return 1;
}

int stack_pop(UndoStack *s, GameSnapshot *out_state) {
    if (!s || stack_is_empty(s)) {
        return 0;
    }
    if (out_state) {
        *out_state = s->states[s->top];
    }
    s->top--;
    return 1;
}

int stack_peek(const UndoStack *s, GameSnapshot *out_state) {
    if (!s || stack_is_empty(s)) {
        return 0;
    }
    if (out_state) {
        *out_state = s->states[s->top];
    }
    return 1;
}

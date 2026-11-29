#ifndef GAME_H
#define GAME_H

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define EXPORT
#endif

#define MAX_QUEUE_CAPACITY 64
#define MAX_STACK_CAPACITY 128
#define MAX_EXITED_LOG 128
#define MAX_LABEL_LEN 24
#define MAX_MESSAGE_LEN 256
#define TOLL_GATE_CAPACITY 2

#define VEHICLE_CAR 1
#define VEHICLE_BUS 2

#define STATUS_PLAYING 0
#define STATUS_VICTORY 1
#define STATUS_GAMEOVER 2

typedef struct {
    int id;
    int type;              /* VEHICLE_CAR (1) or VEHICLE_BUS (2) */
    int units;             /* 1 for car, 2 for bus */
    int passes_total;      /* 1 for car, 2 for bus */
    int passes_remaining;  /* Decrements on each pass through toll gate */
    char label[MAX_LABEL_LEN];
} Vehicle;

typedef struct {
    Vehicle items[MAX_QUEUE_CAPACITY];
    int front;
    int rear;
    int count;
} VehicleQueue;

typedef struct {
    int id;
    int type;
    char label[MAX_LABEL_LEN];
    int exit_round;
} ExitedRecord;

typedef struct {
    VehicleQueue queue;
    ExitedRecord exited[MAX_EXITED_LOG];
    int exited_count;
    int current_round;
    int max_rounds;
    int score;
    int next_vehicle_id;
    int game_status;
    int current_level;
    int initial_optimal_rounds;
    char last_message[MAX_MESSAGE_LEN];
} GameSnapshot;

typedef struct {
    GameSnapshot states[MAX_STACK_CAPACITY];
    int top;
} UndoStack;

typedef struct {
    GameSnapshot current;
    UndoStack undo_stack;
    int last_error_code;
} GameEngine;

/* Array-based FIFO Queue operations (queue.c) */
void queue_init(VehicleQueue *q);
int queue_is_empty(const VehicleQueue *q);
int queue_is_full(const VehicleQueue *q);
int queue_size(const VehicleQueue *q);
int queue_enqueue(VehicleQueue *q, Vehicle v);
int queue_dequeue(VehicleQueue *q, Vehicle *out);
int queue_peek(const VehicleQueue *q, Vehicle *out);
int queue_get_at(const VehicleQueue *q, int offset, Vehicle *out);
int queue_find_index_by_id(const VehicleQueue *q, int id);
int queue_update_by_id(VehicleQueue *q, int id, int new_type, const char *new_label);
int queue_delete_by_id(VehicleQueue *q, int id);

/* LIFO Stack operations for Undo (stack.c) */
void stack_init(UndoStack *s);
int stack_is_empty(const UndoStack *s);
int stack_is_full(const UndoStack *s);
int stack_size(const UndoStack *s);
int stack_push(UndoStack *s, const GameSnapshot *state);
int stack_pop(UndoStack *s, GameSnapshot *out_state);
int stack_peek(const UndoStack *s, GameSnapshot *out_state);

/* Core Game & Exported WebAssembly API (main.c) */
EXPORT void init_game(int level);
EXPORT void restart_game(void);
EXPORT int add_vehicle(int type, const char *label);
EXPORT int update_vehicle(int id, int new_type, const char *new_label);
EXPORT int delete_vehicle(int id);
EXPORT int validate_dispatch(int dispatch_count);
EXPORT int process_round(int dispatch_count);
EXPORT int process_selection(int idx0, int idx1, int sel_count);
EXPORT int undo_action(void);
EXPORT int compute_greedy_optimal_rounds(void);
EXPORT int get_greedy_next_batch_size(void);
EXPORT const char* get_state_json(void);

/* Scalar Getters */
EXPORT int get_queue_count(void);
EXPORT int get_undo_count(void);
EXPORT int get_current_round(void);
EXPORT int get_max_rounds(void);
EXPORT int get_score(void);
EXPORT int get_game_status(void);
EXPORT int get_optimal_rounds(void);
EXPORT int get_current_level(void);
EXPORT int get_exited_count(void);
EXPORT int get_last_error_code(void);
EXPORT int get_vehicle_id(int offset);
EXPORT int get_vehicle_type(int offset);
EXPORT int get_vehicle_units(int offset);
EXPORT int get_vehicle_passes_remaining(int offset);
EXPORT int get_vehicle_passes_total(int offset);
EXPORT const char* get_vehicle_label(int offset);
EXPORT const char* get_last_message(void);

#endif /* GAME_H */

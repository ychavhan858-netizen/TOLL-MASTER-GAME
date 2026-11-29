#include "game.h"
#include <stdio.h>
#include <string.h>

static GameEngine g_engine;
static char g_json_buffer[16384];
static char g_label_buffer[MAX_LABEL_LEN];

static Vehicle create_vehicle_struct(int id, int type, const char *custom_label) {
    Vehicle v;
    memset(&v, 0, sizeof(Vehicle));
    v.id = id;
    v.type = (type == VEHICLE_BUS) ? VEHICLE_BUS : VEHICLE_CAR;
    if (v.type == VEHICLE_BUS) {
        v.units = 2;
        v.passes_total = 2;
        v.passes_remaining = 2;
    } else {
        v.units = 1;
        v.passes_total = 1;
        v.passes_remaining = 1;
    }

    if (custom_label && custom_label[0] != '\0') {
        snprintf(v.label, MAX_LABEL_LEN, "%s", custom_label);
    } else {
        snprintf(v.label, MAX_LABEL_LEN, "%s-%02d",
                 v.type == VEHICLE_BUS ? "BUS" : "CAR", v.id);
    }
    return v;
}

static void json_escape(const char *src, char *dst, size_t dst_size) {
    size_t j = 0;
    if (!src || dst_size == 0) {
        if (dst_size > 0) dst[0] = '\0';
        return;
    }
    for (size_t i = 0; src[i] != '\0' && j + 2 < dst_size; i++) {
        unsigned char c = (unsigned char)src[i];
        if (c == '"' || c == '\\') {
            if (j + 3 >= dst_size) break;
            dst[j++] = '\\';
            dst[j++] = (char)c;
        } else if (c == '\n') {
            if (j + 3 >= dst_size) break;
            dst[j++] = '\\';
            dst[j++] = 'n';
        } else if (c == '\r') {
            continue;
        } else if (c >= 32) {
            dst[j++] = (char)c;
        }
    }
    dst[j] = '\0';
}

static void set_message(const char *msg, int error_code) {
    snprintf(g_engine.current.last_message, MAX_MESSAGE_LEN, "%s", msg ? msg : "");
    g_engine.last_error_code = error_code;
}

static void seed_vehicle(int type) {
    if (queue_is_full(&g_engine.current.queue)) return;
    int id = g_engine.current.next_vehicle_id++;
    Vehicle v = create_vehicle_struct(id, type, NULL);
    queue_enqueue(&g_engine.current.queue, v);
}

static void recalculate_optimal_after_edit(void) {
    int rem = compute_greedy_optimal_rounds();
    g_engine.current.initial_optimal_rounds = g_engine.current.current_round + rem;
    if (g_engine.current.current_level == 0) {
        int target_max = g_engine.current.initial_optimal_rounds + 3;
        if (target_max < 3) target_max = 3;
        g_engine.current.max_rounds = target_max;
    } else if (g_engine.current.max_rounds < g_engine.current.initial_optimal_rounds) {
        g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds + 2;
    }
}

EXPORT void init_game(int level) {
    memset(&g_engine, 0, sizeof(GameEngine));
    queue_init(&g_engine.current.queue);
    stack_init(&g_engine.undo_stack);

    g_engine.current.current_round = 0;
    g_engine.current.score = 0;
    g_engine.current.exited_count = 0;
    g_engine.current.next_vehicle_id = 1;
    g_engine.current.game_status = STATUS_PLAYING;
    g_engine.current.current_level = level;
    g_engine.last_error_code = 0;

    switch (level) {
        case 1: /* Morning Commute: [Car, Car, Bus, Car] -> Optimal: 4, Worst: 5 */
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds;
            set_message("Level 1: Morning Commute. Pair the 2 front cars to clear in 4 rounds!", 0);
            break;

        case 2: /* Express Lane: [Bus, Car, Car, Bus, Car] -> Optimal: 6, Worst: 7 */
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds;
            set_message("Level 2: Express Lane. Buses take 2 passes and return to queue rear!", 0);
            break;

        case 3: /* Rush Hour Convoy: [Car, Car, Car, Car, Bus, Car, Car] -> Optimal: 5, Worst: 8 */
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds + 1;
            set_message("Level 3: Rush Hour Convoy. Keep strict FIFO order & minimize rounds!", 0);
            break;

        case 4: /* Double Decker Fleet: [Bus, Bus, Car, Car, Car, Bus] -> Optimal: 8, Worst: 9 */
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds;
            set_message("Level 4: Double Decker Fleet. Heavy bus traffic ahead!", 0);
            break;

        case 5: /* Highway Gridlock: [Car, Bus, Car, Car, Bus, Car, Car, Bus] -> Optimal: 9, Worst: 11 */
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds + 1;
            set_message("Level 5: Highway Gridlock. Master the Greedy toll schedule!", 0);
            break;

        case 0: /* Custom Sandbox */
        default:
            g_engine.current.current_level = 0;
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_CAR);
            seed_vehicle(VEHICLE_BUS);
            g_engine.current.initial_optimal_rounds = compute_greedy_optimal_rounds();
            g_engine.current.max_rounds = g_engine.current.initial_optimal_rounds + 3;
            set_message("Custom Sandbox: Add, Edit, or Delete vehicles in the FIFO queue!", 0);
            break;
    }
}

EXPORT void restart_game(void) {
    init_game(g_engine.current.current_level);
}

EXPORT int add_vehicle(int type, const char *label) {
    if (type != VEHICLE_CAR && type != VEHICLE_BUS) {
        set_message("Invalid vehicle type! Use Car (1) or Bus (2).", 1);
        return 0;
    }
    if (queue_is_full(&g_engine.current.queue)) {
        set_message("Waiting queue is full (max 64 vehicles)!", 2);
        return 0;
    }
    if (g_engine.current.game_status == STATUS_GAMEOVER) {
        set_message("Game Over! Undo or Restart before adding vehicles.", 3);
        return 0;
    }

    stack_push(&g_engine.undo_stack, &g_engine.current);

    int id = g_engine.current.next_vehicle_id++;
    Vehicle v = create_vehicle_struct(id, type, label);
    queue_enqueue(&g_engine.current.queue, v);

    /* Adding a vehicle reactivates play if already in victory state */
    if (g_engine.current.game_status == STATUS_VICTORY) {
        g_engine.current.game_status = STATUS_PLAYING;
    }

    recalculate_optimal_after_edit();

    char msg[MAX_MESSAGE_LEN];
    snprintf(msg, sizeof(msg), "Added %s (%s, %d unit%s, %d pass%s) to queue rear.",
             v.label,
             v.type == VEHICLE_BUS ? "Bus" : "Car",
             v.units, v.units > 1 ? "s" : "",
             v.passes_total, v.passes_total > 1 ? "es" : "");
    set_message(msg, 0);
    return id;
}

EXPORT int update_vehicle(int id, int new_type, const char *new_label) {
    if (new_type != VEHICLE_CAR && new_type != VEHICLE_BUS) {
        set_message("Invalid vehicle type for update.", 1);
        return 0;
    }
    if (g_engine.current.game_status != STATUS_PLAYING) {
        set_message("Cannot edit vehicles after level ends. Undo or Restart first.", 3);
        return 0;
    }

    int idx = queue_find_index_by_id(&g_engine.current.queue, id);
    if (idx < 0) {
        set_message("Vehicle not found in queue.", 4);
        return 0;
    }

    stack_push(&g_engine.undo_stack, &g_engine.current);

    if (!queue_update_by_id(&g_engine.current.queue, id, new_type, new_label)) {
        GameSnapshot dummy;
        stack_pop(&g_engine.undo_stack, &dummy);
        set_message("Failed to update vehicle.", 4);
        return 0;
    }

    recalculate_optimal_after_edit();

    Vehicle updated;
    queue_get_at(&g_engine.current.queue, idx, &updated);
    char msg[MAX_MESSAGE_LEN];
    snprintf(msg, sizeof(msg), "Updated #%d -> %s (%s).",
             id, updated.label, updated.type == VEHICLE_BUS ? "Bus" : "Car");
    set_message(msg, 0);
    return 1;
}

EXPORT int delete_vehicle(int id) {
    if (g_engine.current.game_status != STATUS_PLAYING) {
        set_message("Cannot delete vehicles after level ends. Undo or Restart first.", 3);
        return 0;
    }

    int idx = queue_find_index_by_id(&g_engine.current.queue, id);
    if (idx < 0) {
        set_message("Vehicle not found in queue.", 4);
        return 0;
    }

    Vehicle target;
    queue_get_at(&g_engine.current.queue, idx, &target);

    stack_push(&g_engine.undo_stack, &g_engine.current);
    queue_delete_by_id(&g_engine.current.queue, id);

    recalculate_optimal_after_edit();

    char msg[MAX_MESSAGE_LEN];
    snprintf(msg, sizeof(msg), "Deleted %s from waiting queue (FIFO preserved).", target.label);
    set_message(msg, 0);
    return 1;
}

EXPORT int validate_dispatch(int dispatch_count) {
    if (g_engine.current.game_status != STATUS_PLAYING) {
        return 0;
    }
    int q_len = queue_size(&g_engine.current.queue);
    if (q_len == 0) {
        return 0;
    }
    if (dispatch_count < 1 || dispatch_count > 2 || dispatch_count > q_len) {
        return 0;
    }

    Vehicle v0;
    queue_get_at(&g_engine.current.queue, 0, &v0);
    int total_units = v0.units;

    if (dispatch_count == 2) {
        Vehicle v1;
        queue_get_at(&g_engine.current.queue, 1, &v1);
        total_units += v1.units;
    }

    return (total_units <= TOLL_GATE_CAPACITY) ? 1 : 0;
}

EXPORT int process_round(int dispatch_count) {
    if (g_engine.current.game_status == STATUS_VICTORY) {
        set_message("Level already cleared! Restart or select next level.", 3);
        return 0;
    }
    if (g_engine.current.game_status == STATUS_GAMEOVER) {
        set_message("Game Over! Out of rounds. Use UNDO or Restart.", 3);
        return 0;
    }

    int q_len = queue_size(&g_engine.current.queue);
    if (q_len == 0) {
        set_message("Queue is empty! Add vehicles to dispatch.", 5);
        return 0;
    }

    if (dispatch_count < 1 || dispatch_count > 2) {
        set_message("Invalid combination: Toll gate processes 1 or 2 front vehicles per round.", 6);
        return 0;
    }

    if (dispatch_count > q_len) {
        set_message("Not enough vehicles in the waiting queue for that batch size.", 6);
        return 0;
    }

    Vehicle v0;
    queue_get_at(&g_engine.current.queue, 0, &v0);
    int total_units = v0.units;
    Vehicle v1;
    if (dispatch_count == 2) {
        queue_get_at(&g_engine.current.queue, 1, &v1);
        total_units += v1.units;
    }

    if (total_units > TOLL_GATE_CAPACITY) {
        char msg[MAX_MESSAGE_LEN];
        snprintf(msg, sizeof(msg),
                 "Invalid combination: %s (%du) + %s (%du) = %d units exceeds gate capacity of %d!",
                 v0.label, v0.units, v1.label, v1.units, total_units, TOLL_GATE_CAPACITY);
        set_message(msg, 7);
        return 0;
    }

    /* Valid move: save snapshot onto LIFO Undo Stack */
    stack_push(&g_engine.undo_stack, &g_engine.current);

    g_engine.current.current_round++;
    char msg[MAX_MESSAGE_LEN];
    msg[0] = '\0';

    if (dispatch_count == 1) {
        Vehicle dispatched;
        queue_dequeue(&g_engine.current.queue, &dispatched);
        dispatched.passes_remaining--;

        if (dispatched.passes_remaining > 0) {
            /* Long Bus after Pass 1: return to rear of waiting queue */
            queue_enqueue(&g_engine.current.queue, dispatched);
            g_engine.current.score += 50;
            snprintf(msg, sizeof(msg),
                     "Round %d: %s completed Pass 1/%d (2u) & returned to queue rear (+50 pts).",
                     g_engine.current.current_round, dispatched.label, dispatched.passes_total);
        } else {
            if (g_engine.current.exited_count < MAX_EXITED_LOG) {
                ExitedRecord rec;
                rec.id = dispatched.id;
                rec.type = dispatched.type;
                snprintf(rec.label, MAX_LABEL_LEN, "%s", dispatched.label);
                rec.exit_round = g_engine.current.current_round;
                g_engine.current.exited[g_engine.current.exited_count++] = rec;
            }
            int pts = (dispatched.type == VEHICLE_BUS) ? 150 : 100;
            g_engine.current.score += pts;
            snprintf(msg, sizeof(msg),
                     "Round %d: %s cleared the toll gate and exited! (+%d pts)",
                     g_engine.current.current_round, dispatched.label, pts);
        }
    } else {
        /* Dispatching 2 Cars (1u + 1u = 2u) */
        Vehicle c0, c1;
        queue_dequeue(&g_engine.current.queue, &c0);
        queue_dequeue(&g_engine.current.queue, &c1);

        c0.passes_remaining = 0;
        c1.passes_remaining = 0;

        if (g_engine.current.exited_count < MAX_EXITED_LOG) {
            ExitedRecord r0 = {c0.id, c0.type, "", g_engine.current.current_round};
            snprintf(r0.label, MAX_LABEL_LEN, "%s", c0.label);
            g_engine.current.exited[g_engine.current.exited_count++] = r0;
        }
        if (g_engine.current.exited_count < MAX_EXITED_LOG) {
            ExitedRecord r1 = {c1.id, c1.type, "", g_engine.current.current_round};
            snprintf(r1.label, MAX_LABEL_LEN, "%s", c1.label);
            g_engine.current.exited[g_engine.current.exited_count++] = r1;
        }

        g_engine.current.score += 250; /* 200 base + 50 greedy combo bonus */
        snprintf(msg, sizeof(msg),
                 "Round %d: Combo! %s + %s (2/2 units) exited together! (+250 pts)",
                 g_engine.current.current_round, c0.label, c1.label);
    }

    /* Check Victory / Game Over conditions */
    if (queue_is_empty(&g_engine.current.queue) && g_engine.current.exited_count > 0) {
        g_engine.current.game_status = STATUS_VICTORY;
        int rounds_saved = g_engine.current.max_rounds - g_engine.current.current_round;
        if (rounds_saved > 0) {
            g_engine.current.score += rounds_saved * 100;
        }
        if (g_engine.current.current_round <= g_engine.current.initial_optimal_rounds) {
            g_engine.current.score += 300;
            snprintf(msg, sizeof(msg),
                     "VICTORY in %d rounds (Greedy Optimal %d)! +300 Master Bonus!",
                     g_engine.current.current_round, g_engine.current.initial_optimal_rounds);
        } else {
            snprintf(msg, sizeof(msg),
                     "VICTORY! All vehicles cleared in %d rounds (Optimal: %d).",
                     g_engine.current.current_round, g_engine.current.initial_optimal_rounds);
        }
    } else if (g_engine.current.current_round >= g_engine.current.max_rounds) {
        g_engine.current.game_status = STATUS_GAMEOVER;
        snprintf(msg, sizeof(msg),
                 "GAME OVER! Reached max %d rounds with %d vehicle(s) left. Undo or Restart!",
                 g_engine.current.max_rounds, queue_size(&g_engine.current.queue));
    }

    set_message(msg, 0);
    return 1;
}

EXPORT int process_selection(int idx0, int idx1, int sel_count) {
    if (g_engine.current.game_status == STATUS_VICTORY) {
        set_message("Level already cleared! Restart or choose another level.", 3);
        return 0;
    }
    if (g_engine.current.game_status == STATUS_GAMEOVER) {
        set_message("Game Over! Use UNDO or Restart to try again.", 3);
        return 0;
    }
    int q_len = queue_size(&g_engine.current.queue);
    if (q_len == 0) {
        set_message("Queue is empty! Add vehicles before dispatching.", 5);
        return 0;
    }
    if (sel_count <= 0) {
        set_message("Select at least 1 front vehicle to send through the toll gate.", 6);
        return 0;
    }
    if (sel_count > 2) {
        set_message("Invalid combination: Max 2 vehicles / 2 units allowed per round!", 7);
        return 0;
    }

    if (sel_count == 1) {
        if (idx0 != 0) {
            set_message("FIFO Violation: Strict FIFO order requires dispatching #1 (front) first!", 8);
            return 0;
        }
        return process_round(1);
    }

    /* sel_count == 2: normalize order */
    int first = idx0 < idx1 ? idx0 : idx1;
    int second = idx0 < idx1 ? idx1 : idx0;

    if (first != 0 || second != 1) {
        set_message("FIFO Violation: You must dispatch consecutive vehicles from the front (#1 and #2)!", 8);
        return 0;
    }

    return process_round(2);
}

EXPORT int undo_action(void) {
    if (stack_is_empty(&g_engine.undo_stack)) {
        set_message("Nothing to undo! Undo stack is empty.", 9);
        return 0;
    }

    GameSnapshot prev;
    if (!stack_pop(&g_engine.undo_stack, &prev)) {
        set_message("Undo failed.", 9);
        return 0;
    }

    g_engine.current = prev;
    set_message("Undid last action (restored from LIFO Stack).", 0);
    return 1;
}

EXPORT int compute_greedy_optimal_rounds(void) {
    VehicleQueue sim = g_engine.current.queue;
    int rounds = 0;

    /* Safety cap prevents infinite loops on malformed state */
    int guard = 0;
    while (!queue_is_empty(&sim) && guard < 1024) {
        guard++;
        Vehicle v0;
        queue_dequeue(&sim, &v0);

        if (v0.type == VEHICLE_CAR) {
            /* Greedily pair with second vehicle if it is also a 1-unit Car */
            if (!queue_is_empty(&sim)) {
                Vehicle v1;
                queue_peek(&sim, &v1);
                if (v0.units + v1.units <= TOLL_GATE_CAPACITY) {
                    queue_dequeue(&sim, &v1);
                }
            }
            rounds++;
        } else {
            /* Long Bus consumes full 2 units of gate capacity */
            v0.passes_remaining--;
            if (v0.passes_remaining > 0) {
                queue_enqueue(&sim, v0);
            }
            rounds++;
        }
    }

    return rounds;
}

EXPORT int get_greedy_next_batch_size(void) {
    int q_len = queue_size(&g_engine.current.queue);
    if (q_len == 0) return 0;
    if (q_len >= 2) {
        Vehicle v0, v1;
        queue_get_at(&g_engine.current.queue, 0, &v0);
        queue_get_at(&g_engine.current.queue, 1, &v1);
        if (v0.units + v1.units <= TOLL_GATE_CAPACITY) {
            return 2;
        }
    }
    return 1;
}

EXPORT const char* get_state_json(void) {
    char esc_msg[MAX_MESSAGE_LEN * 2];
    char esc_label[MAX_LABEL_LEN * 2];
    json_escape(g_engine.current.last_message, esc_msg, sizeof(esc_msg));

    int greedy_rem = compute_greedy_optimal_rounds();
    int greedy_next = get_greedy_next_batch_size();
    int q_len = queue_size(&g_engine.current.queue);

    int pos = snprintf(
        g_json_buffer, sizeof(g_json_buffer),
        "{\"level\":%d,\"round\":%d,\"maxRounds\":%d,\"optimalRounds\":%d,"
        "\"greedyRemaining\":%d,\"greedyNextBatch\":%d,\"score\":%d,"
        "\"status\":%d,\"undoCount\":%d,\"errorCode\":%d,\"message\":\"%s\",\"queue\":[",
        g_engine.current.current_level,
        g_engine.current.current_round,
        g_engine.current.max_rounds,
        g_engine.current.initial_optimal_rounds,
        greedy_rem,
        greedy_next,
        g_engine.current.score,
        g_engine.current.game_status,
        stack_size(&g_engine.undo_stack),
        g_engine.last_error_code,
        esc_msg
    );

    for (int i = 0; i < q_len && pos < (int)sizeof(g_json_buffer) - 256; i++) {
        Vehicle v;
        queue_get_at(&g_engine.current.queue, i, &v);
        json_escape(v.label, esc_label, sizeof(esc_label));
        pos += snprintf(
            g_json_buffer + pos, sizeof(g_json_buffer) - (size_t)pos,
            "%s{\"id\":%d,\"type\":%d,\"units\":%d,\"passesTotal\":%d,\"passesRemaining\":%d,\"label\":\"%s\"}",
            (i > 0) ? "," : "",
            v.id, v.type, v.units, v.passes_total, v.passes_remaining, esc_label
        );
    }

    pos += snprintf(g_json_buffer + pos, sizeof(g_json_buffer) - (size_t)pos, "],\"exited\":[");

    for (int i = 0; i < g_engine.current.exited_count && pos < (int)sizeof(g_json_buffer) - 128; i++) {
        ExitedRecord *r = &g_engine.current.exited[i];
        json_escape(r->label, esc_label, sizeof(esc_label));
        pos += snprintf(
            g_json_buffer + pos, sizeof(g_json_buffer) - (size_t)pos,
            "%s{\"id\":%d,\"type\":%d,\"label\":\"%s\",\"exitRound\":%d}",
            (i > 0) ? "," : "",
            r->id, r->type, esc_label, r->exit_round
        );
    }

    snprintf(g_json_buffer + pos, sizeof(g_json_buffer) - (size_t)pos, "]}");
    return g_json_buffer;
}

/* Scalar getters */
EXPORT int get_queue_count(void) { return queue_size(&g_engine.current.queue); }
EXPORT int get_undo_count(void) { return stack_size(&g_engine.undo_stack); }
EXPORT int get_current_round(void) { return g_engine.current.current_round; }
EXPORT int get_max_rounds(void) { return g_engine.current.max_rounds; }
EXPORT int get_score(void) { return g_engine.current.score; }
EXPORT int get_game_status(void) { return g_engine.current.game_status; }
EXPORT int get_optimal_rounds(void) { return g_engine.current.initial_optimal_rounds; }
EXPORT int get_current_level(void) { return g_engine.current.current_level; }
EXPORT int get_exited_count(void) { return g_engine.current.exited_count; }
EXPORT int get_last_error_code(void) { return g_engine.last_error_code; }

EXPORT int get_vehicle_id(int offset) {
    Vehicle v;
    return queue_get_at(&g_engine.current.queue, offset, &v) ? v.id : -1;
}

EXPORT int get_vehicle_type(int offset) {
    Vehicle v;
    return queue_get_at(&g_engine.current.queue, offset, &v) ? v.type : 0;
}

EXPORT int get_vehicle_units(int offset) {
    Vehicle v;
    return queue_get_at(&g_engine.current.queue, offset, &v) ? v.units : 0;
}

EXPORT int get_vehicle_passes_remaining(int offset) {
    Vehicle v;
    return queue_get_at(&g_engine.current.queue, offset, &v) ? v.passes_remaining : 0;
}

EXPORT int get_vehicle_passes_total(int offset) {
    Vehicle v;
    return queue_get_at(&g_engine.current.queue, offset, &v) ? v.passes_total : 0;
}

EXPORT const char* get_vehicle_label(int offset) {
    Vehicle v;
    if (!queue_get_at(&g_engine.current.queue, offset, &v)) {
        g_label_buffer[0] = '\0';
        return g_label_buffer;
    }
    snprintf(g_label_buffer, MAX_LABEL_LEN, "%s", v.label);
    return g_label_buffer;
}

EXPORT const char* get_last_message(void) {
    return g_engine.current.last_message;
}

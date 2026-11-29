#include "game.h"
#include <stdio.h>
#include <string.h>

void queue_init(VehicleQueue *q) {
    if (!q) return;
    memset(q, 0, sizeof(VehicleQueue));
    q->front = 0;
    q->rear = -1;
    q->count = 0;
}

int queue_is_empty(const VehicleQueue *q) {
    return (!q || q->count == 0);
}

int queue_is_full(const VehicleQueue *q) {
    return (!q || q->count >= MAX_QUEUE_CAPACITY);
}

int queue_size(const VehicleQueue *q) {
    return q ? q->count : 0;
}

int queue_enqueue(VehicleQueue *q, Vehicle v) {
    if (!q || queue_is_full(q)) {
        return 0;
    }
    q->rear = (q->rear + 1) % MAX_QUEUE_CAPACITY;
    q->items[q->rear] = v;
    q->count++;
    return 1;
}

int queue_dequeue(VehicleQueue *q, Vehicle *out) {
    if (!q || queue_is_empty(q)) {
        return 0;
    }
    if (out) {
        *out = q->items[q->front];
    }
    q->front = (q->front + 1) % MAX_QUEUE_CAPACITY;
    q->count--;
    if (q->count == 0) {
        q->front = 0;
        q->rear = -1;
    }
    return 1;
}

int queue_peek(const VehicleQueue *q, Vehicle *out) {
    if (!q || queue_is_empty(q)) {
        return 0;
    }
    if (out) {
        *out = q->items[q->front];
    }
    return 1;
}

int queue_get_at(const VehicleQueue *q, int offset, Vehicle *out) {
    if (!q || offset < 0 || offset >= q->count) {
        return 0;
    }
    int idx = (q->front + offset) % MAX_QUEUE_CAPACITY;
    if (out) {
        *out = q->items[idx];
    }
    return 1;
}

int queue_find_index_by_id(const VehicleQueue *q, int id) {
    if (!q) return -1;
    for (int i = 0; i < q->count; i++) {
        int idx = (q->front + i) % MAX_QUEUE_CAPACITY;
        if (q->items[idx].id == id) {
            return i;
        }
    }
    return -1;
}

int queue_update_by_id(VehicleQueue *q, int id, int new_type, const char *new_label) {
    if (!q) return 0;
    if (new_type != VEHICLE_CAR && new_type != VEHICLE_BUS) {
        return 0;
    }

    int offset = queue_find_index_by_id(q, id);
    if (offset < 0) {
        return 0;
    }

    int idx = (q->front + offset) % MAX_QUEUE_CAPACITY;
    Vehicle *v = &q->items[idx];

    if (v->type != new_type) {
        v->type = new_type;
        if (new_type == VEHICLE_CAR) {
            v->units = 1;
            v->passes_total = 1;
            v->passes_remaining = 1;
        } else {
            v->units = 2;
            v->passes_total = 2;
            v->passes_remaining = 2;
        }
    }

    if (new_label && new_label[0] != '\0') {
        snprintf(v->label, MAX_LABEL_LEN, "%s", new_label);
    } else if (v->label[0] == '\0') {
        snprintf(v->label, MAX_LABEL_LEN, "%s-%02d",
                 new_type == VEHICLE_CAR ? "CAR" : "BUS", v->id);
    }

    return 1;
}

int queue_delete_by_id(VehicleQueue *q, int id) {
    if (!q || queue_is_empty(q)) {
        return 0;
    }

    int target_offset = queue_find_index_by_id(q, id);
    if (target_offset < 0) {
        return 0;
    }

    /* Rebuild queue in strict FIFO order without the deleted vehicle */
    VehicleQueue temp;
    queue_init(&temp);

    for (int i = 0; i < q->count; i++) {
        if (i == target_offset) {
            continue;
        }
        Vehicle v;
        queue_get_at(q, i, &v);
        queue_enqueue(&temp, v);
    }

    *q = temp;
    return 1;
}

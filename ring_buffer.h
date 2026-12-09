#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include "plant_config.h"

typedef struct {
    Measurement_t buffer[RING_BUFFER_CAPACITY];
    size_t head;
    size_t count;
} RingBuffer_t;

void RingBuffer_Init(RingBuffer_t *rb);
bool RingBuffer_Push(RingBuffer_t *rb, const Measurement_t *item, bool overwrite, bool *wasOverwritten);
void RingBuffer_PrintAll(const RingBuffer_t *rb);

#endif /* RING_BUFFER_H */
#include "../utils/ring_buffer.h"

void RingBuffer_Init(RingBuffer_t *rb)
{
    rb->head = 0;
    rb->count = 0;
}

bool RingBuffer_Push(RingBuffer_t *rb, const Measurement_t *item, bool overwrite, bool *wasOverwritten)
{
    *wasOverwritten = false;

    if (rb->count == RING_BUFFER_CAPACITY)
    {
        if (!overwrite)
        {
            return false;
        }
        *wasOverwritten = true;
    }
    else
    {
        rb->count++;
    }

    rb->buffer[rb->head] = *item;
    rb->head = (rb->head + 1) % RING_BUFFER_CAPACITY;
    return true;
}

void RingBuffer_PrintAll(const RingBuffer_t *rb)
{
    safe_printf("\n--- HISTORIA POMIAROW (Bufor cykliczny: %u/%u) ---\n",
                (unsigned int)rb->count, (unsigned int)RING_BUFFER_CAPACITY);

    if (rb->count == 0)
    {
        safe_printf("  (Brak zapisanych pomiarow)\n");
        return;
    }

    size_t startIdx = (rb->count == RING_BUFFER_CAPACITY) ? rb->head : 0;

    for (size_t i = 0; i < rb->count; i++)
    {
        size_t idx = (startIdx + i) % RING_BUFFER_CAPACITY;
        const Measurement_t *m = &rb->buffer[idx];
        safe_printf("  #%lu [tick %lu] | T=%.1f C | P=%.2f MPa | Flow=%.0f%% | Turb=%.0f RPM | Gen=%.0f MW\n",
                    (unsigned long)m->sampleId,
                    (unsigned long)m->timestamp,
                    m->temp, m->pressure, m->flow,
                    m->turbineRpm, m->genPowerMW);
    }
    safe_printf("---------------------------------------------------\n\n");
}
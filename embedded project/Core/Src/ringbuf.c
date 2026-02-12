//
// Created by link on 2026/1/21.
//
#include "ringbuf.h"

void ringbuf_init(ringbuf_t *rb, uint8_t *buf, size_t size)
{
    rb->buf  = buf;
    rb->size = size;
    rb->head = 0;
    rb->tail = 0;
}

size_t ringbuf_available(const ringbuf_t *rb)
{
    return (rb->head + rb->size - rb->tail) % rb->size;
}

size_t ringbuf_free(const ringbuf_t *rb)
{
    return rb->size - ringbuf_available(rb) - 1;
}

size_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, size_t len)
{
    size_t written = 0;

    while (written < len && ringbuf_free(rb) > 0)
    {
        rb->buf[rb->head] = data[written++];
        rb->head = (rb->head + 1) % rb->size;
    }
    return written;
}

size_t ringbuf_read(ringbuf_t *rb, uint8_t *data, size_t len)
{
    size_t read = 0;

    while (read < len && ringbuf_available(rb) > 0)
    {
        data[read++] = rb->buf[rb->tail];
        rb->tail = (rb->tail + 1) % rb->size;
    }
    return read;
}

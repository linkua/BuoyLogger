//
// Created by link on 2026/1/21.
//

#ifndef RINGBUF_H
#define RINGBUF_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint8_t *buf;
    size_t size;
    volatile size_t head;
    volatile size_t tail;
} ringbuf_t;

void ringbuf_init(ringbuf_t *rb, uint8_t *buf, size_t size);

size_t ringbuf_available(const ringbuf_t *rb);
size_t ringbuf_free(const ringbuf_t *rb);

size_t ringbuf_write(ringbuf_t *rb, const uint8_t *data, size_t len);
size_t ringbuf_read(ringbuf_t *rb, uint8_t *data, size_t len);


#ifdef __cplusplus
}
#endif

#endif

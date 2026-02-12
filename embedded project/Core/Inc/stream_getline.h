//
// Created by link on 2026/1/16.
//

#ifndef STREAM_GETLINE_H
#define STREAM_GETLINE_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdint.h>
#include "ringbuf.h"

typedef struct {
    size_t i;
    uint8_t start_found;
} stream_getline_ctx_t;

void stream_getline_init(stream_getline_ctx_t *ctx);

int stream_getline(
    ringbuf_t *rb,
    stream_getline_ctx_t *ctx,
    char *line,
    size_t maxlen);

#ifdef __cplusplus
}
#endif


#endif

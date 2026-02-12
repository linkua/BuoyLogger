//
// Created by link on 2026/1/16.
//
#include "stream_getline.h"

void stream_getline_init(stream_getline_ctx_t *ctx)
{
    ctx->i = 0;
    ctx->start_found = 0;
}

int stream_getline(ringbuf_t *rb, stream_getline_ctx_t *ctx, char *line, size_t maxlen)
{
    while (ringbuf_available(rb) > 0)
    {
        uint8_t ch;
        ringbuf_read(rb, &ch, 1);

        if (!ctx->start_found)
        {
            if (ch == '$')
            {
                ctx->start_found = 1;
                ctx->i = 0;
                line[ctx->i++] = ch;
            }
        }
        else
        {
            /* 帧内再次遇到 '$'，重同步 */
            if (ch == '$')
            {
                ctx->i = 0;
                line[ctx->i++] = ch;
                continue;
            }

            if (ctx->i < maxlen - 1)
            {
                line[ctx->i++] = ch;
            }
            else
            {
                /* 超长帧，放弃 */
                ctx->start_found = 0;
                ctx->i = 0;
                continue;
            }

            if (ctx->i >= 2 &&
                line[ctx->i - 2] == '\r' &&
                line[ctx->i - 1] == '\n')
            {
                line[ctx->i] = '\0';
                ctx->start_found = 0;
                ctx->i = 0;
                return 1;
            }
        }
    }
    return 0;
}

//
// Created by link on 2025/12/5.
//

#ifndef G070C_APP_H
#define G070C_APP_H

#ifdef __cplusplus
extern "C" {
#endif
#include "main.h"

typedef struct {
    uint32_t total_cnt;     // 总接收数
    uint32_t last_cnt;      // 上次统计时的总数
    uint32_t last_tick;     // 上次统计时间
    uint32_t expect_hz;     // 频率
    uint32_t lost_cnt;      // 丢失统计
} msg_stat_t;

typedef enum
{
    MSG_GNGGA,
    MSG_GNTXT,
    MSG_HHRNG,
    MSG_MAX
} msg_type_t;



void app_init(void);

void app_task(void);


#ifdef __cplusplus
}
#endif

#endif //G070C_APP_H

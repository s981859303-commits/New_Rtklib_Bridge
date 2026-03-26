/**
 * @file context_manager.c
 * @brief RTKLIB 上下文管理器实现
 */

#include "context_manager.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#endif

 /* ==================== RTKLIB 头文件 ==================== */
 /* 如果有 RTKLIB 源码，取消下面的注释 */
 /*
 #include "../rtklib/src/rtklib.h"
 */

 /* ==================== 内部宏定义 ==================== */

#define MAX_CONTEXTS    256

/* ==================== 全局状态 ==================== */

static RtklibContext g_contexts[MAX_CONTEXTS];
static int g_initialized = 0;

#ifdef _WIN32
static CRITICAL_SECTION g_mutex;
#else
static pthread_mutex_t g_mutex;
#endif

/* ==================== 内部函数 ==================== */

/**
 * @brief 获取当前时间戳（毫秒）
 */
static int64_t get_current_time_ms(void) {
#ifdef _WIN32
    return (int64_t)GetTickCount64();
#else
    struct timespec ts;
    clock_gettime(CLOCK_REALTIME, &ts);
    return (int64_t)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
#endif
}

/**
 * @brief 初始化互斥锁
 */
static void mutex_init(void) {
#ifdef _WIN32
    InitializeCriticalSection(&g_mutex);
#else
    pthread_mutex_init(&g_mutex, NULL);
#endif
}

/**
 * @brief 销毁互斥锁
 */
static void mutex_destroy(void) {
#ifdef _WIN32
    DeleteCriticalSection(&g_mutex);
#else
    pthread_mutex_destroy(&g_mutex);
#endif
}

/**
 * @brief 加锁
 */
static void mutex_lock(void) {
#ifdef _WIN32
    EnterCriticalSection(&g_mutex);
#else
    pthread_mutex_lock(&g_mutex);
#endif
}

/**
 * @brief 解锁
 */
static void mutex_unlock(void) {
#ifdef _WIN32
    LeaveCriticalSection(&g_mutex);
#else
    pthread_mutex_unlock(&g_mutex);
#endif
}

/* ==================== 公共接口实现 ==================== */

/**
 * @brief 初始化上下文管理器
 */
int context_manager_init(void) {
    if (g_initialized) {
        return 0;  /* 已初始化 */
    }

    mutex_init();

    /* 初始化所有上下文槽位 */
    memset(g_contexts, 0, sizeof(g_contexts));
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        g_contexts[i].id = i;
        g_contexts[i].in_use = 0;
    }

    g_initialized = 1;
    return 0;
}

/**
 * @brief 关闭上下文管理器
 */
void context_manager_shutdown(void) {
    if (!g_initialized) {
        return;
    }

    mutex_lock();

    /* 销毁所有活跃的上下文 */
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        if (g_contexts[i].in_use) {
            context_destroy(&g_contexts[i]);
        }
    }

    g_initialized = 0;

    mutex_unlock();
    mutex_destroy();
}

/**
 * @brief 创建新的解析上下文
 */
RtklibContext* context_create(void) {
    if (!g_initialized) {
        context_manager_init();
    }

    mutex_lock();

    /* 查找空闲槽位 */
    RtklibContext* ctx = NULL;
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        if (!g_contexts[i].in_use) {
            ctx = &g_contexts[i];
            break;
        }
    }

    if (ctx == NULL) {
        mutex_unlock();
        return NULL;  /* 无可用槽位 */
    }

    /* 初始化上下文 */
    memset(ctx, 0, sizeof(RtklibContext));
    ctx->id = ctx - g_contexts;
    ctx->in_use = 1;
    ctx->create_time = get_current_time_ms();
    ctx->last_used_time = ctx->create_time;

    /* 分配观测值缓冲区 */
    ctx->obs_buffer_size = MAX_OBS_PER_EPOCH * sizeof(JavaObs);
    ctx->obs_buffer = malloc(ctx->obs_buffer_size);
    if (ctx->obs_buffer == NULL) {
        ctx->in_use = 0;
        mutex_unlock();
        return NULL;
    }
    memset(ctx->obs_buffer, 0, ctx->obs_buffer_size);

    /*
     * 初始化 RTKLIB 解码器状态
     * 如果有 RTKLIB 源码，在这里初始化 rtcm_t 结构
     *
     * ctx->rtcm_decoder = malloc(sizeof(rtcm_t));
     * init_rtcm(ctx->rtcm_decoder);
     */

    mutex_unlock();
    return ctx;
}

/**
 * @brief 销毁解析上下文
 */
void context_destroy(RtklibContext* ctx) {
    if (ctx == NULL || !g_initialized) {
        return;
    }

    mutex_lock();

    if (!ctx->in_use) {
        mutex_unlock();
        return;
    }

    /* 释放 RTKLIB 解码器状态 */
    if (ctx->rtcm_decoder != NULL) {
        /*
         * 如果有 RTKLIB 源码，在这里释放 rtcm_t 结构
         *
         * free_rtcm(ctx->rtcm_decoder);
         */
        free(ctx->rtcm_decoder);
        ctx->rtcm_decoder = NULL;
    }

    /* 释放观测值缓冲区 */
    if (ctx->obs_buffer != NULL) {
        free(ctx->obs_buffer);
        ctx->obs_buffer = NULL;
    }

    ctx->in_use = 0;

    mutex_unlock();
}

/**
 * @brief 重置上下文状态
 */
void context_reset(RtklibContext* ctx) {
    if (ctx == NULL || !g_initialized || !ctx->in_use) {
        return;
    }

    mutex_lock();

    /* 重置统计信息 */
    ctx->total_frames = 0;
    ctx->total_sats = 0;
    ctx->error_count = 0;
    ctx->last_error = RTCM_ERROR_NONE;

    /* 重置 RTKLIB 解码器状态 */
    if (ctx->rtcm_decoder != NULL) {
        /*
         * 如果有 RTKLIB 源码，在这里重置 rtcm_t 结构
         *
         * init_rtcm(ctx->rtcm_decoder);
         */
    }

    /* 清空观测值缓冲区 */
    if (ctx->obs_buffer != NULL) {
        memset(ctx->obs_buffer, 0, ctx->obs_buffer_size);
    }

    mutex_unlock();
}

/**
 * @brief 获取上下文统计信息
 */
void context_get_stats(RtklibContext* ctx, ContextStats* stats) {
    if (ctx == NULL || stats == NULL || !g_initialized) {
        return;
    }

    mutex_lock();

    stats->totalFrames = (int32_t)ctx->total_frames;
    stats->totalSats = (int32_t)ctx->total_sats;
    stats->errorCount = ctx->error_count;
    stats->lastError = ctx->last_error;

    mutex_unlock();
}

/**
 * @brief 获取当前活跃上下文数量
 */
int context_get_active_count(void) {
    if (!g_initialized) {
        return 0;
    }

    mutex_lock();

    int count = 0;
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        if (g_contexts[i].in_use) {
            count++;
        }
    }

    mutex_unlock();
    return count;
}

/**
 * @brief 检查上下文是否有效
 */
int context_is_valid(RtklibContext* ctx) {
    if (ctx == NULL || !g_initialized) {
        return 0;
    }

    /* 检查指针是否在有效范围内 */
    if (ctx < g_contexts || ctx >= g_contexts + MAX_CONTEXTS) {
        return 0;
    }

    return ctx->in_use;
}

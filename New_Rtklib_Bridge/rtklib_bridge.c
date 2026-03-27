/*
 * 文件路径：rtklib_bridge/rtklib_bridge.c
 *
 * 改造说明：
 * 1. 新增 rtklib_context_t 结构体，封装所有需要隔离的状态
 * 2. 新增 rtklib_create_context() 创建上下文
 * 3. 新增 rtklib_destroy_context() 销毁上下文
 * 4. 新增 rtklib_parse_rtcm_frame_ex() 带上下文参数的解析函数
 * 5. 保留旧接口 parse_rtcm_frame() 以兼容现有代码
 */

#define ENAGPS 1
#define ENACMP 1
#define ENAGLO 1
#define ENAGAL 1
#define NFREQ  3


#include "rtklib.h"
#include <string.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#pragma comment(lib, "winmm.lib")   /* 引入 Windows 多媒体时间库 (解决 timeGetTime) */
#pragma comment(lib, "ws2_32.lib")  /* 引入 Windows 网络库 (RTKLIB 底层通常需要) */
#endif

 /* 外部回调函数（RTKLIB需要） */
extern int showmsg(const char* format, ...) { return 0; }
extern void settspan(gtime_t ts, gtime_t te) {}

/* ============================================================
 * 观测数据结构体（用于Java交互）
 * ============================================================ */
typedef struct {
    int sat;
    double P[3];
    double L[3];
    float snr[3];
    char id[8];
    char code[3][8]; /* 存放 1C, 2W 等代码 */
} java_obs_t;

/* ============================================================
 * Context 统计信息结构体（新增）
 * ============================================================ */
typedef struct {
    int totalFrames;        /* 总帧数 */
    int totalObs;           /* 总观测值数 */
    int errorCount;         /* 错误计数 */
    int lastMessageType;    /* 最后消息类型 */
} context_stats_t;

/* ============================================================
 * Context 结构体定义
 * 每个站点/基站拥有独立的 Context，包含所有需要隔离的状态
 * ============================================================ */
typedef struct rtklib_context {
    rtcm_t rtcm;                    /* RTCM 解析状态 */
    int is_initialized;             /* 初始化标志 */
    int context_id;                 /* Context ID（用于调试） */
    char station_id[64];            /* 站点ID（可选） */

#ifdef _WIN32
    CRITICAL_SECTION lock;          /* Windows 临界区锁 */
#else
    pthread_mutex_t lock;           /* Linux 互斥锁 */
#endif

    int ref_count;                  /* 引用计数 */

    /* 统计信息（新增） */
    int total_frames;               /* 总帧数 */
    int total_obs;                  /* 总观测值数 */
    int error_count;                /* 错误计数 */
    int last_message_type;          /* 最后消息类型 */
} rtklib_context_t;

/* ============================================================
 * 全局静态 Context（用于兼容旧接口）
 * ============================================================ */
static rtcm_t g_rtcm = { 0 };
static int g_is_initialized = 0;

#ifdef _WIN32
static CRITICAL_SECTION g_global_lock;
static int g_lock_initialized = 0;
#else
static pthread_mutex_t g_global_lock = PTHREAD_MUTEX_INITIALIZER;
#endif

/* Context 管理表 */
#define MAX_CONTEXTS 256
static rtklib_context_t* g_contexts[MAX_CONTEXTS] = { NULL };
static int g_next_context_id = 1;

/* ============================================================
 * 内部辅助函数
 * ============================================================ */

 /* 初始化全局锁 */
static void ensure_global_lock_initialized(void) {
#ifdef _WIN32
    if (!g_lock_initialized) {
        InitializeCriticalSection(&g_global_lock);
        g_lock_initialized = 1;
    }
#endif
}

/* 锁定全局锁 */
static void lock_global(void) {
    ensure_global_lock_initialized();
#ifdef _WIN32
    EnterCriticalSection(&g_global_lock);
#else
    pthread_mutex_lock(&g_global_lock);
#endif
}

/* 解锁全局锁 */
static void unlock_global(void) {
#ifdef _WIN32
    LeaveCriticalSection(&g_global_lock);
#else
    pthread_mutex_unlock(&g_global_lock);
#endif
}

/* 初始化 Context 锁 */
static void init_context_lock(rtklib_context_t* ctx) {
#ifdef _WIN32
    InitializeCriticalSection(&ctx->lock);
#else
    pthread_mutex_init(&ctx->lock, NULL);
#endif
}

/* 销毁 Context 锁 */
static void destroy_context_lock(rtklib_context_t* ctx) {
#ifdef _WIN32
    DeleteCriticalSection(&ctx->lock);
#else
    pthread_mutex_destroy(&ctx->lock);
#endif
}

/* 锁定 Context */
static void lock_context(rtklib_context_t* ctx) {
#ifdef _WIN32
    EnterCriticalSection(&ctx->lock);
#else
    pthread_mutex_lock(&ctx->lock);
#endif
}

/* 解锁 Context */
static void unlock_context(rtklib_context_t* ctx) {
#ifdef _WIN32
    LeaveCriticalSection(&ctx->lock);
#else
    pthread_mutex_unlock(&ctx->lock);
#endif
}

/* ============================================================
 * 导出函数实现 - Context 生命周期管理
 * ============================================================ */

 /**
  * 创建新的 Context
  *
  * @param station_id 站点ID（可选，传NULL使用默认值）
  * @return Context 指针，失败返回 NULL
  */
__declspec(dllexport) void* rtklib_create_context(const char* station_id) {
    rtklib_context_t* ctx = (rtklib_context_t*)malloc(sizeof(rtklib_context_t));
    if (!ctx) {
        return NULL;
    }

    memset(ctx, 0, sizeof(rtklib_context_t));

    /* 初始化 RTCM 状态 */
    init_rtcm(&ctx->rtcm);
    ctx->rtcm.time = utc2gpst(timeget());
    ctx->is_initialized = 1;
    ctx->ref_count = 1;

    /* 初始化统计信息 */
    ctx->total_frames = 0;
    ctx->total_obs = 0;
    ctx->error_count = 0;
    ctx->last_message_type = 0;

    /* 分配 Context ID */
    lock_global();
    ctx->context_id = g_next_context_id++;

    /* 存入 Context 表 */
    int slot = ctx->context_id % MAX_CONTEXTS;
    while (g_contexts[slot] != NULL) {
        slot = (slot + 1) % MAX_CONTEXTS;
    }
    g_contexts[slot] = ctx;
    unlock_global();

    /* 设置站点ID */
    if (station_id) {
        strncpy(ctx->station_id, station_id, sizeof(ctx->station_id) - 1);
        ctx->station_id[sizeof(ctx->station_id) - 1] = '\0';
    }
    else {
        snprintf(ctx->station_id, sizeof(ctx->station_id), "station_%d", ctx->context_id);
    }

    /* 初始化锁 */
    init_context_lock(ctx);

    printf("[DLL] Context Created: id=%d, station=%s\n", ctx->context_id, ctx->station_id);

    return ctx;
}

/**
* 销毁 Context
*
* @param handle Context 指针
*/
__declspec(dllexport) void rtklib_destroy_context(void* handle) {
    if (!handle) {
        return;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;

    lock_context(ctx);

    /* 检查引用计数 */
    ctx->ref_count--;
    if (ctx->ref_count > 0) {
        unlock_context(ctx);
        return;
    }

    /* 从全局表中移除 */
    lock_global();
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        if (g_contexts[i] == ctx) {
            g_contexts[i] = NULL;
            break;
        }
    }
    unlock_global();

    printf("[DLL] Context Destroying: id=%d, station=%s\n", ctx->context_id, ctx->station_id);

    /* 释放 RTCM 资源 */
    if (ctx->is_initialized) {
        free_rtcm(&ctx->rtcm);
    }

    unlock_context(ctx);
    destroy_context_lock(ctx);

    free(ctx);
}

/**
* 增加 Context 引用计数
*
* @param handle Context 指针
*/
__declspec(dllexport) void rtklib_context_addref(void* handle) {
    if (!handle) {
        return;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;
    lock_context(ctx);
    ctx->ref_count++;
    unlock_context(ctx);
}

/**
* 获取 Context 信息
*
* @param handle Context 指针
* @param station_id_out 输出站点ID缓冲区
* @param station_id_size 缓冲区大小
* @return Context ID，失败返回 -1
*/
__declspec(dllexport) int rtklib_get_context_info(void* handle, char* station_id_out, int station_id_size) {
    if (!handle) {
        return -1;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;

    if (station_id_out && station_id_size > 0) {
        lock_context(ctx);
        strncpy(station_id_out, ctx->station_id, station_id_size - 1);
        station_id_out[station_id_size - 1] = '\0';
        unlock_context(ctx);
    }

    return ctx->context_id;
}

/* ============================================================
 * 导出函数实现 - RTCM 解析（带 Context）
 * ============================================================ */

 /**
  * 解析 RTCM 数据帧（带 Context）
  *
  * @param handle Context 指针
  * @param buff 输入的二进制 RTCM 数据
  * @param len 数据长度
  * @param out_obs 输出的观测值数组
  * @param max_obs 数组最大容量
  * @return 解析出的卫星数量，失败返回 -1
  */
__declspec(dllexport) int rtklib_parse_rtcm_frame_ex(
    void* handle,
    unsigned char* buff,
    int len,
    java_obs_t* out_obs,
    int max_obs
) {
    if (!handle || !buff || len <= 0 || !out_obs || max_obs <= 0) {
        return -1;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;

    lock_context(ctx);

    /* 确保 Context 已初始化 */
    if (!ctx->is_initialized) {
        init_rtcm(&ctx->rtcm);
        ctx->rtcm.time = utc2gpst(timeget());
        ctx->is_initialized = 1;
    }

    int obs_count = 0;
    int result = 0;

    for (int i = 0; i < len; i++) {
        result = input_rtcm3(&ctx->rtcm, buff[i]);
        if (result == 1) {
            /* 更新统计信息 */
            ctx->total_frames++;
            ctx->last_message_type = ctx->rtcm.msgtype;

            for (int j = 0; j < ctx->rtcm.obs.n && j < max_obs; j++) {
                out_obs[j].sat = ctx->rtcm.obs.data[j].sat;

                /* 生成卫星名 (G01) */
                satno2id(ctx->rtcm.obs.data[j].sat, out_obs[j].id);

                for (int f = 0; f < 3; f++) {
                    out_obs[j].P[f] = ctx->rtcm.obs.data[j].P[f];
                    out_obs[j].L[f] = ctx->rtcm.obs.data[j].L[f];
                    out_obs[j].snr[f] = (float)(ctx->rtcm.obs.data[j].SNR[f] * 0.25);

                    /* code2obs 只传 1 个参数 */
                    char* codeStr = code2obs(ctx->rtcm.obs.data[j].code[f]);

                    if (codeStr) {
                        strcpy(out_obs[j].code[f], codeStr);
                    }
                    else {
                        out_obs[j].code[f][0] = '\0';
                    }
                }
            }
            obs_count = ctx->rtcm.obs.n;
            ctx->total_obs += obs_count;
            break;
        }
    }

    unlock_context(ctx);

    return obs_count;
}

/* ============================================================
 * 导出函数实现 - 兼容旧接口
 * ============================================================ */

 /**
  * 解析 RTCM 数据帧（旧接口，使用全局静态 Context）
  *
  * @deprecated 建议使用 rtklib_parse_rtcm_frame_ex
  * @param buff 输入的二进制 RTCM 数据
  * @param len 数据长度
  * @param out_obs 输出的观测值数组
  * @param max_obs 数组最大容量
  * @return 解析出的卫星数量
  */
__declspec(dllexport) int parse_rtcm_frame(
    unsigned char* buff,
    int len,
    java_obs_t* out_obs,
    int max_obs
) {
    /* 使用全局锁保护静态状态 */
    lock_global();

    if (!g_is_initialized) {
        init_rtcm(&g_rtcm);
        g_rtcm.time = utc2gpst(timeget());
        g_is_initialized = 1;
        printf("[DLL] RTCM Context Initialized (Static Mode - DEPRECATED)\n");
    }

    int obs_count = 0;
    int result = 0;

    for (int i = 0; i < len; i++) {
        result = input_rtcm3(&g_rtcm, buff[i]);
        if (result == 1) {
            for (int j = 0; j < g_rtcm.obs.n && j < max_obs; j++) {
                out_obs[j].sat = g_rtcm.obs.data[j].sat;

                /* 生成卫星名 (G01) */
                satno2id(g_rtcm.obs.data[j].sat, out_obs[j].id);

                for (int f = 0; f < 3; f++) {
                    out_obs[j].P[f] = g_rtcm.obs.data[j].P[f];
                    out_obs[j].L[f] = g_rtcm.obs.data[j].L[f];
                    out_obs[j].snr[f] = (float)(g_rtcm.obs.data[j].SNR[f] * 0.25);

                    char* codeStr = code2obs(g_rtcm.obs.data[j].code[f]);

                    if (codeStr) {
                        strcpy(out_obs[j].code[f], codeStr);
                    }
                    else {
                        out_obs[j].code[f][0] = '\0';
                    }
                }
            }
            obs_count = g_rtcm.obs.n;
            break;
        }
    }

    unlock_global();

    return obs_count;
}

/* ============================================================
 * 导出函数实现 - 工具函数
 * ============================================================ */

 /**
  * 获取 DLL 版本信息
  *
  * @return 版本字符串
  */
__declspec(dllexport) const char* rtklib_get_version(void) {
    return "rtklib_bridge v2.0.0 - Multi-Context Support";
}

/**
* 获取当前活跃的 Context 数量
*
* @return 活跃 Context 数量
*/
__declspec(dllexport) int rtklib_get_active_context_count(void) {
    int count = 0;
    lock_global();
    for (int i = 0; i < MAX_CONTEXTS; i++) {
        if (g_contexts[i] != NULL) {
            count++;
        }
    }
    unlock_global();
    return count;
}

/**
* 重置 Context 的 RTCM 状态
*
* @param handle Context 指针
* @return 0 成功，-1 失败
*/
__declspec(dllexport) int rtklib_reset_context(void* handle) {
    if (!handle) {
        return -1;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;

    lock_context(ctx);

    /* 释放旧资源 */
    if (ctx->rtcm.dgps) {
        free(ctx->rtcm.dgps);
        ctx->rtcm.dgps = NULL;
    }

    /* 重新初始化 */
    memset(&ctx->rtcm, 0, sizeof(rtcm_t));
    init_rtcm(&ctx->rtcm);
    ctx->rtcm.time = utc2gpst(timeget());

    /* 重置统计信息 */
    ctx->total_frames = 0;
    ctx->total_obs = 0;
    ctx->error_count = 0;
    ctx->last_message_type = 0;

    unlock_context(ctx);

    printf("[DLL] Context Reset: id=%d\n", ctx->context_id);

    return 0;
}

/**
* 获取 Context 统计信息
*
* @param handle Context 指针
* @param stats 输出的统计信息结构体
* @return 0 成功，-1 失败
*/
__declspec(dllexport) int rtklib_get_context_stats(void* handle, context_stats_t* stats) {
    if (!handle || !stats) {
        return -1;
    }

    rtklib_context_t* ctx = (rtklib_context_t*)handle;

    lock_context(ctx);
    stats->totalFrames = ctx->total_frames;
    stats->totalObs = ctx->total_obs;
    stats->errorCount = ctx->error_count;
    stats->lastMessageType = ctx->last_message_type;
    unlock_context(ctx);

    return 0;
}

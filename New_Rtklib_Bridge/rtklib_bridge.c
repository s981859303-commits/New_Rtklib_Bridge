/**
 * @file rtklib_bridge.c
 * @brief RTKLIB Bridge DLL 主实现
 */

#include "rtklib_bridge.h"
#include "context_manager.h"
#include <stdlib.h>
#include <string.h>

 /* ==================== RTKLIB 头文件 ==================== */
 /* 如果有 RTKLIB 源码，取消下面的注释并调整路径 */
 /*
 #include "../rtklib/src/rtklib.h"
 */

 /* ==================== 版本定义 ==================== */

#define VERSION_MAJOR   2
#define VERSION_MINOR   0
#define VERSION_PATCH   0
#define VERSION_NUMBER  ((VERSION_MAJOR << 16) | (VERSION_MINOR << 8) | VERSION_PATCH)

/* ==================== 全局状态（兼容旧版） ==================== */

static int g_legacy_initialized = 0;
static void* g_legacy_context = NULL;

#ifdef _WIN32
#include <windows.h>
static CRITICAL_SECTION g_legacy_mutex;
#else
#include <pthread.h>
static pthread_mutex_t g_legacy_mutex;
#endif

/* ==================== 内部函数 ==================== */

/**
 * @brief 初始化全局互斥锁
 */
static void init_mutex(void) {
#ifdef _WIN32
    static LONG initialized = 0;
    if (InterlockedCompareExchange(&initialized, 1, 0) == 0) {
        InitializeCriticalSection(&g_legacy_mutex);
    }
#else
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, (void(*)(void))pthread_mutex_init);
#endif
}

/**
 * @brief 加锁
 */
static void lock(void) {
#ifdef _WIN32
    EnterCriticalSection(&g_legacy_mutex);
#else
    pthread_mutex_lock(&g_legacy_mutex);
#endif
}

/**
 * @brief 解锁
 */
static void unlock(void) {
#ifdef _WIN32
    LeaveCriticalSection(&g_legacy_mutex);
#else
    pthread_mutex_unlock(&g_legacy_mutex);
#endif
}

/**
 * @brief 将 RTKLIB obsd_t 转换为 JavaObs
 *
 * @param obs    RTKLIB 观测值结构体
 * @param javaObs Java 观测值结构体
 *
 * @note 如果有 RTKLIB 源码，取消此函数的注释并实现
 */
 /*
 static void convert_obs_to_java(const obsd_t* obs, JavaObs* javaObs) {
     int i;

     // 卫星号
     javaObs->sat = obs->sat;

     // 卫星ID字符串
     satno2id(obs->sat, javaObs->id);

     // 伪距和载波相位
     for (i = 0; i < MAX_FREQ && i < NFREQ; i++) {
         javaObs->P[i] = obs->P[i];
         javaObs->L[i] = obs->L[i];
         javaObs->snr[i] = (float)obs->SNR[i] * 0.25f;  // SNR 单位转换

         // 信号代码
         if (obs->code[i] != CODE_NONE) {
             strncpy(&javaObs->code[i * 8], code2obs(obs->code[i]), 8);
         }
     }
 }
 */

 /**
  * @brief 解析单帧 RTCM 数据（内部实现）
  *
  * @param ctx    上下文指针
  * @param buff   输入数据
  * @param len    数据长度
  * @param outObs 输出观测值
  * @param maxObs 最大观测值数量
  * @return 解析出的卫星数量
  */
static int parse_rtcm_internal(
    RtklibContext* ctx,
    const unsigned char* buff,
    int len,
    JavaObs* outObs,
    int maxObs
) {
    int sat_count = 0;

    if (ctx == NULL || buff == NULL || outObs == NULL || maxObs <= 0) {
        return RTCM_ERROR_NULL_BUFFER;
    }

    ctx->last_used_time = 0;  /* 更新使用时间 */

    /*
     * ============================================
     * RTKLIB 解析实现
     * ============================================
     * 如果有 RTKLIB 源码，取消下面的注释并实现
     *
     * rtcm_t* rtcm = (rtcm_t*)ctx->rtcm_decoder;
     *
     * // 逐字节输入到 RTCM 解码器
     * for (int i = 0; i < len; i++) {
     *     int ret = input_rtcm3(rtcm, buff[i]);
     *
     *     if (ret > 0) {
     *         // 解码成功，提取观测值
     *         for (int j = 0; j < rtcm->obs.n && sat_count < maxObs; j++) {
     *             convert_obs_to_java(&rtcm->obs.data[j], &outObs[sat_count]);
     *             sat_count++;
     *         }
     *
     *         ctx->total_sats += sat_count;
     *     }
     * }
     *
     * ctx->total_frames++;
     */

     /* ============================================
      * 模拟实现（用于测试，无 RTKLIB 时使用）
      * ============================================ */

      /* 检测 RTCM 帧头 */
    if (len < 6 || buff[0] != 0xD3) {
        ctx->error_count++;
        ctx->last_error = RTCM_ERROR_PARSE_FAILED;
        return 0;
    }

    /* 提取消息类型 */
    int msg_type = ((buff[3] & 0x03) << 8) | ((buff[4] & 0xF0) >> 4);

    /* 模拟解析观测值（仅用于演示） */
    if (msg_type == 1074 || msg_type == 1077 ||  /* GPS MSM4/MSM7 */
        msg_type == 1094 || msg_type == 1097 ||  /* Galileo MSM4/MSM7 */
        msg_type == 1124 || msg_type == 1127) {  /* BeiDou MSM4/MSM7 */

        /* 模拟返回一些观测值 */
        int sim_sat_count = (len % 10) + 1;  /* 模拟卫星数量 */
        if (sim_sat_count > maxObs) {
            sim_sat_count = maxObs;
        }

        for (int i = 0; i < sim_sat_count; i++) {
            memset(&outObs[i], 0, sizeof(JavaObs));

            /* 模拟卫星号 */
            outObs[i].sat = i + 1;

            /* 模拟卫星ID */
            snprintf(outObs[i].id, MAX_SAT_ID_LEN, "G%02d", i + 1);

            /* 模拟伪距和相位 */
            outObs[i].P[0] = 20000000.0 + i * 1000.0;
            outObs[i].L[0] = 105263157.0 + i * 5.0;
            outObs[i].snr[0] = 40.0f + i * 2.0f;

            /* 模拟信号代码 */
            strncpy(&outObs[i].code[0], "C1C    ", 8);

            sat_count++;
        }

        ctx->total_sats += sat_count;
    }

    ctx->total_frames++;

    return sat_count;
}

/* ==================== 公共接口实现 ==================== */

/**
 * @brief 获取 DLL 版本号
 */
RTKLIB_API int rtcm_get_version(void) {
    return VERSION_NUMBER;
}

/**
 * @brief 检查是否支持多实例模式
 */
RTKLIB_API int rtcm_supports_multi_instance(void) {
    return 1;  /* 新版本支持多实例 */
}

/**
 * @brief 创建独立的解析上下文
 */
RTKLIB_API void* rtcm_create_context(void) {
    /* 确保上下文管理器已初始化 */
    context_manager_init();

    RtklibContext* ctx = context_create();
    return ctx;
}

/**
 * @brief 销毁解析上下文
 */
RTKLIB_API void rtcm_destroy_context(void* handle) {
    if (handle == NULL) {
        return;
    }

    RtklibContext* ctx = (RtklibContext*)handle;

    if (context_is_valid(ctx)) {
        context_destroy(ctx);
    }
}

/**
 * @brief 重置上下文状态
 */
RTKLIB_API void rtcm_reset_context(void* handle) {
    if (handle == NULL) {
        return;
    }

    RtklibContext* ctx = (RtklibContext*)handle;

    if (context_is_valid(ctx)) {
        context_reset(ctx);
    }
}

/**
 * @brief 使用指定上下文解析 RTCM 数据
 */
RTKLIB_API int rtcm_parse_frame_ex(
    void* handle,
    const unsigned char* buff,
    int len,
    JavaObs* outObs,
    int maxObs
) {
    if (handle == NULL) {
        return RTCM_ERROR_INVALID_HANDLE;
    }

    RtklibContext* ctx = (RtklibContext*)handle;

    if (!context_is_valid(ctx)) {
        return RTCM_ERROR_INVALID_HANDLE;
    }

    return parse_rtcm_internal(ctx, buff, len, outObs, maxObs);
}

/**
 * @brief 获取上下文统计信息
 */
RTKLIB_API void rtcm_get_context_stats(
    void* handle,
    ContextStats* stats
) {
    if (handle == NULL || stats == NULL) {
        return;
    }

    RtklibContext* ctx = (RtklibContext*)handle;

    if (context_is_valid(ctx)) {
        context_get_stats(ctx, stats);
    }
}

/* ==================== 兼容旧版接口 ==================== */

/**
 * @brief 解析 RTCM 数据（旧版，使用全局状态）
 */
RTKLIB_API int parse_rtcm_frame(
    const unsigned char* buff,
    int len,
    JavaObs* outObs,
    int maxObs
) {
    int result;

    init_mutex();
    lock();

    /* 延迟初始化全局上下文 */
    if (!g_legacy_initialized) {
        g_legacy_context = rtcm_create_context();
        g_legacy_initialized = 1;
    }

    /* 使用全局上下文解析 */
    result = rtcm_parse_frame_ex(g_legacy_context, buff, len, outObs, maxObs);

    unlock();

    return result;
}

/* ==================== DLL 入口点 ==================== */

#ifdef _WIN32
/**
 * @brief DLL 入口点
 */
BOOL WINAPI DllMain(
    HINSTANCE hinstDLL,
    DWORD fdwReason,
    LPVOID lpvReserved
) {
    switch (fdwReason) {
    case DLL_PROCESS_ATTACH:
        /* 进程加载 DLL */
        init_mutex();
        break;

    case DLL_THREAD_ATTACH:
        /* 新线程创建 */
        break;

    case DLL_THREAD_DETACH:
        /* 线程退出 */
        break;

    case DLL_PROCESS_DETACH:
        /* 进程卸载 DLL */
        if (g_legacy_context != NULL) {
            rtcm_destroy_context(g_legacy_context);
            g_legacy_context = NULL;
        }
        context_manager_shutdown();
        break;
    }

    return TRUE;
}
#endif

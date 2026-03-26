/**
 * @file java_obs.h
 * @brief Java 交互结构体定义
 *
 * 这些结构体通过 JNA 与 Java 层交互，必须保持内存布局一致。
 * 结构体字段顺序和大小必须与 Java 端 RtklibNative.JavaObs 完全匹配。
 */

#ifndef JAVA_OBS_H
#define JAVA_OBS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

    /* ==================== 常量定义 ==================== */

#define MAX_OBS_PER_EPOCH    64          /* 每历元最大观测值数量 */
#define MAX_SAT_ID_LEN       8           /* 卫星ID最大长度 */
#define MAX_CODE_LEN         24          /* 信号代码最大长度 (3频点 * 8字节) */
#define MAX_FREQ             3           /* 最大频点数 */
#define MAX_CONTEXTS         256         /* 最大上下文数量 */

/* ==================== 观测数据结构体 ==================== */

/**
 * @brief 观测数据结构体
 *
 * 与 Java 端 RtklibNative.JavaObs 结构体对应
 *
 * 内存布局：
 * - sat:   4 bytes (int)
 * - P:     24 bytes (double[3])
 * - L:     24 bytes (double[3])
 * - snr:   12 bytes (float[3])
 * - id:    8 bytes  (byte[8])
 * - code:  24 bytes (byte[24])
 * 总计:    96 bytes
 */
#pragma pack(push, 1)
    typedef struct {
        int32_t sat;                            /* 卫星号 (1-32 for GPS, etc.) */
        double  P[MAX_FREQ];                    /* 伪距 (米) */
        double  L[MAX_FREQ];                    /* 载波相位 (周) */
        float   snr[MAX_FREQ];                  /* 信噪比 */
        char    id[MAX_SAT_ID_LEN];             /* 卫星ID字符串 (如 "G01") */
        char    code[MAX_CODE_LEN];             /* 信号代码 (如 "C1C", "C2W" 等) */
    } JavaObs;
#pragma pack(pop)

    /* ==================== 上下文统计结构体 ==================== */

    /**
     * @brief 上下文统计信息结构体
     */
#pragma pack(push, 1)
    typedef struct {
        int32_t totalFrames;                    /* 总帧数 */
        int32_t totalSats;                      /* 总卫星数 */
        int32_t errorCount;                     /* 错误计数 */
        int32_t lastError;                      /* 最后错误码 */
    } ContextStats;
#pragma pack(pop)

    /* ==================== 错误码定义 ==================== */

#define RTCM_ERROR_NONE           0        /* 无错误 */
#define RTCM_ERROR_INVALID_HANDLE -1       /* 无效句柄 */
#define RTCM_ERROR_NULL_BUFFER   -2       /* 空缓冲区 */
#define RTCM_ERROR_PARSE_FAILED  -3       /* 解析失败 */
#define RTCM_ERROR_NO_MEMORY     -4       /* 内存不足 */
#define RTCM_ERROR_CONTEXT_FULL  -5       /* 上下文已满 */

#ifdef __cplusplus
}
#endif

#endif /* JAVA_OBS_H */

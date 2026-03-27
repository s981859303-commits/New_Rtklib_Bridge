// 文件路径：New_Rtklib_Bridge/New_Rtklib_Bridge/rtklib_bridge.h
#ifndef RTKLIB_BRIDGE_H
#define RTKLIB_BRIDGE_H

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
    #ifdef RTKLIB_BRIDGE_EXPORTS
        #define RTKLIB_BRIDGE_API __declspec(dllexport)
    #else
        #define RTKLIB_BRIDGE_API __declspec(dllimport)
    #endif
#else
    #define RTKLIB_BRIDGE_API
#endif

/* 观测数据结构体（用于Java交互） */
typedef struct {
    int sat;
    double P[3];
    double L[3];
    float snr[3];
    char id[8];
    char code[3][8];
} java_obs_t;

/* Context 统计信息结构体 */
typedef struct {
    int totalFrames;
    int totalObs;
    int errorCount;
    int lastMessageType;
} context_stats_t;

/* ==================== Context 生命周期管理 ==================== */

/**
 * 创建新的 Context
 * @param station_id 站点ID（可选，传NULL使用默认值）
 * @return Context 指针，失败返回 NULL
 */
RTKLIB_BRIDGE_API void* rtklib_create_context(const char* station_id);

/**
 * 销毁 Context
 * @param handle Context 指针
 */
RTKLIB_BRIDGE_API void rtklib_destroy_context(void* handle);

/**
 * 增加 Context 引用计数
 * @param handle Context 指针
 */
RTKLIB_BRIDGE_API void rtklib_context_addref(void* handle);

/**
 * 获取 Context 信息
 * @param handle Context 指针
 * @param station_id_out 输出站点ID缓冲区
 * @param station_id_size 缓冲区大小
 * @return Context ID，失败返回 -1
 */
RTKLIB_BRIDGE_API int rtklib_get_context_info(void* handle, char* station_id_out, int station_id_size);

/* ==================== RTCM 解析 ==================== */

/**
 * 解析 RTCM 数据帧（带 Context）
 * @param handle Context 指针
 * @param buff 输入的二进制 RTCM 数据
 * @param len 数据长度
 * @param out_obs 输出的观测值数组
 * @param max_obs 数组最大容量
 * @return 解析出的卫星数量，失败返回 -1
 */
RTKLIB_BRIDGE_API int rtklib_parse_rtcm_frame_ex(
    void* handle,
    unsigned char* buff,
    int len,
    java_obs_t* out_obs,
    int max_obs
);

/**
 * 解析 RTCM 数据帧（旧接口，使用全局静态 Context）
 * @deprecated 建议使用 rtklib_parse_rtcm_frame_ex
 * @param buff 输入的二进制 RTCM 数据
 * @param len 数据长度
 * @param out_obs 输出的观测值数组
 * @param max_obs 数组最大容量
 * @return 解析出的卫星数量
 */
RTKLIB_BRIDGE_API int parse_rtcm_frame(
    unsigned char* buff,
    int len,
    java_obs_t* out_obs,
    int max_obs
);

/* ==================== 工具函数 ==================== */

/**
 * 获取 DLL 版本信息
 * @return 版本字符串
 */
RTKLIB_BRIDGE_API const char* rtklib_get_version(void);

/**
 * 获取当前活跃的 Context 数量
 * @return 活跃 Context 数量
 */
RTKLIB_BRIDGE_API int rtklib_get_active_context_count(void);

/**
 * 重置 Context 的 RTCM 状态
 * @param handle Context 指针
 * @return 0 成功，-1 失败
 */
RTKLIB_BRIDGE_API int rtklib_reset_context(void* handle);

/**
 * 获取 Context 统计信息
 * @param handle Context 指针
 * @param stats 输出的统计信息结构体
 * @return 0 成功，-1 失败
 */
RTKLIB_BRIDGE_API int rtklib_get_context_stats(void* handle, context_stats_t* stats);

#ifdef __cplusplus
}
#endif

#endif /* RTKLIB_BRIDGE_H */

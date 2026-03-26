/**
 * @file context_manager.h
 * @brief RTKLIB 上下文管理器
 *
 * 管理多个独立的 RTKLIB 解析上下文，支持多站点并发处理。
 * 每个站点拥有独立的上下文，避免状态污染。
 */

#ifndef CONTEXT_MANAGER_H
#define CONTEXT_MANAGER_H

#include "java_obs.h"

#ifdef __cplusplus
extern "C" {
#endif

    /* ==================== 上下文结构体 ==================== */

    /**
     * @brief RTKLIB 解析上下文
     */
    typedef struct {
        int         id;                         /* 上下文ID */
        int         in_use;                     /* 是否在使用 */

        /* RTKLIB 内部状态 */
        void* rtcm_decoder;               /* RTCM 解码器状态 */
        void* obs_buffer;                 /* 观测值缓冲区 */
        int         obs_buffer_size;            /* 缓冲区大小 */

        /* 统计信息 */
        int64_t     total_frames;               /* 总帧数 */
        int64_t     total_sats;                 /* 总卫星数 */
        int         error_count;                /* 错误计数 */
        int         last_error;                 /* 最后错误码 */

        /* 时间戳 */
        int64_t     create_time;                /* 创建时间 */
        int64_t     last_used_time;             /* 最后使用时间 */

    } RtklibContext;

    /* ==================== 上下文管理器 ==================== */

    /**
     * @brief 初始化上下文管理器
     * @return 0 成功，-1 失败
     */
    int context_manager_init(void);

    /**
     * @brief 关闭上下文管理器，释放所有资源
     */
    void context_manager_shutdown(void);

    /**
     * @brief 创建新的解析上下文
     * @return 上下文指针，失败返回 NULL
     */
    RtklibContext* context_create(void);

    /**
     * @brief 销毁解析上下文
     * @param ctx 上下文指针
     */
    void context_destroy(RtklibContext* ctx);

    /**
     * @brief 重置上下文状态
     * @param ctx 上下文指针
     */
    void context_reset(RtklibContext* ctx);

    /**
     * @brief 获取上下文统计信息
     * @param ctx   上下文指针
     * @param stats 统计信息输出
     */
    void context_get_stats(RtklibContext* ctx, ContextStats* stats);

    /**
     * @brief 获取当前活跃上下文数量
     * @return 活跃上下文数量
     */
    int context_get_active_count(void);

    /**
     * @brief 检查上下文是否有效
     * @param ctx 上下文指针
     * @return 1 有效，0 无效
     */
    int context_is_valid(RtklibContext* ctx);

#ifdef __cplusplus
}
#endif

#endif /* CONTEXT_MANAGER_H */

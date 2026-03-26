/**
 * @file rtklib_bridge.h
 * @brief RTKLIB Bridge DLL 导出接口
 *
 * 提供 Java/JNA 调用的 C 接口，支持多站点并发处理。
 *
 * 使用方式：
 * 1. 调用 rtcm_create_context() 创建独立上下文
 * 2. 调用 rtcm_parse_frame_ex() 解析 RTCM 数据
 * 3. 使用完毕后调用 rtcm_destroy_context() 释放资源
 *
 * @author GNSS Team
 * @date 2026-03-26
 */

#ifndef RTKLIB_BRIDGE_H
#define RTKLIB_BRIDGE_H

#include "java_obs.h"

#ifdef _WIN32
#ifdef RTKLIB_BRIDGE_EXPORTS
#define RTKLIB_API __declspec(dllexport)
#else
#define RTKLIB_API __declspec(dllimport)
#endif
#else
#define RTKLIB_API
#endif

#ifdef __cplusplus
extern "C" {
#endif

    /* ==================== 版本信息 ==================== */

    /**
     * @brief 获取 DLL 版本号
     *
     * @return 版本号，格式：0xMMmmpp (主版本.次版本.补丁)
     *         例如：0x010200 表示 1.2.0
     */
    RTKLIB_API int rtcm_get_version(void);

    /**
     * @brief 检查是否支持多实例模式
     *
     * @return 1 表示支持多实例，0 表示仅支持全局单例
     */
    RTKLIB_API int rtcm_supports_multi_instance(void);

    /* ==================== 上下文管理 ==================== */

    /**
     * @brief 创建独立的解析上下文
     *
     * 每个站点应该创建独立的上下文，避免状态污染。
     * 使用完毕后必须调用 rtcm_destroy_context() 释放资源。
     *
     * @return 上下文句柄指针，失败返回 NULL
     *
     * @note 线程安全
     */
    RTKLIB_API void* rtcm_create_context(void);

    /**
     * @brief 销毁解析上下文
     *
     * 释放上下文占用的所有资源。
     *
     * @param handle 上下文句柄（由 rtcm_create_context 返回）
     *
     * @note 线程安全
     */
    RTKLIB_API void rtcm_destroy_context(void* handle);

    /**
     * @brief 重置上下文状态
     *
     * 清除上下文中的所有解析状态和缓存数据，
     * 使上下文恢复到刚创建时的状态。
     *
     * @param handle 上下文句柄
     *
     * @note 线程安全
     */
    RTKLIB_API void rtcm_reset_context(void* handle);

    /* ==================== 数据解析 ==================== */

    /**
     * @brief 使用指定上下文解析 RTCM 数据
     *
     * 解析 RTCM 数据帧，提取观测值信息。
     *
     * @param handle 上下文句柄
     * @param buff   输入的二进制 RTCM 数据
     * @param len    数据长度（字节）
     * @param outObs 输出的观测值数组（由调用方分配内存）
     * @param maxObs 数组最大容量（防止越界）
     *
     * @return 解析出的卫星数量
     *         正数：成功解析的卫星数量
     *         0：无有效数据
     *         负数：错误码（见 RTCM_ERROR_* 定义）
     *
     * @note 线程安全（不同上下文可并发调用）
     */
    RTKLIB_API int rtcm_parse_frame_ex(
        void* handle,
        const unsigned char* buff,
        int len,
        JavaObs* outObs,
        int maxObs
    );

    /**
     * @brief 获取上下文统计信息
     *
     * @param handle 上下文句柄
     * @param stats  统计信息输出结构体
     */
    RTKLIB_API void rtcm_get_context_stats(
        void* handle,
        ContextStats* stats
    );

    /* ==================== 兼容旧版接口 ==================== */

    /**
     * @brief 解析 RTCM 数据（旧版，使用全局状态）
     *
     * @param buff   输入的二进制 RTCM 数据
     * @param len    数据长度
     * @param outObs 输出的观测值数组
     * @param maxObs 数组最大容量
     *
     * @return 解析出的卫星数量
     *
     * @deprecated 请使用 rtcm_parse_frame_ex，此接口不支持多站点并发
     * @warning 多线程调用可能导致状态污染
     */
    RTKLIB_API int parse_rtcm_frame(
        const unsigned char* buff,
        int len,
        JavaObs* outObs,
        int maxObs
    );

#ifdef __cplusplus
}
#endif

#endif /* RTKLIB_BRIDGE_H */

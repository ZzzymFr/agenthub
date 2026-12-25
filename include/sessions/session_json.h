/// @file sessions/session_json.h
/// @brief 会话文件和 Electron 响应共用的 JSON 格式。
#ifndef AGENTHUB_SESSION_JSON_H
#define AGENTHUB_SESSION_JSON_H

#include "session.h"
#include <nlohmann/json_fwd.hpp>

/**
 * @brief 解析请求参数和会话文件中的模型列表。null 表示该位置未启用。
 * @param data 由三个模型名称或 null 组成的数组。
 * @param[out] slots 解析成功时写入指向静态常量的指针或 nullptr。
 * @return 全部停用或数组长度、元素类型、模型名无效时返回 false，保留原值。
 */
bool parse_session_models(const nlohmann::json& data, session::model_slots& slots);

/**
 * @brief 将会话转换为 JSON，排除保存委托等进程内状态。
 * @param[out] record 包含 session_id、name 和 models 的对象。
 * @param value 需要序列化的会话。
 */
void to_json(nlohmann::json& record, const session& value);

#endif // AGENTHUB_SESSION_JSON_H

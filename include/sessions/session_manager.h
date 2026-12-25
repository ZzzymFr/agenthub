//
// Created by Frank Zha on 12/24/26.
//

/// @file sessions/session_manager.h
/// @brief 会话集合的管理类型声明。
#ifndef AGENTHUB_SESSION_MANAGER_H
#define AGENTHUB_SESSION_MANAGER_H

#include <deque>
#include <memory>
#include <vector>

#include "session.h"

class user_settings;

/// @brief 管理会话保存委托，在用户配置的目录中读写会话 JSON 文件。
class session_manager {
public:
    /**
     * @brief 使用同一份设置，每次加载和保存时读取最新目录。
     * @param settings 生命周期必须覆盖管理器的用户设置。
     */
    explicit session_manager(user_settings& settings);

    session_manager(const session_manager&) = delete;
    session_manager& operator=(const session_manager&) = delete;

    /**
     * @brief 创建会话并自动绑定保存委托。
     * @param name 会话显示名称。
     * @param session_id 会话标识符，相同 ID 保存到同一文件。
     * @return 管理器持有的会话引用，在管理器销毁前有效。
     */
    session& create_session(std::string name, std::string session_id);

    /**
     * @brief 从当前保存目录加载所有有效会话，按 ID 排序并绑定保存委托。
     *
     * 只读取目录中的普通 `session-<ID>.json` 文件。忽略损坏、字段无效或
     * 文件名与 ID 不符的记录。目录不存在时返回空列表，不创建目录。
     * 重新加载替换上次加载的列表，不影响 create_session() 创建的会话。
     *
     * @return 管理器持有的列表。元素引用在下次成功加载或管理器销毁时失效。
     * @throws std::logic_error 未设置保存目录。
     * @throws std::invalid_argument 保存目录包含 NUL。
     * @throws std::exception 遍历目录或读取文件失败，保留上次成功加载的列表。
     */
    const std::vector<session>& load_sessions();

    /**
     * @brief 将已有会话的保存操作绑定到本管理器，不接管其所有权。
     * @param value 需要绑定的会话。
     */
    void bind(session& value) const;

private:
    void save_session(const session& value) const;

    const user_settings& settings_;
    std::deque<session> created_sessions_;
    std::vector<session> loaded_sessions_;
    std::shared_ptr<session::save_delegate> on_save_;
};
#endif //AGENTHUB_SESSION_MANAGER_H

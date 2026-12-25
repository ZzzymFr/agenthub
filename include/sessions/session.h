//
// Created by Frank Zha on 12/24/26.
//

/// @file sessions/session.h
/// @brief 单个会话的类型声明。
#ifndef AGENTHUB_SESSION_H
#define AGENTHUB_SESSION_H

#include <array>
#include <memory>
#include <string>
#include "delegate.h"
#include "models.h"

/// @brief 通过 session_manager 绑定的委托保存自身状态的会话。
class session {
public:
    /**
     * @brief 创建独立会话。保存前需要调用 session_manager::bind()。
     * @param name 会话显示名称。
     * @param session_id 不含路径分隔符和文件名保留字符的标识符。
     */
    explicit session(std::string name, std::string session_id);

    /// @return 会话显示名称。
    const std::string& get_name() const noexcept { return name_; }

    /// @return 会话标识符。
    const std::string& get_session_id() const noexcept { return session_id_; }

    /// @return 按会话中的顺序排列的模型系列。
    const std::array<models::models, 3>& get_models() const noexcept { return models_; }

    /**
     * @brief 调用 delegate::broadcast()，将当前会话发送给绑定的管理器保存。
     * @throws std::logic_error 未绑定、管理器已销毁或未配置保存目录。
     * @throws std::invalid_argument 会话标识符或保存目录无效。
     * @throws std::exception 序列化或文件操作失败。
     */
    void save() const;

private:
    friend class session_manager;
    using save_delegate = delegate<const session&>;

    std::string name_;
    std::string session_id_;
    std::array<models::models, 3> models_{};
    std::weak_ptr<save_delegate> on_save_;
};

#endif //AGENTHUB_SESSION_H

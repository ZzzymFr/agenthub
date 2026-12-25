//
// Created by Frank Zha on 12/24/26.
//

/// @file sessions/session.h
/// @brief 单个会话的类型声明。
#ifndef AGENTHUB_SESSION_H
#define AGENTHUB_SESSION_H

#include <array>
#include <filesystem>
#include <memory>
#include <string>
#include <utility>
#include "delegate.h"
#include "models.h"

/// @brief 通过 session_manager 绑定的委托保存自身状态的会话。
class session {
public:
    /// @brief 三个可选模型槽位。nullptr 表示未启用，非空指针指向只读的模型枚举。
    using model_slots = std::array<const models::models*, 3>;

    /**
     * @brief 创建独立会话。保存前需要调用 session_manager::bind()。
     * @param name 会话显示名称。
     * @param session_id 不含路径分隔符和文件名保留字符的标识符。
     * @param slots 至少启用一个模型。只在构造时读取指针所指的枚举值。
     * @throws std::invalid_argument 三个槽位全部停用或模型枚举无效。
     */
    explicit session(std::string name, std::string session_id, const model_slots& slots);

    /// @return 会话显示名称。
    const std::string& get_name() const noexcept { return name_; }

    /// @return 会话标识符，构造后保持不变。
    const std::string& get_session_id() const noexcept { return session_id_; }

    /// @return 按槽位排列的模型指针。非空指针指向静态常量，调用方无需释放。
    const model_slots& get_models() const noexcept { return models_; }

    /**
     * @brief 调用 delegate::broadcast()，将当前会话发送给绑定的管理器保存。
     * @throws std::logic_error 未绑定、管理器已销毁或未配置保存目录。
     * @throws std::invalid_argument 会话标识符或保存目录无效。
     * @throws std::exception 序列化或文件操作失败。
     */
    void save() const;

    /// @brief 仅修改内存中的显示名称，保留会话 ID 和模型配置。
    /// @param name 新的显示名称。
    void rename(std::string name) { name_ = std::move(name); }

private:
    friend class session_manager;
    using save_delegate = delegate<const session&>;

    std::string name_;
    const std::string session_id_;
    model_slots models_{};
    std::weak_ptr<save_delegate> on_save_;
    // save() 为 const，仅在加载或写入成功时记录实际文件路径。
    mutable std::filesystem::path file_path_;
};

#endif //AGENTHUB_SESSION_H

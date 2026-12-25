//
// Created by Frank Zha on 12/24/26.
//

/// @file sessions/session_manager.h
/// @brief 会话集合的管理类型声明。
#ifndef AGENTHUB_SESSION_MANAGER_H
#define AGENTHUB_SESSION_MANAGER_H

#include <memory>
#include <vector>

#include "session.h"

class user_settings;

/// @brief 管理会话保存委托，在用户配置的目录中读写会话 JSON 文件。
class session_manager {
public:
    /// @brief 管理器独占每个会话，列表扩容时只移动智能指针。
    using session_list = std::vector<std::unique_ptr<session>>;

    /**
     * @brief 使用同一份设置，启动加载和每次保存时读取最新目录。
     * @param settings 生命周期必须覆盖管理器的用户设置。
     */
    explicit session_manager(user_settings& settings);

    session_manager(const session_manager&) = delete;
    session_manager& operator=(const session_manager&) = delete;

    /**
     * @brief 生成唯一 ID，绑定保存委托并立即调用 session::save() 保存新会话。
     * @param name 会话显示名称，允许重名。
     * @param slots 三个模型槽位，至少有一个非空指针。
     * @return 新会话的引用。追加会话不会改变其地址，删除该会话或销毁管理器后引用失效。
     * @details 对 32 字节随机数计算 SHA-256，生成 64 位小写十六进制 ID。
     *          与列表中的 ID 或保存目录中的文件名冲突时重新生成。
     *          首次保存失败时从列表移除本次创建的会话，并向调用方传递异常。
     * @throws std::invalid_argument 所有模型均停用或模型枚举无效。
     * @throws std::logic_error 未设置保存目录。
     * @throws std::exception 无法生成唯一 ID、检查保存路径或写入会话文件。
     */
    session& create_session(std::string name, const session::model_slots& slots);

    /**
     * @brief 按 ID 查询已经加载或新建的会话。
     * @param id 会话标识符。
     * @return 管理器持有的会话指针，未找到时返回 nullptr。
     */
    const session* get_session(const std::string& id) const noexcept;

    /**
     * @brief 启动时在创建会话前调用一次，按 ID 排序加载有效会话并绑定保存委托。
     *
     * 只读取目录中的普通 `session-<ID>.json` 文件。忽略损坏、字段无效或
     * 文件名与 ID 不符的记录。目录不存在时返回空列表，不创建目录。
     * 加载时不写回文件。列表已有会话时直接返回。
     *
     * @return 与 get_sessions() 相同的列表。
     * @throws std::logic_error 未设置保存目录。
     * @throws std::invalid_argument 保存目录包含 NUL。
     * @throws std::exception 遍历目录或读取文件失败，列表保持为空。
     */
    const session_list& load_sessions();

    /**
     * @brief 将已有会话的保存操作绑定到本管理器，不接管其所有权。
     * @param value 需要绑定的会话。
     */
    void bind(session& value) const;

    /**
     * @return 已加载和新建会话共用的只读列表，通过 `sessions[i]->save()` 保存。
     * @note 创建或删除会话可能使列表迭代器和指向智能指针的引用失效。
     *       其他会话对象本身的地址保持不变。
     */
    const session_list& get_sessions() const noexcept { return sessions_; }

    /**
     * @brief 按 ID 修改已加载或新建会话的显示名称，不写入文件。
     * @param session_id 会话标识符。
     * @param new_name 新的显示名称，允许重名。
     * @return 管理器持有的更新后会话指针，未找到时返回 nullptr。
     */
    const session* rename_session(const std::string& session_id, std::string new_name);

    /**
     * @brief 删除会话最近加载或成功保存的文件，随后从列表移除会话。
     * @param session_id 要删除的会话标识符。
     * @details 文件已不存在时仍移除会话。删除成功后，该会话的指针和引用立即失效。
     * @throws std::out_of_range 会话不存在。
     * @throws std::filesystem::filesystem_error 路径指向非普通文件或删除失败，保留内存中的会话。
     */
    void delete_session(const std::string& session_id);

    session* search_session(std::string& keyword);


private:
    static std::string generate_session_id();
    session& append_session(std::unique_ptr<session> value);
    void save_session(const session& value) const;

    const user_settings& settings_;
    session_list sessions_;
    std::shared_ptr<session::save_delegate> on_save_;
};
#endif //AGENTHUB_SESSION_MANAGER_H

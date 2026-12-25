//
// Created by Frank Zha on 12/24/26.
//

/// @file user_settings.h
/// @brief 用户设置类型声明。
#ifndef AGENTHUB_USER_SETTINGS_H
#define AGENTHUB_USER_SETTINGS_H

#include <array>
#include <string>
#include <utility>
#include "provider.h"

/// @brief 用户的服务商配置和会话存储位置。
class user_settings {
public:
    /**
     * @brief 读取工作目录下的 user_setting.json。首次创建配置时写入默认会话目录。
     * @details 缺少 save_location 或值为空字符串时，使用当前用户本地数据目录下
     *          的 `AgentHub/sessions`，不改写已有配置。首次保存会话时才创建目录。
     * @throws std::runtime_error 未指定会话目录且无法确定用户本地数据目录。
     */
    user_settings();

    /// @return 当前会话保存目录的 UTF-8 路径。配置无效或手动清空时返回空字符串。
    inline std::string get_save_location() const { return save_location; }

    /// @param location 下一次加载或保存使用的 UTF-8 目录。仅修改内存，不迁移文件。
    void set_save_location(std::string location) { save_location = std::move(location); }

private:
    std::array<provider::provider*, 4> providers;
    std::string save_location;

    void initialise_settings();
};
#endif //AGENTHUB_USER_SETTINGS_H

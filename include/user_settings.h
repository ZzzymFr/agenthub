//
// Created by Frank Zha on 12/24/26.
//

/// @file user_settings.h
/// @brief 用户设置类型声明。
#ifndef AGENTHUB_USER_SETTINGS_H
#define AGENTHUB_USER_SETTINGS_H

#include <array>
#include <map>
#include <nlohmann/json_fwd.hpp>
#include <string>
#include <variant>
#include "provider.h"

/// @brief 运行时服务商指针，设置对象不持有服务商的所有权。
using provider_slots = std::array<provider::provider*, 4>;

/// @brief 用户设置支持的值类型。
using setting_variant = std::variant<provider_slots, std::string>;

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

    /**
     * @brief 按键读取已解析的设置。providers 保留给运行时服务商指针。
     * @param key 区分大小写的设置名。
     * @return 设置值的只读引用，生命周期由当前 user_settings 管理。
     * @throws std::out_of_range 指定的设置不存在。
     */
    const setting_variant& get_setting(const std::string& key) const { return settings.at(key); }

    /**
     * @brief 添加或更新当前进程中的一项设置，不改写配置文件。
     * @param term 设置名。
     * @param item providers 使用 provider_slots，其他设置使用字符串。
     * @throws std::invalid_argument 设置值的类型与键不匹配。
     */
    void edit_settings(std::string term, setting_variant item);

    /// @return 当前设置表的只读引用，包含仅限进程内使用的服务商指针。
    const std::map<std::string, setting_variant>& get_settings() const noexcept { return settings; }

private:
    std::map<std::string, setting_variant> settings;

    void initialise_settings() const;
};

/**
 * @brief 将字符串设置序列化为 JSON，跳过运行时指针。
 * @param[out] config 用于配置文件和 Electron 响应的 JSON 对象。
 * @param value 当前用户设置。
 */
void to_json(nlohmann::json& config, const user_settings& value);

#endif //AGENTHUB_USER_SETTINGS_H

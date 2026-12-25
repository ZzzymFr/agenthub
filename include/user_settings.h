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
    /// 读取工作目录下 user_setting.json 的 save_location。缺少该配置时目录为空。
    user_settings();

    /// @return 当前会话保存目录，空字符串表示未配置。
    inline std::string get_save_location() const { return save_location; }

    /// @param location 下一次加载或保存使用的 UTF-8 目录。仅修改内存，不迁移文件。
    void set_save_location(std::string location) { save_location = std::move(location); }

private:
    std::array<provider::provider*, 4> providers;
    std::string save_location;

    void initialise_settings();
};
#endif //AGENTHUB_USER_SETTINGS_H

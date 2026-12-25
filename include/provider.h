//
// Created by Frank Zha on 12/24/26.
//

/// @file provider.h
/// @brief 服务商接入方式和各服务商类型声明。
#ifndef AGENTHUB_PROVIDER_H
#define AGENTHUB_PROVIDER_H

#include <string>

/// @brief 服务商类型。具体服务商的登录和推理流程尚未实现。
namespace provider {

/// @brief 区分 API 和订阅计划两种接入方式。
enum type {
    api,   ///< 使用服务商 API 凭证。
    plan   ///< 使用订阅计划。
};

/// @brief 服务商的公共类型。构造函数尚未实现。
class provider {
public:
    /**
     * @brief 声明服务商配置。
     * @param name 服务商名称。
     * @param api_key 可选的 API 密钥。
     */
    provider(std::string name, std::string api_key = "");

    /// @brief 读取服务商配置中的接入方式。
    /// @return 当前服务商的接入方式。
    type get_type() const noexcept { return type_; }


private:
    std::string name_;
    type type_;
    std::string base_url;
};

    /// @brief Claude Code 接入类型声明，当前没有公开构造入口。
    class claude_code :public provider {
    private:
        explicit claude_code();
    };
    /// @brief ChatGPT 订阅接入类型声明，当前没有公开构造入口。
    class chatgpt:public provider {
        private:
        explicit chatgpt();
    };
    /// @brief OpenAI API 接入类型声明，当前没有公开构造入口。
    class openai_api:public provider {
        private:
        explicit openai_api();
    };
    /// @brief Claude API 接入类型声明，当前没有公开构造入口。
    class claude_api :public provider {
        private:
        explicit claude_api();
    };



}

#endif //AGENTHUB_PROVIDER_H

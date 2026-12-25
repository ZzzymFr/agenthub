//
// Created by Frank Zha on 12/24/26.
//

/// @file models.h
/// @brief AgentHub 使用的模型系列枚举。
#ifndef AGENTHUB_MODELS_H
#define AGENTHUB_MODELS_H

/// @brief 应用内部的模型分类。
namespace models {
    /// @brief 标识模型系列。发送请求时仍需使用服务商提供的具体模型 ID。
    enum class models {
        Haiku,   ///< Claude Haiku 系列。
        Sonnet,  ///< Claude Sonnet 系列。
        Opus,    ///< Claude Opus 系列。
        Fable,   ///< Claude Fable 系列。
        Sol,     ///< GPT Sol 系列。
        Astra,   ///< GPT Astra 系列。
        Luna,    ///< GPT Luna 系列。
        Terra    ///< GPT Terra 系列。
    };
}

#endif //AGENTHUB_MODELS_H

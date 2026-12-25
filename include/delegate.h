/**
 * @file delegate.h
 * @brief 同步多播委托。
 */
#ifndef AGENTHUB_DELEGATE_H
#define AGENTHUB_DELEGATE_H

#include <cstddef>
#include <deque>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

/**
 * @brief 按绑定顺序同步调用多个监听函数。
 * @tparam Args 广播参数类型。值参数向每个监听函数各复制一份。
 *               大对象或不可复制的对象可使用 const 引用，允许修改时可使用引用。
 *
 * 无参数事件使用 `delegate<>`。重复绑定会重复调用，返回值会被忽略。
 * 同一委托的绑定和广播需要由调用方串行执行。
 *
 * @code{.cpp}
 * struct counter {
 *     int total = 0;
 *     void add(int n) { total += n; }
 * };
 * counter count;
 * delegate<int> changed;
 * changed.bind(count, &counter::add);
 * int last = 0;
 * changed.bind([&last](int n) { last = n; });
 * changed.broadcast(3);
 * @endcode
 */
template<class... Args>
class delegate {
public:
    /**
     * @brief 绑定普通函数、静态成员函数、Lambda 或可复制的函数对象。
     * @param callback 接受广播参数的可调用对象，委托保存其副本或移入的值。
     * @throws std::invalid_argument 传入空回调。
     */
    void bind(std::function<void(Args...)> callback) {
        if (!callback)
            throw std::invalid_argument("Empty delegate callback");
        callbacks_.push_back(std::move(callback));
    }

    /**
     * @brief 按引用绑定成员函数，支持 const 成员函数。
     * @param object 目标对象。委托不接管所有权，对象必须在每次调用时仍然有效。
     * @param method 与广播参数兼容的成员函数指针。
     * @throws std::invalid_argument 成员函数指针为空。
     */
    template<class T, class Method>
    void bind(T& object, Method method) {
        bind(std::addressof(object), method);
    }

    /**
     * @brief 通过对象指针绑定成员函数。
     * @param object 非空的目标对象指针，调用方负责其生命周期。
     * @param method 与广播参数兼容的成员函数指针。
     * @throws std::invalid_argument 对象或成员函数指针为空。
     */
    template<class T, class Method>
    void bind(T* object, Method method) {
        if (!object || !method)
            throw std::invalid_argument("Empty delegate target");
        bind([object, method](Args... args) {
            (object->*method)(std::forward<Args>(args)...);
        });
    }

    /**
     * @brief 按绑定顺序通知广播开始时已有的监听函数。没有监听函数时直接返回。
     * @param args 传给各监听函数的参数。
     * @details 广播期间新绑定的函数从下一次广播起生效。监听函数抛出异常时，
     *          广播立即停止，异常原样传给调用方。
     */
    void broadcast(Args... args) const {
        // 在尾部新增回调时，deque 保持当前正在执行的回调对象有效。
        const auto count = callbacks_.size();
        for (std::size_t i = 0; i < count; ++i)
            callbacks_[i](args...);
    }

private:
    std::deque<std::function<void(Args...)>> callbacks_;
};

#endif // AGENTHUB_DELEGATE_H

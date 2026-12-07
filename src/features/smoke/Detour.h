#pragma once
#include <khook.hpp>
#include <memory>
#include <utility>
namespace cs2bv::smoke_density {
template <typename F> class Detour;
template <typename R, typename... Args> class Detour<R (*)(Args...)>
{
    using Function = R (*)(Args...);
    using Callback = KHook::Return<R> (*)(Args...);
    class Registered : public KHook::Function<R, Args...>
    {
      public:
        using KHook::Function<R, Args...>::Function;
        bool Active() const { return this->_associated_hook_id != KHook::INVALID_HOOK; }
    };
    Function target_ = nullptr;
    Callback callback_ = nullptr;
    std::unique_ptr<Registered> hook_;

  public:
    bool Create(void* target, Callback callback)
    {
        if (target_ || !target || !callback) return false;
        target_ = reinterpret_cast<Function>(target);
        callback_ = callback;
        return true;
    }
    bool Enable()
    {
        if (!target_ || hook_) return false;
        auto hook = std::make_unique<Registered>(callback_, nullptr);
        hook->Configure(target_);
        if (!hook->Active()) return false;
        hook_ = std::move(hook);
        return true;
    }
    KHook::Return<R> Continue(Args... args)
    {
        return KHook::Recall(target_, KHook::Return<R>{ KHook::Action::Ignore }, std::forward<Args>(args)...);
    }
    bool Enabled() const { return hook_ != nullptr; }
    void Reset()
    {
        hook_.reset();
        target_ = nullptr;
        callback_ = nullptr;
    }
};
} // namespace cs2bv::smoke_density

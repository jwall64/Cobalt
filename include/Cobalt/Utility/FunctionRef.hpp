#pragma once

#include <utility>
#include <functional>
#include <concepts>
#include <type_traits>
#include <cstring>
#include <memory>

namespace co {

template <typename Signature>
class FunctionRef;

template <typename R, typename... Args>
class FunctionRef<R(Args...)> {
public:

    FunctionRef() = delete;

    template<typename F> 
    requires (std::is_invocable_r_v<R, F&, Args...> 
           && !std::same_as<std::remove_cvref_t<F>, FunctionRef>)
    constexpr FunctionRef(F&& f) noexcept {
        using RawF = std::remove_reference_t<F>;

        // F is a function pointer
        if constexpr(std::is_pointer_v<RawF>) {

            _mObj.ptr = reinterpret_cast<void*>(f);
            _pfnFunc = [](const Storage& obj, Args&&... args) -> R {
                auto fn = reinterpret_cast<RawF>(obj.ptr);
                return std::invoke_r<R>(fn, std::forward<Args>(args)...);
            };

        // F is a function reference
        } else if constexpr(std::is_function_v<RawF>) {

            _mObj.ptr = reinterpret_cast<void*>(std::addressof(f));
            _pfnFunc = [](const Storage& obj, Args&&... args) -> R {
                auto fn = reinterpret_cast<RawF*>(obj.ptr);
                return std::invoke_r<R>(fn, std::forward<Args>(args)...);
            };

        // F is a member pointer (stored by value to avoid dangling temporaries)
        } else if constexpr(std::is_member_pointer_v<std::remove_cvref_t<F>>) {

            using MemberPtr = std::remove_cvref_t<F>;
            static_assert(sizeof(MemberPtr) <= sizeof(Storage::member),
                "Member pointer exceeds FunctionRef inline storage");
            std::memcpy(_mObj.member, std::addressof(f), sizeof(MemberPtr));
            _pfnFunc = [](const Storage& obj, Args&&... args) -> R {
                MemberPtr fn;
                std::memcpy(&fn, obj.member, sizeof(MemberPtr));
                return std::invoke_r<R>(fn, std::forward<Args>(args)...);
            };

        // F is a lambda or another callable with state
        } else {
            _mObj.ptr = const_cast<void*>(reinterpret_cast<const void*>(std::addressof(f)));
            _pfnFunc = [](const Storage& obj, Args&&... args) -> R {
                auto& fn = *reinterpret_cast<RawF*>(obj.ptr);
                return std::invoke_r<R>(fn, std::forward<Args>(args)...);
            };
        }
    }

    constexpr FunctionRef(const FunctionRef&) noexcept = default;
    constexpr FunctionRef& operator=(const FunctionRef& other) noexcept = default;


    constexpr R operator()(Args... args) const {
        return _pfnFunc(_mObj, std::forward<Args>(args)...);
    }

private:

    union Storage {
        void* ptr;
        unsigned char member[sizeof(void*) * 2];
    };

    Storage _mObj{};
    R(*_pfnFunc)(const Storage&, Args&&...) = nullptr;

};

}

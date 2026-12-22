#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Core/Span.hpp>

#include <limits>

#if !defined(CO_THREAD_LOCAL_ARENA_CAPACITY)
#define CO_THREAD_LOCAL_ARENA_CAPACITY 1024 * 1024 * 32 // 32 MiB
#endif

namespace co {

struct LinearAllocationFunctions {
    Result (*pfnPush)     (void* impl, void** outPtr, usize amount) noexcept;
    Result (*pfnPop)      (void* impl, usize amount) noexcept;
    void*  (*pfnGet)      (const void* impl, usize index) noexcept;
    usize  (*pfnIndex)    (const void* impl) noexcept;
    usize  (*pfnCapacity) (const void* impl) noexcept;
};

class LinearAllocator {
public:

    LinearAllocator(void* impl, const LinearAllocationFunctions* vtable) noexcept :
        _pImpl(impl),
        _pVtable(vtable)
    { }

    LinearAllocator(const LinearAllocator&) = default;
    LinearAllocator(LinearAllocator&&) noexcept = default;

    LinearAllocator& operator=(const LinearAllocator&) = default;
    LinearAllocator& operator=(LinearAllocator&&) noexcept = default;


    Result push(void** outPtr, usize amount) noexcept {
        return _pVtable->pfnPush(_pImpl, outPtr, amount);
    }

    template<typename T>
    Result allocate(T** out, usize amount = 1) noexcept {
        if(amount == 0) return Result::NO_CHANGE;
        if(out == nullptr) return Result::INVALID_ARGUMENT;
        if(sizeof(T) > std::numeric_limits<usize>::max() / amount) return Result::OUT_OF_MEMORY;
        void* ptr = nullptr;
        Result res = push(&ptr, amount * sizeof(T));
        if(res.success()) {
            *out = static_cast<T*>(ptr);
        }
        return res;
    }

    template<typename T>
    inline Result allocate(Span<T>* span) noexcept {
        if(span == nullptr || span->length() == 0 || span->data() != nullptr) return Result::INVALID_ARGUMENT;

        T* data;
        CO_CHECK(allocate(&data, span->length()));
        *span = Span<T>(data, span->length());
        return Result::SUCCESS;
    }

    Result write(const void* data, usize length) noexcept {
        if(data == nullptr || length == 0) return Result::INVALID_ARGUMENT;
        void* allocated = nullptr;
        CO_CHECK(push(&allocated, length));
        memcpy(allocated, data, length);
        return Result::SUCCESS;
    }

    Result pop(usize amount) noexcept {
        return _pVtable->pfnPop(_pImpl, amount);
    }

    Result popTo(usize index) noexcept {
        usize current = _pVtable->pfnIndex(_pImpl);
        if(index == current) return Result::NO_CHANGE;
        if(index > current) return Result::OUT_OF_BOUNDS;
        return pop(current - index);
    }

    Result popToPtr(void* ptr) noexcept {
        usize start = static_cast<usize>(reinterpret_cast<uintptr_t>(get(0)));
        usize intPtr = static_cast<usize>(reinterpret_cast<uintptr_t>(ptr));

        if(start == 0 || intPtr < start) return Result::OUT_OF_BOUNDS;
        usize target = intPtr - start;

        return popTo(target);
    }

    Result clear() noexcept {
        return popTo(0);
    }

    usize index() const noexcept {
        return _pVtable->pfnIndex(_pImpl);
    }

    usize capacity() const noexcept {
        return _pVtable->pfnCapacity(_pImpl);
    }

    void* get(usize index) const noexcept {
        return _pVtable->pfnGet(_pImpl, index);
    }

    void* end() const noexcept {
        return static_cast<u8*>(get(0)) + index();
    }

    void* begin() const noexcept {
        return get(0);
    }

    const void* impl() const noexcept { return _pImpl; }

    inline Writer writer() noexcept {
        return Writer {
            .impl = this,
            .pfnWrite = _write
        };
    }

private:

    static inline Result _write(void* impl, const void* data, usize dataLength, usize* written) noexcept {
        LinearAllocator* self = static_cast<LinearAllocator*>(impl);
        CO_CHECK(self->write(data, dataLength));
        if(written) *written = dataLength;
        return Result::SUCCESS;
    }

    void* _pImpl;
    const LinearAllocationFunctions* _pVtable;
};

class ConstLinearAllocator {
public:

    ConstLinearAllocator(const void* impl, const LinearAllocationFunctions* vtable) noexcept :
        _pImpl(impl),
        _pVtable(vtable)
    { }

    ConstLinearAllocator(const ConstLinearAllocator&) = default;
    ConstLinearAllocator(ConstLinearAllocator&&) noexcept = default;

    ConstLinearAllocator& operator=(const ConstLinearAllocator&) = default;
    ConstLinearAllocator& operator=(ConstLinearAllocator&&) noexcept = default;

    usize index() const noexcept {
        return _pVtable->pfnIndex(_pImpl);
    }

    usize capacity() const noexcept {
        return _pVtable->pfnCapacity(_pImpl);
    }

    void* get(usize index) const noexcept {
        return _pVtable->pfnGet(_pImpl, index);
    }

    void* end() const noexcept {
        return static_cast<u8*>(get(0)) + index();
    }

    void* begin() const noexcept {
        return get(0);
    }

    const void* impl() const noexcept { return _pImpl; }

private:
    const void* _pImpl;
    const LinearAllocationFunctions* _pVtable;
};




class CO_API AllocationFrame {
public:

    AllocationFrame(LinearAllocator allocator) noexcept : 
        _mParent(allocator),
        _mLastIndex(allocator.index()),
        _mStartIndex(_mLastIndex)
    { }

    AllocationFrame(const AllocationFrame& other) = delete;
    AllocationFrame(AllocationFrame&& other);

    ~AllocationFrame() noexcept;

    AllocationFrame& operator=(const AllocationFrame& other) = delete;
    AllocationFrame& operator=(AllocationFrame&& other);


    LinearAllocator asAllocator() noexcept {
        return LinearAllocator(this, &_vtable);
    }

    operator LinearAllocator() noexcept {
        return asAllocator();
    }

    ConstLinearAllocator asAllocator() const noexcept {
        return ConstLinearAllocator(this, &_vtable);
    }

    operator ConstLinearAllocator() const noexcept {
        return asAllocator();
    }


    Result push(void** outPtr, usize amount) noexcept {
        return asAllocator().push(outPtr, amount);
    }

    template<typename T>
    Result allocate(T** out, usize amount = 1) noexcept {
        return asAllocator().allocate(out, amount);
    }

    template<typename T>
    Result allocate(Span<T>* span) noexcept {
        return asAllocator().allocate(span);
    }

    Result pop(usize amount) noexcept {
        return asAllocator().pop(amount);
    }

    Result popTo(usize index) noexcept {
        return asAllocator().popTo(index);
    }

    Result popToPtr(void* ptr) noexcept {
        return asAllocator().popToPtr(ptr);
    }

    Result clear() noexcept {
        return popTo(0);
    }

    usize index() const noexcept {
        return asAllocator().index();
    }

    usize capacity() const noexcept {
        return asAllocator().capacity();
    }

    void* get(usize index) const noexcept {
        return asAllocator().get(index);
    }

    void* end() const noexcept {
        return asAllocator().end();
    }

    void* begin() const noexcept {
        return asAllocator().begin();
    }


private:

    LinearAllocator& _parent() {
        return _mParent;
    }

    const LinearAllocator& _parent() const {
        return _mParent;
    }

    const static LinearAllocationFunctions _vtable;

    LinearAllocator _mParent;
    usize _mLastIndex;
    usize _mStartIndex;
};


class CO_API InPlaceAllocator {
public:

    InPlaceAllocator(void* buffer, usize bufferSize) noexcept : 
        _pBuffer(buffer),
        _mIndex(0),
        _mBufferSize(bufferSize)
    { }

    template<typename T>
    InPlaceAllocator(Span<T> span) noexcept : 
        _pBuffer(span.data()),
        _mIndex(0),
        _mBufferSize(span.template reinterpret<u8>().length())
    { }

    InPlaceAllocator(const InPlaceAllocator& other) = delete;
    InPlaceAllocator(InPlaceAllocator&& other) noexcept :
        _pBuffer(other._pBuffer),
        _mIndex(other._mIndex),
        _mBufferSize(other._mBufferSize)
    { 
        other._pBuffer = nullptr;
        other._mIndex = 0;
        other._mBufferSize = 0;
    }

    ~InPlaceAllocator() {
        _pBuffer = nullptr;
        _mIndex = 0;
        _mBufferSize = 0;
    }

    InPlaceAllocator& operator=(const InPlaceAllocator& other) = delete;
    InPlaceAllocator& operator=(InPlaceAllocator&& other) noexcept {
        if(&other == this) return *this;

        _pBuffer = other._pBuffer;
        _mIndex = other._mIndex;
        _mBufferSize = other._mBufferSize;

        other._pBuffer = nullptr;
        other._mIndex = 0;
        other._mBufferSize = 0;

        return *this;
    };

    LinearAllocator asAllocator() noexcept {
        return LinearAllocator(this, &_vtable);
    }

    operator LinearAllocator() noexcept {
        return asAllocator();
    }

    ConstLinearAllocator asAllocator() const noexcept {
        return ConstLinearAllocator(this, &_vtable);
    }

    operator ConstLinearAllocator() const noexcept {
        return asAllocator();
    }

private:

    const static LinearAllocationFunctions _vtable;

    void* _pBuffer;
    usize _mIndex;
    usize _mBufferSize;

};


class CO_API Arena {
public:
 
    Arena() :
        _pData(nullptr),
        _mCapacity(0),
        _mIndex(0),
        _mPageSize(0)
    { }

    Arena(const Arena& other) = delete;
    Arena(Arena&& other) noexcept :
        _pData(other._pData),
        _mCapacity(other._mCapacity),
        _mIndex(other._mIndex),
        _mPageSize(other._mPageSize)
    { 
        other._pData = nullptr;
        other._mCapacity = 0;
        other._mIndex = 0;
        other._mPageSize = 0;
    }

    ~Arena();

    Arena& operator=(const Arena& other) = delete;
    Arena& operator=(Arena&& other) noexcept;

    LinearAllocator asAllocator() noexcept {
        return LinearAllocator(this, &_vtable);
    }

    operator LinearAllocator() noexcept {
        return asAllocator();
    }

    ConstLinearAllocator asAllocator() const noexcept {
        return ConstLinearAllocator(this, &_vtable);
    }

    operator ConstLinearAllocator() const noexcept {
        return asAllocator();
    }

    static Result create(usize capacity, Arena* outArena) noexcept;
    static LinearAllocator threadLocal() noexcept;

private:

    const static LinearAllocationFunctions _vtable;

    void* _pData;
    usize _mCapacity;
    usize _mIndex;
    usize _mPageSize;
};

}

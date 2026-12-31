#pragma once

#include <Cobalt/Core/Types.hpp>
#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Allocator.hpp>

#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace co {


template<typename T>
class Pool {
public:

    Pool() :
        _mArena{},
        _pFirstFree(nullptr),
        _mCount(0)
    { }

    Pool(const Pool&) = delete;
    Pool& operator=(const Pool&) = delete;

    Pool(Pool&& other) noexcept :
        _mArena(std::move(other._mArena)),
        _pFirstFree(other._pFirstFree),
        _mCount(other._mCount)
    {
        other._pFirstFree = nullptr;
        other._mCount = 0;
    }

    Pool& operator=(Pool&& other) noexcept {
        if(&other == this) return *this;

        _destroyLive();

        _mArena = std::move(other._mArena);
        _pFirstFree = other._pFirstFree;
        _mCount = other._mCount;

        other._pFirstFree = nullptr;
        other._mCount = 0;

        return *this;
    }

    ~Pool() {
        _destroyLive();
    }

    Result push(T** outPtr) {
        if(outPtr == nullptr) return Result::INVALID_ARGUMENT;

        if(_mCount == capacity()) {
            return Result::OUT_OF_SPACE;
        }

        Slot* slot = nullptr;
        if(_pFirstFree == nullptr) {
            CO_CHECK(_alloc().allocate(&slot));
        } else {
            slot = _pFirstFree;
            _pFirstFree = _pFirstFree->next;
        }

        std::memset(slot->storage, 0, sizeof(T));
        T* out = std::construct_at(reinterpret_cast<T*>(slot->storage));

        _mCount++;

        *outPtr = out;
        return Result::SUCCESS;
    }

    Result pop(T* ptr) {
        uintptr_t beginAddr = reinterpret_cast<uintptr_t>(_beginSlot());
        uintptr_t endAddr = reinterpret_cast<uintptr_t>(_endSlot());
        uintptr_t ptrAddr = reinterpret_cast<uintptr_t>(ptr);

        if(ptr == nullptr || ptrAddr < beginAddr || ptrAddr >= endAddr) {
            return Result::OUT_OF_BOUNDS;
        }

        if((ptrAddr - beginAddr) % sizeof(Slot) != 0) {
            return Result::INVALID_ARGUMENT;
        }

        Slot* slot = reinterpret_cast<Slot*>(ptr);

        // Keep free list sorted by address and reject double-frees.
        Slot* prev = nullptr;
        Slot* next = nullptr;
        if(_pFirstFree == nullptr || slot < _pFirstFree) {
            next = _pFirstFree;
        } else if(_pFirstFree == slot) {
            return Result::INVALID_ARGUMENT;
        } else {
            prev = _pFirstFree;
            next = prev->next;
            while(next != nullptr && next < slot) {
                prev = next;
                next = next->next;
            }
            if(next == slot) {
                return Result::INVALID_ARGUMENT;
            }
        }

        std::destroy_at(ptr);

        std::memset(static_cast<void*>(slot), 0, sizeof(Slot));
        _mCount--;

        slot->next = next;
        if(prev == nullptr) {
            _pFirstFree = slot;
        } else {
            prev->next = slot;
        }

        return Result::SUCCESS;
    }

    const T* get(usize index) const noexcept {
        const Slot* begin = _beginSlot();
        const Slot* end = _endSlot();
        if(begin == nullptr || end == nullptr) return nullptr;

        const usize slotCount = static_cast<usize>(end - begin);
        if(index >= slotCount) return nullptr;

        const Slot* slot = begin + index;
        const Slot* currentFree = _pFirstFree;
        while(currentFree != nullptr && currentFree <= slot) {
            if(currentFree == slot) return nullptr;
            currentFree = currentFree->next;
        }

        return std::launder(reinterpret_cast<const T*>(slot->storage));
    }

    T* get(usize index) noexcept {
        Slot* begin = _beginSlot();
        Slot* end = _endSlot();
        if(begin == nullptr || end == nullptr) return nullptr;

        const usize slotCount = static_cast<usize>(end - begin);
        if(index >= slotCount) return nullptr;

        Slot* slot = begin + index;
        Slot* currentFree = _pFirstFree;
        while(currentFree != nullptr && currentFree <= slot) {
            if(currentFree == slot) return nullptr;
            currentFree = currentFree->next;
        }

        return std::launder(reinterpret_cast<T*>(slot->storage));
    }

    Result indexOf(void* ptr, usize* index) const noexcept {
        if(index == nullptr) return Result::INVALID_ARGUMENT;
        if(ptr == nullptr || ptr < static_cast<const void*>(_beginSlot()) || ptr >= static_cast<const void*>(_endSlot())) {
            return Result::OUT_OF_BOUNDS;
        }

        const usize diff = static_cast<const u8*>(static_cast<const void*>(ptr))
            - static_cast<const u8*>(static_cast<const void*>(_beginSlot()));
        if(diff % sizeof(Slot) != 0) return Result::INVALID_ARGUMENT;

        *index = diff / sizeof(Slot);
        return Result::SUCCESS;
    }


    usize capacity() const {
        return _alloc().capacity() / sizeof(Slot);
    }

    usize count() const {
        return _mCount;
    }

    static Result create(usize numItems, Pool* outPool) {
        if(outPool == nullptr || numItems == 0) {
            return Result::INVALID_ARGUMENT;
        }

        if(numItems > std::numeric_limits<usize>::max() / sizeof(Slot)) {
            return Result::OUT_OF_MEMORY;
        }

        Pool pool{};

        CO_CHECK(Arena::create(numItems * sizeof(Slot), &pool._mArena));
        pool._pFirstFree = nullptr;
        pool._mCount = 0;

        *outPool = std::move(pool);

        return Result::SUCCESS;
    }

private:

    union Slot {
        Slot* next;
        alignas(T) u8 storage[sizeof(T)];
    };


    Slot* _beginSlot() noexcept {
        return static_cast<Slot*>(_alloc().begin());
    }

    const Slot* _beginSlot() const noexcept {
        return static_cast<const Slot*>(_alloc().begin());
    }

    Slot* _endSlot() noexcept {
        usize idx = _alloc().index();
        if(idx == 0) return nullptr;
        return reinterpret_cast<Slot*>(static_cast<u8*>(_alloc().begin()) + idx);
    }

    const Slot* _endSlot() const noexcept {
        usize idx = _alloc().index();
        if(idx == 0) return nullptr;
        return reinterpret_cast<const Slot*>(static_cast<const u8*>(_alloc().begin()) + idx);
    }


    LinearAllocator _alloc() noexcept {
        return _mArena;
    }

    ConstLinearAllocator _alloc() const noexcept {
        return _mArena;
    }


    void _destroyLive() {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            if(_mCount == 0) return;

            Slot* current = _beginSlot();
            Slot* end = _endSlot();
            Slot* nextFree = _pFirstFree;

            while(current < end) {
                if(current == nextFree) {
                    nextFree = nextFree->next;
                } else {
                    std::destroy_at(std::launder(reinterpret_cast<T*>(current->storage)));
                }
                current++;
            }

            _mCount = 0;
            _pFirstFree = nullptr;
        }
    }


    Arena _mArena;
    Slot* _pFirstFree;
    usize _mCount;

    friend class Iterator;
    friend class ConstIterator;

public:

    class Iterator {
    public:

        T& operator*() const {
            CO_ASSERT(_pCurrent < _pEnd);
            return *std::launder(reinterpret_cast<T*>(_pCurrent->storage));
        }

        T* operator->() const {
            CO_ASSERT(_pCurrent < _pEnd);
            return std::launder(reinterpret_cast<T*>(_pCurrent->storage));
        }

        Iterator& operator++() {
            CO_ASSERT(_pCurrent < _pEnd);
            _pCurrent++;
            _skip();
            return *this;
        }

        Iterator operator++(int) {
            Iterator out = *this;
            ++(*this);
            return out;
        }

        bool operator==(const Iterator& other) const {
            return other._pParent == _pParent && other._pCurrent == _pCurrent;
        }

        bool operator!=(const Iterator& other) const {
            return !(*this == other);
        }

    private:

        Iterator(Slot* nextSkip, Slot* current, Slot* end, Pool* parent) :
            _pNextSkip(nextSkip),
            _pCurrent(current),
            _pEnd(end),
            _pParent(parent)
        { }

        void _skip() {
            while(_pCurrent < _pEnd && _pCurrent == _pNextSkip) {
                _pCurrent++;
                _pNextSkip = _pNextSkip->next;
            }
        }

        Slot* _pNextSkip;
        Slot* _pCurrent;
        Slot* _pEnd;
        Pool* _pParent;

        friend class Pool;
    };


    class ConstIterator {
    public:

        const T& operator*() const {
            CO_ASSERT(_pCurrent < _pEnd);
            return *std::launder(reinterpret_cast<const T*>(_pCurrent->storage));
        }

        const T* operator->() const {
            CO_ASSERT(_pCurrent < _pEnd);
            return std::launder(reinterpret_cast<const T*>(_pCurrent->storage));
        }

        ConstIterator& operator++() {
            CO_ASSERT(_pCurrent < _pEnd);
            _pCurrent++;
            _skip();
            return *this;
        }

        ConstIterator operator++(int) {
            ConstIterator out = *this;
            ++(*this);
            return out;
        }

        bool operator==(const ConstIterator& other) const {
            return other._pParent == _pParent && other._pCurrent == _pCurrent;
        }

        bool operator!=(const ConstIterator& other) const {
            return !(*this == other);
        }

    private:

        ConstIterator(const Slot* nextSkip, const Slot* current, const Slot* end, const Pool* parent) :
            _pNextSkip(nextSkip),
            _pCurrent(current),
            _pEnd(end),
            _pParent(parent)
        { }

        void _skip() {
            while(_pCurrent < _pEnd && _pCurrent == _pNextSkip) {
                _pCurrent++;
                _pNextSkip = _pNextSkip->next;
            }
        }

        const Slot* _pNextSkip;
        const Slot* _pCurrent;
        const Slot* _pEnd;
        const Pool* _pParent;

        friend class Pool;
    };

    Iterator begin() {
        auto out = Iterator(_pFirstFree, _beginSlot(), _endSlot(), this);
        out._skip();
        return out;
    }
    Iterator end() {
        Slot* endPtr = _endSlot();
        return Iterator(nullptr, endPtr, endPtr, this);
    }

    ConstIterator begin() const {
        auto out = ConstIterator(_pFirstFree, _beginSlot(), _endSlot(), this);
        out._skip();
        return out;
    }
    ConstIterator end() const {
        const Slot* endPtr = _endSlot();
        return ConstIterator(nullptr, endPtr, endPtr, this);
    }

};


}

#include <Cobalt/Platform/Allocator.hpp>

#include "Platform/Memory.hpp"

#include <Cobalt/Core/Math.hpp>

#include <cstring>
#include <limits>
#include <utility>


namespace {

co::LinearAllocationFunctions _nullVtable = {
    .pfnPush = [](void* impl, void** outPtr, usize amount) noexcept -> co::Result {
        return co::Result::OUT_OF_MEMORY;
    },
    .pfnPop = [](void* impl, usize amount) noexcept -> co::Result {
        return co::Result::OUT_OF_BOUNDS;
    },
    .pfnGet = [](const void* impl, usize index) noexcept -> void* {
        return nullptr;
    },
    .pfnIndex = [](const void* impl) noexcept -> usize {
        return 0;
    },
    .pfnCapacity = [](const void* impl) noexcept -> usize {
        return 0;
    }
};

co::LinearAllocator _nullAllocator(nullptr, &_nullVtable);

} // namespace


co::AllocationFrame::AllocationFrame(AllocationFrame&& other) :
    _mParent(other._mParent),
    _mLastIndex(other._mLastIndex),
    _mStartIndex(other._mStartIndex)
{ 
    other._mParent = _nullAllocator;
    other._mStartIndex = 0;
    other._mLastIndex = 0;
}
co::AllocationFrame::~AllocationFrame() noexcept {
    if(_mLastIndex != _mStartIndex) {
        CO_ASSERT(_mParent.index() == _mLastIndex);
        _mParent.popTo(_mStartIndex);
        _mParent = _nullAllocator;
    }
}

co::AllocationFrame& co::AllocationFrame::operator=(AllocationFrame&& other) {
        if(&other == this) return *this;

        if(_mLastIndex != _mStartIndex) {
            CO_ASSERT(_mParent.index() == _mLastIndex);
            _mParent.popTo(_mStartIndex);
        }

        _mParent = other._mParent;
        _mLastIndex = other._mLastIndex;
        _mStartIndex = other._mStartIndex;

        other._mParent = _nullAllocator;
        other._mStartIndex = 0;
        other._mLastIndex = 0;
        return *this;
    };


const co::LinearAllocationFunctions co::AllocationFrame::_vtable = {
    .pfnPush = [](void* impl, void** outPtr, usize amount) noexcept -> Result {
        AllocationFrame* frame = static_cast<AllocationFrame*>(impl);
        CO_ASSERT(frame->_parent().index() == frame->_mLastIndex);
        Result res = frame->_parent().push(outPtr, amount);
        if(res.error()) return res;
        frame->_mLastIndex = frame->_parent().index();
        return res;
    },
    .pfnPop = [](void* impl, usize amount) noexcept -> Result {
        AllocationFrame* frame = static_cast<AllocationFrame*>(impl);
        CO_ASSERT(frame->_parent().index() == frame->_mLastIndex);
        usize localIndex = frame->_parent().index() - frame->_mStartIndex;
        if(amount > localIndex) return Result::OUT_OF_BOUNDS;
        Result res = frame->_parent().pop(amount);
        if(res.error()) return res;
        frame->_mLastIndex = frame->_parent().index();
        return res;
    },
    .pfnGet = [](const void* impl, usize index) noexcept -> void* {
        const AllocationFrame* frame = static_cast<const AllocationFrame*>(impl);
        CO_ASSERT(frame->_parent().index() == frame->_mLastIndex);
        return frame->_parent().get(index + frame->_mStartIndex);
    },
    .pfnIndex = [](const void* impl) noexcept -> usize {
        const AllocationFrame* frame = static_cast<const AllocationFrame*>(impl);
        CO_ASSERT(frame->_parent().index() == frame->_mLastIndex);
        return frame->_parent().index() - frame->_mStartIndex;
    },
    .pfnCapacity = [](const void* impl) noexcept -> usize {
        const AllocationFrame* frame = static_cast<const AllocationFrame*>(impl);
        CO_ASSERT(frame->_parent().index() == frame->_mLastIndex);
        return frame->_parent().capacity() - frame->_mStartIndex;
    }
};


const co::LinearAllocationFunctions co::InPlaceAllocator::_vtable = {
    .pfnPush = [](void* impl, void** outPtr, usize amount) noexcept -> Result {
        if(amount == 0) return Result::NO_CHANGE;
        if(outPtr == nullptr) return Result::INVALID_ARGUMENT;

        InPlaceAllocator* self = static_cast<InPlaceAllocator*>(impl);

        usize available = self->_mBufferSize - self->_mIndex;
        if(amount > available) return Result::OUT_OF_MEMORY;

        u8* current = static_cast<u8*>(self->_pBuffer) + self->_mIndex;
        std::memset(current, 0, amount);

        *outPtr = current;
        self->_mIndex += amount;

        return Result::SUCCESS;
    },
    .pfnPop = [](void* impl, usize amount) noexcept -> Result {
        if(amount == 0) return Result::NO_CHANGE;

        InPlaceAllocator* self = static_cast<InPlaceAllocator*>(impl);
        if(amount > self->_mIndex) return Result::OUT_OF_BOUNDS;

        self->_mIndex -= amount;

        return Result::SUCCESS;
    },
    .pfnGet = [](const void* impl, usize index) noexcept -> void* {
        const InPlaceAllocator* self = static_cast<const InPlaceAllocator*>(impl);
        if(index > self->_mIndex) return nullptr;
        return static_cast<u8*>(self->_pBuffer) + index;
    },
    .pfnIndex = [](const void* impl) noexcept -> usize {
        const InPlaceAllocator* self = static_cast<const InPlaceAllocator*>(impl);
        return self->_mIndex;
    },
    .pfnCapacity = [](const void* impl) noexcept -> usize {
        const InPlaceAllocator* self = static_cast<const InPlaceAllocator*>(impl);
        return self->_mBufferSize;
    }
};


const co::LinearAllocationFunctions co::Arena::_vtable = {
    .pfnPush = [](void* impl, void** outPtr, usize amount) noexcept -> Result {
        if(amount == 0) return Result::NO_CHANGE;
        if(outPtr == nullptr) return Result::INVALID_ARGUMENT;

        Arena* self = static_cast<Arena*>(impl);
        if(self->_pData == nullptr) return Result::UNINITIALIZED;

        usize available = self->_mCapacity - self->_mIndex;
        if(amount > available) return Result::OUT_OF_MEMORY;

        usize oldIndex = self->_mIndex;
        usize newIndex = oldIndex + amount;

        usize oldCommitted = alignUp(oldIndex, self->_mPageSize);
        usize newCommitted = alignUp(newIndex, self->_mPageSize);

        if(newCommitted > oldCommitted) {
            u8* commitStart = static_cast<u8*>(self->_pData) + oldCommitted;
            usize commitSize = newCommitted - oldCommitted;
            CO_CHECK(commitMemory(commitStart, commitSize));
        }

        u8* current = static_cast<u8*>(self->_pData) + oldIndex;
        std::memset(current, 0, amount);

        *outPtr = current;
        self->_mIndex = newIndex;

        return Result::SUCCESS;
    },
    .pfnPop = [](void* impl, usize amount) noexcept -> Result {
        if(amount == 0) return Result::NO_CHANGE;

        Arena* self = static_cast<Arena*>(impl);
        if(self->_pData == nullptr) return Result::UNINITIALIZED;
        if(amount > self->_mIndex) return Result::OUT_OF_BOUNDS;

        usize oldIndex = self->_mIndex;
        usize newIndex = oldIndex - amount;

        usize oldCommitted = alignUp(oldIndex, self->_mPageSize);
        usize newCommitted = alignUp(newIndex, self->_mPageSize);

        usize oldPages = oldCommitted / self->_mPageSize;
        usize newPages = newCommitted / self->_mPageSize;

        if(oldPages - newPages > 1) {
            u8* decommitStart = static_cast<u8*>(self->_pData) + newCommitted;
            usize decommitSize = oldCommitted - newCommitted;
            CO_CHECK(decommitMemory(decommitStart, decommitSize));
        }

        self->_mIndex = newIndex;

        return Result::SUCCESS;
    },
    .pfnGet = [](const void* impl, usize index) noexcept -> void* {
        const Arena* self = static_cast<const Arena*>(impl);
        if(self->_pData == nullptr || index > self->_mIndex) return nullptr;
        return static_cast<u8*>(self->_pData) + index;
    },
    .pfnIndex = [](const void* impl) noexcept -> usize {
        const Arena* self = static_cast<const Arena*>(impl);
        return self->_mIndex;
    },
    .pfnCapacity = [](const void* impl) noexcept -> usize {
        const Arena* self = static_cast<const Arena*>(impl);
        return self->_mCapacity;
    }
};

co::Arena::~Arena() {
    if(_pData != nullptr) {
        unmapMemory(_pData, _mCapacity);
        _pData = nullptr;
        _mCapacity = 0;
        _mIndex = 0;
        _mPageSize = 0;
    }
}

co::Arena& co::Arena::operator=(Arena&& other) noexcept {
    if(&other == this) return *this;

    if(_pData != nullptr) {
        unmapMemory(_pData, _mCapacity);
    }

    _pData = other._pData;
    _mCapacity = other._mCapacity;
    _mIndex = other._mIndex;
    _mPageSize = other._mPageSize;

    other._pData = nullptr;
    other._mCapacity = 0;
    other._mIndex = 0;
    other._mPageSize = 0;

    return *this;
}

co::Result co::Arena::create(usize capacity, Arena* outArena) noexcept {
    if(outArena == nullptr || capacity == 0) {
        return Result::INVALID_ARGUMENT;
    }

    usize ps = pageSize();
    if(ps == 0) {
        return Result::OS_ERROR;
    }

    if(capacity > std::numeric_limits<usize>::max() - (ps - 1)) {
        return Result::OUT_OF_MEMORY;
    }

    usize alignedCapacity = alignUp(capacity, ps);

    void* ptr = nullptr;
    CO_CHECK(mapMemory(alignedCapacity, &ptr));

    Arena arena{};
    arena._pData = ptr;
    arena._mCapacity = alignedCapacity;
    arena._mIndex = 0;
    arena._mPageSize = ps;

    *outArena = std::move(arena);
    return Result::SUCCESS;
}


namespace {

thread_local co::Arena _sThreadArena{};

} // namespace

co::LinearAllocator co::Arena::threadLocal() noexcept {
    if(_sThreadArena._mCapacity == 0 && CO_THREAD_LOCAL_ARENA_CAPACITY > 0) {
        CO_ASSERT(Arena::create(CO_THREAD_LOCAL_ARENA_CAPACITY, &_sThreadArena) == Result::SUCCESS);
    }
    return _sThreadArena.asAllocator();
}

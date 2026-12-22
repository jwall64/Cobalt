#include "ThreadPool.hpp"

#include <Cobalt/Core/Result.hpp>
#include <Cobalt/Platform/Thread.hpp>

namespace {

bool _initialized = false;

} //namespace


co::Pool<co::ThreadData> co::gThreadPool = {};
co::Mutex co::gThreadMutex = {};


co::Result co::initializeThreading() {

    if(_initialized) return Result::NO_CHANGE;
    CO_CHECK(Pool<co::ThreadData>::create(CO_MAX_THREADS, &gThreadPool));
    CO_CHECK(Mutex::create(&gThreadMutex));
    _initialized = true;

    return Result::SUCCESS;
}

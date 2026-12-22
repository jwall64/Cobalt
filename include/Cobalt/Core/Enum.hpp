#pragma once

#define CO_TYPED_BITWISE_ENUM(e, es, underlying) \
    enum class e : underlying; \
    typedef underlying es; \
    inline es operator&(e p1, e p2) { return static_cast<es>(p1) & static_cast<es>(p2); } \
    inline es operator&(e p1, es p2) { return static_cast<es>(p1) & p2; } \
    inline es operator&(es p1, e p2) { return p1 & static_cast<es>(p2); } \
    inline es& operator&=(es& p1, e p2) { p1 &= static_cast<es>(p2); return p1; } \
    inline es operator|(e p1, e p2) { return static_cast<es>(p1) | static_cast<es>(p2); } \
    inline es operator|(e p1, es p2) { return static_cast<es>(p1) | p2; } \
    inline es operator|(es p1, e p2) { return p1 | static_cast<es>(p2); } \
    inline es& operator|=(es& p1, e p2) { p1 |= static_cast<es>(p2); return p1; } \
    enum class e : underlying 

#define CO_BITWISE_ENUM(e, es) CO_TYPED_BITWISE_ENUM(e, es, u64)


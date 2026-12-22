#include <gtest/gtest.h>

#include <Cobalt/Core/Types.hpp>

#include <cstddef>
#include <type_traits>

TEST(TypesTest, SignedIntegerAliasesHaveExpectedWidths) {
    static_assert(sizeof(co::i8) == 1);
    static_assert(sizeof(co::i16) == 2);
    static_assert(sizeof(co::i32) == 4);
    static_assert(sizeof(co::i64) == 8);

    EXPECT_TRUE(std::is_signed_v<co::i8>);
    EXPECT_TRUE(std::is_signed_v<co::i16>);
    EXPECT_TRUE(std::is_signed_v<co::i32>);
    EXPECT_TRUE(std::is_signed_v<co::i64>);
}

TEST(TypesTest, UnsignedIntegerAliasesHaveExpectedWidths) {
    static_assert(sizeof(co::u8) == 1);
    static_assert(sizeof(co::u16) == 2);
    static_assert(sizeof(co::u32) == 4);
    static_assert(sizeof(co::u64) == 8);

    EXPECT_TRUE(std::is_unsigned_v<co::u8>);
    EXPECT_TRUE(std::is_unsigned_v<co::u16>);
    EXPECT_TRUE(std::is_unsigned_v<co::u32>);
    EXPECT_TRUE(std::is_unsigned_v<co::u64>);
}

TEST(TypesTest, FloatingPointAliasesMatchBuiltins) {
    static_assert(std::is_same_v<co::f32, float>);
    static_assert(std::is_same_v<co::f64, double>);
    SUCCEED();
}

TEST(TypesTest, SizeAliasesMatchStandardTypes) {
    static_assert(std::is_same_v<co::usize, std::size_t>);
    static_assert(std::is_same_v<co::isize, std::ptrdiff_t>);
    SUCCEED();
}

TEST(TypesTest, GlobalAliasesAreAvailableWhenEnabled) {
#if CO_GLOBAL_TYPES
    static_assert(std::is_same_v<::i8, co::i8>);
    static_assert(std::is_same_v<::i16, co::i16>);
    static_assert(std::is_same_v<::i32, co::i32>);
    static_assert(std::is_same_v<::i64, co::i64>);
    static_assert(std::is_same_v<::u8, co::u8>);
    static_assert(std::is_same_v<::u16, co::u16>);
    static_assert(std::is_same_v<::u32, co::u32>);
    static_assert(std::is_same_v<::u64, co::u64>);
    static_assert(std::is_same_v<::f32, co::f32>);
    static_assert(std::is_same_v<::f64, co::f64>);
    static_assert(std::is_same_v<::usize, co::usize>);
    static_assert(std::is_same_v<::isize, co::isize>);
    SUCCEED();
#else
    GTEST_SKIP() << "CO_GLOBAL_TYPES is disabled";
#endif
}

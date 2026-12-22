#include <gtest/gtest.h>

#include <Cobalt/Core/Enum.hpp>
#include <Cobalt/Core/Types.hpp>

namespace {

CO_BITWISE_ENUM(Permission, Permissions) {
    NONE = 0,
    READ = 1,
    WRITE = 2,
    EXECUTE = 4,
};

} // namespace

TEST(EnumTest, BitwiseOrCombinesFlags) {
    EXPECT_EQ(Permission::READ | Permission::WRITE, 3u);
    EXPECT_EQ(Permission::READ | Permissions(4), 5u);
    EXPECT_EQ(Permissions(1) | Permission::WRITE, 3u);
}

TEST(EnumTest, BitwiseAndTestsFlags) {
    const Permissions flags = Permission::READ | Permission::WRITE;

    EXPECT_EQ(flags & Permission::READ, 1u);
    EXPECT_EQ(Permission::READ & flags, 1u);
    EXPECT_EQ(flags & Permissions(2), 2u);
    EXPECT_EQ(flags & Permission::EXECUTE, 0u);
}

TEST(EnumTest, CompoundAssignmentOperators) {
    Permissions flags = 0;

    flags |= Permission::READ;
    flags |= Permission::WRITE;
    EXPECT_EQ(flags, 3u);

    flags |= Permission::EXECUTE;
    EXPECT_EQ(flags, 7u);

    flags &= Permission::READ;
    EXPECT_EQ(flags, 1u);
}

TEST(EnumTest, EnumeratorsKeepTheirDeclaredValues) {
    static_assert(static_cast<co::u64>(Permission::NONE) == 0);
    static_assert(static_cast<co::u64>(Permission::READ) == 1);
    static_assert(static_cast<co::u64>(Permission::WRITE) == 2);
    static_assert(static_cast<co::u64>(Permission::EXECUTE) == 4);
    SUCCEED();
}

#include <gtest/gtest.h>

#include <Cobalt/Platform/DynamicLibrary.hpp>

#include <cmath>
#include <cstring>
#include <string>
#include <utility>

namespace {

#if defined(CO_PLATFORM_WINDOWS)
constexpr const char* kMathLibName = "ucrtbase.dll";
#else
constexpr const char* kMathLibName = "libm.so.6";
#endif

using MathUnaryFn = double (*)(double);

} // namespace

TEST(DynamicLibraryTest, FileExtensionMatchesPlatform) {
#if defined(CO_PLATFORM_LINUX)
    EXPECT_STREQ(CO_DYNAMIC_LIBRARY_FILE_EXT, ".so");
#elif defined(CO_PLATFORM_WINDOWS)
    EXPECT_STREQ(CO_DYNAMIC_LIBRARY_FILE_EXT, ".dll");
#endif
}

TEST(DynamicLibraryTest, DefaultConstructedLibraryIsSafeAndRejectsFindSymbol) {
    co::DynamicLibrary lib;
    MathUnaryFn fn = nullptr;
    EXPECT_TRUE(lib.findSymbol("cos", &fn).error());
    EXPECT_EQ(fn, nullptr);
}

TEST(DynamicLibraryTest, LoadValidatesArgumentsAndMissingLibrary) {
    co::DynamicLibrary lib;

    EXPECT_EQ(co::DynamicLibrary::load("", &lib), co::Result::INVALID_ARGUMENT);
    EXPECT_EQ(co::DynamicLibrary::load(kMathLibName, nullptr), co::Result::INVALID_ARGUMENT);
    const std::string missingLib = std::string("libdefinitely_does_not_exist_cobalt") + CO_DYNAMIC_LIBRARY_FILE_EXT;
    EXPECT_TRUE(co::DynamicLibrary::load(missingLib.c_str(), &lib).error());
}

TEST(DynamicLibraryTest, LoadAndFindSymbolWithNullTerminatedAndSlicedStrings) {
    co::DynamicLibrary lib;
    ASSERT_EQ(co::DynamicLibrary::load(kMathLibName, &lib), co::Result::SUCCESS);

    MathUnaryFn cosFn = nullptr;
    ASSERT_EQ(lib.findSymbol("cos", &cosFn), co::Result::SUCCESS);
    ASSERT_NE(cosFn, nullptr);
    EXPECT_NEAR(cosFn(0.0), 1.0, 1e-12);

    // Non-null-terminated symbol name slice.
    const char symBuf[] = "sinXXX";
    co::StringView symView(symBuf, 3, false);
    MathUnaryFn sinFn = nullptr;
    ASSERT_EQ(lib.findSymbol(symView, &sinFn), co::Result::SUCCESS);
    ASSERT_NE(sinFn, nullptr);
    EXPECT_NEAR(sinFn(0.0), 0.0, 1e-12);

    // Non-null-terminated library path slice.
    const std::string pathBuf = std::string(kMathLibName) + "XXX";
    co::StringView pathView(pathBuf.data(), std::strlen(kMathLibName), false);
    co::DynamicLibrary lib2;
    ASSERT_EQ(co::DynamicLibrary::load(pathView, &lib2), co::Result::SUCCESS);
    MathUnaryFn sqrtFn = nullptr;
    ASSERT_EQ(lib2.findSymbol("sqrt", &sqrtFn), co::Result::SUCCESS);
    ASSERT_NE(sqrtFn, nullptr);
    EXPECT_NEAR(sqrtFn(9.0), 3.0, 1e-12);
}

TEST(DynamicLibraryTest, FindSymbolReturnsErrorForMissingSymbol) {
    co::DynamicLibrary lib;
    ASSERT_EQ(co::DynamicLibrary::load(kMathLibName, &lib), co::Result::SUCCESS);

    MathUnaryFn fn = reinterpret_cast<MathUnaryFn>(0x1234);
    EXPECT_TRUE(lib.findSymbol("cobalt_nonexistent_symbol_xyz", &fn).error());
    EXPECT_EQ(fn, reinterpret_cast<MathUnaryFn>(0x1234));
}

TEST(DynamicLibraryTest, MoveConstructionAndAssignmentTransferOwnership) {
    co::DynamicLibrary first;
    ASSERT_EQ(co::DynamicLibrary::load(kMathLibName, &first), co::Result::SUCCESS);

    co::DynamicLibrary moved(std::move(first));
    MathUnaryFn fn = nullptr;
    EXPECT_TRUE(first.findSymbol("cos", &fn).error());
    ASSERT_EQ(moved.findSymbol("cos", &fn), co::Result::SUCCESS);
    ASSERT_NE(fn, nullptr);
    EXPECT_NEAR(fn(0.0), 1.0, 1e-12);

    co::DynamicLibrary second;
    ASSERT_EQ(co::DynamicLibrary::load(kMathLibName, &second), co::Result::SUCCESS);
    second = std::move(moved);
    EXPECT_TRUE(moved.findSymbol("cos", &fn).error());
    ASSERT_EQ(second.findSymbol("cos", &fn), co::Result::SUCCESS);
    ASSERT_NE(fn, nullptr);
    EXPECT_NEAR(fn(0.0), 1.0, 1e-12);
}

#include <gtest/gtest.h>

#include <Cobalt/Utility/FunctionRef.hpp>

#include <memory>
#include <type_traits>

namespace {

int add(int a, int b) {
    return a + b;
}

int returnValue = 0;
void setReturnValue(int v) {
    returnValue = v;
}

struct Multiplier {
    int factor;
    int operator()(int x) const {
        return x * factor;
    }
};

struct Counter {
    int count = 0;
    int operator()() {
        return ++count;
    }
};

} // namespace

TEST(FunctionRefTest, TypeTraitsMatchNonOwningRefSemantics) {
    static_assert(!std::is_default_constructible_v<co::FunctionRef<void()>>);
    static_assert(std::is_copy_constructible_v<co::FunctionRef<int(int, int)>>);
    static_assert(std::is_copy_assignable_v<co::FunctionRef<int(int, int)>>);
    SUCCEED();
}

TEST(FunctionRefTest, InvokesFunctionPointersAndFreeFunctions) {
    int (*fnPtr)(int, int) = &add;
    co::FunctionRef<int(int, int)> fromPtrVar(fnPtr);
    EXPECT_EQ(fromPtrVar(3, 4), 7);

    co::FunctionRef<int(int, int)> fromAddr(&add);
    EXPECT_EQ(fromAddr(10, 20), 30);

    co::FunctionRef<int(int, int)> fromFuncName(add);
    EXPECT_EQ(fromFuncName(-5, 8), 3);

    int (*const constFnPtr)(int, int) = &add;
    co::FunctionRef<int(int, int)> fromConstPtr(constFnPtr);
    EXPECT_EQ(fromConstPtr(6, 7), 13);

    returnValue = 0;
    co::FunctionRef<void(int)> voidRef(&setReturnValue);
    voidRef(42);
    EXPECT_EQ(returnValue, 42);
}

TEST(FunctionRefTest, InvokesStatelessStatefulAndMutableLambdas) {
    auto stateless = [](int x) { return x * 2; };
    co::FunctionRef<int(int)> refStateless(stateless);
    EXPECT_EQ(refStateless(5), 10);

    int bias = 100;
    auto stateful = [&bias](int x) { return x + bias; };
    co::FunctionRef<int(int)> refStateful(stateful);
    EXPECT_EQ(refStateful(7), 107);
    bias = 200;
    EXPECT_EQ(refStateful(7), 207);

    auto mutableLambda = [total = 0](int delta) mutable {
        total += delta;
        return total;
    };
    co::FunctionRef<int(int)> refMutable(mutableLambda);
    EXPECT_EQ(refMutable(3), 3);
    EXPECT_EQ(refMutable(4), 7);
    EXPECT_EQ(mutableLambda(0), 7);
}

TEST(FunctionRefTest, InvokesTemporaryLambdaInCallExpression) {
    auto invoke = [](co::FunctionRef<int(int)> fn, int x) {
        return fn(x);
    };

    int result = invoke([](int v) { return v * v; }, 6);
    EXPECT_EQ(result, 36);
}

TEST(FunctionRefTest, InvokesConstAndMutableFunctors) {
    const Multiplier mul{ 4 };
    co::FunctionRef<int(int)> mulRef(mul);
    EXPECT_EQ(mulRef(9), 36);

    Counter counter{};
    co::FunctionRef<int()> counterRef(counter);
    EXPECT_EQ(counterRef(), 1);
    EXPECT_EQ(counterRef(), 2);
    EXPECT_EQ(counter.count, 2);
}

TEST(FunctionRefTest, CopyConstructionAndAssignmentRetarget) {
    auto first = [](int x) { return x + 1; };
    auto second = [](int x) { return x * 10; };

    co::FunctionRef<int(int)> ref1(first);
    co::FunctionRef<int(int)> ref2(ref1);
    EXPECT_EQ(ref2(5), 6);

    ref2 = co::FunctionRef<int(int)>(second);
    EXPECT_EQ(ref1(5), 6);
    EXPECT_EQ(ref2(5), 50);
}

TEST(FunctionRefTest, SupportsReferenceAndMoveOnlyArgumentsAndVoidDiscard) {
    auto increment = [](int& x) -> int& {
        ++x;
        return x;
    };
    co::FunctionRef<int&(int&)> refInc(increment);
    int value = 10;
    int& returned = refInc(value);
    EXPECT_EQ(&returned, &value);
    EXPECT_EQ(value, 11);

    auto consume = [](std::unique_ptr<int> p) {
        return *p;
    };
    co::FunctionRef<int(std::unique_ptr<int>)> refConsume(consume);
    EXPECT_EQ(refConsume(std::make_unique<int>(77)), 77);

    co::FunctionRef<void(int, int)> discardRef(&add);
    discardRef(1, 2);
}

TEST(FunctionRefTest, InvokesMemberFunctionPointer) {
    struct Box {
        int value;
        int addTo(int delta) const { return value + delta; }
    };

    Box box{ 15 };
    co::FunctionRef<int(const Box&, int)> ref(&Box::addTo);
    EXPECT_EQ(ref(box, 27), 42);
}

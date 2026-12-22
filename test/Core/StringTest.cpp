#include <gtest/gtest.h>

#include <Cobalt/Core/String.hpp>

#include <string>

TEST(StringTest, ConstructorsAndBasicProperties) {
    const co::StringView empty;
    EXPECT_TRUE(empty.empty());
    EXPECT_EQ(empty.length(), 0u);
    EXPECT_EQ(empty.data(), nullptr);
    EXPECT_FALSE(empty.nullTerminated());

    const char* literal = "hello";
    const co::StringView fromLiteral(literal);
    EXPECT_EQ(fromLiteral.length(), 5u);
    EXPECT_EQ(fromLiteral.data(), literal);
    EXPECT_TRUE(fromLiteral.nullTerminated());
    EXPECT_EQ(fromLiteral[0], 'h');
    EXPECT_EQ(fromLiteral[4], 'o');

    const co::StringView explicitView("hello world", 5);
    EXPECT_EQ(explicitView, "hello");
    EXPECT_FALSE(explicitView.nullTerminated());

    const co::StringView explicitNullTerminated("hello world", 5, true);
    EXPECT_EQ(explicitNullTerminated, "hello");
    EXPECT_TRUE(explicitNullTerminated.nullTerminated());
}

TEST(StringTest, AssignmentFromCString) {
    co::StringView view;
    view = "hello";

    EXPECT_EQ(view, "hello");
    EXPECT_EQ(view.length(), 5u);
    EXPECT_TRUE(view.nullTerminated());
}

TEST(StringTest, EqualityAndInequality) {
    const co::StringView a("hello");
    const co::StringView b("hello");
    const co::StringView c("world");

    EXPECT_TRUE(a == b);
    EXPECT_TRUE(a == "hello");
    EXPECT_TRUE(a != c);
    EXPECT_TRUE(a != "world");
    EXPECT_FALSE(a == co::StringView("hell"));
}

TEST(StringTest, HashIsStableAndDependsOnContent) {
    EXPECT_EQ(co::StringView("abc").hash(), co::StringView("abc").hash());
    EXPECT_NE(co::StringView("abc").hash(), co::StringView("abd").hash());
    EXPECT_EQ(co::StringView().hash(), 5381u);
}

TEST(StringTest, StartsWithAndEndsWith) {
    const co::StringView view("hello world");

    EXPECT_TRUE(view.startsWith("hello"));
    EXPECT_TRUE(view.startsWith(""));
    EXPECT_FALSE(view.startsWith("world"));
    EXPECT_FALSE(view.startsWith("hello world!"));

    EXPECT_TRUE(view.endsWith("world"));
    EXPECT_TRUE(view.endsWith(""));
    EXPECT_FALSE(view.endsWith("hello"));
    EXPECT_FALSE(view.endsWith("my hello world"));
}

TEST(StringTest, SliceHeadAndTail) {
    const co::StringView view("hello world");

    const auto word = view.slice(6, 5);
    EXPECT_EQ(word, "world");
    EXPECT_TRUE(word.nullTerminated());

    const auto prefix = view.slice(0, 5);
    EXPECT_EQ(prefix, "hello");
    EXPECT_FALSE(prefix.nullTerminated());

    const auto whole = view.slice(0);
    EXPECT_EQ(whole, "hello world");
    EXPECT_TRUE(whole.nullTerminated());

    EXPECT_EQ(view.head(5), "hello");
    EXPECT_FALSE(view.head(5).nullTerminated());
    EXPECT_EQ(view.head(100), "hello world");

    EXPECT_EQ(view.tail(5), "world");
    EXPECT_TRUE(view.tail(5).nullTerminated());
    EXPECT_EQ(view.tail(100), "hello world");
}

TEST(StringTest, LstripRemovesLeadingMatchingCharacters) {
    EXPECT_EQ(co::StringView("   hello").lstrip(), "hello");
    EXPECT_EQ(co::StringView("xxhellox").lstrip('x'), "hellox");
}

TEST(StringTest, LstripRespectsMinimumLength) {
    EXPECT_EQ(co::StringView("   hi").lstrip(' ', 3), " hi");
}

TEST(StringTest, RstripRemovesTrailingMatchingCharacters) {
    EXPECT_EQ(co::StringView("hello   ").rstrip(), "hello");
    EXPECT_EQ(co::StringView("xhelloxx").rstrip('x'), "xhello");
    EXPECT_EQ(co::StringView("hello   ").rstrip(' ', 6), "hello ");
}

TEST(StringTest, FindFirstReturnsFirstMatchOrNotFound) {
    const co::StringView view("hello world");
    co::usize index = 99;

    EXPECT_EQ(view.findFirst('o', &index), co::Result::SUCCESS);
    EXPECT_EQ(index, 4u);

    EXPECT_EQ(view.findFirst('o', &index, 5), co::Result::SUCCESS);
    EXPECT_EQ(index, 7u);

    EXPECT_EQ(view.findFirst('z', &index), co::Result::NOT_FOUND);
}

TEST(StringTest, FindLastReturnsLastMatch) {
    const co::StringView view("hello world");
    co::usize index = 99;

    EXPECT_EQ(view.findLast('l', &index), co::Result::SUCCESS);
    EXPECT_EQ(index, 9u);
    EXPECT_EQ(view.findLast('o', &index), co::Result::SUCCESS);
    EXPECT_EQ(index, 7u);
    EXPECT_EQ(view.findLast('z', &index), co::Result::NOT_FOUND);
}

TEST(StringTest, FindLastExaminesTheFirstCharacter) {
    co::usize index = 99;

    EXPECT_EQ(co::StringView("abc").findLast('a', &index), co::Result::SUCCESS);
    EXPECT_EQ(index, 0u);
}

TEST(StringTest, DistanceComputesLevenshteinDistance) {
    EXPECT_EQ(co::StringView("kitten").distance("sitting"), 3u);
    EXPECT_EQ(co::StringView("abc").distance("abc"), 0u);
    EXPECT_EQ(co::StringView("abc").distance(""), 3u);
    EXPECT_EQ(co::StringView("").distance("abc"), 3u);
}

TEST(StringTest, StringReaderReadsPartialChunksAndSignalsEof) {
    co::StringReader reader("hello");
    char buffer[3]{};
    co::usize count = 99;

    EXPECT_EQ(reader.read(buffer, 3, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 3u);
    EXPECT_EQ(std::string(buffer, 3), "hel");

    EXPECT_EQ(reader.read(buffer, 3, &count), co::Result::SUCCESS);
    EXPECT_EQ(count, 2u);
    EXPECT_EQ(std::string(buffer, 2), "lo");

    EXPECT_EQ(reader.read(buffer, 3, &count), co::Result::END_OF_STREAM);
    EXPECT_EQ(count, 0u);
}

TEST(StringTest, StringReaderWorksThroughReaderInterface) {
    co::StringReader source("hello");
    co::Reader reader = source;
    char buffer[5]{};

    EXPECT_EQ(reader.readAll(buffer, 5), co::Result::SUCCESS);
    EXPECT_EQ(std::string(buffer, 5), "hello");
}

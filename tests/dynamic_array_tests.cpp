#include "dynamic_array.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

TEST(DynamicArray, StartsEmpty) {
    DynamicArray<int> numbers;

    const auto size = numbers.size();

    EXPECT_EQ(size, 0u);
    EXPECT_TRUE(numbers.empty());
    EXPECT_EQ(numbers.begin(), numbers.end());
}

TEST(DynamicArray, CreatesRequestedNumberOfElements) {
    constexpr std::size_t count = 3;

    DynamicArray<int> numbers(count);

    ASSERT_EQ(numbers.size(), count);
    EXPECT_EQ(numbers[0], 0);
    EXPECT_EQ(numbers[2], 0);
}

TEST(DynamicArray, PushBackAppendsOneElement) {
    DynamicArray<int> numbers;

    numbers.push_back(10);

    ASSERT_EQ(numbers.size(), 1u);
    EXPECT_EQ(numbers.back(), 10);
}

TEST(DynamicArray, GrowthPreservesElementsAndOrder) {
    DynamicArray<std::string> words;
    words.push_back("один");
    words.push_back("два");

    words.push_back(words[0]);

    ASSERT_EQ(words.size(), 3u);
    EXPECT_EQ(words[0], "один");
    EXPECT_EQ(words[1], "два");
    EXPECT_EQ(words[2], "один");
}

struct CountedSlot {
    inline static int created = 0;

    CountedSlot() { ++created; }
};

TEST(DynamicArray, DoublesStorageWhenFull) {
    DynamicArray<CountedSlot> slots(3);
    CountedSlot extra;
    const int before = CountedSlot::created;

    slots.push_back(extra);

    EXPECT_EQ(slots.size(), 4u);
    EXPECT_EQ(CountedSlot::created - before, 6);
}

TEST(DynamicArray, IndexChangesOnlySelectedElement) {
    DynamicArray<int> numbers(3);

    numbers[1] = 7;

    EXPECT_EQ(numbers[0], 0);
    EXPECT_EQ(numbers[1], 7);
    EXPECT_EQ(numbers[2], 0);
}

TEST(DynamicArray, PopBackReleasesOnlyLastElement) {
    DynamicArray<std::shared_ptr<int>> numbers;
    numbers.push_back(std::make_shared<int>(1));
    numbers.push_back(std::make_shared<int>(2));
    std::weak_ptr<int> first = numbers[0];
    std::weak_ptr<int> last = numbers[1];

    numbers.pop_back();

    ASSERT_EQ(numbers.size(), 1u);
    EXPECT_EQ(numbers.back(), first.lock());
    EXPECT_FALSE(first.expired());
    EXPECT_TRUE(last.expired());
}

TEST(DynamicArray, BackOnEmptyThrows) {
    DynamicArray<int> numbers;

    EXPECT_THROW(numbers.back(), std::out_of_range);

    EXPECT_TRUE(numbers.empty());
}

TEST(DynamicArray, PopBackOnEmptyThrows) {
    DynamicArray<int> numbers;

    EXPECT_THROW(numbers.pop_back(), std::out_of_range);

    EXPECT_TRUE(numbers.empty());
}

TEST(DynamicArray, CopyConstructorCreatesIndependentArray) {
    DynamicArray<int> source(1);
    source[0] = 7;

    DynamicArray<int> copy = source;
    source[0] = 10;

    ASSERT_EQ(copy.size(), 1u);
    EXPECT_EQ(copy[0], 7);
}

TEST(DynamicArray, CopyAssignmentReplacesOldContents) {
    DynamicArray<int> source(1);
    source[0] = 7;
    DynamicArray<int> target(3);

    target = source;
    source[0] = 10;

    ASSERT_EQ(target.size(), 1u);
    EXPECT_EQ(target[0], 7);
}

TEST(DynamicArray, MoveConstructorTransfersStorage) {
    DynamicArray<int> source(1);
    source[0] = 7;
    const auto* original = source.begin();

    DynamicArray<int> target = std::move(source);

    EXPECT_TRUE(source.empty());
    EXPECT_EQ(target.begin(), original);
    ASSERT_EQ(target.size(), 1u);
    EXPECT_EQ(target[0], 7);
}

TEST(DynamicArray, MovedFromArrayCanBeReused) {
    DynamicArray<int> source(1);
    source[0] = 7;
    DynamicArray<int> target = std::move(source);

    source.push_back(5);

    ASSERT_EQ(source.size(), 1u);
    EXPECT_EQ(source.back(), 5);
    EXPECT_EQ(target.back(), 7);
}

TEST(DynamicArray, ClearReleasesElements) {
    DynamicArray<std::shared_ptr<int>> numbers;
    numbers.push_back(std::make_shared<int>(1));
    std::weak_ptr<int> element = numbers[0];

    numbers.clear();

    EXPECT_TRUE(numbers.empty());
    EXPECT_EQ(numbers.size(), 0u);
    EXPECT_TRUE(element.expired());
}

TEST(DynamicArray, ClearedArrayCanBeReused) {
    DynamicArray<std::string> words;
    words.push_back("один");
    words.clear();

    words.push_back("снова");

    ASSERT_EQ(words.size(), 1u);
    EXPECT_EQ(words[0], "снова");
}

TEST(DynamicArray, DestructorReleasesElements) {
    auto value = std::make_shared<int>(42);
    std::weak_ptr<int> element = value;

    {
        DynamicArray<std::shared_ptr<int>> numbers;
        numbers.push_back(std::move(value));
    }

    EXPECT_TRUE(element.expired());
}

TEST(DynamicArray, MoveOnlyElementsCannotBeCopied) {
    using Owners = DynamicArray<std::unique_ptr<int>>;

    constexpr bool canCopy = std::copy_constructible<Owners>;
    constexpr bool canAssignCopy = std::is_copy_assignable_v<Owners>;

    EXPECT_FALSE(canCopy);
    EXPECT_FALSE(canAssignCopy);
    EXPECT_TRUE(std::movable<Owners>);
}

TEST(DynamicArray, GrowthPreservesMoveOnlyElements) {
    DynamicArray<std::unique_ptr<int>> numbers;
    numbers.push_back(std::make_unique<int>(7));

    numbers.push_back(std::make_unique<int>(9));

    ASSERT_EQ(numbers.size(), 2u);
    ASSERT_NE(numbers[0], nullptr);
    ASSERT_NE(numbers[1], nullptr);
    EXPECT_EQ(*numbers[0], 7);
    EXPECT_EQ(*numbers[1], 9);
}

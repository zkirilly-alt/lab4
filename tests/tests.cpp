#include "binary_search_tree.hpp"
#include "dynamic_array.hpp"
#include "value_types.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <random>
#include <set>

TEST(DynamicArray, GrowthAndClear) {
    DynamicArray<std::string> words;
    EXPECT_TRUE(words.empty());
    EXPECT_THROW(words.back(), std::out_of_range);
    EXPECT_THROW(words.pop_back(), std::out_of_range);

    words.push_back("один");
    words.push_back(words[0]);
    words.push_back("три");
    ASSERT_EQ(words.size(), 3u);
    EXPECT_EQ(words[0], "один");
    EXPECT_EQ(words[1], "один");
    EXPECT_EQ(words.back(), "три");
    words.pop_back();
    EXPECT_EQ(words.back(), "один");
    words.clear();
    EXPECT_TRUE(words.empty());
    words.push_back("снова");
    EXPECT_EQ(words[0], "снова");
}

TEST(DynamicArray, CopyAndMove) {
    DynamicArray<int> numbers(3);
    ASSERT_EQ(numbers.size(), 3u);
    EXPECT_EQ(numbers[0], 0);
    numbers[1] = 7;
    DynamicArray<int> copy = numbers;
    copy[1] = 10;
    EXPECT_EQ(numbers[1], 7);

    DynamicArray<int> assigned;
    assigned = copy;
    copy[1] = 20;
    EXPECT_EQ(assigned[1], 10);
    DynamicArray<int> moved = std::move(assigned);
    EXPECT_TRUE(assigned.empty());
    EXPECT_EQ(moved[1], 10);
    assigned.push_back(5);
    EXPECT_EQ(assigned.back(), 5);
}

TEST(BinarySearchTree, BasicOperations) {
    BinarySearchTree<int> tree;
    EXPECT_FALSE(tree.contains(8));
    EXPECT_FALSE(tree.remove(8));
    for (int value : {8, 4, 12, 2, 6, 10, 14, 11}) {
        ASSERT_TRUE(tree.insert(value));
    }
    EXPECT_FALSE(tree.insert(8));
    EXPECT_TRUE(tree.contains(10));
    EXPECT_FALSE(tree.contains(16));

    ASSERT_TRUE(tree.remove(8));
    EXPECT_EQ(tree.atPath(""), 10);
    EXPECT_EQ(tree.atPath("RL"), 11);

    EXPECT_TRUE(tree.remove(2));
    EXPECT_TRUE(tree.remove(4));
    EXPECT_EQ(tree.atPath("L"), 6);
    EXPECT_TRUE(tree.remove(10));
    EXPECT_TRUE(tree.remove(11));
    EXPECT_EQ(tree.atPath(""), 12);
    EXPECT_TRUE(tree.remove(6));
    EXPECT_TRUE(tree.remove(14));
    EXPECT_TRUE(tree.remove(12));
    EXPECT_TRUE(tree.toString().empty());
}

TEST(BinarySearchTree, BalanceAndThreads) {
    BinarySearchTree<int> tree;
    tree.balance();
    tree.threadInOrder();
    EXPECT_TRUE(tree.threadedValues().empty());

    for (int i = 1; i <= 7; ++i) {
        tree.insert(i);
    }
    EXPECT_EQ(tree.atPath("RRRRRR"), 7);
    tree.balance();
    EXPECT_EQ(tree.atPath(""), 4);
    EXPECT_EQ(tree.atPath("ЛЛ"), 1);
    EXPECT_EQ(tree.atPath("ПП"), 7);

    tree.threadInOrder();
    const std::array<int, 7> before{1, 2, 3, 4, 5, 6, 7};
    auto values = tree.threadedValues();
    EXPECT_TRUE(std::equal(values.begin(), values.end(), before.begin(), before.end()));
    EXPECT_THROW(tree.atPath("LLLL"), std::out_of_range);
    EXPECT_THROW(tree.atPath("X"), std::invalid_argument);

    ASSERT_TRUE(tree.remove(4));
    EXPECT_THROW(tree.threadedValues(), std::logic_error);
    tree.threadInOrder();
    auto moved = std::move(tree);
    const std::array<int, 6> after{1, 2, 3, 5, 6, 7};
    values = moved.threadedValues();
    EXPECT_TRUE(std::equal(values.begin(), values.end(), after.begin(), after.end()));
    EXPECT_TRUE(tree.toString().empty());
}

TEST(BinarySearchTree, MapWhereReduce) {
    using Tree = BinarySearchTree<int>;
    const auto tree = Tree::fromString("{4}({2}()[])[{6}()[]]");
    const auto mapped = tree.map([](int value) { return std::to_string(value / 4); });
    EXPECT_TRUE(mapped.contains("0"));
    EXPECT_TRUE(mapped.contains("1"));
    EXPECT_EQ(mapped.reduce(0, [](int count, const std::string&) { return count + 1; }), 2);

    const auto filtered = tree.where([](int value) { return value > 2; });
    EXPECT_TRUE(filtered.contains(4));
    EXPECT_TRUE(filtered.contains(6));
    EXPECT_FALSE(filtered.contains(2));
    EXPECT_TRUE(tree.contains(2));

    const auto add = [](int total, int value) { return total + value; };
    EXPECT_EQ(tree.reduce(10, add), 22);
    EXPECT_EQ(Tree{}.reduce(10, add), 10);

    int (*emptyFunction)(int) = nullptr;
    EXPECT_THROW(tree.map(emptyFunction), std::invalid_argument);
    const auto descending = tree.map([](int value) { return value; }, std::greater<int>{});
    EXPECT_EQ(descending.atPath("L"), 6);
}

TEST(BinarySearchTree, SubtreesAndMerge) {
    using Tree = BinarySearchTree<int>;
    const auto tree = Tree::fromString("{8}({4}({2}()[])[{6}()[]])[{12}()[]]");
    auto extracted = tree.subtree(4);
    EXPECT_TRUE(tree.containsSubtree(extracted));
    EXPECT_TRUE(tree.containsSubtree(Tree{}));
    EXPECT_EQ(tree.atPath(4, "П"), 6);

    ASSERT_TRUE(extracted.remove(2));
    EXPECT_FALSE(tree.containsSubtree(extracted));
    EXPECT_TRUE(tree.contains(2));
    EXPECT_FALSE(tree.containsSubtree(Tree::fromString("{10}()[]")));
    EXPECT_THROW(tree.subtree(1), std::out_of_range);

    const auto merged = tree.merge(Tree::fromString("{10}({8}()[])[]"));
    EXPECT_TRUE(merged.contains(10));
    EXPECT_TRUE(merged.contains(12));
    EXPECT_FALSE(tree.contains(10));
    EXPECT_EQ(merged.reduce(0, [](int count, int) { return count + 1; }), 6);
}

TEST(BinarySearchTree, Formats) {
    using Tree = BinarySearchTree<int>;
    const auto tree = Tree::fromString("{2}({1}()[])[{3}()[]]");
    const std::array<std::pair<std::string, std::string>, 6> cases{{
        {u8"{К}(Л)[П]", "{2}({1}()[])[{3}()[]]"},
        {u8"{К}[П](Л)", "{2}[{3}[]()]({1}[]())"},
        {u8"(Л){К}[П]", "((){1}[]){2}[(){3}[]]"},
        {u8"(Л)[П]{К}", "(()[]{1})[()[]{3}]{2}"},
        {u8"[П](Л){К}", "[[](){3}]([](){1}){2}"},
        {u8"[П]{К}(Л)", "[[]{3}()]{2}([]{1}())"}
    }};
    for (const auto& [format, expected] : cases) {
        EXPECT_EQ(tree.toString(format), expected) << format;
        EXPECT_EQ(Tree::fromString(expected, format).toString(), tree.toString()) << format;
    }

    const std::string mixed = u8"{Л]{К}[П}";
    EXPECT_EQ(Tree::fromString(tree.toString(mixed), mixed).toString(), tree.toString());
}

TEST(BinarySearchTree, InvalidInputAndTypes) {
    using Tree = BinarySearchTree<int>;
    EXPECT_TRUE(Tree::fromString("  ").toString().empty());
    EXPECT_THROW(Tree::fromString("{2}()[]x"), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}()["), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}({3}()[])[]"), std::invalid_argument);
    EXPECT_THROW(Tree::fromString("{2}({2}()[])[]"), std::invalid_argument);
    EXPECT_THROW(Tree{}.toString("{K}(L)[L]"), std::invalid_argument);
    EXPECT_THROW(Tree{}.toString("{L]K"), std::invalid_argument);

    BinarySearchTree<std::string> strings;
    strings.insert("A \"quoted\" [text]");
    strings.insert("");
    const auto loaded = BinarySearchTree<std::string>::fromString(strings.toString());
    EXPECT_TRUE(loaded.contains(""));
    EXPECT_TRUE(loaded.contains("A \"quoted\" [text]"));

    BinarySearchTree<double> real;
    const double key = 0.12345678901234567;
    real.insert(key);
    EXPECT_TRUE(BinarySearchTree<double>::fromString(real.toString()).contains(key));
    EXPECT_THROW(real.insert(std::numeric_limits<double>::quiet_NaN()), std::invalid_argument);

    using ComplexTree = BinarySearchTree<std::complex<double>, ComplexLess>;
    const auto complex = ComplexTree::fromString("{(2,1)}({(2,-1)}()[])[]");
    EXPECT_EQ(complex.atPath("L"), std::complex<double>(2, -1));

    const auto student = BinarySearchTree<Student>::fromString("{7 \"Иванов Иван\" \"2005-09-10\"}()[]");
    EXPECT_EQ(student.atPath("").fullName, "Иванов Иван");
    const auto teacher = BinarySearchTree<Teacher>::fromString("{5 \"Петров Петр\" \"1980-03-21\"}()[]");
    EXPECT_EQ(teacher.atPath("").id, 5);
    const auto function = BinarySearchTree<NamedFunction>::fromString("{\"twice\"}()[]");
    ASSERT_NE(function.atPath("").call, nullptr);
    EXPECT_EQ(function.atPath("").call(8), 16);
}

TEST(BinarySearchTree, DeepTree) {
    std::string text;
    constexpr int size = 20000;
    for (int value = 0; value < size; ++value) {
        text += "{" + std::to_string(value) + "}()[";
    }
    text.append(size, ']');
    auto tree = BinarySearchTree<int>::fromString(text);

    EXPECT_TRUE(tree.toString() == text);
    EXPECT_TRUE(tree.contains(size - 1));
    EXPECT_TRUE(tree.subtree(1).contains(size - 1));

    tree.balance();
    EXPECT_EQ(tree.atPath(""), size / 2);
    EXPECT_TRUE(tree.contains(size - 1));
}

TEST(BinarySearchTree, MatchesStdSet) {
    BinarySearchTree<int> tree;
    std::set<int> reference;
    std::mt19937 random(17);
    std::uniform_int_distribution<int> valueDistribution(-300, 300);
    std::uniform_int_distribution<int> actionDistribution(0, 2);
    for (int i = 0; i < 5000; ++i) {
        const int value = valueDistribution(random);
        const int action = actionDistribution(random);
        if (action == 0) {
            ASSERT_EQ(tree.insert(value), reference.insert(value).second) << value;
        } else if (action == 1) {
            ASSERT_EQ(tree.remove(value), reference.erase(value) != 0) << value;
        } else {
            ASSERT_EQ(tree.contains(value), reference.count(value) != 0) << value;
        }
    }

    tree.threadInOrder();
    const auto values = tree.threadedValues();
    EXPECT_TRUE(std::equal(values.begin(), values.end(), reference.begin(), reference.end()));
}

TEST(BinarySearchTree, DrawingBranches) {
    BinarySearchTree<int> tree;
    for (int key : {1, 22, 12, 4, 33, 634, 43}) {
        tree.insert(key);
    }

    bool clipped = false;
    auto branches = tree.branches(7, clipped);
    ASSERT_EQ(branches.size(), 7u);
    EXPECT_FALSE(clipped);
    EXPECT_EQ(*branches[0].key, 1);
    EXPECT_EQ(branches[0].left, -1);
    EXPECT_EQ(branches[0].right, 3);
    EXPECT_EQ(*branches[3].key, 22);
    EXPECT_EQ(branches[3].left, 2);
    EXPECT_EQ(branches[3].right, 4);
    EXPECT_EQ(*branches[5].key, 43);
    EXPECT_EQ(branches[5].depth, 4);

    branches = tree.branches(2, clipped);
    ASSERT_EQ(branches.size(), 2u);
    EXPECT_TRUE(clipped);
    EXPECT_EQ(branches[1].left, -1);
    EXPECT_EQ(branches[1].right, -1);
}

#include "binary_search_tree.hpp"
#include "value_types.hpp"

#include <gtest/gtest.h>

#include <limits>

template<class T>
concept DefaultTreeKey = requires { typename BinarySearchTree<T>; };

TEST(KeyTypes, RequiresComparableKeys) {
    struct NoOrder {};

    constexpr bool acceptsInt = DefaultTreeKey<int>;
    constexpr bool acceptsUnordered = DefaultTreeKey<NoOrder>;

    EXPECT_TRUE(acceptsInt);
    EXPECT_FALSE(acceptsUnordered);
    EXPECT_FALSE((KeyOrder<void (*)(int, int), int>));
    EXPECT_TRUE((KeyOrder<ComplexLess, std::complex<double>>));
}

TEST(KeyTypes, OrdersSignedIntegers) {
    BinarySearchTree<int> tree;
    tree.insert(0);

    tree.insert(-1);
    tree.insert(1);

    EXPECT_EQ(tree.atPath("L"), -1);
    EXPECT_EQ(tree.atPath("R"), 1);
}

TEST(KeyTypes, RealNumberKeepsPrecision) {
    BinarySearchTree<double> tree;
    const double key = 0.12345678901234567;
    tree.insert(key);

    const auto loaded = BinarySearchTree<double>::fromString(tree.toString());

    EXPECT_EQ(loaded.atPath(""), key);
}

TEST(KeyTypes, RejectsNonFiniteComponents) {
    BinarySearchTree<double> real;
    BinarySearchTree<std::complex<double>, ComplexLess> complex;
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();

    for (double value : {inf, -inf, nan}) {
        EXPECT_THROW(real.insert(value), std::invalid_argument);
        EXPECT_THROW(complex.insert({value, 1}), std::invalid_argument);
        EXPECT_THROW(complex.insert({1, value}), std::invalid_argument);
    }

    EXPECT_TRUE(real.toString().empty());
    EXPECT_TRUE(complex.toString().empty());
}

TEST(KeyTypes, OrdersComplexByRealThenImaginaryPart) {
    using Tree = BinarySearchTree<std::complex<double>, ComplexLess>;
    auto tree = Tree::fromString("{(2,1)}()[]");

    tree.insert({2, -1});
    tree.insert({3, -9});

    EXPECT_EQ(tree.atPath("L"), std::complex<double>(2, -1));
    EXPECT_EQ(tree.atPath("R"), std::complex<double>(3, -9));
}

TEST(KeyTypes, StringsKeepQuotesAndEmptyKeys) {
    BinarySearchTree<std::string> strings;
    strings.insert("A \"quoted\" [text]");
    strings.insert("");

    const auto loaded = BinarySearchTree<std::string>::fromString(strings.toString());

    EXPECT_EQ(loaded.atPath(""), "A \"quoted\" [text]");
    EXPECT_EQ(loaded.atPath("L"), "");
}

TEST(KeyTypes, PeopleAreIdentifiedById) {
    auto students = BinarySearchTree<Student>::fromString("{7 \"Иванов Иван\" \"2005-09-10\"}()[]");
    auto teachers = BinarySearchTree<Teacher>::fromString("{5 \"Петров Петр\" \"1980-03-21\"}()[]");

    const bool duplicate = students.insert({7, "Другой", "2005-01-01"});
    teachers.insert({2, "Сидоров", "1981-01-01"});

    EXPECT_FALSE(duplicate);
    EXPECT_EQ(students.atPath("").fullName, "Иванов Иван");
    EXPECT_EQ(teachers.atPath("").id, 5);
    EXPECT_EQ(teachers.atPath("L").id, 2);
}

TEST(KeyTypes, RejectsInvalidPeopleBeforeChangingTree) {
    BinarySearchTree<Student> students;
    BinarySearchTree<Teacher> teachers;

    EXPECT_THROW(students.insert({0, "Иванов", "2005-09-10"}), std::invalid_argument);
    EXPECT_THROW(students.insert({7, "", "2005-09-10"}), std::invalid_argument);
    EXPECT_THROW(students.insert({7, "Иванов", ""}), std::invalid_argument);
    EXPECT_THROW(teachers.insert({-1, "Петров", "1980-03-21"}), std::invalid_argument);

    EXPECT_TRUE(students.toString().empty());
    EXPECT_TRUE(teachers.toString().empty());
}

TEST(KeyTypes, NamedFunctionsCanBeCalledAfterLoading) {
    BinarySearchTree<NamedFunction> tree;
    for (const auto& function : namedFunctions) {
        tree.insert(function);
    }

    const auto loaded = BinarySearchTree<NamedFunction>::fromString(tree.toString());

    for (const auto& function : namedFunctions) {
        const auto& key = loaded.atPath(function, "");
        ASSERT_NE(key.call, nullptr);
        EXPECT_EQ(key.call(8), function.call(8));
    }
}

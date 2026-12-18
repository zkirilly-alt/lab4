#include "benchmark.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <sstream>

TEST(Benchmark, SizesIncludeExactLimitOnce) {
    const std::array expected{10000, 30000, 30001};

    const auto sizes = benchmarkSizes(30001);
    const auto minimum = benchmarkSizes(10000);

    EXPECT_TRUE(std::ranges::equal(sizes, expected));
    EXPECT_TRUE(std::ranges::equal(minimum, std::array{10000}));
    EXPECT_THROW(benchmarkSizes(9999), std::invalid_argument);
    EXPECT_THROW(benchmarkSizes(100000001), std::invalid_argument);
}

TEST(Benchmark, ShuffledKeysContainEveryIndexOnce) {
    constexpr int size = 10000;

    auto keys = benchmarkValues(size, 3101);
    const bool shuffled = !std::ranges::is_sorted(keys);
    std::ranges::sort(keys);

    EXPECT_TRUE(shuffled);
    ASSERT_EQ(keys.size(), size);
    for (int i = 0; i < size; ++i) {
        ASSERT_EQ(keys[i], i);
    }
}

TEST(Benchmark, UsesMedianOfThreeRounds) {
    const std::array times{8.0, 100.0, 4.0};

    const double middle = median(times);

    EXPECT_EQ(middle, 8.0);
    EXPECT_EQ(median({2.0, 2.0, 0.1}), 2.0);
}

TEST(Benchmark, DetectsIncorrectMiddleKeyOrMissingKey) {
    auto tree = BinarySearchTree<int>::fromString("{3}({0}()[])[{4}()[]]");

    const bool wrongKey = matchesSequence(tree, 0, 2, 3);
    const bool missingKey = matchesSequence(tree, 0, 1, 5);

    EXPECT_FALSE(wrongKey);
    EXPECT_FALSE(missingKey);
}

TEST(Benchmark, WritesEightMeasurementsPerSize) {
    const auto sizes = benchmarkSizes(10001);
    std::ostringstream csv;

    writeBenchmark(sizes, csv);

    std::istringstream input(csv.str());
    std::string line;
    ASSERT_TRUE(std::getline(input, line));
    EXPECT_EQ(line, "elements,insert_ms,search_ms,balance_ms,thread_ms,remove_ms,map_ms,where_ms,reduce_ms");
    for (int size : sizes) {
        ASSERT_TRUE(std::getline(input, line));
        std::istringstream row(line);
        int count;
        ASSERT_TRUE(row >> count);
        EXPECT_EQ(count, size);
        for (int i = 0; i < 8; ++i) {
            char comma;
            double time;
            ASSERT_TRUE(row >> comma >> time);
            EXPECT_EQ(comma, ',');
            EXPECT_TRUE(std::isfinite(time));
            EXPECT_GE(time, 0);
        }
        EXPECT_EQ(row.peek(), EOF);
    }
    EXPECT_FALSE(std::getline(input, line));
}

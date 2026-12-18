#pragma once

#include "binary_search_tree.hpp"
#include "dynamic_array.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <concepts>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>
#include <ranges>

inline double measureMilliseconds(std::invocable auto action) {
    const auto start = std::chrono::steady_clock::now();
    action();
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

inline DynamicArray<int> benchmarkSizes(int maxSize) {
    if (maxSize < 10000 || maxSize > 100000000) {
        throw std::invalid_argument("Допустимый максимум от 10000 до 100000000");
    }
    DynamicArray<int> sizes;
    for (int count : {10000, 30000, 100000, 300000, 1000000, 3000000, 10000000, 30000000}) {
        if (count < maxSize) {
            sizes.push_back(count);
        }
    }
    sizes.push_back(maxSize);
    return sizes;
}

inline DynamicArray<int> benchmarkValues(int size, unsigned seed) {
    DynamicArray<int> values(size);
    std::iota(values.begin(), values.end(), 0);
    std::mt19937 random(seed);
    std::ranges::shuffle(values, random);
    return values;
}

using Timings = std::array<double, 3>;

inline double median(Timings times) {
    std::ranges::sort(times);
    return times[times.size() / 2];
}

inline bool matchesSequence(const BinarySearchTree<int>& tree, int first, int step, int count) {
    int index = tree.reduce(0, [&](int i, int key) {
        if (i < 0 || key != first + i * step) {
            return -1;
        }
        return i + 1;
    });
    return index == count;
}

inline void writeBenchmark(const DynamicArray<int>& sizes, std::ostream& output) {
    output << "elements,insert_ms,search_ms,balance_ms,thread_ms,remove_ms,map_ms,where_ms,reduce_ms\n";

    for (int size : sizes) {
        Timings insertTimes{}, searchTimes{}, balanceTimes{}, threadTimes{}, removeTimes{};
        Timings mapTimes{}, whereTimes{}, reduceTimes{};

        for (std::size_t round = 0; round < insertTimes.size(); ++round) {
            auto values = benchmarkValues(size, 3101 + round);
            BinarySearchTree<int> tree;

            insertTimes[round] = measureMilliseconds([&] {
                for (int value : values) {
                    tree.insert(value);
                }
            });
            int found = 0;
            searchTimes[round] = measureMilliseconds([&] {
                for (int value : values) {
                    found += tree.contains(value);
                }
            });
            balanceTimes[round] = measureMilliseconds([&] { tree.balance(); });
            if (tree.atPath("") != size / 2 || !matchesSequence(tree, 0, 1, size)) {
                throw std::logic_error("Балансировка нарушила порядок или состав ключей");
            }
            threadTimes[round] = measureMilliseconds([&] { tree.threadInOrder(); });
            {
                const auto keys = tree.threadedValues();
                if (!std::ranges::equal(keys, std::views::iota(0, size))) {
                    throw std::logic_error("Некорректная прошивка дерева");
                }
            }
            {
                BinarySearchTree<int> mapped;
                mapTimes[round] = measureMilliseconds([&] {
                    mapped = tree.map([](int value) { return -value; });
                });
                if (!matchesSequence(mapped, 1 - size, 1, size)) {
                    throw std::logic_error("При замере map не найден преобразованный ключ");
                }
            }
            {
                BinarySearchTree<int> filtered;
                whereTimes[round] = measureMilliseconds([&] {
                    filtered = tree.where([](int value) { return value % 2 == 0; });
                });
                if (!matchesSequence(filtered, 0, 2, (size + 1) / 2)) {
                    throw std::logic_error("При замере where получен неверный результат");
                }
            }
            long long sum = 0;
            reduceTimes[round] = measureMilliseconds([&] {
                sum = tree.reduce(0LL, [](long long total, int value) { return total + value; });
            });
            int removed = 0;
            removeTimes[round] = measureMilliseconds([&] {
                for (int value : values) {
                    removed += tree.remove(value);
                }
            });
            if (found != size || removed != size || sum != 1LL * size * (size - 1) / 2) {
                throw std::logic_error("При замере поиска, удаления или reduce получен неверный результат");
            }
        }

        output << size << ',' << median(insertTimes) << ',' << median(searchTimes) << ','
               << median(balanceTimes) << ',' << median(threadTimes) << ',' << median(removeTimes)
               << ',' << median(mapTimes) << ',' << median(whereTimes) << ',' << median(reduceTimes) << std::endl;
        if (!output) {
            throw std::runtime_error("Не удалось записать результаты замера");
        }
        std::cout << "Замер выполнен для " << size << " элементов.\n" << std::flush;
    }
}

inline void runBenchmark(int maxSize) {
    const auto sizes = benchmarkSizes(maxSize);
    std::ofstream output("benchmark.csv");
    if (!output) {
        throw std::runtime_error("Не удалось открыть benchmark.csv");
    }
    writeBenchmark(sizes, output);
}

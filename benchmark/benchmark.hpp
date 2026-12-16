#pragma once

#include "binary_search_tree.hpp"
#include "dynamic_array.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <numeric>
#include <random>

template<class Function>
double measureMilliseconds(Function action) {
    const auto start = std::chrono::steady_clock::now();
    action();
    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<double, std::milli>(end - start).count();
}

inline void runBenchmark(int maxSize) {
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

    std::ofstream output("benchmark.csv");
    if (!output) {
        throw std::runtime_error("Не удалось открыть benchmark.csv");
    }
    output << "elements,insert_ms,search_ms,balance_ms,thread_ms,remove_ms,map_ms,where_ms,reduce_ms\n";

    for (int size : sizes) {
        constexpr int rounds = 3;
        std::array<double, rounds> insertTimes{}, searchTimes{}, balanceTimes{}, threadTimes{}, removeTimes{};
        std::array<double, rounds> mapTimes{}, whereTimes{}, reduceTimes{};

        for (int round = 0; round < rounds; ++round) {
            DynamicArray<int> values(size);
            std::iota(values.begin(), values.end(), 0);
            std::mt19937 random(3101 + round);
            std::shuffle(values.begin(), values.end(), random);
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
            threadTimes[round] = measureMilliseconds([&] { tree.threadInOrder(); });
            {
                BinarySearchTree<int> mapped;
                mapTimes[round] = measureMilliseconds([&] {
                    mapped = tree.map([](int value) { return -value; });
                });
                if (!mapped.contains(1 - size)) {
                    throw std::logic_error("При замере map не найден преобразованный ключ");
                }
            }
            {
                BinarySearchTree<int> filtered;
                whereTimes[round] = measureMilliseconds([&] {
                    filtered = tree.where([](int value) { return value % 2 == 0; });
                });
                if (!filtered.contains(0) || filtered.contains(1)) {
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

        const auto median = [](auto times) {
            std::sort(times.begin(), times.end());
            return times[1];
        };
        output << size << ',' << median(insertTimes) << ',' << median(searchTimes) << ','
               << median(balanceTimes) << ',' << median(threadTimes) << ',' << median(removeTimes)
               << ',' << median(mapTimes) << ',' << median(whereTimes) << ',' << median(reduceTimes) << std::endl;
        if (!output) {
            throw std::runtime_error("Не удалось записать результаты замера");
        }
        std::cout << "Замер выполнен для " << size << " элементов.\n" << std::flush;
    }
}

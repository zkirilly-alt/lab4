#pragma once

#include <algorithm>
#include <concepts>
#include <memory>
#include <stdexcept>
#include <utility>

template<std::movable T>
    requires std::default_initializable<T>
class DynamicArray {
    std::unique_ptr<T[]> data;
    std::size_t count = 0;
    std::size_t capacity = 0;

    void grow() {
        const std::size_t newCapacity = capacity == 0 ? 1 : capacity * 2;
        if (newCapacity <= capacity) {
            throw std::length_error("Слишком большой массив");
        }
        auto larger = std::make_unique<T[]>(newCapacity);
        std::ranges::move(*this, larger.get());
        data = std::move(larger);
        capacity = newCapacity;
    }

public:
    DynamicArray() = default;

    explicit DynamicArray(std::size_t size)
        : data(std::make_unique<T[]>(size)), count(size), capacity(size) {}

    DynamicArray(const DynamicArray& other) requires std::copyable<T>
        : DynamicArray(other.count) {
        std::ranges::copy(other, begin());
    }

    DynamicArray(DynamicArray&& other) noexcept
        : data(std::move(other.data)), count(std::exchange(other.count, 0)),
          capacity(std::exchange(other.capacity, 0)) {}

    DynamicArray& operator=(DynamicArray other) noexcept {
        data = std::move(other.data);
        count = other.count;
        capacity = other.capacity;
        return *this;
    }

    [[nodiscard]] std::size_t size() const noexcept { return count; }
    [[nodiscard]] bool empty() const noexcept { return count == 0; }

    T& operator[](std::size_t index) noexcept { return data[index]; }
    const T& operator[](std::size_t index) const noexcept { return data[index]; }

    T* begin() noexcept { return data.get(); }
    T* end() noexcept { return begin() + count; }
    const T* begin() const noexcept { return data.get(); }
    const T* end() const noexcept { return begin() + count; }

    void push_back(T value) {
        if (count == capacity) {
            grow();
        }
        data[count] = std::move(value);
        ++count;
    }

    T& back() {
        if (empty()) {
            throw std::out_of_range("Массив пуст");
        }
        return data[count - 1];
    }

    void pop_back() {
        back() = T{};
        --count;
    }

    void clear() {
        while (!empty()) {
            pop_back();
        }
    }
};

#pragma once

#include <cstddef>
#include <stdexcept>
#include <utility>

template<class T>
class DynamicArray {
    T* data = nullptr;
    std::size_t count = 0;
    std::size_t capacity = 0;

    void swap(DynamicArray& other) {
        std::swap(data, other.data);
        std::swap(count, other.count);
        std::swap(capacity, other.capacity);
    }

    void grow() {
        std::size_t newCapacity = capacity == 0 ? 1 : capacity * 2;
        if (newCapacity <= capacity) {
            throw std::length_error("Слишком большой массив");
        }
        DynamicArray larger(newCapacity);
        for (std::size_t i = 0; i < count; ++i) {
            larger.data[i] = std::move(data[i]);
        }
        larger.count = count;
        swap(larger);
    }

public:
    DynamicArray() = default;

    explicit DynamicArray(std::size_t size)
        : data(new T[size]{}), count(size), capacity(size) {}

    DynamicArray(const DynamicArray& other) : DynamicArray(other.count) {
        for (std::size_t i = 0; i < count; ++i) {
            data[i] = other.data[i];
        }
    }

    DynamicArray(DynamicArray&& other) noexcept {
        swap(other);
    }

    DynamicArray& operator=(DynamicArray other) {
        swap(other);
        return *this;
    }

    ~DynamicArray() {
        delete[] data;
    }

    std::size_t size() const { return count; }
    bool empty() const { return count == 0; }

    T& operator[](std::size_t index) { return data[index]; }
    const T& operator[](std::size_t index) const { return data[index]; }

    T* begin() { return data; }
    T* end() { return data + count; }
    const T* begin() const { return data; }
    const T* end() const { return data + count; }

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

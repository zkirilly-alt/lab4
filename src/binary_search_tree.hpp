#pragma once

#include "dynamic_array.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

template<class T, class Compare = std::less<T>>
class BinarySearchTree {
public:
    struct Branch {
        const T* key;
        int depth;
        int left;
        int right;
    };

private:
    template<class, class>
    friend class BinarySearchTree;

    struct Node {
        T value;
        Node* left = nullptr;
        Node* right = nullptr;
        Node* next = nullptr;
    };

    struct SearchResult {
        Node* node;
        Node* parent;
    };

    Node* root = nullptr;
    Compare less;
    bool threaded = false;

    static int collectBranches(const Node* node, int depth, int levels,
                               DynamicArray<Branch>& branches, bool& clipped) {
        if (node == nullptr) {
            return -1;
        }
        if (depth == levels) {
            clipped = true;
            return -1;
        }
        int left = collectBranches(node->left, depth + 1, levels, branches, clipped);
        int index = static_cast<int>(branches.size());
        branches.push_back({&node->value, depth, left, -1});
        int right = collectBranches(node->right, depth + 1, levels, branches, clipped);
        branches[index].right = right;
        return index;
    }

    static std::string latin(const std::string& text) {
        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text.compare(i, 2, u8"К") == 0) {
                result += 'K';
                ++i;
            } else if (text.compare(i, 2, u8"Л") == 0) {
                result += 'L';
                ++i;
            } else if (text.compare(i, 2, u8"П") == 0) {
                result += 'R';
                ++i;
            } else {
                result += text[i];
            }
        }
        return result;
    }

    static std::string checkFormat(const std::string& text) {
        std::string format = latin(text);
        if (format.size() != 9) {
            throw std::invalid_argument("Формат должен выглядеть как {К}(Л)[П]");
        }
        std::string letters;
        for (int i = 0; i < 9; i += 3) {
            char open = format[i];
            char part = format[i + 1];
            char close = format[i + 2];
            if (std::string("{([<").find(open) == std::string::npos ||
                std::string("})]>").find(close) == std::string::npos ||
                std::string("KLR").find(part) == std::string::npos ||
                letters.find(part) != std::string::npos) {
                throw std::invalid_argument("В формате нужны К, Л и П по одному разу, каждый в скобках");
            }
            letters += part;
        }
        return format;
    }

    static void checkKey(const T& value) {
        if constexpr (std::is_floating_point_v<T>) {
            if (!std::isfinite(value)) {
                throw std::invalid_argument("Число должно быть конечным");
            }
        } else if constexpr (std::is_same_v<T, std::complex<double>>) {
            if (!std::isfinite(value.real()) || !std::isfinite(value.imag())) {
                throw std::invalid_argument("Обе части числа должны быть конечными");
            }
        }
    }

    template<class Function>
    static void checkFunction(const Function& function) {
        if constexpr (std::is_pointer_v<Function>) {
            if (function == nullptr) {
                throw std::invalid_argument("Указатель на функцию пуст");
            }
        }
    }

    static Node* leftmost(Node* node) {
        while (node != nullptr && node->left != nullptr) {
            node = node->left;
        }
        return node;
    }

    template<class Action>
    static void inOrder(Node* node, Action action) {
        DynamicArray<Node*> stack;
        while (node != nullptr || !stack.empty()) {
            while (node != nullptr) {
                stack.push_back(node);
                node = node->left;
            }
            node = stack.back();
            stack.pop_back();
            action(node);
            node = node->right;
        }
    }

    SearchResult find(const T& value) const {
        checkKey(value);
        Node* node = root;
        Node* parent = nullptr;
        while (node != nullptr) {
            if (less(value, node->value)) {
                parent = node;
                node = node->left;
            } else if (less(node->value, value)) {
                parent = node;
                node = node->right;
            } else {
                break;
            }
        }
        return {node, parent};
    }

    static void build(Node*& node, const DynamicArray<T>& keys, std::size_t low, std::size_t high) {
        if (low == high) {
            return;
        }
        std::size_t middle = (low + high) / 2;
        node = new Node{keys[middle]};
        build(node->left, keys, low, middle);
        build(node->right, keys, middle + 1, high);
    }

    void buildFromKeys(DynamicArray<T>& keys) {
        if (keys.empty()) {
            return;
        }
        std::stable_sort(keys.begin(), keys.end(), less);
        auto uniqueEnd = std::unique(keys.begin(), keys.end(), [&](const T& a, const T& b) {
            return !less(a, b) && !less(b, a);
        });
        build(root, keys, 0, uniqueEnd - keys.begin());
    }

    static void copy(Node*& destination, Node* source) {
        if (source != nullptr) {
            destination = new Node{source->value};
            copy(destination->left, source->left);
            copy(destination->right, source->right);
        }
    }

    bool same(Node* a, Node* b) const {
        if (a == nullptr || b == nullptr) {
            return a == b;
        }
        return !less(a->value, b->value) && !less(b->value, a->value) &&
               same(a->left, b->left) && same(a->right, b->right);
    }

    static const T& follow(Node* node, const std::string& path) {
        for (char step : latin(path)) {
            if (step != 'L' && step != 'R') {
                throw std::invalid_argument("В пути допустимы только Л и П");
            }
            if (node == nullptr) {
                break;
            }
            node = step == 'L' ? node->left : node->right;
        }
        if (node == nullptr) {
            throw std::out_of_range("Такого пути в дереве нет");
        }
        return node->value;
    }

    static void write(Node* node, const std::string& format, std::ostream& out) {
        if (node == nullptr) {
            return;
        }
        for (int i = 0; i < 9; i += 3) {
            out << format[i];
            if (format[i + 1] == 'K') {
                if constexpr (std::is_same_v<T, std::string>) {
                    out << std::quoted(node->value);
                } else {
                    out << node->value;
                }
            } else if (format[i + 1] == 'L') {
                write(node->left, format, out);
            } else {
                write(node->right, format, out);
            }
            out << format[i + 2];
        }
    }

    static void expect(std::istream& in, char symbol) {
        char actual;
        if (!(in >> actual) || actual != symbol) {
            throw std::invalid_argument("Строка дерева не соответствует формату");
        }
    }

    static void read(Node*& node, const std::string& format, std::istream& in) {
        node = new Node{T{}};
        for (int i = 0; i < 9; i += 3) {
            expect(in, format[i]);
            if (format[i + 1] == 'K') {
                if constexpr (std::is_same_v<T, std::string>) {
                    in >> std::ws;
                    if (in.peek() != '"') {
                        throw std::invalid_argument("Строковый ключ должен быть в кавычках");
                    }
                    in >> std::quoted(node->value);
                } else {
                    in >> node->value;
                }
                if (!in) {
                    throw std::invalid_argument("Некорректное значение в дереве");
                }
                checkKey(node->value);
            } else {
                in >> std::ws;
                if (in.peek() != format[i + 2]) {
                    if (format[i + 1] == 'L') {
                        read(node->left, format, in);
                    } else {
                        read(node->right, format, in);
                    }
                }
            }
            expect(in, format[i + 2]);
        }
    }

public:
    DynamicArray<Branch> branches(int levels, bool& clipped) const {
        if (levels < 1) {
            throw std::invalid_argument("Число уровней должно быть положительным");
        }
        DynamicArray<Branch> result;
        clipped = false;
        collectBranches(root, 0, levels, result, clipped);
        return result;
    }

    explicit BinarySearchTree(Compare compare = Compare{}) : less(std::move(compare)) {}

    BinarySearchTree(BinarySearchTree&& other)
        : BinarySearchTree(std::move(other.less)) {
        root = other.root;
        threaded = other.threaded;
        other.root = nullptr;
        other.threaded = false;
    }

    BinarySearchTree& operator=(BinarySearchTree&& other) {
        if (this != &other) {
            clear();
            less = std::move(other.less);
            root = other.root;
            threaded = other.threaded;
            other.root = nullptr;
            other.threaded = false;
        }
        return *this;
    }

    ~BinarySearchTree() {
        clear();
    }

    void clear() {
        threaded = false;
        while (root != nullptr) {
            if (root->left != nullptr) {
                Node* left = root->left;
                root->left = left->right;
                left->right = root;
                root = left;
            } else {
                Node* old = root;
                root = root->right;
                delete old;
            }
        }
    }

    bool insert(const T& value) {
        auto [node, parent] = find(value);
        if (node != nullptr) {
            return false;
        }

        if (parent == nullptr) {
            root = new Node{value};
        } else if (less(value, parent->value)) {
            parent->left = new Node{value};
        } else {
            parent->right = new Node{value};
        }
        threaded = false;
        return true;
    }

    bool contains(const T& value) const {
        return find(value).node != nullptr;
    }

    bool remove(const T& value) {
        auto [node, parent] = find(value);
        if (node == nullptr) {
            return false;
        }

        Node* replacement;
        if (node->left == nullptr) {
            replacement = node->right;
        } else if (node->right == nullptr) {
            replacement = node->left;
        } else {
            Node* successor = node->right;
            Node* successorParent = node;
            while (successor->left != nullptr) {
                successorParent = successor;
                successor = successor->left;
            }
            if (successorParent != node) {
                successorParent->left = successor->right;
                successor->right = node->right;
            }
            successor->left = node->left;
            replacement = successor;
        }

        if (parent == nullptr) {
            root = replacement;
        } else if (parent->left == node) {
            parent->left = replacement;
        } else {
            parent->right = replacement;
        }
        delete node;
        threaded = false;
        return true;
    }

    void balance() {
        DynamicArray<T> keys;
        inOrder(root, [&](Node* node) { keys.push_back(node->value); });
        BinarySearchTree balanced(less);
        build(balanced.root, keys, 0, keys.size());
        std::swap(root, balanced.root);
        threaded = false;
    }

    template<class Function, class NewKey = std::decay_t<std::invoke_result_t<Function, const T&>>,
             class Order = std::less<NewKey>>
    auto map(Function transform, Order compare = Order{}) const {
        checkFunction(transform);
        BinarySearchTree<NewKey, Order> result(compare);
        DynamicArray<NewKey> keys;
        inOrder(root, [&](Node* node) {
            const T& value = node->value;
            NewKey key = transform(value);
            result.checkKey(key);
            keys.push_back(std::move(key));
        });
        result.buildFromKeys(keys);
        return result;
    }

    template<class Predicate>
    BinarySearchTree where(Predicate matches) const {
        checkFunction(matches);
        BinarySearchTree result(less);
        DynamicArray<T> keys;
        inOrder(root, [&](Node* node) {
            const T& value = node->value;
            if (matches(value)) {
                keys.push_back(value);
            }
        });
        build(result.root, keys, 0, keys.size());
        return result;
    }

    template<class Result, class Function>
    Result reduce(Result result, Function combine) const {
        checkFunction(combine);
        inOrder(root, [&](Node* node) {
            const T& value = node->value;
            result = combine(std::move(result), value);
        });
        return result;
    }

    void threadInOrder() {
        threaded = false;
        Node* previous = nullptr;
        inOrder(root, [&](Node* node) {
            if (previous != nullptr && previous->right == nullptr) {
                previous->next = node;
            }
            node->next = nullptr;
            previous = node;
        });
        threaded = true;
    }

    DynamicArray<T> threadedValues() const {
        if (!threaded) {
            throw std::logic_error("Сначала выполните прошивку дерева");
        }
        DynamicArray<T> values;
        for (Node* node = leftmost(root); node != nullptr; ) {
            values.push_back(node->value);
            node = node->right == nullptr ? node->next : leftmost(node->right);
        }
        return values;
    }

    BinarySearchTree subtree(const T& value) const {
        Node* node = find(value).node;
        if (node == nullptr) {
            throw std::out_of_range("Корень поддерева не найден");
        }
        BinarySearchTree result(less);
        copy(result.root, node);
        return result;
    }

    bool containsSubtree(const BinarySearchTree& other) const {
        return other.root == nullptr || same(find(other.root->value).node, other.root);
    }

    BinarySearchTree merge(const BinarySearchTree& other) const {
        BinarySearchTree result(less);
        DynamicArray<T> keys;
        inOrder(root, [&](Node* node) { keys.push_back(node->value); });
        inOrder(other.root, [&](Node* node) { keys.push_back(node->value); });
        result.buildFromKeys(keys);
        return result;
    }

    const T& atPath(const std::string& path) const {
        return follow(root, path);
    }

    const T& atPath(const T& start, const std::string& path) const {
        return follow(find(start).node, path);
    }

    std::string toString(const std::string& format = "{K}(L)[R]") const {
        std::ostringstream out;
        out << std::setprecision(std::numeric_limits<long double>::max_digits10);
        write(root, checkFormat(format), out);
        if (!out) {
            throw std::runtime_error("Не удалось записать дерево");
        }
        return out.str();
    }

    static BinarySearchTree fromString(const std::string& text,
                                       const std::string& format = "{K}(L)[R]",
                                       Compare compare = Compare{}) {
        BinarySearchTree result(std::move(compare));
        std::string order = checkFormat(format);
        std::istringstream in(text);
        in >> std::ws;
        if (in.eof()) {
            return result;
        }

        read(result.root, order, in);
        in >> std::ws;
        if (!in.eof()) {
            throw std::invalid_argument("После дерева остались лишние символы");
        }

        Node* previous = nullptr;
        inOrder(result.root, [&](Node* node) {
            if (previous != nullptr && !result.less(previous->value, node->value)) {
                throw std::invalid_argument("Строка не задаёт корректное дерево поиска");
            }
            previous = node;
        });
        return result;
    }
};

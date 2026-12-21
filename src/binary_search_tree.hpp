#pragma once

#include "dynamic_array.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <concepts>
#include <functional>
#include <iomanip>
#include <limits>
#include <memory>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>

template<class Compare, class T>
concept KeyOrder = std::strict_weak_order<const Compare&, const T&, const T&>;

template<class Function, class Result, class T>
concept Reducer = std::is_invocable_r_v<Result, Function&, Result, const T&>;

template<std::semiregular T, KeyOrder<T> Compare = std::less<>>
class BinarySearchTree {
public:
    struct Branch {
        const T* key;
        int depth;
        int left;
        int right;
    };

private:
    template<std::semiregular Key, KeyOrder<Key> Order>
    friend class BinarySearchTree;

    struct Node {
        T value;
        std::unique_ptr<Node> left;
        std::unique_ptr<Node> right;
        Node* next = nullptr;

        explicit Node(const T& key) : value(key) {}
    };

    using NodePtr = std::unique_ptr<Node>;

    Compare less;
    NodePtr root;
    bool threaded = false;

    DynamicArray<Branch> collectBranches(int levels, bool& clipped) const {
        struct Frame {
            const Node* node;
            int depth;
            int step;
            int index;
        };
        DynamicArray<Branch> branches;
        DynamicArray<Frame> stack;
        stack.push_back({root.get(), 0, 0, -1});
        int last = -1;
        clipped = false;
        while (!stack.empty()) {
            auto& frame = stack.back();
            if (!frame.node || (levels > 0 && frame.depth == levels)) {
                clipped = clipped || frame.node != nullptr;
                last = -1;
                stack.pop_back();
            } else if (frame.step == 0) {
                frame.step = 1;
                stack.push_back({frame.node->left.get(), frame.depth + 1, 0, -1});
            } else if (frame.step == 1) {
                frame.index = static_cast<int>(branches.size());
                branches.push_back({&frame.node->value, frame.depth, last, -1});
                frame.step = 2;
                stack.push_back({frame.node->right.get(), frame.depth + 1, 0, -1});
            } else {
                branches[frame.index].right = last;
                last = frame.index;
                stack.pop_back();
            }
        }
        return branches;
    }

    static std::string latin(const std::string& text) {
        std::string result;
        for (std::size_t i = 0; i < text.size(); ++i) {
            if (text.compare(i, 2, "К") == 0) {
                result += 'K';
                ++i;
            } else if (text.compare(i, 2, "Л") == 0) {
                result += 'L';
                ++i;
            } else if (text.compare(i, 2, "П") == 0) {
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
            if (!std::string_view("{([<").contains(open) ||
                !std::string_view("})]>").contains(close) ||
                !std::string_view("KLR").contains(part) ||
                letters.contains(part)) {
                throw std::invalid_argument("В формате нужны К, Л и П по одному разу, каждый в скобках");
            }
            letters += part;
        }
        return format;
    }

    static void checkKey(const T& value) {
        if constexpr (std::floating_point<T>) {
            if (!std::isfinite(value)) {
                throw std::invalid_argument("Число должно быть конечным");
            }
        } else if constexpr (std::same_as<T, std::complex<double>>) {
            if (!std::isfinite(value.real()) || !std::isfinite(value.imag())) {
                throw std::invalid_argument("Обе части числа должны быть конечными");
            }
        } else if constexpr (requires { value.id; value.fullName; value.birthDate; }) {
            if (value.id <= 0 || value.fullName.empty() || value.birthDate.empty()) {
                throw std::invalid_argument("Запись человека должна содержать положительный ID, имя и дату рождения");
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

    template<class Result, class... Args>
    static void checkFunction(const std::function<Result(Args...)>& function) {
        if (!function) {
            throw std::invalid_argument("Функция пуста");
        }
    }

    static const Node* leftmost(const Node* node) {
        while (node != nullptr && node->left != nullptr) {
            node = node->left.get();
        }
        return node;
    }

    void visit(std::invocable<Node*> auto action, std::string_view parts = "LKR") const {
        struct Step {
            Node* node;
            int part;
        };
        DynamicArray<Step> stack;
        if (root) {
            stack.push_back({root.get(), 0});
        }
        while (!stack.empty()) {
            auto& step = stack.back();
            if (step.part == 3) {
                stack.pop_back();
                continue;
            }
            const char part = parts[step.part++];
            if (part == 'K') {
                action(step.node);
            } else {
                const auto& child = part == 'L' ? step.node->left : step.node->right;
                if (child) {
                    stack.push_back({child.get(), 0});
                }
            }
        }
    }

    auto& place(auto& start, const T& value, auto observe) const {
        checkKey(value);
        auto* link = &start;
        while (*link) {
            Node& node = **link;
            observe(std::as_const(node.value));
            if (less(value, node.value)) {
                link = &node.left;
            } else if (less(node.value, value)) {
                link = &node.right;
            } else {
                break;
            }
        }
        return *link;
    }

    auto& place(auto& start, const T& value) const {
        return place(start, value, [](const T&) {});
    }

    static NodePtr build(std::span<const T> keys) {
        if (keys.empty()) {
            return nullptr;
        }
        const auto middle = keys.size() / 2;
        auto node = std::make_unique<Node>(keys[middle]);
        node->left = build(keys.first(middle));
        node->right = build(keys.subspan(middle + 1));
        return node;
    }

    void buildFromKeys(DynamicArray<T>& keys) {
        if (keys.empty()) {
            return;
        }
        std::ranges::stable_sort(keys, less);
        auto duplicates = std::ranges::unique(keys, [&](const T& a, const T& b) {
            return !less(a, b) && !less(b, a);
        });
        root = build(std::span(keys.begin(), duplicates.begin()));
    }

    static void copy(NodePtr& destination, const NodePtr& source) {
        if (source != nullptr) {
            destination = std::make_unique<Node>(source->value);
            copy(destination->left, source->left);
            copy(destination->right, source->right);
        }
    }

    bool same(const NodePtr& a, const NodePtr& b) const {
        if (a == nullptr || b == nullptr) {
            return a == b;
        }
        return !less(a->value, b->value) && !less(b->value, a->value) &&
               same(a->left, b->left) && same(a->right, b->right);
    }

    static const T& follow(const Node* node, const std::string& path) {
        for (char step : latin(path)) {
            if (step != 'L' && step != 'R') {
                throw std::invalid_argument("В пути допустимы только Л и П");
            }
            if (node != nullptr) {
                node = step == 'L' ? node->left.get() : node->right.get();
            }
        }
        if (node == nullptr) {
            throw std::out_of_range("Такого пути в дереве нет");
        }
        return node->value;
    }

    static void write(const NodePtr& node, const std::string& format, std::ostream& out) {
        if (node == nullptr) {
            return;
        }
        for (int i = 0; i < 9; i += 3) {
            out << format[i];
            if (format[i + 1] == 'K') {
                if constexpr (std::same_as<T, std::string>) {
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

    static void read(NodePtr& node, const std::string& format, std::istream& in) {
        node = std::make_unique<Node>(T{});
        for (int i = 0; i < 9; i += 3) {
            expect(in, format[i]);
            if (format[i + 1] == 'K') {
                if constexpr (std::same_as<T, std::string>) {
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
    DynamicArray<T> traverse(const std::string& order) const {
        const auto parts = latin(order);
        if (!std::ranges::is_permutation(parts, std::string_view("KLR"))) {
            throw std::invalid_argument("В порядке обхода нужны К, Л и П по одному разу");
        }
        DynamicArray<T> values;
        visit([&](const Node* node) { values.push_back(node->value); }, parts);
        return values;
    }

    DynamicArray<Branch> branches(int levels, bool& clipped) const {
        if (levels < 1) {
            throw std::invalid_argument("Число уровней должно быть положительным");
        }
        return collectBranches(levels, clipped);
    }

    DynamicArray<Branch> branches() const {
        bool clipped;
        return collectBranches(0, clipped);
    }

    BinarySearchTree() = default;

    explicit BinarySearchTree(Compare compare) : less(std::move(compare)) {}

    BinarySearchTree(BinarySearchTree&& other)
        : less(std::move(other.less)), root(std::move(other.root)),
          threaded(std::exchange(other.threaded, false)) {}

    BinarySearchTree& operator=(BinarySearchTree&& other) {
        if (this != &other) {
            clear();
            less = std::move(other.less);
            root = std::move(other.root);
            threaded = std::exchange(other.threaded, false);
        }
        return *this;
    }

    ~BinarySearchTree() {
        clear();
    }

    void clear() noexcept {
        threaded = false;
        while (root) {
            auto node = std::move(root);
            if (node->left) {
                root = std::move(node->left);
                node->left = std::move(root->right);
                root->right = std::move(node);
            } else {
                root = std::move(node->right);
            }
        }
    }

    bool insert(const T& value) {
        auto& link = place(root, value);
        if (link) {
            return false;
        }
        link = std::make_unique<Node>(value);
        threaded = false;
        return true;
    }

    bool contains(const T& value) const {
        return place(root, value) != nullptr;
    }

    bool contains(const T& value, std::invocable<const T&> auto observe) const {
        return place(root, value, observe) != nullptr;
    }

    bool remove(const T& value) {
        auto& link = place(root, value);
        if (!link) {
            return false;
        }

        auto node = std::move(link);
        if (!node->left) {
            link = std::move(node->right);
        } else if (!node->right) {
            link = std::move(node->left);
        } else {
            auto* smallest = &node->right;
            while ((*smallest)->left) {
                smallest = &(*smallest)->left;
            }
            link = std::move(*smallest);
            *smallest = std::move(link->right);
            link->left = std::move(node->left);
            link->right = std::move(node->right);
        }
        threaded = false;
        return true;
    }

    void balance() {
        auto keys = traverse("LKR");
        auto balanced = build(keys);
        clear();
        root = std::move(balanced);
    }

    template<std::invocable<const T&> Function,
             std::semiregular NewKey = std::decay_t<std::invoke_result_t<Function&, const T&>>,
             KeyOrder<NewKey> Order = std::less<>>
    auto map(Function transform, Order compare = Order{}) const {
        checkFunction(transform);
        BinarySearchTree<NewKey, Order> result(compare);
        DynamicArray<NewKey> keys;
        visit([&](const Node* node) {
            NewKey key = std::invoke(transform, node->value);
            result.checkKey(key);
            keys.push_back(std::move(key));
        });
        result.buildFromKeys(keys);
        return result;
    }

    BinarySearchTree where(std::predicate<const T&> auto matches) const {
        checkFunction(matches);
        BinarySearchTree result(less);
        DynamicArray<T> keys;
        visit([&](const Node* node) {
            if (std::invoke(matches, node->value)) {
                keys.push_back(node->value);
            }
        });
        result.root = build(keys);
        return result;
    }

    template<class Result>
    Result reduce(Result result, Reducer<Result, T> auto combine) const {
        checkFunction(combine);
        visit([&](const Node* node) {
            result = std::invoke(combine, std::move(result), node->value);
        });
        return result;
    }

    void threadInOrder() {
        threaded = false;
        Node* previous = nullptr;
        visit([&](Node* node) {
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
        for (const Node* node = leftmost(root.get()); node != nullptr; ) {
            values.push_back(node->value);
            node = node->right == nullptr ? node->next : leftmost(node->right.get());
        }
        return values;
    }

    BinarySearchTree subtree(const T& value) const {
        const auto& node = place(root, value);
        if (node == nullptr) {
            throw std::out_of_range("Корень поддерева не найден");
        }
        BinarySearchTree result(less);
        copy(result.root, node);
        return result;
    }

    bool containsSubtree(const BinarySearchTree& other) const {
        return other.root == nullptr || same(place(root, other.root->value), other.root);
    }

    BinarySearchTree merge(const BinarySearchTree& other) const {
        BinarySearchTree result(less);
        auto keys = traverse("LKR");
        other.visit([&](const Node* node) { keys.push_back(node->value); });
        result.buildFromKeys(keys);
        return result;
    }

    const T& atPath(const std::string& path) const {
        return follow(root.get(), path);
    }

    const T& atPath(const T& start, const std::string& path) const {
        return follow(place(root, start).get(), path);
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
        result.visit([&](Node* node) {
            if (previous != nullptr && !result.less(previous->value, node->value)) {
                throw std::invalid_argument("Строка не задаёт корректное дерево поиска");
            }
            previous = node;
        });
        return result;
    }
};

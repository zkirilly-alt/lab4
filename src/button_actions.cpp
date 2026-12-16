#include "button_actions.hpp"
#include "dynamic_array.hpp"

#include <numeric>
#include <random>

template<class T>
T readValue(const std::string& text) {
    if constexpr (std::is_same_v<T, std::string>) {
        return text;
    } else {
        std::istringstream input(text);
        T value{};
        if (!(input >> value)) {
            throw std::invalid_argument("Введите значение нужного типа");
        }
        input >> std::ws;
        if (!input.eof()) {
            throw std::invalid_argument("После значения остались лишние символы");
        }
        return value;
    }
}

template<class T>
std::string valueText(const T& value) {
    std::ostringstream result;
    result << std::setprecision(std::numeric_limits<long double>::max_digits10) << value;
    return result.str();
}

void generateIntegers(BinarySearchTree<int>& tree, const std::string& countText,
                      const std::string& seedText) {
    int count = readValue<int>(countText);
    if (count < 1 || count > 100000) {
        throw std::invalid_argument("Число ключей должно быть от 1 до 100000");
    }
    unsigned seed = seedText.empty() ? 1 : readValue<unsigned>(seedText);

    DynamicArray<int> numbers(count);
    std::iota(numbers.begin(), numbers.end(), 1);
    std::mt19937 random(seed);
    std::shuffle(numbers.begin(), numbers.end(), random);

    BinarySearchTree<int> generated;
    for (int number : numbers) {
        generated.insert(number);
    }
    tree = std::move(generated);
}

template<class T, class Compare>
std::string execute(BinarySearchTree<T, Compare>& tree, Command command, const std::string& key,
                    const std::string& extra, const std::string& format) {
    using Tree = BinarySearchTree<T, Compare>;
    switch (command) {
        case Insert:
            return tree.insert(readValue<T>(key)) ? "Ключ добавлен" : "Такой ключ уже есть";
        case Find:
            return tree.contains(readValue<T>(key)) ? "Ключ найден" : "Ключ не найден";
        case Remove:
            return tree.remove(readValue<T>(key)) ? "Ключ удалён" : "Ключ не найден";
        case Balance:
            tree.balance();
            return "Дерево сбалансировано";
        case Map:
            return tree.map([&](const T& value) { return extra + valueText(value); }).toString(format);
        case Where: {
            T limit = readValue<T>(key);
            Compare less;
            return tree.where([&](const T& value) { return !less(value, limit); }).toString(format);
        }
        case Reduce:
            if constexpr (std::is_same_v<T, int>) {
                return valueText(tree.reduce(0LL, [](long long sum, int value) { return sum + value; }));
            } else if constexpr (std::is_same_v<T, double>) {
                return valueText(tree.reduce(0.0L, [](long double sum, double value) { return sum + value; }));
            } else if constexpr (std::is_same_v<T, std::complex<double>>) {
                return valueText(tree.reduce(T{}, [](T sum, const T& value) { return sum + value; }));
            } else {
                auto count = tree.reduce(0, [](int total, const T&) { return total + 1; });
                return "Число узлов: " + std::to_string(count);
            }
        case Thread: {
            tree.threadInOrder();
            std::string result;
            for (const T& value : tree.threadedValues()) {
                result += valueText(value) + '\n';
            }
            return result;
        }
        case Save:
            return tree.toString(format);
        case Load:
            tree = Tree::fromString(extra, format);
            return "Дерево загружено";
        case Subtree:
            return tree.subtree(readValue<T>(key)).toString(format);
        case FindSubtree:
            return tree.containsSubtree(Tree::fromString(extra, format)) ? "Поддерево найдено" : "Поддерево не найдено";
        case Merge:
            tree = tree.merge(Tree::fromString(extra, format));
            return "Деревья объединены";
        case Path:
            return valueText(tree.atPath(extra));
        case RelativePath:
            return valueText(tree.atPath(readValue<T>(key), extra));
        case Generate:
            if constexpr (std::is_same_v<T, int>) {
                generateIntegers(tree, key, extra);
                return "Создано дерево из " + key + " ключей";
            }
            throw std::invalid_argument("Выберите тип «Целые числа»");
        case Call:
            if constexpr (std::is_same_v<T, NamedFunction>) {
                NamedFunction function = tree.atPath(readValue<T>(key), "");
                return std::to_string(function.call(readValue<int>(extra)));
            }
            throw std::invalid_argument("Выберите тип «Функции»");
    }
    throw std::invalid_argument("Неизвестная операция");
}

void setText(GtkTextBuffer* buffer, const std::string& text) {
    gtk_text_buffer_set_text(buffer, text.c_str(), -1);
}

template<class T, class Compare>
void showTree(Program& program, const BinarySearchTree<T, Compare>& tree) {
    std::string text = tree.toString();
    setText(program.current, text.empty() ? "(пустое дерево)" : text);

    bool clipped;
    auto branches = tree.branches(7, clipped);
    program.drawing.nodes.clear();
    for (const auto& branch : branches) {
        std::string key;
        if constexpr (std::is_same_v<T, Student> || std::is_same_v<T, Teacher>) {
            key = std::to_string(branch.key->id);
        } else if constexpr (std::is_same_v<T, NamedFunction>) {
            key = branch.key->name;
        } else {
            key = valueText(*branch.key);
        }
        program.drawing.nodes.push_back({key, branch.depth, branch.left, branch.right});
    }
    refreshDrawing(program.drawing, clipped);
}

template<class T, class Compare>
void update(Program& program, BinarySearchTree<T, Compare>& tree, Command command) {
    const char* key = gtk_editable_get_text(GTK_EDITABLE(program.key));
    const char* extra = gtk_editable_get_text(GTK_EDITABLE(program.extra));
    std::string format = gtk_editable_get_text(GTK_EDITABLE(program.format));
    if (format.empty()) {
        format = "{K}(L)[R]";
    }

    std::string message = execute(tree, command, key, extra, format);
    setText(program.result, message.empty() ? "(пустое дерево)" : message);
    showTree(program, tree);
}

void onButton(GtkButton* button, gpointer data) {
    Program& program = *static_cast<Program*>(data);
    auto command = static_cast<Command>(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "command")));
    try {
        switch (gtk_drop_down_get_selected(program.type)) {
            case 0: update(program, program.integers, command); break;
            case 1: update(program, program.realNumbers, command); break;
            case 2: update(program, program.complexNumbers, command); break;
            case 3: update(program, program.strings, command); break;
            case 4: update(program, program.functions, command); break;
            case 5: update(program, program.students, command); break;
            case 6: update(program, program.teachers, command); break;
        }
    } catch (const std::exception& error) {
        setText(program.result, std::string("Ошибка: ") + error.what());
    }
}

void onTypeChanged(GObject*, GParamSpec*, gpointer data) {
    Program& p = *static_cast<Program*>(data);
    const char* example = "Введите ключ";
    switch (gtk_drop_down_get_selected(p.type)) {
        case 0: showTree(p, p.integers); break;
        case 1: showTree(p, p.realNumbers); break;
        case 2: showTree(p, p.complexNumbers); example = "(3.5,-2)"; break;
        case 3: showTree(p, p.strings); break;
        case 4: showTree(p, p.functions); example = "increment, twice или square"; break;
        case 5: showTree(p, p.students); example = "17 \"Иванов Иван\" \"2005-09-10\""; break;
        case 6: showTree(p, p.teachers); example = "5 \"Петров Петр\" \"1980-03-21\""; break;
    }
    gtk_entry_set_placeholder_text(p.key, example);
    setText(p.result, "");
}

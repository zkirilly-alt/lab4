#include "button_actions.hpp"
#include "dynamic_array.hpp"

#include <algorithm>
#include <concepts>
#include <limits>
#include <numeric>
#include <random>
#include <unordered_map>

template<std::default_initializable T>
T readValue(const std::string& text) {
    if constexpr (std::same_as<T, std::string>) {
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

template<class T>
std::string keyInput(const T& value) {
    if constexpr (std::same_as<T, NamedFunction>) {
        return value.name;
    } else {
        return valueText(value);
    }
}

using Visits = std::unordered_map<std::string, int>;

void generateIntegers(BinarySearchTree<int>& tree, const std::string& countText,
                      const std::string& seedText) {
    int count = readValue<int>(countText);
    if (count < 1 || count > 100000) {
        throw std::invalid_argument("Число ключей должно быть от 1 до 100000");
    }
    const long long seed = seedText.empty() ? 1 : readValue<long long>(seedText);
    if (seed < 0 || seed > std::numeric_limits<unsigned>::max()) {
        throw std::invalid_argument("Начальное число генератора вне допустимого диапазона");
    }

    DynamicArray<int> numbers(count);
    std::iota(numbers.begin(), numbers.end(), 1);
    std::mt19937 random(static_cast<unsigned>(seed));
    std::ranges::shuffle(numbers, random);

    BinarySearchTree<int> generated;
    for (int number : numbers) {
        generated.insert(number);
    }
    tree = std::move(generated);
}

template<std::semiregular T, KeyOrder<T> Compare>
std::string execute(Program& program, BinarySearchTree<T, Compare>& tree, Command command, const std::string& key,
                    const std::string& extra, const std::string& format, Visits& visits) {
    using Tree = BinarySearchTree<T, Compare>;
    using enum Command;
    int visitCount = 0;
    auto observe = [&](const T& keyValue) {
        visits.try_emplace(keyInput(keyValue), ++visitCount);
    };
    auto publish = [&](auto result) {
        auto text = result.toString(format);
        program.results.push_back(std::move(result));
        return text;
    };
    switch (command) {
        case Insert: {
            const T value = readValue<T>(key);
            const bool inserted = tree.insert(value);
            observe(value);
            return inserted ? "Ключ добавлен" : "Такой ключ уже есть";
        }
        case Find:
            return tree.contains(readValue<T>(key), observe) ? "Ключ найден" : "Ключ не найден";
        case Remove:
            return tree.remove(readValue<T>(key)) ? "Ключ удалён" : "Ключ не найден";
        case Balance:
            tree.balance();
            return "Дерево сбалансировано";
        case Map:
            return publish(tree.map([&](const T& value) { observe(value); return extra + valueText(value); }));
        case Where: {
            T limit = readValue<T>(key);
            Compare less;
            return publish(tree.where([&](const T& value) { observe(value); return !less(value, limit); }));
        }
        case Reduce:
            if constexpr (std::same_as<T, int>) {
                return valueText(tree.reduce(0LL, [&](long long sum, int value) { observe(value); return sum + value; }));
            } else if constexpr (std::same_as<T, double>) {
                return valueText(tree.reduce(0.0L, [&](long double sum, double value) { observe(value); return sum + value; }));
            } else if constexpr (std::same_as<T, std::complex<double>>) {
                return valueText(tree.reduce(T{}, [&](T sum, const T& value) { observe(value); return sum + value; }));
            } else {
                auto count = tree.reduce(0, [&](int total, const T& value) { observe(value); return total + 1; });
                return "Число узлов: " + std::to_string(count);
            }
        case Thread: {
            tree.threadInOrder();
            std::string result;
            for (const T& value : tree.threadedValues()) {
                observe(value);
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
            return publish(tree.subtree(readValue<T>(key)));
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
            if constexpr (std::same_as<T, int>) {
                generateIntegers(tree, key, extra);
                return "Создано дерево из " + key + " ключей";
            }
            throw std::invalid_argument("Выберите тип «Целые числа»");
        case Call:
            if constexpr (std::same_as<T, NamedFunction>) {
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

void visitTree(Program& p, int id, auto action) {
    switch (id) {
        case 0: action(p.integers); break;
        case 1: action(p.realNumbers); break;
        case 2: action(p.complexNumbers); break;
        case 3: action(p.strings); break;
        case 4: action(p.functions); break;
        case 5: action(p.students); break;
        case 6: action(p.teachers); break;
        default: std::visit(action, p.results[id - keyTypeCount]); break;
    }
}

template<std::semiregular T, KeyOrder<T> Compare>
void addTreeDrawing(Program& program, int id, const BinarySearchTree<T, Compare>& tree, bool& clipped) {
    bool treeClipped;
    const auto branches = tree.branches(7, treeClipped);
    if (id < keyTypeCount) {
        if (!branches.empty()) {
            program.used[id] = true;
        }
        if (!program.used[id]) {
            return;
        }
    }
    clipped = clipped || treeClipped;
    const int first = static_cast<int>(program.drawing.nodes.size());
    const int count = static_cast<int>(branches.size());
    program.drawing.trees.push_back({id, first, count});
    for (const auto& branch : branches) {
        std::string key;
        if constexpr (std::same_as<T, Student> || std::same_as<T, Teacher>) {
            key = std::to_string(branch.key->id);
        } else if constexpr (std::same_as<T, NamedFunction>) {
            key = branch.key->name;
        } else if constexpr (std::same_as<T, std::string>) {
            key = branch.key->empty() ? "\"\"" : *branch.key;
        } else {
            key = valueText(*branch.key);
        }
        const int left = branch.left < 0 ? -1 : first + branch.left;
        const int right = branch.right < 0 ? -1 : first + branch.right;
        program.drawing.nodes.push_back({key, branch.depth, left, right, keyInput(*branch.key)});
    }
}

void showTrees(Program& p) {
    p.drawing.activeTree = p.activeTree;
    p.drawing.selectedNode = -1;
    p.drawing.treeSelected = false;
    p.drawing.nodes.clear();
    p.drawing.trees.clear();
    bool clipped = false;
    const int count = keyTypeCount + static_cast<int>(p.results.size());
    for (int id = 0; id < count; ++id) {
        visitTree(p, id, [&](const auto& tree) { addTreeDrawing(p, id, tree, clipped); });
    }
    visitTree(p, p.activeTree, [&](const auto& tree) {
        const auto text = tree.toString();
        setText(p.current, text.empty() ? "(пустое дерево)" : text);
    });
    refreshDrawing(p.drawing, clipped);
}

int treeType(const Program& p, int id) {
    return id < keyTypeCount ? id : static_cast<int>(p.results[id - keyTypeCount].index());
}

void onDrawingPressed(GtkGestureClick*, int, double x, double y, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    auto& drawing = p.drawing;
    auto* area = GTK_WIDGET(drawing.area);
    const int width = gtk_widget_get_width(area);
    const double spacing = drawingSpacing(drawing, width);
    double center = firstCenter(drawing, width);
    int treeId = -1;
    int localNode = -1;
    for (const auto& tree : drawing.trees) {
        const int columns = std::max(1, tree.count);
        const double left = center - spacing / 2;
        if (y >= 0 && y < gtk_widget_get_height(area) &&
            x >= left && x < left + columns * spacing) {
            treeId = tree.id;
            for (int i = 0; i < tree.count; ++i) {
                const double dx = x - (center + i * spacing);
                const double dy = y - nodeY(drawing.nodes[tree.first + i]);
                if (dx * dx + dy * dy <= 26 * 26) {
                    localNode = i;
                    break;
                }
            }
            break;
        }
        center += (columns + 1) * spacing;
    }

    drawing.selectedNode = -1;
    drawing.treeSelected = false;
    if (treeId >= 0) {
        if (p.activeTree != treeId) {
            gtk_label_set_text(GTK_LABEL(drawing.feedback), "");
            gtk_widget_set_tooltip_text(drawing.feedback, nullptr);
            setText(p.result, "");
        }
        p.activeTree = treeId;
        const auto type = static_cast<guint>(treeType(p, treeId));
        if (gtk_drop_down_get_selected(p.type) == type) {
            showTrees(p);
        } else {
            gtk_drop_down_set_selected(p.type, type);
        }
        drawing.treeSelected = true;
        for (const auto& tree : drawing.trees) {
            if (tree.id == treeId && localNode >= 0) {
                drawing.selectedNode = tree.first + localNode;
                gtk_editable_set_text(GTK_EDITABLE(p.key), drawing.nodes[drawing.selectedNode].input.c_str());
                break;
            }
        }
    }
    gtk_widget_queue_draw(area);
}

template<std::semiregular T, KeyOrder<T> Compare>
std::string update(Program& program, BinarySearchTree<T, Compare>& tree, Command command, Visits& visits) {
    const char* key = gtk_editable_get_text(GTK_EDITABLE(program.key));
    const char* extra = gtk_editable_get_text(GTK_EDITABLE(program.extra));
    std::string format = gtk_editable_get_text(GTK_EDITABLE(program.format));
    if (format.empty()) {
        format = "{K}(L)[R]";
    }

    return execute(program, tree, command, key, extra, format, visits);
}

struct InputField {
    const char* label = nullptr;
    const char* example = nullptr;
};

struct OperationInputs {
    InputField key;
    InputField extra;
    bool format = false;
};

const char* keyExample(int type) {
    constexpr std::array examples{
        "42", "3.5", "(3.5,-2)", "яблоко", "square",
        "17 \"Иванов Иван\" \"2005-09-10\"", "5 \"Петров Петр\" \"1980-03-21\""
    };
    return examples[type];
}

const char* treeExample(int type) {
    constexpr std::array examples{
        "{42}()[]", "{3.5}()[]", "{(3.5,-2)}()[]", "{\"яблоко\"}()[]", "{\"square\"}()[]",
        "{17 \"Иванов Иван\" \"2005-09-10\"}()[]", "{5 \"Петров Петр\" \"1980-03-21\"}()[]"
    };
    return examples[type];
}

OperationInputs inputsFor(Command command, int type) {
    const InputField key{"Ключ", keyExample(type)};
    const InputField path{"Путь", "ЛП"};
    const InputField serialized{"Строка дерева", treeExample(type)};
    using enum Command;
    switch (command) {
        case Insert: case Find: case Remove: return {key, {}};
        case Subtree: return {key, {}, true};
        case Where: return {{"Нижняя граница", key.example}, {}, true};
        case Map: return {{}, {"Префикс", "новый_"}, true};
        case Save: return {{}, {}, true};
        case Load: case Merge: case FindSubtree: return {{}, serialized, true};
        case Path: return {{}, path};
        case RelativePath: return {{"Начальный ключ", key.example}, path};
        case Generate: return {{"Количество узлов", "10"}, {"Число генератора (необязательно)", "1"}};
        case Call: return {{"Имя функции", key.example}, {"Аргумент", "5"}};
        default: return {};
    }
}

void showInput(GtkEntry* entry, int row, InputField field) {
    auto* widget = GTK_WIDGET(entry);
    auto* grid = GTK_GRID(gtk_widget_get_parent(widget));
    auto* label = gtk_grid_get_child_at(grid, 0, row);
    gtk_widget_set_visible(widget, field.label != nullptr);
    gtk_widget_set_visible(label, field.label != nullptr);
    if (field.label) {
        gtk_label_set_text(GTK_LABEL(label), field.label);
        const auto example = std::string("Например, ") + field.example + " · Enter выполняет действие";
        gtk_entry_set_placeholder_text(entry, example.c_str());
    }
}

void showInputs(Program& p, const OperationInputs& inputs) {
    showInput(p.key, 1, inputs.key);
    showInput(p.extra, 2, inputs.extra);
    showInput(p.format, 3, inputs.format ? InputField{"Формат обхода", "{К}(Л)[П]"} : InputField{});
}

void showFeedback(Program& p, const std::string& action, const std::string& message,
                  const std::string& detail = {}) {
    setText(p.result, message);
    const auto summary = action + " — " + (detail.empty() ? message.substr(0, message.find('\n')) : detail);
    gtk_label_set_text(GTK_LABEL(p.drawing.feedback), summary.c_str());
    gtk_widget_set_tooltip_text(p.drawing.feedback, summary.c_str());
}

void onButton(GtkButton* button, gpointer data) {
    Program& program = *static_cast<Program*>(data);
    auto command = static_cast<Command>(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "command")));
    program.inputAction = button;
    const auto inputs = inputsFor(command, treeType(program, program.activeTree));
    showInputs(program, inputs);
    const std::string action = gtk_button_get_label(button);
    for (auto& node : program.drawing.nodes) {
        node.visit = 0;
    }
    try {
        Visits visits;
        std::string message;
        if (command == Command::Remove && program.drawing.treeSelected) {
            const int treeId = program.activeTree;
            if (program.drawing.selectedNode >= 0) {
                const std::string selectedKey = program.drawing.nodes[program.drawing.selectedNode].input;
                bool removed = false;
                visitTree(program, treeId, [&]<std::semiregular T, KeyOrder<T> Compare>(
                    BinarySearchTree<T, Compare>& tree) {
                    removed = tree.remove(readValue<T>(selectedKey));
                });
                message = removed ? "Ключ удалён" : "Ключ не найден";
            } else {
                if (treeId < keyTypeCount) {
                    visitTree(program, treeId, [](auto& tree) { tree.clear(); });
                    program.used[treeId] = false;
                } else {
                    const int index = treeId - keyTypeCount;
                    const int type = treeType(program, treeId);
                    for (int i = index; i + 1 < static_cast<int>(program.results.size()); ++i) {
                        program.results[i] = std::move(program.results[i + 1]);
                    }
                    program.results.pop_back();
                    program.activeTree = type;
                    gtk_drop_down_set_selected(program.type, static_cast<guint>(type));
                }
                message = "Дерево удалено";
            }
            showTrees(program);
            showFeedback(program, action, message);
            return;
        }
        visitTree(program, program.activeTree, [&](auto& tree) { message = update(program, tree, command, visits); });
        showTrees(program);
        for (const auto& tree : program.drawing.trees) {
            if (tree.id == program.activeTree) {
                for (int i = tree.first; i < tree.first + tree.count; ++i) {
                    auto& node = program.drawing.nodes[i];
                    if (const auto entry = visits.find(node.input); entry != visits.end()) {
                        node.visit = entry->second;
                    }
                }
            }
        }
        std::string detail;
        if (command == Command::Thread) {
            detail = message.empty() ? "Дерево пустое" : "Порядок показан числами у узлов";
        } else if (command == Command::Map || command == Command::Where || command == Command::Subtree) {
            detail = message.empty() ? "Рядом добавлено пустое дерево" : "Рядом добавлено новое дерево";
        }
        showFeedback(program, action, message.empty() ? "(пустое дерево)" : message, detail);
    } catch (const std::exception& error) {
        std::string message = std::string("Ошибка: ") + error.what();
        for (const auto& field : {inputs.key, inputs.extra}) {
            if (field.label) {
                message += ". ";
                message += field.label;
                message += " — например, ";
                message += field.example;
            }
        }
        showFeedback(program, action, message);
        if (inputs.key.label) {
            gtk_widget_grab_focus(GTK_WIDGET(program.key));
        } else if (inputs.extra.label) {
            gtk_widget_grab_focus(GTK_WIDGET(program.extra));
        }
        gtk_widget_queue_draw(GTK_WIDGET(program.drawing.area));
    }
}

void onInputActivated(GtkEntry*, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    if (p.inputAction && gtk_widget_get_visible(GTK_WIDGET(p.inputAction))) {
        onButton(p.inputAction, &p);
    }
}

void onTypeChanged(GObject*, GParamSpec*, gpointer data) {
    Program& p = *static_cast<Program*>(data);
    auto* fields = gtk_widget_get_parent(GTK_WIDGET(p.type));
    auto* buttons = gtk_widget_get_next_sibling(fields);
    for (auto* button = gtk_widget_get_first_child(buttons); button;
         button = gtk_widget_get_next_sibling(button)) {
        const int typeIndex = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "type")) - 1;
        const guint selected = gtk_drop_down_get_selected(p.type);
        gtk_widget_set_visible(button, typeIndex == -1 || (typeIndex >= 0 && static_cast<guint>(typeIndex) == selected));
    }
    if (!p.inputAction || !gtk_widget_get_visible(GTK_WIDGET(p.inputAction))) {
        p.inputAction = GTK_BUTTON(gtk_grid_get_child_at(GTK_GRID(buttons), 0, 0));
    }
    const auto selectedType = static_cast<int>(gtk_drop_down_get_selected(p.type));
    if (selectedType >= 0 && selectedType < keyTypeCount && treeType(p, p.activeTree) != selectedType) {
        p.activeTree = selectedType;
    }
    showTrees(p);
    showInputs(p, inputsFor(static_cast<Command>(GPOINTER_TO_INT(
        g_object_get_data(G_OBJECT(p.inputAction), "command"))), treeType(p, p.activeTree)));
    setText(p.result, "");
    gtk_label_set_text(GTK_LABEL(p.drawing.feedback), "");
}

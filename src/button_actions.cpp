#include "button_actions.hpp"
#include "dynamic_array.hpp"

#include <algorithm>
#include <cmath>
#include <concepts>
#include <limits>
#include <memory>
#include <numeric>
#include <random>
#include <unordered_map>
#include <utility>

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

BinarySearchTree<int> generateIntegers(const std::string& countText, const std::string& seedText) {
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
    return generated;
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
        case FindSubtree: {
            const auto candidate = Tree::fromString(extra, format);
            if (!tree.containsSubtree(candidate)) {
                return "Поддерево не найдено";
            }
            for (const auto& value : candidate.traverse("LKR")) {
                observe(value);
            }
            return "Поддерево найдено";
        }
        case Merge:
            tree = tree.merge(Tree::fromString(extra, format));
            return "Деревья объединены";
        case Path:
            return valueText(tree.atPath(extra));
        case RelativePath:
            return valueText(tree.atPath(readValue<T>(key), extra));
        case Generate:
            if constexpr (std::same_as<T, int>) {
                program.results.push_back(generateIntegers(key, extra));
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
void addTreeDrawing(Program& program, int id, const BinarySearchTree<T, Compare>& tree) {
    const auto branches = tree.branches();
    if (id < keyTypeCount) {
        if (!branches.empty()) {
            program.used[id] = true;
        }
        if (!program.used[id]) {
            return;
        }
    }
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

void updateActionVisibility(Program& p);

void showTrees(Program& p) {
    p.drawing.activeTree = p.activeTree;
    p.drawing.selectedNode = -1;
    p.drawing.treeSelected = false;
    p.drawing.nodes.clear();
    p.drawing.trees.clear();
    const int count = keyTypeCount + static_cast<int>(p.results.size());
    for (int id = 0; id < count; ++id) {
        visitTree(p, id, [&](const auto& tree) { addTreeDrawing(p, id, tree); });
    }
    if (p.activeTree >= 0) {
        visitTree(p, p.activeTree, [&](const auto& tree) {
            const auto text = tree.toString();
            setText(p.current, text.empty() ? "(пустое дерево)" : text);
        });
    } else {
        setText(p.current, "");
    }
    refreshDrawing(p.drawing);
    updateActionVisibility(p);
}

int treeType(const Program& p, int id) {
    if (id < 0) {
        return static_cast<int>(gtk_drop_down_get_selected(p.type));
    }
    return id < keyTypeCount ? id : static_cast<int>(p.results[id - keyTypeCount].index());
}

bool unselectTree(DynamicArray<int>& selected, int treeId) {
    auto* found = std::ranges::find(selected, treeId);
    if (found == selected.end()) {
        return false;
    }
    std::move(found + 1, selected.end(), found);
    selected.pop_back();
    return true;
}

void selectDrawing(Program& p, double x, double y, bool toggle, bool context) {
    auto& drawing = p.drawing;
    gtk_popover_popdown(drawing.contextMenu);
    auto* area = GTK_WIDGET(drawing.area);
    int width = gtk_widget_get_width(area);
    int height = gtk_widget_get_height(area);
    if (drawing.zoom != 1.0) {
        auto* horizontal = gtk_scrolled_window_get_hadjustment(drawing.scroll);
        auto* vertical = gtk_scrolled_window_get_vadjustment(drawing.scroll);
        width = drawingExtent(drawing, std::max(gtk_adjustment_get_page_size(horizontal),
            static_cast<double>(gtk_drawing_area_get_content_width(drawing.area))));
        height = drawingExtent(drawing, std::max(gtk_adjustment_get_page_size(vertical),
            static_cast<double>(gtk_drawing_area_get_content_height(drawing.area))));
        x = drawingCoordinate(drawing, x);
        y = drawingCoordinate(drawing, y);
    }
    const double spacing = drawingSpacing(drawing, width);
    double center = firstCenter(drawing, width);
    int treeId = -1;
    int localNode = -1;
    for (const auto& tree : drawing.trees) {
        const int columns = std::max(1, tree.count);
        const double left = center - spacing / 2;
        if (y >= 0 && y < height &&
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

    if (!context && treeId >= 0) {
        auto& selected = drawing.selectedTrees;
        if (toggle) {
            if (!unselectTree(selected, treeId)) {
                selected.push_back(treeId);
            } else {
                treeId = p.activeTree;
                if (std::ranges::find(selected, treeId) == selected.end()) {
                    treeId = selected.empty() ? -1 : selected.back();
                }
                if (treeId < 0) {
                    p.activeTree = -1;
                    showTrees(p);
                    return;
                }
            }
            localNode = -1;
        } else {
            selected.clear();
            selected.push_back(treeId);
        }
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

void onDrawingPressed(GtkGestureClick* gesture, int, double x, double y, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    auto* controller = gesture ? GTK_EVENT_CONTROLLER(gesture) : nullptr;
    const auto state = controller && gtk_event_controller_get_current_event(controller)
        ? gtk_event_controller_get_current_event_state(controller)
        : gesture ? p.modifiers : GdkModifierType{};
    selectDrawing(p, x, y, (state & GDK_CONTROL_MASK) != 0, false);
}

void onDrawingMotion(GtkEventControllerMotion*, double x, double y, gpointer data) {
    auto& drawing = static_cast<Program*>(data)->drawing;
    drawing.pointerX = x - gtk_adjustment_get_value(gtk_scrolled_window_get_hadjustment(drawing.scroll));
    drawing.pointerY = y - gtk_adjustment_get_value(gtk_scrolled_window_get_vadjustment(drawing.scroll));
}

void zoomScrollAxis(GtkAdjustment* axis, double pointer, double ratio, int contentSize) {
    const double page = gtk_adjustment_get_page_size(axis);
    const double offset = (gtk_adjustment_get_value(axis) + pointer) * ratio - pointer;
    gtk_adjustment_configure(axis, offset, 0, std::max(page, static_cast<double>(contentSize)),
        gtk_adjustment_get_step_increment(axis), gtk_adjustment_get_page_increment(axis), page);
}

gboolean onDrawingScroll(GtkEventControllerScroll* scroll, double, double dy, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    auto* controller = GTK_EVENT_CONTROLLER(scroll);
    const auto state = gtk_event_controller_get_current_event(controller)
        ? gtk_event_controller_get_current_event_state(controller) : p.modifiers;
    if ((state & GDK_CONTROL_MASK) == 0 || dy == 0) {
        return false;
    }

    auto& drawing = p.drawing;
    const double next = std::clamp(drawing.zoom * std::pow(1.2, -dy), 0.25, 3.0);
    if (next != drawing.zoom) {
        const double ratio = next / drawing.zoom;
        drawing.zoom = next;
        resizeDrawing(drawing);
        zoomScrollAxis(gtk_scrolled_window_get_hadjustment(drawing.scroll), drawing.pointerX, ratio,
            gtk_drawing_area_get_content_width(drawing.area));
        zoomScrollAxis(gtk_scrolled_window_get_vadjustment(drawing.scroll), drawing.pointerY, ratio,
            gtk_drawing_area_get_content_height(drawing.area));
    }
    return true;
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
    const char* hint = "Enter выполняет действие · Esc возвращает к вставке";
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
        case Insert: return {{"Ключ", key.example, "Enter добавляет ключ"}, {}};
        case Find: case Remove: return {key, {}};
        case Subtree: return {key, {}, true};
        case Where: return {{"Нижняя граница", key.example}, {}, true};
        case Map: return {{}, {"Префикс", "новый_"}, true};
        case Save: return {{}, {}, true};
        case Load: case Merge: return {{}, serialized, true};
        case FindSubtree: return {{}, {"Строка поддерева", serialized.example, "Enter запускает поиск"}, true};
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
        const auto example = std::string("Например, ") + field.example + " · " + field.hint;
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

void resetInput(Program& p) {
    p.inputAction = Command::Insert;
    p.inputAllowsGroup = true;
    p.inputActionName = "Вставить";
    showInputs(p, inputsFor(p.inputAction, treeType(p, p.activeTree)));
}

OperationInputs prepareInput(Program& program, Command command, const std::string& action) {
    program.inputAction = command;
    program.inputActionName = action;
    const auto inputs = inputsFor(command, treeType(program, program.activeTree));
    showInputs(program, inputs);
    return inputs;
}

bool groupIncludes(const Program& program, int id) {
    const auto& selected = program.drawing.selectedTrees;
    return selected.size() > 1 && std::ranges::find(selected, id) != selected.end();
}

void applyVisits(TreeDrawing& drawing, const DrawnTree& tree, const Visits& visits) {
    for (int i = tree.first; i < tree.first + tree.count; ++i) {
        auto& node = drawing.nodes[i];
        if (const auto entry = visits.find(node.input); entry != visits.end()) {
            node.visit = entry->second;
        }
    }
}

struct GroupTarget {
    int id;
    int position;
    bool empty;
};

void runForSelectedTrees(Program& program, Command command, const std::string& action) {
    auto& drawing = program.drawing;
    DynamicArray<GroupTarget> targets;
    DynamicArray<Visits> highlights(keyTypeCount + program.results.size());
    int position = 0;
    for (const auto& drawn : drawing.trees) {
        ++position;
        if (groupIncludes(program, drawn.id)) {
            targets.push_back({drawn.id, position, drawn.count == 0});
        } else {
            for (int i = drawn.first; i < drawn.first + drawn.count; ++i) {
                const auto& node = drawing.nodes[i];
                if (node.visit > 0) {
                    highlights[drawn.id].emplace(node.input, node.visit);
                }
            }
        }
    }

    const std::string key = command == Command::Remove && drawing.selectedNode >= 0
        ? drawing.nodes[drawing.selectedNode].input
        : gtk_editable_get_text(GTK_EDITABLE(program.key));
    const std::string extra = gtk_editable_get_text(GTK_EDITABLE(program.extra));
    std::string format = gtk_editable_get_text(GTK_EDITABLE(program.format));
    if (format.empty()) {
        format = "{K}(L)[R]";
    }

    auto* types = GTK_STRING_LIST(gtk_drop_down_get_model(program.type));
    std::string report;
    for (const auto& target : targets) {
        const int id = target.id;
        const int type = treeType(program, id);
        if (!report.empty()) {
            report += '\n';
        }
        report += "Дерево " + std::to_string(target.position) + " (" +
            gtk_string_list_get_string(types, static_cast<guint>(type)) + "): ";

        std::string message;
        if (command == Command::Generate && type != 0) {
            message = "Пропущено: генерация доступна для целых чисел";
        } else if (command == Command::Call && type != 4) {
            message = "Пропущено: вызов доступен для функций";
        } else if (command == Command::Balance && target.empty) {
            message = "Пустое дерево пропущено";
        } else {
            try {
                visitTree(program, id, [&](auto& tree) {
                    message = execute(program, tree, command, key, extra, format, highlights[id]);
                });
            } catch (const std::exception& error) {
                message = (command == Command::Remove ? std::string("Пропущено: ") : std::string("Ошибка: ")) +
                    error.what();
                const auto inputs = inputsFor(command, type);
                for (const auto& field : {inputs.key, inputs.extra}) {
                    if (field.label) {
                        message += std::string(". ") + field.label + " — например, " + field.example;
                    }
                }
            }
        }
        report += message.empty() ? "(пустое дерево)" : message;
    }

    showTrees(program);
    for (const auto& drawn : drawing.trees) {
        if (static_cast<std::size_t>(drawn.id) >= highlights.size()) {
            continue;
        }
        applyVisits(drawing, drawn, highlights[drawn.id]);
    }
    showFeedback(program, action, report, "Результаты по деревьям слева направо — внизу");
    gtk_widget_queue_draw(GTK_WIDGET(drawing.area));
}

void runCommand(Program& program, Command command, std::string action, bool allowGroup) {
    if (program.activeTree < 0) {
        showFeedback(program, action, "Выберите дерево");
        return;
    }
    const auto inputs = prepareInput(program, command, action);
    program.inputAllowsGroup = allowGroup;
    if (!inputs.key.label && !inputs.extra.label && !inputs.format) {
        resetInput(program);
    }
    if (allowGroup && program.drawing.selectedTrees.size() > 1) {
        if (command == Command::Remove && program.drawing.selectedNode < 0 &&
            std::string_view(gtk_editable_get_text(GTK_EDITABLE(program.key))).find_first_not_of(" \t\r\n") ==
                std::string_view::npos) {
            showFeedback(program, action, "Выберите или введите ключ");
            gtk_widget_grab_focus(GTK_WIDGET(program.key));
            return;
        }
        runForSelectedTrees(program, command, action);
        return;
    }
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
                auto& selected = program.drawing.selectedTrees;
                unselectTree(selected, treeId);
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
                    for (int& id : selected) {
                        if (id > treeId) {
                            --id;
                        }
                    }
                    program.activeTree = type;
                }
                if (!selected.empty()) {
                    program.activeTree = selected.back();
                }
                gtk_drop_down_set_selected(program.type, static_cast<guint>(treeType(program, program.activeTree)));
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
                applyVisits(program.drawing, tree, visits);
            }
        }
        std::string detail;
        if (command == Command::Thread) {
            detail = message.empty() ? "Дерево пустое" : "Порядок показан числами у узлов";
        } else if (command == Command::Generate || command == Command::Map ||
                   command == Command::Where || command == Command::Subtree) {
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

struct PendingTreeDeletion {
    Program& program;
    DynamicArray<int> targets;
};

void deleteSelectedTrees(const PendingTreeDeletion& pending) {
    auto& p = pending.program;
    const auto& targets = pending.targets;
    auto isTarget = [&](int id) { return std::ranges::find(targets, id) != targets.end(); };

    std::string report;
    int position = 0;
    for (const auto& drawn : p.drawing.trees) {
        ++position;
        if (!isTarget(drawn.id)) {
            continue;
        }
        if (!report.empty()) {
            report += '\n';
        }
        report += "Дерево " + std::to_string(position) + ": удалено";
        if (drawn.id < keyTypeCount) {
            visitTree(p, drawn.id, [](auto& tree) { tree.clear(); });
            p.used[drawn.id] = false;
        }
    }

    std::size_t kept = 0;
    for (std::size_t i = 0; i < p.results.size(); ++i) {
        if (!isTarget(keyTypeCount + static_cast<int>(i))) {
            if (kept != i) {
                p.results[kept] = std::move(p.results[i]);
            }
            ++kept;
        }
    }
    while (p.results.size() > kept) {
        p.results.pop_back();
    }
    p.drawing.selectedTrees.clear();
    p.activeTree = -1;
    showTrees(p);
    resetInput(p);
    showFeedback(p, "Удалить выбранные деревья", report, "Результаты удаления — внизу");
}

void confirmTreeDeletion(Program& p) {
    auto* dialog = GTK_WINDOW(gtk_window_new());
    auto* parent = GTK_WINDOW(gtk_widget_get_root(GTK_WIDGET(p.drawing.area)));
    gtk_window_set_transient_for(dialog, parent);
    gtk_window_set_modal(dialog, true);
    gtk_window_set_destroy_with_parent(dialog, true);
    gtk_window_set_title(dialog, "Удалить выбранные деревья");

    auto* content = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 12));
    gtk_window_set_child(dialog, GTK_WIDGET(content));
    gtk_widget_set_margin_top(GTK_WIDGET(content), 16);
    gtk_widget_set_margin_bottom(GTK_WIDGET(content), 16);
    gtk_widget_set_margin_start(GTK_WIDGET(content), 16);
    gtk_widget_set_margin_end(GTK_WIDGET(content), 16);
    const auto question = "Удалить выбранные деревья (" + std::to_string(p.drawing.selectedTrees.size()) + ")?";
    gtk_box_append(content, gtk_label_new(question.c_str()));

    auto* buttons = GTK_BOX(gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8));
    gtk_widget_set_halign(GTK_WIDGET(buttons), GTK_ALIGN_END);
    gtk_box_append(content, GTK_WIDGET(buttons));
    auto* cancel = gtk_button_new_with_label("Отмена");
    auto* confirm = gtk_button_new_with_label("Удалить");
    gtk_box_append(buttons, cancel);
    gtk_box_append(buttons, confirm);
    gtk_window_set_default_widget(dialog, cancel);
    gtk_window_set_focus(dialog, cancel);

    auto pending = std::make_unique<PendingTreeDeletion>(p, p.drawing.selectedTrees);
    g_object_set_data_full(G_OBJECT(dialog), "pending-tree-deletion", pending.release(),
        +[](gpointer data) { delete static_cast<PendingTreeDeletion*>(data); });
    g_signal_connect_swapped(cancel, "clicked", G_CALLBACK(gtk_window_destroy), dialog);
    g_signal_connect(confirm, "clicked", G_CALLBACK(+[](GtkButton*, gpointer data) {
        auto* dialog = GTK_WINDOW(data);
        std::unique_ptr<PendingTreeDeletion> pending(static_cast<PendingTreeDeletion*>(
            g_object_steal_data(G_OBJECT(dialog), "pending-tree-deletion")));
        if (pending) {
            deleteSelectedTrees(*pending);
        }
        gtk_window_destroy(dialog);
    }), dialog);
    gtk_window_present(dialog);
}

void onButton(GtkButton* button, gpointer data) {
    auto command = static_cast<Command>(GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "command")));
    auto& p = *static_cast<Program*>(data);
    const bool fromMenu = gtk_widget_is_ancestor(GTK_WIDGET(button), GTK_WIDGET(p.drawing.contextMenu));
    const bool allowGroup = !fromMenu || groupIncludes(p, p.activeTree);
    gtk_popover_popdown(p.drawing.contextMenu);
    if (g_object_get_data(G_OBJECT(button), "remove-group-trees")) {
        confirmTreeDeletion(p);
        return;
    }
    if (command == Command::FindSubtree) {
        p.inputAllowsGroup = allowGroup;
        prepareInput(p, command, gtk_button_get_label(button));
        gtk_editable_set_text(GTK_EDITABLE(p.extra), "");
        showFeedback(p, p.inputActionName, "Введите строку поддерева и нажмите Enter");
        gtk_widget_grab_focus(GTK_WIDGET(p.extra));
        return;
    }
    runCommand(p, command, gtk_button_get_label(button), allowGroup);
}

void onDrawingRightPressed(GtkGestureClick*, int, double x, double y, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    auto* menu = p.drawing.contextMenu;
    selectDrawing(p, x, y, false, true);
    if (!p.drawing.treeSelected) {
        return;
    }

    auto* items = GTK_BOX(gtk_box_new(GTK_ORIENTATION_VERTICAL, 2));
    gtk_popover_set_child(menu, GTK_WIDGET(items));
    auto addAction = [&](const char* label, Command command, bool wholeGroup = false) {
        auto* button = gtk_button_new_with_label(label);
        g_object_set_data(G_OBJECT(button), "command", GINT_TO_POINTER(std::to_underlying(command)));
        if (wholeGroup) {
            g_object_set_data(G_OBJECT(button), "remove-group-trees", GINT_TO_POINTER(1));
        }
        g_signal_connect(button, "clicked", G_CALLBACK(onButton), &p);
        gtk_box_append(items, button);
    };

    using enum Command;
    if (p.drawing.selectedNode >= 0) {
        addAction("Извлечь поддерево", Subtree);
        addAction(groupIncludes(p, p.activeTree) ? "Удалить ключ из выбранных деревьев" : "Удалить узел", Remove);
    } else {
        const auto& trees = p.drawing.trees;
        const auto target = std::ranges::find(trees, p.activeTree, &DrawnTree::id);
        const bool hasNodes = target != trees.end() && target->count > 0;

        if (groupIncludes(p, p.activeTree)) {
            addAction("Балансировка выбранных деревьев", Balance);
        } else if (hasNodes) {
            const char* label = p.drawing.selectedTrees.size() > 1
                ? "Балансировка этого дерева" : "Балансировка";
            addAction(label, Balance);
        }
        if (hasNodes) {
            addAction("Найти поддерево", FindSubtree);
        }
        if (groupIncludes(p, p.activeTree)) {
            const auto label = "Удалить выбранные деревья (" + std::to_string(p.drawing.selectedTrees.size()) + ")";
            addAction(label.c_str(), Remove, true);
        } else {
            addAction("Удалить дерево", Remove);
        }
    }
    const GdkRectangle point{static_cast<int>(x), static_cast<int>(y), 1, 1};
    gtk_popover_set_pointing_to(menu, &point);
    gtk_popover_popup(menu);
}

gboolean onInputEscape(GtkEventControllerKey*, guint key, guint, GdkModifierType, gpointer data) {
    if (key != GDK_KEY_Escape) {
        return false;
    }
    auto& p = *static_cast<Program*>(data);
    if (gtk_widget_get_mapped(GTK_WIDGET(p.drawing.contextMenu))) {
        gtk_popover_popdown(p.drawing.contextMenu);
        return true;
    }
    resetInput(p);
    gtk_widget_grab_focus(GTK_WIDGET(p.key));
    return true;
}

void onInputActivated(GtkEntry* entry, gpointer data) {
    auto& p = *static_cast<Program*>(data);
    if (gtk_widget_get_visible(GTK_WIDGET(entry))) {
        runCommand(p, p.inputAction, p.inputActionName, p.inputAllowsGroup);
    }
}

void updateActionVisibility(Program& p) {
    auto* fields = gtk_widget_get_parent(GTK_WIDGET(p.type));
    auto* buttons = gtk_widget_get_next_sibling(fields);
    for (auto* button = gtk_widget_get_first_child(buttons); button;
         button = gtk_widget_get_next_sibling(button)) {
        const int typeIndex = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(button), "type")) - 1;
        const bool available = p.drawing.selectedTrees.size() > 1
            ? std::ranges::any_of(p.drawing.selectedTrees, [&](int id) { return treeType(p, id) == typeIndex; })
            : static_cast<int>(gtk_drop_down_get_selected(p.type)) == typeIndex;
        gtk_widget_set_visible(button, typeIndex == -1 || available);
    }
}

void onTypeChanged(GObject*, GParamSpec*, gpointer data) {
    Program& p = *static_cast<Program*>(data);
    gtk_popover_popdown(p.drawing.contextMenu);
    const auto selectedType = static_cast<int>(gtk_drop_down_get_selected(p.type));
    if (selectedType >= 0 && selectedType < keyTypeCount && (p.activeTree < 0 || treeType(p, p.activeTree) != selectedType)) {
        p.activeTree = selectedType;
        p.drawing.selectedTrees.clear();
    }
    showTrees(p);
    resetInput(p);
    setText(p.result, "");
    gtk_label_set_text(GTK_LABEL(p.drawing.feedback), "");
}

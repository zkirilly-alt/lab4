#include "app_window.hpp"
#include "button_actions.hpp"
#include "gtk_object.hpp"

#include <gtest/gtest.h>
#include <limits>
#include <memory>
#include <string>
#include <type_traits>

TEST(GtkResources, ReleasesObjectAtScopeExit) {
    gpointer observer = nullptr;

    {
        auto buffer = ownGObject(gtk_text_buffer_new(nullptr));
        observer = buffer.get();
        g_object_add_weak_pointer(G_OBJECT(buffer.get()), &observer);
    }

    EXPECT_EQ(observer, nullptr);
}

class WindowTest : public testing::Test {
protected:
    Program program{};
    GtkWindow* window = nullptr;
    GtkWidget* buttons = nullptr;

    GtkWidget* button(const char* label) {
        for (auto* child = gtk_widget_get_first_child(buttons); child;
             child = gtk_widget_get_next_sibling(child)) {
            if (std::string_view(label) == gtk_button_get_label(GTK_BUTTON(child))) {
                return child;
            }
        }
        ADD_FAILURE() << label;
        return nullptr;
    }

    bool hasButton(const char* label) {
        for (auto* child = gtk_widget_get_first_child(buttons); child;
             child = gtk_widget_get_next_sibling(child)) {
            if (std::string_view(label) == gtk_button_get_label(GTK_BUTTON(child))) {
                return true;
            }
        }
        return false;
    }

    void clickTreeArea(int id) {
        auto* area = GTK_WIDGET(program.drawing.area);
        const int width = gtk_drawing_area_get_content_width(program.drawing.area);
        gtk_widget_allocate(area, width, 144, -1, nullptr);
        const double spacing = drawingSpacing(program.drawing, width);
        double center = firstCenter(program.drawing, width);
        for (const auto& tree : program.drawing.trees) {
            if (tree.id == id) {
                onDrawingPressed(nullptr, 1, center - spacing / 2 + 10, 10, &program);
                return;
            }
            center += ((tree.count == 0 ? 1 : tree.count) + 1) * spacing;
        }
        ADD_FAILURE() << "Tree " << id;
    }

    void clickTreeNode(int id, int localNode) {
        auto* area = GTK_WIDGET(program.drawing.area);
        const int width = gtk_drawing_area_get_content_width(program.drawing.area);
        gtk_widget_allocate(area, width, 144, -1, nullptr);
        const double spacing = drawingSpacing(program.drawing, width);
        double center = firstCenter(program.drawing, width);
        for (const auto& tree : program.drawing.trees) {
            if (tree.id == id && localNode >= 0 && localNode < tree.count) {
                const auto& node = program.drawing.nodes[tree.first + localNode];
                onDrawingPressed(nullptr, 1, center + localNode * spacing, nodeY(node), &program);
                return;
            }
            center += ((tree.count == 0 ? 1 : tree.count) + 1) * spacing;
        }
        ADD_FAILURE() << "Tree " << id << ", node " << localNode;
    }
    void SetUp() override {
        if (!gtk_init_check()) {
            GTEST_SKIP() << "GTK requires a display";
        }
        window = GTK_WINDOW(gtk_window_new());
        fillWindow(window, program);
        auto* box = gtk_window_get_child(window);
        auto* fields = gtk_widget_get_first_child(box);
        buttons = gtk_widget_get_next_sibling(fields);
    }

    void TearDown() override {
        if (window) {
            gtk_window_destroy(window);
        }
    }

    std::string click(const std::string& label, const char* key = "", const char* extra = "") {
        gtk_editable_set_text(GTK_EDITABLE(program.key), key);
        gtk_editable_set_text(GTK_EDITABLE(program.extra), extra);
        GtkWidget* target = label == "Вставить" ? nullptr : button(label.c_str());
        if (label == "Вставить") {
            onInputEscape(nullptr, GDK_KEY_Escape, 0, GdkModifierType{}, &program);
            g_signal_emit_by_name(program.key, "activate");
        } else if (target) {
            g_signal_emit_by_name(target, "clicked");
        }
        return resultText();
    }

    std::string resultText() {
        GtkTextIter start, end;
        gtk_text_buffer_get_bounds(program.result, &start, &end);
        std::unique_ptr<char, decltype(&g_free)> text(
            gtk_text_buffer_get_text(program.result, &start, &end, false), g_free);
        return text.get();
    }
};

TEST_F(WindowTest, InvalidInputKeepsCurrentTree) {
    click("Вставить", "42");

    const auto invalid = click("Вставить", "abc");
    const auto badLoad = click("Загрузить из строки", "", "{2}({3}()[])[]");

    EXPECT_TRUE(std::is_scoped_enum_v<Command>);
    EXPECT_TRUE(invalid.starts_with("Ошибка"));
    EXPECT_TRUE(badLoad.starts_with("Ошибка"));
    EXPECT_EQ(program.integers.toString(), "{42}()[]");
    EXPECT_EQ(program.drawing.nodes.size(), 1u);
}

TEST_F(WindowTest, MissingKeyHasFeedbackBesideDrawing) {
    click("Вставить", "4");
    auto* scroll = gtk_widget_get_ancestor(GTK_WIDGET(program.drawing.area), GTK_TYPE_SCROLLED_WINDOW);
    auto* page = gtk_widget_get_parent(scroll);

    click("Найти ключ", "9");

    auto* feedback = gtk_widget_get_first_child(page);
    ASSERT_TRUE(GTK_IS_LABEL(feedback));
    EXPECT_NE(std::string_view(gtk_label_get_text(GTK_LABEL(feedback))).find("Ключ не найден"),
              std::string_view::npos);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
}

TEST_F(WindowTest, SearchAndTraversalMarkOnlyVisitedNodesOfActiveTree) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    click("where", "6");

    click("Найти ключ", "9");
    const auto& nodes = program.drawing.nodes;
    ASSERT_EQ(nodes.size(), 4u);
    EXPECT_EQ(nodes[0].visit, 0);
    EXPECT_EQ(nodes[1].visit, 1);
    EXPECT_EQ(nodes[2].visit, 2);
    EXPECT_EQ(nodes[3].visit, 0);

    click("Прошивка ЛКП");

    EXPECT_EQ(nodes[0].visit, 1);
    EXPECT_EQ(nodes[1].visit, 2);
    EXPECT_EQ(nodes[2].visit, 3);
    EXPECT_EQ(nodes[3].visit, 0);
}

TEST_F(WindowTest, ShowsOnlyButtonsForSelectedKeyType) {
    auto* find = button("Найти ключ");
    auto* generate = button("Сгенерировать");
    auto* call = button("Вызвать функцию");

    gtk_drop_down_set_selected(program.type, 1);
    const bool realFind = gtk_widget_get_visible(find);
    const bool realGenerate = gtk_widget_get_visible(generate);
    const bool realCall = gtk_widget_get_visible(call);

    gtk_drop_down_set_selected(program.type, 4);
    const bool functionGenerate = gtk_widget_get_visible(generate);
    const bool functionCall = gtk_widget_get_visible(call);
    gtk_drop_down_set_selected(program.type, 0);

    EXPECT_TRUE(realFind);
    EXPECT_FALSE(realGenerate);
    EXPECT_FALSE(realCall);
    EXPECT_FALSE(functionGenerate);
    EXPECT_TRUE(functionCall);
    EXPECT_TRUE(gtk_widget_get_visible(generate));
    EXPECT_FALSE(gtk_widget_get_visible(call));
}

TEST_F(WindowTest, InputFieldsAndErrorsFollowTheOperation) {
    click("Вставить", "42");
    const auto source = program.integers.toString();

    click("Найти ключ", "abc");
    const bool keyVisible = gtk_widget_get_visible(GTK_WIDGET(program.key));
    const bool unusedParameterVisible = gtk_widget_get_visible(GTK_WIDGET(program.extra));
    const bool unusedFormatVisible = gtk_widget_get_visible(GTK_WIDGET(program.format));
    const std::string feedback = gtk_label_get_text(GTK_LABEL(program.drawing.feedback));
    gtk_editable_set_text(GTK_EDITABLE(program.key), "42");
    g_signal_emit_by_name(program.key, "activate");
    const std::string retry = gtk_label_get_text(GTK_LABEL(program.drawing.feedback));
    click("Путь от корня", "", "ЛП");
    const bool pathVisible = gtk_widget_get_visible(GTK_WIDGET(program.extra));
    const std::string pathExample = gtk_entry_get_placeholder_text(program.extra);

    EXPECT_TRUE(keyVisible);
    EXPECT_FALSE(unusedParameterVisible);
    EXPECT_FALSE(unusedFormatVisible);
    EXPECT_NE(feedback.find("42"), std::string::npos);
    EXPECT_NE(retry.find("Ключ найден"), std::string::npos);
    EXPECT_FALSE(gtk_widget_get_visible(GTK_WIDGET(program.key)));
    EXPECT_TRUE(pathVisible);
    EXPECT_NE(pathExample.find("ЛП"), std::string::npos);
    EXPECT_EQ(program.integers.toString(), source);
}

TEST_F(WindowTest, KeyTypesHaveIndependentTrees) {
    click("Вставить", "42");
    gtk_drop_down_set_selected(program.type, 3);
    click("Вставить", "текст");

    gtk_drop_down_set_selected(program.type, 0);

    EXPECT_EQ(program.strings.atPath(""), "текст");
    EXPECT_EQ(program.integers.atPath(""), 42);
    ASSERT_EQ(program.drawing.nodes.size(), 2u);
    EXPECT_EQ(program.drawing.nodes[0].key, "42");
    EXPECT_EQ(program.drawing.nodes[1].key, "текст");
}

TEST_F(WindowTest, SearchPathsAndSubtrees) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");

    const auto found = click("Найти ключ", "2");
    const auto path = click("Путь от корня", "", "Л");
    const auto relative = click("Путь от ключа", "4", "П");
    const auto subtree = click("Извлечь поддерево", "2");

    EXPECT_EQ(found, "Ключ найден");
    EXPECT_EQ(path, "2");
    EXPECT_EQ(relative, "6");
    EXPECT_EQ(subtree, "{2}()[]");
}

TEST_F(WindowTest, FunctionalButtonsAndThreads) {
    click("Вставить", "4");
    click("Вставить", "2");

    const auto mapped = click("map", "", "x");
    const auto filtered = click("where", "3");
    const auto sum = click("reduce");
    const auto order = click("Прошивка ЛКП");

    EXPECT_EQ(mapped, "{\"x4\"}({\"x2\"}()[])[]");
    EXPECT_EQ(filtered, "{4}()[]");
    EXPECT_EQ(sum, "6");
    EXPECT_EQ(order, "2\n4\n");
}

TEST_F(WindowTest, NewTreesStayBesideTheirSource) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    const auto source = program.integers.toString();

    click("map", "", "x");
    click("where", "5");
    click("Извлечь поддерево", "2");

    EXPECT_EQ(program.integers.toString(), source);
    EXPECT_EQ(program.drawing.nodes.size(), 8u);
    EXPECT_GE(gtk_drawing_area_get_content_width(program.drawing.area), 8 * nodeSpacing);
}

TEST_F(WindowTest, ClickSelectsNodesByTreeAndKeepsDataOnEmptySpace) {
    click("Вставить", "4");
    click("where", "4");
    auto* area = GTK_WIDGET(program.drawing.area);
    gtk_widget_allocate(area, 216, 144, -1, nullptr);
    auto controllers = ownGObject(gtk_widget_observe_controllers(area));
    GtkGestureClick* gesture = nullptr;
    for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
        auto item = ownGObject(g_list_model_get_item(controllers.get(), i));
        if (GTK_IS_GESTURE_CLICK(item.get())) {
            gesture = GTK_GESTURE_CLICK(item.get());
            break;
        }
    }

    ASSERT_NE(gesture, nullptr);
    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create(CAIRO_FORMAT_RGB24, 216, 144), cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> cr(cairo_create(surface.get()), cairo_destroy);
    auto nodeColor = [&] {
        drawTree(program.drawing.area, cr.get(), 216, 144, &program.drawing);
        cairo_surface_flush(surface.get());
        const int stride = cairo_image_surface_get_stride(surface.get());
        return cairo_image_surface_get_data(surface.get())[23 * stride + 180 * 4];
    };
    const auto unselectedColor = nodeColor();

    g_signal_emit_by_name(gesture, "pressed", 1, 180.0, 36.0);
    const int selectedResult = program.activeTree;
    const int selectedNode = program.drawing.selectedNode;
    const auto selectedColor = nodeColor();
    const std::string selectedKey = gtk_editable_get_text(GTK_EDITABLE(program.key));
    click("Вставить", "6");
    gtk_widget_allocate(area, 288, 144, -1, nullptr);
    g_signal_emit_by_name(gesture, "pressed", 1, 36.0, 36.0);
    const int selectedSource = program.activeTree;
    const int sourceNode = program.drawing.selectedNode;
    g_signal_emit_by_name(gesture, "pressed", 1, 108.0, 2.0);

    EXPECT_EQ(selectedResult, keyTypeCount);
    EXPECT_EQ(selectedKey, "4");
    EXPECT_EQ(selectedNode, 1);
    EXPECT_NE(selectedColor, unselectedColor);
    EXPECT_EQ(selectedSource, 0);
    EXPECT_EQ(sourceNode, 0);
    EXPECT_EQ(program.drawing.selectedNode, -1);
    EXPECT_EQ(program.activeTree, 0);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[{6}()[]]");
}

TEST_F(WindowTest, InvalidGenerationDoesNotAddOrReplaceTrees) {
    click("Вставить", "42");
    click("where", "42");
    const auto source = program.integers.toString();
    const auto neighbor = std::get<BinarySearchTree<int>>(program.results[0]).toString();

    const auto negativeSeed = click("Сгенерировать", "3", "-1");
    const auto zeroCount = click("Сгенерировать", "0", "1");
    const auto oversizedCount = click("Сгенерировать", "100001", "1");

    EXPECT_TRUE(negativeSeed.starts_with("Ошибка"));
    EXPECT_TRUE(zeroCount.starts_with("Ошибка"));
    EXPECT_TRUE(oversizedCount.starts_with("Ошибка"));
    EXPECT_EQ(program.integers.toString(), source);
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), neighbor);
}

TEST_F(WindowTest, ZeroAndMaximumSeedAreAccepted) {
    const auto maximum = std::to_string(std::numeric_limits<unsigned>::max());

    const auto zeroMessage = click("Сгенерировать", "3", "0");
    const auto maxMessage = click("Сгенерировать", "3", maximum.c_str());

    EXPECT_TRUE(zeroMessage.starts_with("Создано дерево"));
    EXPECT_TRUE(maxMessage.starts_with("Создано дерево"));
    EXPECT_TRUE(program.integers.toString().empty());
    ASSERT_EQ(program.results.size(), 2u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).traverse("ЛКП").size(), 3u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[1]).traverse("ЛКП").size(), 3u);
}

TEST_F(WindowTest, CallsSelectedFunction) {
    gtk_drop_down_set_selected(program.type, 4);
    click("Вставить", "square");

    const auto value = click("Вызвать функцию", "square", "9");

    EXPECT_EQ(value, "81");
}

TEST_F(WindowTest, EmptyStringHasVisibleKey) {
    gtk_drop_down_set_selected(program.type, 3);

    click("Вставить", "");

    ASSERT_EQ(program.drawing.nodes.size(), 1u);
    EXPECT_EQ(program.drawing.nodes[0].key, "\"\"");
}

TEST_F(WindowTest, DeepDrawingRefreshesAfterRemoval) {
    for (const char* key : {"1", "2", "3", "4", "5", "6", "7", "8"}) {
        click("Вставить", key);
    }
    const auto shown = program.drawing.nodes.size();

    click("Удалить", "8");

    EXPECT_EQ(shown, 8u);
    EXPECT_EQ(program.drawing.nodes.size(), 7u);
    EXPECT_EQ(gtk_drawing_area_get_content_width(program.drawing.area), 7 * nodeSpacing);
    EXPECT_EQ(gtk_drawing_area_get_content_height(program.drawing.area), 7 * levelSpacing);
}

TEST_F(WindowTest, ClosingReleasesWindowAndWidgets) {
    gpointer widget = program.key;
    g_object_add_weak_pointer(G_OBJECT(widget), &widget);

    gtk_window_destroy(window);
    window = nullptr;

    EXPECT_EQ(widget, nullptr);
}

TEST_F(WindowTest, DrawsEmptyMessageAndSeparateConnectedNodes) {
    constexpr int width = 216;
    constexpr int height = 144;
    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create(CAIRO_FORMAT_RGB24, width, height), cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> cr(cairo_create(surface.get()), cairo_destroy);
    auto render = [&] {
        drawTree(program.drawing.area, cr.get(), width, height, &program.drawing);
        cairo_surface_flush(surface.get());
    };
    auto pixel = [&](int x, int y) {
        const auto* data = cairo_image_surface_get_data(surface.get());
        const int stride = cairo_image_surface_get_stride(surface.get());
        return data[y * stride + x * 4 + 1];
    };

    render();
    const auto background = pixel(0, 0);
    bool hasText = false;
    for (int y = 52; y < 92; ++y) {
        for (int x = 20; x < 196; ++x) {
            hasText |= pixel(x, y) != background;
        }
    }
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    render();

    EXPECT_TRUE(hasText);
    EXPECT_EQ(cairo_status(cr.get()), CAIRO_STATUS_SUCCESS);
    EXPECT_GT(pixel(108, 20), background);
    EXPECT_GT(pixel(36, 124), background);
    EXPECT_GT(pixel(180, 124), background);
    EXPECT_GT(pixel(71, 72), background);
    EXPECT_GT(pixel(144, 72), background);
    EXPECT_EQ(pixel(108, 108), background);
}

TEST_F(WindowTest, DeleteSelectedResultTreeKeepsOriginalTree) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    const auto source = program.integers.toString();
    click("where", "2");
    clickTreeArea(keyTypeCount);

    const auto message = click("Удалить");

    EXPECT_FALSE(hasButton("Удалить дерево"));
    EXPECT_EQ(message, "Дерево удалено");
    EXPECT_EQ(program.results.size(), 0u);
    EXPECT_EQ(program.activeTree, 0);
    EXPECT_EQ(program.integers.toString(), source);
    ASSERT_EQ(program.drawing.trees.size(), 1u);
    EXPECT_EQ(program.drawing.nodes.size(), 3u);
}

TEST_F(WindowTest, DeleteSelectedSourceTreeKeepsOtherTypes) {
    click("Вставить", "42");
    gtk_drop_down_set_selected(program.type, 3);
    click("Вставить", "яблоко");
    gtk_drop_down_set_selected(program.type, 0);
    clickTreeArea(0);

    const auto message = click("Удалить");

    EXPECT_EQ(message, "Дерево удалено");
    EXPECT_TRUE(program.integers.toString().empty());
    EXPECT_EQ(program.strings.atPath(""), "яблоко");
    EXPECT_TRUE(program.results.empty());
    ASSERT_EQ(program.drawing.nodes.size(), 1u);
    EXPECT_EQ(program.drawing.nodes[0].key, "яблоко");
    ASSERT_EQ(program.drawing.trees.size(), 1u);
    EXPECT_EQ(program.drawing.trees[0].id, 3);
}

TEST_F(WindowTest, DeleteRemovesSelectedNodeInsteadOfTypedKey) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    int rootIndex = -1;
    for (int i = 0; i < static_cast<int>(program.drawing.nodes.size()); ++i) {
        if (program.drawing.nodes[i].key == "4") {
            rootIndex = i;
            break;
        }
    }
    ASSERT_GE(rootIndex, 0);
    clickTreeNode(0, rootIndex);
    ASSERT_TRUE(program.drawing.treeSelected);
    ASSERT_GE(program.drawing.selectedNode, 0);
    EXPECT_EQ(program.drawing.nodes[program.drawing.selectedNode].key, "4");

    const auto message = click("Удалить", "2");

    EXPECT_EQ(message, "Ключ удалён");
    EXPECT_EQ(program.integers.toString(), "{6}({2}()[])[]");
}

TEST_F(WindowTest, EnterInKeyInsertsAndOtherOperationKeepsItsOwnInput) {
    gtk_editable_set_text(GTK_EDITABLE(program.key), "42");
    const std::string hint = gtk_entry_get_placeholder_text(program.key);

    g_signal_emit_by_name(program.key, "activate");
    const std::string feedback = gtk_label_get_text(GTK_LABEL(program.drawing.feedback));
    click("Найти ключ", "9");
    g_signal_emit_by_name(program.key, "activate");

    EXPECT_FALSE(hasButton("Вставить"));
    EXPECT_NE(hint.find("Enter добавляет"), std::string::npos);
    EXPECT_NE(feedback.find("Ключ добавлен"), std::string::npos);
    EXPECT_EQ(program.integers.toString(), "{42}()[]");
}

class ContextMenuTest : public WindowTest {
protected:
    void presentDrawing() {
        gtk_window_present(window);
        while (g_main_context_iteration(nullptr, false)) {
        }
    }

    bool rightClick(double x, double y) {
        auto controllers = ownGObject(gtk_widget_observe_controllers(GTK_WIDGET(program.drawing.area)));
        for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
            auto item = ownGObject(g_list_model_get_item(controllers.get(), i));
            if (GTK_IS_GESTURE_CLICK(item.get()) &&
                gtk_gesture_single_get_button(GTK_GESTURE_SINGLE(item.get())) == GDK_BUTTON_SECONDARY) {
                g_signal_emit_by_name(item.get(), "pressed", 1, x, y);
                return true;
            }
        }
        return false;
    }

    GtkWidget* openPopover(GtkWidget* widget) {
        if (GTK_IS_POPOVER(widget) && gtk_widget_get_mapped(widget)) {
            return widget;
        }
        for (auto* child = gtk_widget_get_first_child(widget); child;
             child = gtk_widget_get_next_sibling(child)) {
            if (auto* menu = openPopover(child)) {
                return menu;
            }
        }
        return nullptr;
    }

    GtkWidget* menuButton(GtkWidget* menu, std::string_view name) {
        auto* items = gtk_popover_get_child(GTK_POPOVER(menu));
        for (auto* item = gtk_widget_get_first_child(items); item;
             item = gtk_widget_get_next_sibling(item)) {
            if (GTK_IS_BUTTON(item) && name == gtk_button_get_label(GTK_BUTTON(item))) {
                return item;
            }
        }
        return nullptr;
    }

    bool hasAction(GtkWidget* widget, std::string_view name) {
        if (!gtk_widget_get_visible(widget)) {
            return false;
        }
        if (GTK_IS_LABEL(widget) && name == gtk_label_get_text(GTK_LABEL(widget))) {
            return true;
        }
        for (auto* child = gtk_widget_get_first_child(widget); child;
             child = gtk_widget_get_next_sibling(child)) {
            if (hasAction(child, name)) {
                return true;
            }
        }
        return false;
    }
};

TEST_F(ContextMenuTest, RightClickSelectsTheNodeInTheOtherTree) {
    click("Вставить", "4");
    click("where", "4");
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double x = firstCenter(drawing, width) + 2 * drawingSpacing(drawing, width);

    const bool handled = rightClick(x, nodeY(drawing.nodes[1]));

    ASSERT_TRUE(handled) << "На схеме нет обработчика правого клика";
    EXPECT_EQ(program.activeTree, keyTypeCount);
    EXPECT_EQ(drawing.selectedNode, 1);
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    EXPECT_TRUE(hasAction(menu, "Удалить узел"));
    EXPECT_TRUE(hasAction(menu, "Извлечь поддерево"));
    EXPECT_FALSE(hasAction(menu, "Удалить дерево"));
    EXPECT_FALSE(hasAction(menu, "Балансировка"));
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
}

TEST_F(ContextMenuTest, RightClickOnTreeAreaOffersTreeActions) {
    click("Вставить", "4");
    click("where", "4");
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double spacing = drawingSpacing(drawing, width);
    const double x = firstCenter(drawing, width) + 2 * spacing - spacing / 2 + 10;

    const bool handled = rightClick(x, 12);

    ASSERT_TRUE(handled) << "На схеме нет обработчика правого клика";
    EXPECT_EQ(program.activeTree, keyTypeCount);
    EXPECT_EQ(drawing.selectedNode, -1);
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    EXPECT_TRUE(hasAction(menu, "Удалить дерево"));
    EXPECT_TRUE(hasAction(menu, "Балансировка"));
    EXPECT_FALSE(hasAction(menu, "Удалить узел"));
    EXPECT_FALSE(hasAction(menu, "Извлечь поддерево"));
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
}

TEST_F(ContextMenuTest, RightClickBetweenTreesDoesNotOpenMenu) {
    click("Вставить", "4");
    click("where", "4");
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double x = firstCenter(drawing, width) + drawingSpacing(drawing, width);

    const bool handled = rightClick(x, 36);

    ASSERT_TRUE(handled) << "На схеме нет обработчика правого клика";
    EXPECT_EQ(openPopover(GTK_WIDGET(window)), nullptr);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
}

TEST_F(ContextMenuTest, FindSubtreeIsOnlyInTreeMenuAndReportsMatch) {
    click("Загрузить из строки", "", "{4}({2}()[])[{6}()[]]");
    const auto source = program.integers.toString();
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double x = firstCenter(drawing, width) - drawingSpacing(drawing, width) / 2 + 10;
    ASSERT_TRUE(rightClick(x, 12));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    EXPECT_FALSE(hasButton("Найти поддерево"));
    ASSERT_TRUE(hasAction(menu, "Найти поддерево"));
    auto* item = menuButton(menu, "Найти поддерево");
    ASSERT_NE(item, nullptr);
    g_signal_emit_by_name(item, "clicked");
    const bool inputShown = gtk_widget_get_visible(GTK_WIDGET(program.extra));
    const std::string example = gtk_entry_get_placeholder_text(program.extra);
    const std::string prompt = gtk_label_get_text(GTK_LABEL(drawing.feedback));
    gtk_editable_set_text(GTK_EDITABLE(program.extra), "{2}()[]");
    g_signal_emit_by_name(program.extra, "activate");

    EXPECT_TRUE(inputShown);
    EXPECT_NE(example.find("{42}()[]"), std::string::npos);
    EXPECT_NE(prompt.find("Введите строку поддерева"), std::string::npos);
    EXPECT_NE(std::string_view(gtk_label_get_text(GTK_LABEL(drawing.feedback))).find("Поддерево найдено"),
              std::string::npos);
    EXPECT_EQ(program.integers.toString(), source);
    ASSERT_EQ(drawing.nodes.size(), 3u);
    EXPECT_EQ(drawing.nodes[0].visit, 1);
    EXPECT_EQ(drawing.nodes[1].visit, 0);
    EXPECT_EQ(drawing.nodes[2].visit, 0);

    gtk_editable_set_text(GTK_EDITABLE(program.extra), "{9}()[]");
    g_signal_emit_by_name(program.extra, "activate");

    EXPECT_NE(std::string_view(gtk_label_get_text(GTK_LABEL(drawing.feedback))).find("Поддерево не найдено"),
              std::string::npos);
    EXPECT_EQ(program.integers.toString(), source);
    EXPECT_EQ(drawing.nodes[0].visit, 0);
}

TEST_F(ContextMenuTest, BalanceIsOnlyInTreeMenuAndUsesSelectedTree) {
    click("Вставить", "4");
    gtk_drop_down_set_selected(program.type, 3);
    click("Загрузить из строки", "", R"({"a"}()[{"b"}()[{"c"}()[]]])");
    gtk_drop_down_set_selected(program.type, 0);
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double spacing = drawingSpacing(drawing, width);
    const double x = firstCenter(drawing, width) + 2 * spacing - spacing / 2 + 10;

    ASSERT_TRUE(rightClick(x, 12));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* item = menuButton(menu, "Балансировка");
    ASSERT_NE(item, nullptr);
    g_signal_emit_by_name(item, "clicked");

    EXPECT_FALSE(hasButton("Балансировка"));
    EXPECT_EQ(program.activeTree, 3);
    EXPECT_EQ(program.strings.toString(), R"({"b"}({"a"}()[])[{"c"}()[]])");
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
}

TEST_F(ContextMenuTest, GenerateMergeBalanceAndRemove) {
    click("Сгенерировать", "3", "7");
    clickTreeArea(keyTypeCount);

    click("Объединить", "", "{4}()[]");
    click("Удалить", "1");
    presentDrawing();
    auto& drawing = program.drawing;
    const int width = gtk_widget_get_width(GTK_WIDGET(drawing.area));
    ASSERT_GT(width, 0);
    const double x = firstCenter(drawing, width) - drawingSpacing(drawing, width) / 2 + 10;
    ASSERT_TRUE(rightClick(x, 12));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* balance = menuButton(menu, "Балансировка");
    ASSERT_NE(balance, nullptr);
    g_signal_emit_by_name(balance, "clicked");
    const auto saved = click("Сохранить в строку");

    EXPECT_EQ(saved, "{3}({2}()[])[{4}()[]]");
    ASSERT_EQ(program.drawing.nodes.size(), 3u);
    EXPECT_EQ(program.drawing.nodes[1].left, 0);
    EXPECT_EQ(program.drawing.nodes[1].right, 2);
}

class TreeSelectionTest : public ContextMenuTest {
protected:
    void makeThreeTrees() {
        click("Вставить", "4");
        click("where", "4");
        click("map", "", "копия_");
        presentDrawing();
    }

    int drawingWidth() {
        return gtk_widget_get_width(GTK_WIDGET(program.drawing.area));
    }

    double center(int tree) {
        const auto& drawing = program.drawing;
        int slot = 0;
        for (int i = 0; i < tree; ++i) {
            slot += std::max(1, drawing.trees[i].count) + 1;
        }
        return firstCenter(drawing, drawingWidth()) + slot * drawingSpacing(drawing, drawingWidth());
    }

    void setModifiers(GdkModifierType modifiers) {
        auto keys = ownGObject(gtk_widget_observe_controllers(GTK_WIDGET(window)));
        for (guint i = 0; i < g_list_model_get_n_items(keys.get()); ++i) {
            auto item = ownGObject(g_list_model_get_item(keys.get(), i));
            if (GTK_IS_EVENT_CONTROLLER_KEY(item.get())) {
                gboolean handled = false;
                g_signal_emit_by_name(item.get(), "modifiers", modifiers, &handled);
            }
        }

    }

    bool leftClick(int tree, GdkModifierType modifiers, double y = 36) {
        setModifiers(modifiers);
        return primaryPress(center(tree), y);
    }

    bool primaryPress(double x, double y) {
        auto mouse = ownGObject(gtk_widget_observe_controllers(GTK_WIDGET(program.drawing.area)));
        for (guint i = 0; i < g_list_model_get_n_items(mouse.get()); ++i) {
            auto item = ownGObject(g_list_model_get_item(mouse.get(), i));
            if (GTK_IS_GESTURE_CLICK(item.get()) &&
                gtk_gesture_single_get_button(GTK_GESTURE_SINGLE(item.get())) == GDK_BUTTON_PRIMARY) {
                g_signal_emit_by_name(item.get(), "pressed", 1, x, y);
                return true;
            }
        }
        return false;
    }

    unsigned int frameColor(int tree) {
        auto surface = std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)>(
            cairo_image_surface_create(CAIRO_FORMAT_RGB24, drawingWidth(), 144), cairo_surface_destroy);
        auto context = std::unique_ptr<cairo_t, decltype(&cairo_destroy)>(
            cairo_create(surface.get()), cairo_destroy);
        drawTree(program.drawing.area, context.get(), drawingWidth(), 144, &program.drawing);
        cairo_surface_flush(surface.get());
        const auto* pixels = cairo_image_surface_get_data(surface.get());
        const int offset = 4 * cairo_image_surface_get_stride(surface.get()) + 4 * static_cast<int>(center(tree));
        return static_cast<unsigned>(pixels[offset]) |
               (static_cast<unsigned>(pixels[offset + 1]) << 8) |
               (static_cast<unsigned>(pixels[offset + 2]) << 16);
    }
};

TEST_F(TreeSelectionTest, CtrlTogglesTreesAndPlainClickRestoresOneSelection) {
    makeThreeTrees();
    ASSERT_GT(drawingWidth(), 0);
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    const auto unselected = frameColor(1);

    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const auto originalInGroup = frameColor(0);
    const auto addedToGroup = frameColor(1);
    const int activeAfterAdd = program.activeTree;
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK, 12));
    const auto removedFromGroup = frameColor(1);
    const int activeAfterRemove = program.activeTree;
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_TRUE(leftClick(2, GdkModifierType{}));

    EXPECT_NE(originalInGroup, unselected);
    EXPECT_NE(addedToGroup, unselected);
    EXPECT_EQ(activeAfterAdd, keyTypeCount);
    EXPECT_EQ(removedFromGroup, unselected);
    EXPECT_EQ(activeAfterRemove, 0);
    EXPECT_EQ(frameColor(0), unselected);
    EXPECT_EQ(frameColor(1), unselected);
    EXPECT_NE(frameColor(2), unselected);
    EXPECT_EQ(program.activeTree, keyTypeCount + 1);
    EXPECT_EQ(program.drawing.selectedNode, 2);

    ASSERT_TRUE(leftClick(2, GDK_CONTROL_MASK));
    const auto message = click("Удалить", "4");

    EXPECT_EQ(program.activeTree, -1);
    EXPECT_EQ(message, "Выберите дерево");
    EXPECT_EQ(program.results.size(), 2u);
}

TEST_F(TreeSelectionTest, RightClickOutsideGroupKeepsItsFramesAndDeletesOnlyTarget) {
    makeThreeTrees();
    ASSERT_GT(drawingWidth(), 0);
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    const auto unselected = frameColor(2);
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));

    const double inset = drawingSpacing(program.drawing, drawingWidth()) / 2 - 10;
    ASSERT_TRUE(rightClick(center(2) - inset, 12));
    EXPECT_EQ(program.activeTree, keyTypeCount + 1);
    const auto originalFrame = frameColor(0);
    const auto secondFrame = frameColor(1);
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* remove = menuButton(menu, "Удалить дерево");
    ASSERT_NE(remove, nullptr);
    g_signal_emit_by_name(remove, "clicked");

    EXPECT_NE(originalFrame, unselected);
    EXPECT_NE(secondFrame, unselected);
    EXPECT_EQ(program.activeTree, keyTypeCount);
    EXPECT_NE(frameColor(0), unselected);
    EXPECT_NE(frameColor(1), unselected);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
}

TEST_F(TreeSelectionTest, FindWithOneEnterReportsAndHighlightsEachSelectedTree) {
    makeThreeTrees();
    click("Найти ключ", "0");
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_EQ(program.drawing.nodes.size(), 3u);
    program.drawing.nodes[2].visit = 2;
    gtk_editable_set_text(GTK_EDITABLE(program.key), "4");

    g_signal_emit_by_name(program.key, "activate");

    const auto report = resultText();
    const auto firstMatch = report.find("Ключ найден");
    ASSERT_NE(firstMatch, std::string::npos);
    EXPECT_NE(report.find("Ключ найден", firstMatch + 1), std::string::npos);
    EXPECT_EQ(program.drawing.nodes[0].visit, 1);
    EXPECT_EQ(program.drawing.nodes[1].visit, 1);
    EXPECT_EQ(program.drawing.nodes[2].visit, 2);
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], keyTypeCount);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
}

TEST_F(TreeSelectionTest, FindReportsInputErrorPerTypeAndContinuesInOtherTrees) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(2, GDK_CONTROL_MASK));

    const auto report = click("Найти ключ", "копия_4");

    const auto integerType = report.find("Целые числа");
    ASSERT_NE(integerType, std::string::npos);
    const auto endOfLine = report.find('\n', integerType);
    const auto integerResult = report.substr(integerType, endOfLine - integerType);
    EXPECT_NE(integerResult.find("Ошибка"), std::string::npos);
    EXPECT_NE(integerResult.find("42"), std::string::npos);
    EXPECT_NE(report.find("Ключ найден"), std::string::npos);
    ASSERT_EQ(program.drawing.nodes.size(), 3u);
    EXPECT_EQ(program.drawing.nodes[0].visit, 0);
    EXPECT_EQ(program.drawing.nodes[1].visit, 0);
    EXPECT_EQ(program.drawing.nodes[2].visit, 1);
}

class GroupBalanceTest : public TreeSelectionTest {
protected:
    void makeUnbalancedGroup() {
        click("Загрузить из строки", "", "{1}()[{2}()[{3}()[]]]");
        gtk_drop_down_set_selected(program.type, 1);
        click("Загрузить из строки", "", "{10}()[{20}()[{30}()[]]]");
        gtk_drop_down_set_selected(program.type, 3);
        click("Загрузить из строки", "", R"({"a"}()[{"b"}()[{"c"}()[]]])");
        presentDrawing();
    }

    bool rightClickTreeArea(int tree) {
        const double inset = drawingSpacing(program.drawing, drawingWidth()) / 2 - 10;
        return rightClick(center(tree) - inset, 12);
    }
};

TEST_F(GroupBalanceTest, MenuOnGroupMemberBalancesBothSelectedTrees) {
    makeUnbalancedGroup();
    ASSERT_EQ(program.drawing.trees.size(), 3u);
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const auto untouched = program.strings.toString();
    ASSERT_TRUE(rightClickTreeArea(1));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* action = menuButton(menu, "Балансировка выбранных деревьев");
    const bool groupActionShown = action != nullptr;
    if (!action) {
        action = menuButton(menu, "Балансировка");
    }
    ASSERT_NE(action, nullptr);

    g_signal_emit_by_name(action, "clicked");

    EXPECT_TRUE(groupActionShown);
    EXPECT_EQ(program.integers.toString(), "{2}({1}()[])[{3}()[]]");
    EXPECT_EQ(program.realNumbers.toString(), "{20}({10}()[])[{30}()[]]");
    EXPECT_EQ(program.strings.toString(), untouched);
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], 1);
    const auto report = resultText();
    EXPECT_NE(report.find("Целые числа"), std::string::npos);
    EXPECT_NE(report.find("Вещественные числа"), std::string::npos);
}

TEST_F(GroupBalanceTest, MenuOutsideGroupBalancesOnlyItsTarget) {
    makeUnbalancedGroup();
    ASSERT_EQ(program.drawing.trees.size(), 3u);
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const auto integers = program.integers.toString();
    const auto realNumbers = program.realNumbers.toString();
    ASSERT_TRUE(rightClickTreeArea(2));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* action = menuButton(menu, "Балансировка этого дерева");
    const bool singleActionShown = action != nullptr;
    if (!action) {
        action = menuButton(menu, "Балансировка");
    }
    ASSERT_NE(action, nullptr);

    g_signal_emit_by_name(action, "clicked");

    EXPECT_TRUE(singleActionShown);
    EXPECT_EQ(program.strings.toString(), R"({"b"}({"a"}()[])[{"c"}()[]])");
    EXPECT_EQ(program.integers.toString(), integers);
    EXPECT_EQ(program.realNumbers.toString(), realNumbers);
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], 1);
}

struct GroupPanelCase {
    const char* name;
    const char* button;
    const char* key;
    const char* extra;
    std::size_t newTrees;
};

class GroupPanelTest : public TreeSelectionTest, public testing::WithParamInterface<GroupPanelCase> {};

TEST_P(GroupPanelTest, RunsOnceForEachSelectedTree) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const auto& command = GetParam();
    const auto firstFrame = frameColor(0);
    const auto activeFrame = frameColor(1);
    const auto outsideFrame = frameColor(2);
    const auto untouched = std::get<BinarySearchTree<std::string>>(program.results[1]).toString();

    const auto report = click(command.button, command.key, command.extra);

    EXPECT_NE(report.find("Дерево 1"), std::string::npos);
    EXPECT_NE(report.find("Дерево 2"), std::string::npos);
    EXPECT_EQ(report.find("Дерево 3"), std::string::npos);
    ASSERT_EQ(program.results.size(), 2 + command.newTrees);
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).toString(), untouched);
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], keyTypeCount);
    EXPECT_EQ(program.activeTree, keyTypeCount);
    EXPECT_EQ(gtk_drop_down_get_selected(program.type), 0u);
    EXPECT_EQ(frameColor(0), firstFrame);
    EXPECT_EQ(frameColor(1), activeFrame);
    EXPECT_EQ(frameColor(2), outsideFrame);
    EXPECT_EQ(program.drawing.trees.size(), 3 + command.newTrees);
    const auto& second = std::get<BinarySearchTree<int>>(program.results[0]);
    if (std::string_view(command.name) == "Load") {
        EXPECT_EQ(program.integers.toString(), "{8}()[]");
        EXPECT_EQ(second.toString(), "{8}()[]");
    } else if (std::string_view(command.name) == "Merge") {
        EXPECT_TRUE(program.integers.contains(8));
        EXPECT_TRUE(second.contains(8));
    } else {
        EXPECT_EQ(program.integers.toString(), "{4}()[]");
        EXPECT_EQ(second.toString(), "{4}()[]");
    }
}

INSTANTIATE_TEST_SUITE_P(PanelCommands, GroupPanelTest, testing::Values(
    GroupPanelCase{"Map", "map", "", "новый_", 2},
    GroupPanelCase{"Where", "where", "4", "", 2},
    GroupPanelCase{"Reduce", "reduce", "", "", 0},
    GroupPanelCase{"Thread", "Прошивка ЛКП", "", "", 0},
    GroupPanelCase{"Save", "Сохранить в строку", "", "", 0},
    GroupPanelCase{"Load", "Загрузить из строки", "", "{8}()[]", 0},
    GroupPanelCase{"Extract", "Извлечь поддерево", "4", "", 2},
    GroupPanelCase{"Merge", "Объединить", "", "{8}()[]", 0},
    GroupPanelCase{"Path", "Путь от корня", "", "", 0},
    GroupPanelCase{"RelativePath", "Путь от ключа", "4", "", 0}
), [](const auto& test) { return test.param.name; });

TEST_F(TreeSelectionTest, EnterInsertsOnceInEverySelectedTree) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    onInputEscape(nullptr, GDK_KEY_Escape, 0, GdkModifierType{}, &program);
    gtk_editable_set_text(GTK_EDITABLE(program.key), "8");

    g_signal_emit_by_name(program.key, "activate");

    EXPECT_EQ(program.integers.toString(), "{4}()[{8}()[]]");
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[{8}()[]]");
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
    EXPECT_NE(resultText().find("Дерево 1"), std::string::npos);
    EXPECT_NE(resultText().find("Дерево 2"), std::string::npos);
}

TEST_F(TreeSelectionTest, SubtreeSearchFromMenuChecksTheWholeSelectedGroup) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const double inset = drawingSpacing(program.drawing, drawingWidth()) / 2 - 10;
    ASSERT_TRUE(rightClick(center(1) - inset, 12));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* action = menuButton(menu, "Найти поддерево");
    ASSERT_NE(action, nullptr);

    g_signal_emit_by_name(action, "clicked");
    gtk_editable_set_text(GTK_EDITABLE(program.extra), "{4}()[]");
    g_signal_emit_by_name(program.extra, "activate");

    const auto report = resultText();
    EXPECT_NE(report.find("Дерево 1"), std::string::npos);
    EXPECT_NE(report.find("Дерево 2"), std::string::npos);
    ASSERT_EQ(program.drawing.nodes.size(), 3u);
    EXPECT_EQ(program.drawing.nodes[0].visit, 1);
    EXPECT_EQ(program.drawing.nodes[1].visit, 1);
    EXPECT_EQ(program.drawing.nodes[2].visit, 0);
}

TEST_F(TreeSelectionTest, GenerateIsAvailableWithAStringTreeActiveAndSkipsIt) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_TRUE(leftClick(2, GDK_CONTROL_MASK));
    auto* generate = button("Сгенерировать");
    ASSERT_NE(generate, nullptr);
    const bool visible = gtk_widget_get_visible(generate);

    const auto report = click("Сгенерировать", "3", "7");

    EXPECT_TRUE(visible);
    EXPECT_EQ(program.activeTree, keyTypeCount + 1);
    EXPECT_EQ(gtk_drop_down_get_selected(program.type), 3u);
    EXPECT_TRUE(gtk_widget_get_visible(generate));
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 4u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[2]).traverse("ЛКП").size(), 3u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[3]).traverse("ЛКП").size(), 3u);
    EXPECT_NE(report.find("Дерево 1"), std::string::npos);
    EXPECT_NE(report.find("Дерево 2"), std::string::npos);
    EXPECT_EQ(program.drawing.trees.size(), 5u);
    EXPECT_NE(report.find("Дерево 3"), std::string::npos);
    EXPECT_TRUE(report.find("пропущ") != std::string::npos || report.find("Пропущ") != std::string::npos);
}

TEST_F(TreeSelectionTest, CallIsAvailableWithAnIntegerTreeActiveAndSkipsIt) {
    click("Вставить", "4");
    gtk_drop_down_set_selected(program.type, 4);
    click("Вставить", "square");
    presentDrawing();
    ASSERT_TRUE(leftClick(1, GdkModifierType{}));
    ASSERT_TRUE(leftClick(0, GDK_CONTROL_MASK));
    auto* call = button("Вызвать функцию");
    ASSERT_NE(call, nullptr);
    const bool visible = gtk_widget_get_visible(call);

    const auto report = click("Вызвать функцию", "square", "9");

    EXPECT_TRUE(visible);
    EXPECT_EQ(program.activeTree, 0);
    EXPECT_EQ(gtk_drop_down_get_selected(program.type), 0u);
    EXPECT_TRUE(gtk_widget_get_visible(call));
    EXPECT_NE(report.find("81"), std::string::npos);
    EXPECT_NE(report.find("Дерево 1"), std::string::npos);
    EXPECT_TRUE(report.find("пропущ") != std::string::npos || report.find("Пропущ") != std::string::npos);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
}

class GroupDeleteTest : public TreeSelectionTest {
protected:
    GtkWidget* dialogButton(GtkWidget* widget, std::string_view label) {
        if (GTK_IS_BUTTON(widget) && gtk_button_get_label(GTK_BUTTON(widget)) &&
            label == gtk_button_get_label(GTK_BUTTON(widget))) {
            return widget;
        }
        for (auto* child = gtk_widget_get_first_child(widget); child;
             child = gtk_widget_get_next_sibling(child)) {
            if (auto* button = dialogButton(child, label)) {
                return button;
            }
        }
        return nullptr;
    }

    GtkWindow* confirmation() {
        auto* windows = gtk_window_get_toplevels();
        for (guint i = 0; i < g_list_model_get_n_items(windows); ++i) {
            auto item = ownGObject(g_list_model_get_item(windows, i));
            if (GTK_IS_WINDOW(item.get()) && gtk_window_get_modal(GTK_WINDOW(item.get())) &&
                gtk_window_get_transient_for(GTK_WINDOW(item.get())) == window &&
                gtk_widget_get_visible(GTK_WIDGET(item.get()))) {
                return GTK_WINDOW(item.get());
            }
        }
        return nullptr;
    }
};

TEST_F(GroupDeleteTest, CancelKeepsAllTreesAndTheSelection) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_TRUE(rightClick(center(1), 6));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* remove = menuButton(menu, "Удалить выбранные деревья (2)");
    ASSERT_NE(remove, nullptr);

    g_signal_emit_by_name(remove, "clicked");
    auto* dialog = confirmation();
    ASSERT_NE(dialog, nullptr);
    auto* cancel = dialogButton(GTK_WIDGET(dialog), "Отмена");
    ASSERT_NE(cancel, nullptr);
    g_signal_emit_by_name(cancel, "clicked");
    ASSERT_EQ(confirmation(), nullptr);
    ASSERT_TRUE(rightClick(center(1), 6));
    menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    remove = menuButton(menu, "Удалить выбранные деревья (2)");
    ASSERT_NE(remove, nullptr);
    g_signal_emit_by_name(remove, "clicked");
    dialog = confirmation();
    ASSERT_NE(dialog, nullptr);
    gtk_window_close(dialog);

    EXPECT_EQ(confirmation(), nullptr);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 2u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], keyTypeCount);
    EXPECT_EQ(program.activeTree, keyTypeCount);
}

TEST_F(GroupDeleteTest, ConfirmRemovesGroupAndClearsDeletedTargets) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_TRUE(rightClick(center(0), 6));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* remove = menuButton(menu, "Удалить выбранные деревья (2)");
    ASSERT_NE(remove, nullptr);

    g_signal_emit_by_name(remove, "clicked");
    auto* dialog = confirmation();
    ASSERT_NE(dialog, nullptr);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 2u);
    auto* confirm = dialogButton(GTK_WIDGET(dialog), "Удалить");
    ASSERT_NE(confirm, nullptr);
    g_signal_emit_by_name(confirm, "clicked");

    EXPECT_EQ(confirmation(), nullptr);
    EXPECT_TRUE(program.integers.toString().empty());
    ASSERT_EQ(program.results.size(), 1u);
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[0]).atPath(""), "копия_4");
    ASSERT_EQ(program.drawing.trees.size(), 1u);
    EXPECT_EQ(program.drawing.trees[0].id, keyTypeCount);
    EXPECT_TRUE(program.drawing.selectedTrees.empty());
    EXPECT_EQ(program.activeTree, -1);
    EXPECT_EQ(program.drawing.selectedNode, -1);
    EXPECT_EQ(click("Найти ключ", "4"), "Выберите дерево");
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    EXPECT_EQ(click("Найти ключ", "копия_4"), "Ключ найден");
}

TEST_F(GroupDeleteTest, NodeMenuRemovesOneKeyPerTreeAndKeepsTreeAreas) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    ASSERT_TRUE(rightClick(center(1), 36));
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    auto* remove = menuButton(menu, "Удалить ключ из выбранных деревьев");
    const bool groupActionShown = remove != nullptr;
    if (!remove) {
        remove = menuButton(menu, "Удалить узел");
    }
    ASSERT_NE(remove, nullptr);

    g_signal_emit_by_name(remove, "clicked");

    EXPECT_TRUE(groupActionShown);
    EXPECT_EQ(confirmation(), nullptr);
    EXPECT_TRUE(program.integers.toString().empty());
    ASSERT_EQ(program.results.size(), 2u);
    EXPECT_TRUE(std::get<BinarySearchTree<int>>(program.results[0]).toString().empty());
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
    EXPECT_EQ(program.drawing.trees.size(), 3u);
    EXPECT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedNode, -1);
    EXPECT_NE(resultText().find("Дерево 1"), std::string::npos);
    EXPECT_NE(resultText().find("Дерево 2"), std::string::npos);
}

TEST_F(GroupDeleteTest, PanelWithGroupRequiresKeyAndOnlyRemovesThatKey) {
    makeThreeTrees();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}, 6));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK, 6));

    const auto prompt = click("Удалить");

    EXPECT_NE(prompt.find("ключ"), std::string::npos);
    EXPECT_EQ(program.integers.toString(), "{4}()[]");
    ASSERT_EQ(program.results.size(), 2u);
    EXPECT_EQ(std::get<BinarySearchTree<int>>(program.results[0]).toString(), "{4}()[]");

    const auto report = click("Удалить", "4");

    EXPECT_NE(report.find("Дерево 1"), std::string::npos);
    EXPECT_NE(report.find("Дерево 2"), std::string::npos);
    EXPECT_TRUE(program.integers.toString().empty());
    ASSERT_EQ(program.results.size(), 2u);
    EXPECT_TRUE(std::get<BinarySearchTree<int>>(program.results[0]).toString().empty());
    EXPECT_EQ(std::get<BinarySearchTree<std::string>>(program.results[1]).atPath(""), "копия_4");
    EXPECT_EQ(program.drawing.trees.size(), 3u);
}

TEST_F(ContextMenuTest, DeepestNodeCanBeDrawnAndSelectedAfterScrolling) {
    constexpr int levels = 24;
    std::string chain;
    for (int key = 1; key <= levels; ++key) {
        chain += "{" + std::to_string(key) + "}()[";
    }
    chain.append(levels, ']');
    const auto loaded = click("Загрузить из строки", "", chain.c_str());
    ASSERT_EQ(loaded, "Дерево загружено");
    gtk_drop_down_set_selected(program.type, 3);
    click("Вставить", "сосед");
    gtk_drop_down_set_selected(program.type, 0);
    presentDrawing();

    auto& drawing = program.drawing;
    auto* area = GTK_WIDGET(drawing.area);
    auto* scroll = GTK_SCROLLED_WINDOW(gtk_widget_get_ancestor(area, GTK_TYPE_SCROLLED_WINDOW));
    ASSERT_NE(scroll, nullptr);
    auto* horizontal = gtk_scrolled_window_get_hadjustment(scroll);
    auto* vertical = gtk_scrolled_window_get_vadjustment(scroll);
    const int width = gtk_widget_get_width(area);
    const int height = gtk_widget_get_height(area);
    const double spacing = drawingSpacing(drawing, width);
    const double first = firstCenter(drawing, width);
    const double deepX = first + (levels - 1) * spacing;
    const double deepY = 36 + (levels - 1) * levelSpacing;

    EXPECT_GE(gtk_drawing_area_get_content_height(drawing.area), levels * levelSpacing);
    EXPECT_LT(gtk_drawing_area_get_content_width(drawing.area), 10000);
    ASSERT_EQ(drawing.trees.size(), 2u);
    ASSERT_EQ(drawing.trees[0].count, levels);
    ASSERT_EQ(drawing.nodes[levels - 1].input, "24");

    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create(CAIRO_FORMAT_RGB24, 72, 72), cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> cr(cairo_create(surface.get()), cairo_destroy);
    cairo_translate(cr.get(), 36 - deepX, 36 - deepY);
    drawTree(drawing.area, cr.get(), width, height, &drawing);
    cairo_surface_flush(surface.get());
    const auto* pixels = cairo_image_surface_get_data(surface.get());
    const int stride = cairo_image_surface_get_stride(surface.get());

    gtk_adjustment_set_value(horizontal, deepX - gtk_adjustment_get_page_size(horizontal) / 2);
    gtk_adjustment_set_value(vertical, deepY - gtk_adjustment_get_page_size(vertical) / 2);
    const double left = gtk_adjustment_get_value(horizontal);
    const double top = gtk_adjustment_get_value(vertical);
    const double viewportX = deepX - left;
    const double viewportY = deepY - top;
    onDrawingPressed(nullptr, 1, left + viewportX, top + viewportY, &program);

    EXPECT_GT(pixels[18 * stride + 36 * 4 + 1], pixels[1]);
    EXPECT_GT(left, 0);
    EXPECT_GT(top, 0);
    EXPECT_GE(viewportX, 0);
    EXPECT_LT(viewportX, gtk_adjustment_get_page_size(horizontal));
    EXPECT_GE(viewportY, 0);
    EXPECT_LT(viewportY, gtk_adjustment_get_page_size(vertical));
    EXPECT_EQ(program.activeTree, 0);
    ASSERT_GE(drawing.selectedNode, 0);
    EXPECT_EQ(drawing.nodes[drawing.selectedNode].input, "24");

    const double neighborX = first + (levels + 1) * spacing;
    gtk_adjustment_set_value(horizontal, neighborX - gtk_adjustment_get_page_size(horizontal) / 2);
    gtk_adjustment_set_value(vertical, 0);
    const double neighborInViewport = neighborX - gtk_adjustment_get_value(horizontal);
    onDrawingPressed(nullptr, 1, gtk_adjustment_get_value(horizontal) + neighborInViewport, 36, &program);

    EXPECT_GE(neighborInViewport, 0);
    EXPECT_LT(neighborInViewport, gtk_adjustment_get_page_size(horizontal));
    EXPECT_EQ(program.activeTree, 3);
    ASSERT_GE(drawing.selectedNode, 0);
    EXPECT_EQ(drawing.nodes[drawing.selectedNode].input, "сосед");
    EXPECT_EQ(program.integers.toString(), chain);
}

TEST_F(ContextMenuTest, WideDrawingRendersAndSelectsItsRightmostNode) {
    constexpr int count = 4095;
    click("Сгенерировать", "4095", "7");
    presentDrawing();
    auto& drawing = program.drawing;
    auto* area = GTK_WIDGET(drawing.area);
    const int width = gtk_widget_get_width(area);
    const int height = gtk_widget_get_height(area);
    ASSERT_EQ(drawing.nodes.size(), count);
    const auto& edge = drawing.nodes[count - 1];
    const double x = firstCenter(drawing, width) + (count - 1) * drawingSpacing(drawing, width);
    const double y = nodeY(edge);
    auto* scroll = GTK_SCROLLED_WINDOW(gtk_widget_get_ancestor(area, GTK_TYPE_SCROLLED_WINDOW));
    ASSERT_NE(scroll, nullptr);
    auto* horizontal = gtk_scrolled_window_get_hadjustment(scroll);

    gtk_adjustment_set_value(horizontal, x - gtk_adjustment_get_page_size(horizontal) / 2);
    std::unique_ptr<cairo_surface_t, decltype(&cairo_surface_destroy)> surface(
        cairo_image_surface_create(CAIRO_FORMAT_RGB24, 72, 72), cairo_surface_destroy);
    std::unique_ptr<cairo_t, decltype(&cairo_destroy)> cr(cairo_create(surface.get()), cairo_destroy);
    cairo_translate(cr.get(), 36 - x, 36 - y);
    drawTree(drawing.area, cr.get(), width, height, &drawing);
    cairo_surface_flush(surface.get());
    onDrawingPressed(nullptr, 1, x, y, &program);

    const double visibleX = x - gtk_adjustment_get_value(horizontal);
    const auto* pixels = cairo_image_surface_get_data(surface.get());
    const int stride = cairo_image_surface_get_stride(surface.get());
    EXPECT_GT(gtk_adjustment_get_value(horizontal), 0);
    EXPECT_GE(visibleX, 0);
    EXPECT_LT(visibleX, gtk_adjustment_get_page_size(horizontal));
    EXPECT_GT(pixels[18 * stride + 36 * 4 + 1], pixels[1]);
    ASSERT_GE(drawing.selectedNode, 0);
    EXPECT_EQ(drawing.nodes[drawing.selectedNode].input, "4095");
}

class DrawingZoomTest : public TreeSelectionTest {
protected:
    void makeScrollableDrawing() {
        std::string chain;
        for (int key = 1; key <= 24; ++key) {
            chain += "{" + std::to_string(key) + "}()[";
        }
        chain.append(24, ']');
        click("Загрузить из строки", "", chain.c_str());
        gtk_drop_down_set_selected(program.type, 1);
        click("Вставить", "3.5");
        gtk_drop_down_set_selected(program.type, 3);
        click("Вставить", "сосед");
        gtk_drop_down_set_selected(program.type, 0);
        presentDrawing();
    }

    GtkScrolledWindow* scrollWindow() {
        return GTK_SCROLLED_WINDOW(
            gtk_widget_get_ancestor(GTK_WIDGET(program.drawing.area), GTK_TYPE_SCROLLED_WINDOW));
    }

    bool wheel(double x, double y, double dy, GdkModifierType modifiers) {
        setModifiers(modifiers);
        auto controllers = ownGObject(gtk_widget_observe_controllers(GTK_WIDGET(program.drawing.area)));
        for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
            auto item = ownGObject(g_list_model_get_item(controllers.get(), i));
            if (GTK_IS_EVENT_CONTROLLER_MOTION(item.get())) {
                g_signal_emit_by_name(item.get(), "motion", x, y);
            }
        }
        for (guint i = 0; i < g_list_model_get_n_items(controllers.get()); ++i) {
            auto item = ownGObject(g_list_model_get_item(controllers.get(), i));
            if (GTK_IS_EVENT_CONTROLLER_SCROLL(item.get())) {
                gboolean handled = false;
                g_signal_emit_by_name(item.get(), "scroll", 0.0, dy, &handled);
                presentDrawing();
                return handled;
            }
        }
        return false;
    }

    void revealPoint(double x, double y) {
        auto* horizontal = gtk_scrolled_window_get_hadjustment(scrollWindow());
        auto* vertical = gtk_scrolled_window_get_vadjustment(scrollWindow());
        gtk_adjustment_set_value(horizontal, x - gtk_adjustment_get_page_size(horizontal) / 2);
        gtk_adjustment_set_value(vertical, y - gtk_adjustment_get_page_size(vertical) / 2);
    }
};

TEST_F(DrawingZoomTest, CtrlWheelZoomsBothWaysAroundPointerAfterScrolling) {
    makeScrollableDrawing();
    ASSERT_TRUE(leftClick(0, GdkModifierType{}));
    ASSERT_TRUE(leftClick(1, GDK_CONTROL_MASK));
    const auto source = program.integers.toString();
    auto* horizontal = gtk_scrolled_window_get_hadjustment(scrollWindow());
    auto* vertical = gtk_scrolled_window_get_vadjustment(scrollWindow());
    gtk_adjustment_set_value(horizontal, 250);
    gtk_adjustment_set_value(vertical, 300);
    const double offsetX = gtk_adjustment_get_value(horizontal);
    const double offsetY = gtk_adjustment_get_value(vertical);
    ASSERT_GT(offsetX, 0);
    ASSERT_GT(offsetY, 0);
    constexpr double screenX = 180;
    constexpr double screenY = 150;
    const int width = gtk_drawing_area_get_content_width(program.drawing.area);
    const int height = gtk_drawing_area_get_content_height(program.drawing.area);

    const bool zoomedIn = wheel(offsetX + screenX, offsetY + screenY, -1, GDK_CONTROL_MASK);
    const int largerWidth = gtk_drawing_area_get_content_width(program.drawing.area);
    const int largerHeight = gtk_drawing_area_get_content_height(program.drawing.area);
    const double largerX = gtk_adjustment_get_value(horizontal);
    const double largerY = gtk_adjustment_get_value(vertical);
    const bool zoomedOut = wheel(largerX + screenX, largerY + screenY, 1, GDK_CONTROL_MASK);

    EXPECT_TRUE(zoomedIn);
    EXPECT_TRUE(zoomedOut);
    EXPECT_GT(largerWidth, width);
    EXPECT_GT(largerHeight, height);
    EXPECT_NEAR((offsetX + screenX) * largerWidth / width - largerX, screenX, 2);
    EXPECT_NEAR((offsetY + screenY) * largerHeight / height - largerY, screenY, 2);
    EXPECT_EQ(gtk_drawing_area_get_content_width(program.drawing.area), width);
    EXPECT_EQ(gtk_drawing_area_get_content_height(program.drawing.area), height);
    EXPECT_NEAR(gtk_adjustment_get_value(horizontal), offsetX, 2);
    EXPECT_NEAR(gtk_adjustment_get_value(vertical), offsetY, 2);
    EXPECT_EQ(program.integers.toString(), source);
    EXPECT_EQ(program.activeTree, 1);
    ASSERT_EQ(program.drawing.selectedTrees.size(), 2u);
    EXPECT_EQ(program.drawing.selectedTrees[0], 0);
    EXPECT_EQ(program.drawing.selectedTrees[1], 1);
}

TEST_F(DrawingZoomTest, PlainWheelIsLeftToScrollingWithoutChangingScale) {
    makeScrollableDrawing();
    auto* vertical = gtk_scrolled_window_get_vadjustment(scrollWindow());
    const int width = gtk_drawing_area_get_content_width(program.drawing.area);
    const int height = gtk_drawing_area_get_content_height(program.drawing.area);
    ASSERT_GT(gtk_adjustment_get_upper(vertical), gtk_adjustment_get_page_size(vertical));

    const bool handledByZoom = wheel(180, 150, 1, GdkModifierType{});

    EXPECT_FALSE(handledByZoom);
    EXPECT_EQ(gtk_drawing_area_get_content_width(program.drawing.area), width);
    EXPECT_EQ(gtk_drawing_area_get_content_height(program.drawing.area), height);
}

TEST_F(DrawingZoomTest, ZoomedNodesUseCorrectTargetsForClicksAndMenu) {
    makeScrollableDrawing();
    const int width = gtk_drawing_area_get_content_width(program.drawing.area);
    const int height = gtk_drawing_area_get_content_height(program.drawing.area);
    const auto& drawing = program.drawing;
    ASSERT_EQ(drawing.trees.size(), 3u);
    const double deepX = center(0) + 23 * drawingSpacing(drawing, drawingWidth());
    const double deepY = nodeY(drawing.nodes[23]);
    const double realX = center(1);
    const double stringX = center(2);

    ASSERT_TRUE(wheel(180, 150, -1, GDK_CONTROL_MASK));
    const double scaleX = static_cast<double>(gtk_drawing_area_get_content_width(drawing.area)) / width;
    const double scaleY = static_cast<double>(gtk_drawing_area_get_content_height(drawing.area)) / height;
    ASSERT_GT(scaleX, 1);
    setModifiers(GdkModifierType{});
    revealPoint(deepX * scaleX, deepY * scaleY);
    ASSERT_TRUE(primaryPress(deepX * scaleX, deepY * scaleY));
    const int deepSelection = drawing.selectedNode;
    revealPoint(realX * scaleX, 36 * scaleY);
    setModifiers(GDK_CONTROL_MASK);
    ASSERT_TRUE(primaryPress(realX * scaleX, 36 * scaleY));
    const auto group = drawing.selectedTrees;
    setModifiers(GdkModifierType{});
    revealPoint(stringX * scaleX, 36 * scaleY);
    ASSERT_TRUE(rightClick(stringX * scaleX, 36 * scaleY));

    EXPECT_EQ(deepSelection, 23);
    ASSERT_EQ(group.size(), 2u);
    EXPECT_EQ(group[0], 0);
    EXPECT_EQ(group[1], 1);
    EXPECT_EQ(program.activeTree, 3);
    ASSERT_GE(drawing.selectedNode, 0);
    EXPECT_EQ(drawing.nodes[drawing.selectedNode].input, "сосед");
    EXPECT_EQ(drawing.selectedTrees.size(), 2u);
    auto* menu = openPopover(GTK_WIDGET(window));
    ASSERT_NE(menu, nullptr);
    EXPECT_TRUE(hasAction(menu, "Удалить узел"));
}

TEST_F(WindowTest, RepeatedGenerationAddsSelectableTreesBesideExistingOnes) {
    click("Вставить", "42");
    gtk_drop_down_set_selected(program.type, 3);
    click("Вставить", "сосед");
    gtk_drop_down_set_selected(program.type, 0);

    const auto first = click("Сгенерировать", "3", "7");
    const auto second = click("Сгенерировать", "5", "7");

    EXPECT_TRUE(first.starts_with("Создано дерево"));
    EXPECT_TRUE(second.starts_with("Создано дерево"));
    EXPECT_EQ(program.integers.toString(), "{42}()[]");
    EXPECT_EQ(program.strings.atPath(""), "сосед");
    ASSERT_EQ(program.results.size(), 2u);
    ASSERT_EQ(program.drawing.trees.size(), 4u);
    EXPECT_EQ(program.drawing.trees[2].id, keyTypeCount);
    EXPECT_EQ(program.drawing.trees[3].id, keyTypeCount + 1);
    EXPECT_EQ(program.drawing.trees[2].count, 3);
    EXPECT_EQ(program.drawing.trees[3].count, 5);
    clickTreeNode(keyTypeCount, 0);
    EXPECT_EQ(program.activeTree, keyTypeCount);
    clickTreeNode(keyTypeCount + 1, 0);
    EXPECT_EQ(program.activeTree, keyTypeCount + 1);
    ASSERT_GE(program.drawing.selectedNode, 0);
}

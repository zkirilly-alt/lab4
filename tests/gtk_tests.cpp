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
        for (auto* child = gtk_widget_get_first_child(buttons); child; child = gtk_widget_get_next_sibling(child)) {
            if (label == gtk_button_get_label(GTK_BUTTON(child))) {
                g_signal_emit_by_name(child, "clicked");
                GtkTextIter start, end;
                gtk_text_buffer_get_bounds(program.result, &start, &end);
                std::unique_ptr<char, decltype(&g_free)> text(
                    gtk_text_buffer_get_text(program.result, &start, &end, false), g_free);
                return text.get();
            }
        }
        ADD_FAILURE() << label;
        return {};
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
    auto* insert = button("Вставить");
    auto* generate = button("Сгенерировать");
    auto* call = button("Вызвать функцию");

    gtk_drop_down_set_selected(program.type, 1);
    const bool realInsert = gtk_widget_get_visible(insert);
    const bool realGenerate = gtk_widget_get_visible(generate);
    const bool realCall = gtk_widget_get_visible(call);

    gtk_drop_down_set_selected(program.type, 4);
    const bool functionGenerate = gtk_widget_get_visible(generate);
    const bool functionCall = gtk_widget_get_visible(call);
    gtk_drop_down_set_selected(program.type, 0);

    EXPECT_TRUE(realInsert);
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
    const auto contains = click("Найти поддерево", "", "{2}()[]");

    EXPECT_EQ(found, "Ключ найден");
    EXPECT_EQ(path, "2");
    EXPECT_EQ(relative, "6");
    EXPECT_EQ(subtree, "{2}()[]");
    EXPECT_EQ(contains, "Поддерево найдено");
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

TEST_F(WindowTest, GenerateMergeBalanceAndRemove) {
    click("Сгенерировать", "3", "7");

    click("Объединить", "", "{4}()[]");
    click("Удалить", "1");
    click("Балансировка");
    const auto saved = click("Сохранить в строку");

    EXPECT_EQ(saved, "{3}({2}()[])[{4}()[]]");
    ASSERT_EQ(program.drawing.nodes.size(), 3u);
    EXPECT_EQ(program.drawing.nodes[1].left, 0);
    EXPECT_EQ(program.drawing.nodes[1].right, 2);
}

TEST_F(WindowTest, NegativeSeedIsRejectedWithoutReplacingTree) {
    click("Вставить", "42");
    const auto before = program.integers.toString();

    const auto message = click("Сгенерировать", "3", "-1");

    EXPECT_TRUE(message.starts_with("Ошибка"));
    EXPECT_EQ(program.integers.toString(), before);
}

TEST_F(WindowTest, ZeroAndMaximumSeedAreAccepted) {
    const auto maximum = std::to_string(std::numeric_limits<unsigned>::max());

    const auto zeroMessage = click("Сгенерировать", "3", "0");
    const auto maxMessage = click("Сгенерировать", "3", maximum.c_str());

    EXPECT_TRUE(zeroMessage.starts_with("Создано дерево"));
    EXPECT_TRUE(maxMessage.starts_with("Создано дерево"));
    EXPECT_EQ(program.integers.traverse("ЛКП").size(), 3u);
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

TEST_F(WindowTest, DeepDrawingShowsHintAndRefreshesAfterRemoval) {
    for (const char* key : {"1", "2", "3", "4", "5", "6", "7", "8"}) {
        click("Вставить", key);
    }
    const auto shown = program.drawing.nodes.size();
    const bool hint = gtk_widget_get_visible(program.drawing.hint);

    click("Удалить", "8");

    EXPECT_EQ(shown, 7u);
    EXPECT_TRUE(hint);
    EXPECT_FALSE(gtk_widget_get_visible(program.drawing.hint));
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

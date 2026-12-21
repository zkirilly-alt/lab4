#include "app_window.hpp"
#include "button_actions.hpp"

#include <array>
#include <utility>

GtkWidget* label(const char* text) {
    GtkWidget* widget = gtk_label_new(text);
    gtk_widget_set_halign(widget, GTK_ALIGN_START);
    return widget;
}

GtkEntry* addField(GtkWidget* grid, int row, const char* name) {
    GtkWidget* entry = gtk_entry_new();
    gtk_widget_set_hexpand(entry, true);
    gtk_grid_attach(GTK_GRID(grid), label(name), 0, row, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), entry, 1, row, 1, 1);
    return GTK_ENTRY(entry);
}

GtkTextBuffer* addOutput(GtkWidget* box, bool expand) {
    GtkWidget* scroll = gtk_scrolled_window_new();
    GtkWidget* view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(view), false);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(view), true);
    gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(view), GTK_WRAP_CHAR);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(view), 8);
    gtk_text_view_set_top_margin(GTK_TEXT_VIEW(view), 6);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), view);
    gtk_scrolled_window_set_has_frame(GTK_SCROLLED_WINDOW(scroll), true);
    gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(scroll), 80);
    gtk_widget_set_vexpand(scroll, expand);
    gtk_box_append(GTK_BOX(box), scroll);
    return gtk_text_view_get_buffer(GTK_TEXT_VIEW(view));
}

void activate(GtkApplication* app, gpointer data) {
    Program& p = *static_cast<Program*>(data);
    GtkWindow* open = gtk_application_get_active_window(app);
    if (open != nullptr) {
        gtk_window_present(open);
        return;
    }

    auto* window = GTK_WINDOW(gtk_application_window_new(app));
    fillWindow(window, p);
    gtk_window_present(window);
}

void fillWindow(GtkWindow* window, Program& p) {
    gtk_window_set_title(window, "ЛР №1 — Бинарное дерево поиска");
    gtk_window_set_default_size(window, 940, 850);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 9);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_window_set_child(window, box);

    constexpr auto types = std::to_array<const char*>({
        "Целые числа", "Вещественные числа", "Комплексные числа", "Строки",
        "Функции", "Студенты", "Преподаватели", nullptr
    });
    GtkWidget* fields = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(fields), 7);
    gtk_grid_set_column_spacing(GTK_GRID(fields), 12);
    gtk_box_append(GTK_BOX(box), fields);

    GtkWidget* type = gtk_drop_down_new_from_strings(types.data());
    p.type = GTK_DROP_DOWN(type);
    gtk_grid_attach(GTK_GRID(fields), label("Тип ключа"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), type, 1, 0, 1, 1);

    p.key = addField(fields, 1, "Ключ");
    p.extra = addField(fields, 2, "Параметр");
    p.format = addField(fields, 3, "Формат обхода");
    gtk_editable_set_text(GTK_EDITABLE(p.format), "{К}(Л)[П]");
    for (auto* entry : {p.key, p.extra, p.format}) {
        g_signal_connect(entry, "activate", G_CALLBACK(onInputActivated), &p);
    }

    GtkWidget* buttons = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(buttons), 6);
    gtk_grid_set_column_spacing(GTK_GRID(buttons), 6);
    gtk_grid_set_column_homogeneous(GTK_GRID(buttons), true);
    gtk_box_append(GTK_BOX(box), buttons);

    using enum Command;
    struct Action {
        Command command;
        const char* name;
        int type;
    };
    constexpr auto actions = std::to_array<Action>({
        {Find, "Найти ключ", -1}, {Remove, "Удалить", -1},
        {Map, "map", -1}, {Where, "where", -1},
        {Reduce, "reduce", -1}, {Thread, "Прошивка ЛКП", -1},
        {Save, "Сохранить в строку", -1}, {Load, "Загрузить из строки", -1},
        {Subtree, "Извлечь поддерево", -1},
        {Merge, "Объединить", -1}, {Path, "Путь от корня", -1},
        {RelativePath, "Путь от ключа", -1}, {Generate, "Сгенерировать", 0},
        {Call, "Вызвать функцию", 4}
    });
    int i = 0;
    for (auto [command, name, typeIndex] : actions) {
        GtkWidget* button = gtk_button_new_with_label(name);
        g_object_set_data(G_OBJECT(button), "command", GINT_TO_POINTER(std::to_underlying(command)));
        g_object_set_data(G_OBJECT(button), "type", GINT_TO_POINTER(typeIndex + 1));
        g_signal_connect(button, "clicked", G_CALLBACK(onButton), &p);
        gtk_grid_attach(GTK_GRID(buttons), button, i % 4, i / 4, 1, 1);
        ++i;
    }

    GtkWidget* notebook = gtk_notebook_new();
    gtk_widget_set_vexpand(notebook, true);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), makeDrawing(p.drawing), gtk_label_new("Схема дерева"));
    auto* rightClick = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(rightClick), GDK_BUTTON_SECONDARY);
    g_signal_connect(rightClick, "pressed", G_CALLBACK(onDrawingRightPressed), &p);
    gtk_widget_add_controller(GTK_WIDGET(p.drawing.area), GTK_EVENT_CONTROLLER(rightClick));
    auto* gesture = gtk_gesture_click_new();
    gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(gesture), GDK_BUTTON_PRIMARY);
    g_signal_connect(gesture, "pressed", G_CALLBACK(onDrawingPressed), &p);
    gtk_widget_add_controller(GTK_WIDGET(p.drawing.area), GTK_EVENT_CONTROLLER(gesture));
    auto* motion = gtk_event_controller_motion_new();
    g_signal_connect(motion, "enter", G_CALLBACK(onDrawingMotion), &p);
    g_signal_connect(motion, "motion", G_CALLBACK(onDrawingMotion), &p);
    gtk_widget_add_controller(GTK_WIDGET(p.drawing.area), motion);
    auto* wheel = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL);
    gtk_event_controller_set_propagation_phase(wheel, GTK_PHASE_CAPTURE);
    g_signal_connect(wheel, "scroll", G_CALLBACK(onDrawingScroll), &p);
    gtk_widget_add_controller(GTK_WIDGET(p.drawing.area), wheel);
    GtkWidget* textPage = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    p.current = addOutput(textPage, true);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), textPage, gtk_label_new("Строка дерева"));
    gtk_box_append(GTK_BOX(box), notebook);
    gtk_box_append(GTK_BOX(box), label("Результат операции"));
    p.result = addOutput(box, false);
    g_signal_connect(type, "notify::selected", G_CALLBACK(onTypeChanged), &p);
    auto* escape = gtk_event_controller_key_new();
    g_signal_connect(escape, "key-pressed", G_CALLBACK(onInputEscape), &p);
    g_signal_connect(escape, "modifiers", G_CALLBACK(+[](GtkEventControllerKey*, GdkModifierType state, gpointer data) -> gboolean {
        static_cast<Program*>(data)->modifiers = state;
        return false;
    }), &p);
    gtk_widget_add_controller(GTK_WIDGET(window), escape);
    onTypeChanged(nullptr, nullptr, &p);
}

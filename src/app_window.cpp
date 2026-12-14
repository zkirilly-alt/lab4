#include "app_window.hpp"
#include "button_actions.hpp"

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

    GtkWidget* window = gtk_application_window_new(app);
    gtk_window_set_title(GTK_WINDOW(window), "ЛР №1 — Бинарное дерево поиска");
    gtk_window_set_default_size(GTK_WINDOW(window), 940, 850);

    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 9);
    gtk_widget_set_margin_top(box, 16);
    gtk_widget_set_margin_bottom(box, 16);
    gtk_widget_set_margin_start(box, 16);
    gtk_widget_set_margin_end(box, 16);
    gtk_window_set_child(GTK_WINDOW(window), box);

    const char* types[] = {
        "Целые числа", "Вещественные числа", "Комплексные числа", "Строки",
        "Функции", "Студенты", "Преподаватели", nullptr
    };
    GtkWidget* fields = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(fields), 7);
    gtk_grid_set_column_spacing(GTK_GRID(fields), 12);
    gtk_box_append(GTK_BOX(box), fields);

    GtkWidget* type = gtk_drop_down_new_from_strings(types);
    p.type = GTK_DROP_DOWN(type);
    gtk_grid_attach(GTK_GRID(fields), label("Тип ключа"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(fields), type, 1, 0, 1, 1);

    p.key = addField(fields, 1, "Ключ");
    p.extra = addField(fields, 2, "Дополнительные данные");
    p.format = addField(fields, 3, "Формат обхода");
    gtk_entry_set_placeholder_text(p.extra, "Строка дерева, путь, префикс, аргумент или начальное число");
    gtk_editable_set_text(GTK_EDITABLE(p.format), "{К}(Л)[П]");

    GtkWidget* buttons = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(buttons), 6);
    gtk_grid_set_column_spacing(GTK_GRID(buttons), 6);
    gtk_grid_set_column_homogeneous(GTK_GRID(buttons), true);
    gtk_box_append(GTK_BOX(box), buttons);

    const char* names[] = {
        "Вставить", "Найти ключ", "Удалить", "Балансировка",
        "map", "where", "reduce", "Прошивка ЛКП",
        "Сохранить в строку", "Загрузить из строки", "Извлечь поддерево", "Найти поддерево",
        "Объединить", "Путь от корня", "Путь от ключа", "Сгенерировать", "Вызвать функцию"
    };
    for (int i = Insert; i <= Call; ++i) {
        GtkWidget* button = gtk_button_new_with_label(names[i]);
        g_object_set_data(G_OBJECT(button), "command", GINT_TO_POINTER(i));
        g_signal_connect(button, "clicked", G_CALLBACK(onButton), &p);
        gtk_grid_attach(GTK_GRID(buttons), button, i % 4, i / 4, 1, 1);
    }

    GtkWidget* notebook = gtk_notebook_new();
    gtk_widget_set_vexpand(notebook, true);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), makeDrawing(p.drawing), gtk_label_new("Схема дерева"));
    GtkWidget* textPage = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    p.current = addOutput(textPage, true);
    gtk_notebook_append_page(GTK_NOTEBOOK(notebook), textPage, gtk_label_new("Строка дерева"));
    gtk_box_append(GTK_BOX(box), notebook);
    gtk_box_append(GTK_BOX(box), label("Результат операции"));
    p.result = addOutput(box, false);
    g_signal_connect(type, "notify::selected", G_CALLBACK(onTypeChanged), &p);
    onTypeChanged(nullptr, nullptr, &p);
    gtk_window_present(GTK_WINDOW(window));
}

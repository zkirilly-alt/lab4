#pragma once

#include "dynamic_array.hpp"

#include <gtk/gtk.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <string>

struct DrawnNode {
    std::string key;
    int depth;
    int left;
    int right;
};

struct TreeDrawing {
    GtkDrawingArea* area;
    GtkWidget* hint;
    DynamicArray<DrawnNode> nodes;
};

inline constexpr int nodeSpacing = 72;
inline constexpr int levelSpacing = 72;

inline void drawTree(GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer data) {
    const auto& nodes = static_cast<TreeDrawing*>(data)->nodes;
    cairo_set_source_rgb(cr, 0.145, 0.153, 0.175);
    cairo_paint(cr);

    PangoLayout* text = pango_cairo_create_layout(cr);
    if (nodes.empty()) {
        pango_layout_set_text(text, "Дерево пустое", -1);
        int textWidth, textHeight;
        pango_layout_get_pixel_size(text, &textWidth, &textHeight);
        cairo_set_source_rgb(cr, 0.73, 0.76, 0.82);
        cairo_move_to(cr, (width - textWidth) / 2.0, (height - textHeight) / 2.0);
        pango_cairo_show_layout(cr, text);
        g_object_unref(text);
        return;
    }

    double spacing = std::clamp(width / static_cast<double>(nodes.size()),
                                static_cast<double>(nodeSpacing), 124.0);
    double start = (width - spacing * (nodes.size() - 1)) / 2.0;
    auto x = [&](int index) { return start + spacing * index; };
    auto y = [&](int index) { return 36 + levelSpacing * nodes[index].depth; };

    cairo_set_line_width(cr, 1.5);
    cairo_set_source_rgb(cr, 0.54, 0.58, 0.66);
    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        for (int child : {nodes[i].left, nodes[i].right}) {
            if (child >= 0) {
                cairo_move_to(cr, x(i), y(i));
                cairo_line_to(cr, x(child), y(child));
            }
        }
    }
    cairo_stroke(cr);

    pango_layout_set_width(text, 43 * PANGO_SCALE);
    pango_layout_set_alignment(text, PANGO_ALIGN_CENTER);
    pango_layout_set_single_paragraph_mode(text, true);
    pango_layout_set_ellipsize(text, PANGO_ELLIPSIZE_END);

    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        cairo_new_sub_path(cr);
        cairo_arc(cr, x(i), y(i), 26, 0, 2 * G_PI);
        if (nodes[i].depth == 0) {
            cairo_set_source_rgb(cr, 0.92, 0.85, 0.99);
        } else {
            cairo_set_source_rgb(cr, 0.83, 0.9, 1.0);
        }
        cairo_fill_preserve(cr);
        cairo_set_source_rgb(cr, 0.09, 0.11, 0.17);
        cairo_stroke(cr);

        pango_layout_set_text(text, nodes[i].key.c_str(), -1);
        int textHeight;
        pango_layout_get_pixel_size(text, nullptr, &textHeight);
        cairo_move_to(cr, x(i) - 21.5, y(i) - textHeight / 2.0);
        pango_cairo_show_layout(cr, text);
    }
    g_object_unref(text);
}

inline GtkWidget* makeDrawing(TreeDrawing& drawing) {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget* scroll = gtk_scrolled_window_new();
    GtkWidget* area = gtk_drawing_area_new();

    drawing.area = GTK_DRAWING_AREA(area);
    drawing.hint = gtk_label_new("На схеме показаны первые 7 уровней");
    gtk_widget_set_visible(drawing.hint, false);
    gtk_widget_set_vexpand(scroll, true);
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), area);
    gtk_box_append(GTK_BOX(page), scroll);
    gtk_box_append(GTK_BOX(page), drawing.hint);
    gtk_drawing_area_set_draw_func(drawing.area, drawTree, &drawing, nullptr);
    return page;
}

inline void refreshDrawing(TreeDrawing& drawing, bool clipped) {
    int height = levelSpacing;
    for (const DrawnNode& node : drawing.nodes) {
        height = std::max(height, (node.depth + 1) * levelSpacing);
    }
    gtk_drawing_area_set_content_width(drawing.area, static_cast<int>(drawing.nodes.size()) * nodeSpacing);
    gtk_drawing_area_set_content_height(drawing.area, height);
    gtk_widget_set_visible(drawing.hint, clipped);
    gtk_widget_queue_draw(GTK_WIDGET(drawing.area));
}

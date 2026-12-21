#pragma once

#include "dynamic_array.hpp"
#include "gtk_object.hpp"

#include <gtk/gtk.h>
#include <pango/pangocairo.h>

#include <algorithm>
#include <cmath>
#include <string>

struct DrawnNode {
    std::string key;
    int depth;
    int left;
    int right;
    std::string input;
    int visit = 0;
    int column = 0;
};

struct DrawnTree {
    int id;
    int first;
    int count;
};

struct TreeDrawing {
    GtkDrawingArea* area;
    GtkScrolledWindow* scroll;
    GtkWidget* feedback;
    GtkPopover* contextMenu;
    DynamicArray<DrawnNode> nodes;
    DynamicArray<DrawnTree> trees;
    DynamicArray<int> selectedTrees;
    int activeTree = 0;
    int selectedNode = -1;
    bool treeSelected = false;
    double zoom = 1.0;
    double pointerX = 0.0;
    double pointerY = 0.0;
    int contentHeight = 0;
};

inline constexpr int nodeSpacing = 72;
inline constexpr int levelSpacing = 72;

inline int drawingSlots(const TreeDrawing& drawing) {
    int slots = 0;
    for (const auto& tree : drawing.trees) {
        slots += std::max(1, tree.count) + 1;
    }
    return std::max(1, slots - 1);
}

inline double drawingSpacing(const TreeDrawing& drawing, int width) {
    return std::clamp(width / static_cast<double>(drawingSlots(drawing)),
                      static_cast<double>(nodeSpacing), 124.0);
}

inline double firstCenter(const TreeDrawing& drawing, int width) {
    return (width - drawingSpacing(drawing, width) * (drawingSlots(drawing) - 1)) / 2.0;
}

inline double drawingCoordinate(const TreeDrawing& drawing, double pixels) {
    return pixels / drawing.zoom;
}

inline int drawingExtent(const TreeDrawing& drawing, double pixels) {
    return static_cast<int>(std::lround(drawingCoordinate(drawing, pixels)));
}

inline int nodeY(const DrawnNode& node) {
    return 36 + levelSpacing * node.depth;
}

inline void drawTree(GtkDrawingArea*, cairo_t* cr, int width, int height, gpointer data) {
    const auto& drawing = *static_cast<TreeDrawing*>(data);
    const auto& nodes = drawing.nodes;
    cairo_save(cr);
    cairo_scale(cr, drawing.zoom, drawing.zoom);
    width = drawingExtent(drawing, width);
    height = drawingExtent(drawing, height);
    cairo_set_source_rgb(cr, 0.145, 0.153, 0.175);
    cairo_paint(cr);

    auto layout = ownGObject(pango_cairo_create_layout(cr));
    auto* text = layout.get();
    if (nodes.empty() && drawing.trees.size() <= 1) {
        pango_layout_set_text(text, "Дерево пустое", -1);
        int textWidth, textHeight;
        pango_layout_get_pixel_size(text, &textWidth, &textHeight);
        cairo_set_source_rgb(cr, 0.73, 0.76, 0.82);
        cairo_move_to(cr, (width - textWidth) / 2.0, (height - textHeight) / 2.0);
        pango_cairo_show_layout(cr, text);
        cairo_restore(cr);
        return;
    }

    const double spacing = drawingSpacing(drawing, width);
    const double start = firstCenter(drawing, width);
    int slot = 0;
    for (const auto& tree : drawing.trees) {
        const int columns = std::max(1, tree.count);
        const double left = start + spacing * (slot - 0.5);
        const bool active = tree.id == drawing.activeTree;
        const bool selected = std::ranges::find(drawing.selectedTrees, tree.id) != drawing.selectedTrees.end();
        if (drawing.trees.size() > 1 || selected) {
            if (active) {
                cairo_set_source_rgb(cr, 0.42, 0.73, 1.0);
            } else if (selected) {
                cairo_set_source_rgb(cr, 0.42, 0.73, 0.85);
            } else {
                cairo_set_source_rgb(cr, 0.29, 0.32, 0.38);
            }
            cairo_set_line_width(cr, active ? 3 : selected ? 2 : 1);
            cairo_rectangle(cr, left + 4, 4, columns * spacing - 8, height - 8);
            cairo_stroke(cr);
        }
        if (tree.count == 0) {
            pango_layout_set_text(text, "Пусто", -1);
            int textWidth;
            pango_layout_get_pixel_size(text, &textWidth, nullptr);
            cairo_set_source_rgb(cr, 0.73, 0.76, 0.82);
            cairo_move_to(cr, start + spacing * slot - textWidth / 2.0, 29);
            pango_cairo_show_layout(cr, text);
        }
        slot += columns + 1;
    }
    auto x = [&](int index) { return start + spacing * nodes[index].column; };
    auto y = [&](int index) { return nodeY(nodes[index]); };

    double minX, minY, maxX, maxY;
    cairo_clip_extents(cr, &minX, &minY, &maxX, &maxY);

    cairo_set_line_width(cr, 1.5);
    cairo_set_source_rgb(cr, 0.54, 0.58, 0.66);
    for (int i = 0; i < static_cast<int>(nodes.size()); ++i) {
        for (int child : {nodes[i].left, nodes[i].right}) {
            if (child >= 0 &&
                std::max(x(i), x(child)) >= minX - 1 && std::min(x(i), x(child)) <= maxX + 1 &&
                std::max(y(i), y(child)) >= minY - 1 && std::min(y(i), y(child)) <= maxY + 1) {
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
        if (x(i) + 56 < minX || x(i) - 27 > maxX || y(i) + 56 < minY || y(i) - 27 > maxY) {
            continue;
        }
        cairo_new_sub_path(cr);
        cairo_arc(cr, x(i), y(i), 26, 0, 2 * G_PI);
        if (i == drawing.selectedNode) {
            cairo_set_source_rgb(cr, 1, 0.76, 0.31);
        } else if (nodes[i].visit > 0) {
            cairo_set_source_rgb(cr, 0.47, 0.87, 0.68);
        } else if (nodes[i].depth == 0) {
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
        if (nodes[i].visit > 0) {
            const auto number = std::to_string(nodes[i].visit);
            pango_layout_set_text(text, number.c_str(), -1);
            cairo_set_source_rgb(cr, 0.72, 0.97, 0.83);
            cairo_move_to(cr, x(i) + 10, y(i) + 20);
            pango_cairo_show_layout(cr, text);
        }
    }
    cairo_restore(cr);
}

inline GtkWidget* makeDrawing(TreeDrawing& drawing) {
    GtkWidget* page = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    GtkWidget* scroll = gtk_scrolled_window_new();
    GtkWidget* area = gtk_drawing_area_new();

    drawing.area = GTK_DRAWING_AREA(area);
    drawing.scroll = GTK_SCROLLED_WINDOW(scroll);
    drawing.feedback = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(drawing.feedback), 0);
    gtk_label_set_ellipsize(GTK_LABEL(drawing.feedback), PANGO_ELLIPSIZE_END);
    gtk_widget_set_vexpand(scroll, true);
    auto* overlay = GTK_OVERLAY(gtk_overlay_new());
    gtk_overlay_set_child(overlay, area);
    drawing.contextMenu = GTK_POPOVER(gtk_popover_new());
    gtk_overlay_add_overlay(overlay, GTK_WIDGET(drawing.contextMenu));
    gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scroll), GTK_WIDGET(overlay));
    gtk_box_append(GTK_BOX(page), drawing.feedback);
    gtk_box_append(GTK_BOX(page), scroll);
    gtk_drawing_area_set_draw_func(drawing.area, drawTree, &drawing, nullptr);
    return page;
}

inline void resizeDrawing(TreeDrawing& drawing) {
    const int width = static_cast<int>(std::lround(drawingSlots(drawing) * nodeSpacing * drawing.zoom));
    const int height = static_cast<int>(std::lround(drawing.contentHeight * drawing.zoom));
    gtk_drawing_area_set_content_width(drawing.area, width);
    gtk_drawing_area_set_content_height(drawing.area, height);
    gtk_widget_queue_draw(GTK_WIDGET(drawing.area));
}

inline void refreshDrawing(TreeDrawing& drawing) {
    int height = levelSpacing;
    int slot = 0;
    for (const auto& tree : drawing.trees) {
        for (int i = 0; i < tree.count; ++i) {
            auto& node = drawing.nodes[tree.first + i];
            node.column = slot + i;
            height = std::max(height, (node.depth + 1) * levelSpacing);
        }
        slot += std::max(1, tree.count) + 1;
    }
    drawing.contentHeight = height;
    resizeDrawing(drawing);
}

#pragma once

#include "binary_search_tree.hpp"
#include "tree_drawing.hpp"
#include "value_types.hpp"

#include <array>
#include <variant>

using TreeResult = std::variant<BinarySearchTree<int>, BinarySearchTree<double>,
    BinarySearchTree<std::complex<double>, ComplexLess>, BinarySearchTree<std::string>,
    BinarySearchTree<NamedFunction>, BinarySearchTree<Student>, BinarySearchTree<Teacher>>;

inline constexpr int keyTypeCount = std::variant_size_v<TreeResult>;

struct Program {
    BinarySearchTree<int> integers;
    BinarySearchTree<double> realNumbers;
    BinarySearchTree<std::complex<double>, ComplexLess> complexNumbers;
    BinarySearchTree<std::string> strings;
    BinarySearchTree<NamedFunction> functions;
    BinarySearchTree<Student> students;
    BinarySearchTree<Teacher> teachers;

    GtkDropDown* type;
    GtkEntry* key;
    GtkEntry* extra;
    GtkEntry* format;
    GtkTextBuffer* current;
    GtkTextBuffer* result;
    GtkButton* inputAction = nullptr;
    TreeDrawing drawing;
    DynamicArray<TreeResult> results;
    std::array<bool, keyTypeCount> used{};
    int activeTree = 0;
};

enum class Command {
    Insert, Find, Remove, Balance,
    Map, Where, Reduce, Thread,
    Save, Load, Subtree, FindSubtree,
    Merge, Path, RelativePath, Generate, Call
};

void onButton(GtkButton* button, gpointer data);
void onInputActivated(GtkEntry* entry, gpointer data);
void onTypeChanged(GObject* object, GParamSpec* property, gpointer data);
void onDrawingPressed(GtkGestureClick* gesture, int presses, double x, double y, gpointer data);

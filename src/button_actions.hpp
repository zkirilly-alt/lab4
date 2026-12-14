#pragma once

#include "binary_search_tree.hpp"
#include "tree_drawing.hpp"
#include "value_types.hpp"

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
    TreeDrawing drawing;
};

enum Command {
    Insert, Find, Remove, Balance,
    Map, Where, Reduce, Thread,
    Save, Load, Subtree, FindSubtree,
    Merge, Path, RelativePath, Generate, Call
};

void onButton(GtkButton* button, gpointer data);
void onTypeChanged(GObject* object, GParamSpec* property, gpointer data);

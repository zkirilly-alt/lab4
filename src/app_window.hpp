#pragma once

#include <gtk/gtk.h>

struct Program;

void fillWindow(GtkWindow* window, Program& program);
void activate(GtkApplication* app, gpointer data);

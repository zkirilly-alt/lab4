#include "app_window.hpp"
#include "button_actions.hpp"

int main(int argc, char** argv) {
    Program program;
    GtkApplication* app = gtk_application_new("org.student.lab1", G_APPLICATION_DEFAULT_FLAGS);
    g_signal_connect(app, "activate", G_CALLBACK(activate), &program);
    int status = g_application_run(G_APPLICATION(app), argc, argv);
    g_object_unref(app);
    return status;
}

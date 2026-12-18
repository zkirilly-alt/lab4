#include "app_window.hpp"
#include "button_actions.hpp"
#include "gtk_object.hpp"

int main(int argc, char** argv) {
    Program program{};
    auto app = ownGObject(gtk_application_new("org.student.lab1", G_APPLICATION_DEFAULT_FLAGS));
    g_signal_connect(app.get(), "activate", G_CALLBACK(activate), &program);
    return g_application_run(G_APPLICATION(app.get()), argc, argv);
}

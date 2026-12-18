#pragma once

#include <glib-object.h>
#include <memory>

template<class T>
auto ownGObject(T* object) {
    return std::unique_ptr<T, decltype(&g_object_unref)>(object, g_object_unref);
}

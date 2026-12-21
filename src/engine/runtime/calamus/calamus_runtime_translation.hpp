#pragma once

#include "slinky/jnienv.h"

extern "C" void oneclient_calamus_set_active(int active);
extern "C" int oneclient_calamus_is_active();
extern "C" void oneclient_calamus_set_display_methods(int active);
extern "C" int oneclient_calamus_display_methods();
extern "C" const char *oneclient_calamus_class_name(const char *name);
extern "C" int oneclient_calamus_translate_hook(const char *owner, const char *name, const char *desc, int kind,
                                                 char *owner_out, unsigned owner_size,
                                                 char *name_out, unsigned name_size,
                                                 char *desc_out, unsigned desc_size);
extern "C" jfieldID oneclient_calamus_get_field_id(JNIEnv *env, jclass owner, const char *name, const char *desc);
extern "C" jfieldID oneclient_calamus_get_static_field_id(JNIEnv *env, jclass owner, const char *name, const char *desc);
extern "C" jmethodID oneclient_calamus_get_method_id(JNIEnv *env, jclass owner, const char *name, const char *desc);
extern "C" jmethodID oneclient_calamus_get_static_method_id(JNIEnv *env, jclass owner, const char *name, const char *desc);

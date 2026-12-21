#pragma once

#include "slinky/runtime_backend.hpp"

class RuntimeBackend {
public:
    virtual ~RuntimeBackend() = default;
    virtual bool detect(JNIEnv *env) = 0;
    virtual const char *runtime_name() const = 0;
    virtual const char *runtime_version() const = 0;
    virtual bool resolve(JNIEnv *env, jobject loader, jmethodID load_class) = 0;
    virtual bool install_hooks() = 0;
    virtual bool remove_hooks() = 0;
    virtual bool reload(JNIEnv *env, jobject loader, jmethodID load_class) = 0;
    virtual bool stop() = 0;
    virtual RuntimeDiagnostics diagnostics() const = 0;
};

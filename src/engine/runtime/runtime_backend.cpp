#include "slinky/runtime_backend.hpp"

struct RuntimeVmTable {
    void *reserved0;
    void *reserved1;
    void *reserved2;
    void *reserved3;
    int (*AttachCurrentThread)(void *, void **, void *);
    int (*DetachCurrentThread)(void *);
    int (*GetEnv)(void *, void **, int);
    int (*AttachCurrentThreadAsDaemon)(void *, void **, void *);
};

static RuntimeVmTable *runtime_vm_table(void *vm) {
    return vm ? *static_cast<RuntimeVmTable **>(vm) : nullptr;
}

bool runtime_jni_enter(void *vm, RuntimeJniScope *scope) {
    if (!scope) return false;
    scope->env = nullptr;
    scope->attached = false;
    RuntimeVmTable *table = runtime_vm_table(vm);
    if (!table || !table->GetEnv) return false;
    void *env = nullptr;
    if (table->GetEnv(vm, &env, 0x00010008) == 0 && env) {
        scope->env = static_cast<JNIEnv *>(env);
        return true;
    }
    if (!table->AttachCurrentThreadAsDaemon) return false;
    if (table->AttachCurrentThreadAsDaemon(vm, &env, nullptr) != 0 || !env) return false;
    scope->env = static_cast<JNIEnv *>(env);
    scope->attached = true;
    return true;
}

void runtime_jni_leave(void *vm, RuntimeJniScope *scope) {
    if (!scope || !scope->attached) return;
    RuntimeVmTable *table = runtime_vm_table(vm);
    if (table && table->DetachCurrentThread) table->DetachCurrentThread(vm);
    scope->env = nullptr;
    scope->attached = false;
}

const char *runtime_lifecycle_name(RuntimeLifecycle state) {
    switch (state) {
        case RuntimeLifecycle::disabled: return "DISABLED";
        case RuntimeLifecycle::starting: return "STARTING";
        case RuntimeLifecycle::waiting_for_jvm: return "WAITING_FOR_JVM";
        case RuntimeLifecycle::waiting_for_minecraft: return "WAITING_FOR_MINECRAFT";
        case RuntimeLifecycle::resolving_mappings: return "RESOLVING_MAPPINGS";
        case RuntimeLifecycle::installing_hooks: return "INSTALLING_HOOKS";
        case RuntimeLifecycle::ready: return "READY";
        case RuntimeLifecycle::reloading: return "RELOADING";
        case RuntimeLifecycle::stopping: return "STOPPING";
        case RuntimeLifecycle::stopped: return "STOPPED";
        case RuntimeLifecycle::failed: return "FAILED";
    }
    return "UNKNOWN";
}

unsigned long long runtime_capability_bits(RuntimeCapability capability) {
    return static_cast<unsigned long long>(capability);
}

OneClientKeyCodes oneclient_key_codes() {
    return {48, 47, 49, 58, 27, 26, 54, 14, 15, 44, 59};
}

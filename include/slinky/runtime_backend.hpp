#pragma once

#include "slinky/jnienv.h"

enum class RuntimeCapability : unsigned long long {
    none = 0,
    player = 1ull << 0,
    current_screen = 1ull << 1,
    game_settings = 1ull << 2,
    mouse_helper = 1ull << 3,
    tick = 1ull << 4,
    render = 1ull << 5,
    mouse = 1ull << 6,
    gui_input = 1ull << 7,
    controls_init = 1ull << 8,
    key_set_state = 1ull << 9,
    key_is_down = 1ull << 10,
    key_code = 1ull << 11,
    key_pressed = 1ull << 12,
    key_tick = 1ull << 13,
};

inline RuntimeCapability operator|(RuntimeCapability left, RuntimeCapability right) {
    return static_cast<RuntimeCapability>(static_cast<unsigned long long>(left) |
                                          static_cast<unsigned long long>(right));
}

struct MethodSpec {
    const char *owner;
    const char *name;
    const char *descriptor;
    RuntimeCapability capability;
    bool required;
    bool is_static = false;
};

struct FieldSpec {
    const char *owner;
    const char *name;
    const char *descriptor;
    RuntimeCapability capability;
    bool required;
};

enum class RuntimeLifecycle : unsigned char {
    disabled,
    starting,
    waiting_for_jvm,
    waiting_for_minecraft,
    resolving_mappings,
    installing_hooks,
    ready,
    reloading,
    stopping,
    stopped,
    failed,
};

struct RuntimeDiagnostics {
    RuntimeLifecycle lifecycle;
    unsigned long long active_capabilities;
    unsigned required_mappings;
    unsigned missing_required_mappings;
    unsigned missing_optional_mappings;
    unsigned reload_count;
    unsigned callbacks_in_flight;
    unsigned long long mapping_hash;
    const char *last_jni_error;
    const char *last_missing_mapping;
};

struct RuntimeCallbacks {
    void (*on_tick_begin)();
    void (*on_tick_end)();
    void (*on_render_begin)(float partial_tick, long long frame_time, int width, int height);
    void (*on_render_end)();
    void (*on_mouse)(int delta_x, int delta_y, int focused, int cursor_owned);
    void (*on_gui_action)(jobject action);
    void (*on_controls_init)();
};

struct OneClientKeyCodes {
    int b;
    int v;
    int n;
    int caps_lock;
    int right_bracket;
    int left_bracket;
    int right_shift;
    int backspace;
    int tab;
    int z;
    int f1;
};

struct RuntimeJniScope {
    JNIEnv *env;
    bool attached;
};

bool runtime_jni_enter(void *vm, RuntimeJniScope *scope);
void runtime_jni_leave(void *vm, RuntimeJniScope *scope);

const char *runtime_lifecycle_name(RuntimeLifecycle state);
unsigned long long runtime_capability_bits(RuntimeCapability capability);
OneClientKeyCodes oneclient_key_codes();

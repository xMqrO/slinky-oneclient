#include "oneclient_calamus_backend.hpp"

#include "slinky/jnienv.h"

extern "C" void slinky_logf(const char *fmt, ...);

namespace {

const char *const kRuntimeName = "OneClient";
const char *const kRuntimeVersion = "1.8.9";

const FieldSpec kFields[] = {
    {"net/minecraft/client/Minecraft", "f_28396371", "Lnet/minecraft/unmapped/C_57778754;", RuntimeCapability::player, true},
    {"net/minecraft/client/Minecraft", "f_70816363", "Lnet/minecraft/unmapped/C_85740840;", RuntimeCapability::current_screen, true},
    {"net/minecraft/client/Minecraft", "f_58088711", "Lnet/minecraft/unmapped/C_76792751;", RuntimeCapability::game_settings, true},
    {"net/minecraft/client/Minecraft", "f_50256989", "Lnet/minecraft/unmapped/C_49760106;", RuntimeCapability::mouse_helper, true},
};

const MethodSpec kMethods[] = {
    {"net/minecraft/client/Minecraft", "m_67975642", "()V", RuntimeCapability::tick, true},
    {"net/minecraft/unmapped/C_03140863", "m_08357947", "(FJ)V", RuntimeCapability::render, true},
    {"net/minecraft/unmapped/C_49760106", "m_33715851", "()V", RuntimeCapability::mouse, true},
    {"net/minecraft/unmapped/C_85740840", "m_30778170", "(Lnet/minecraft/unmapped/C_85125467;)V", RuntimeCapability::gui_input, true},
    {"net/minecraft/unmapped/C_67645866", "m_41805697", "()V", RuntimeCapability::controls_init, true},
    {"net/minecraft/unmapped/C_23708450", "m_57566831", "(IZ)V", RuntimeCapability::key_set_state, true, true},
    {"net/minecraft/unmapped/C_23708450", "m_70603120", "()Z", RuntimeCapability::key_is_down, true},
    {"net/minecraft/unmapped/C_23708450", "m_31350030", "()I", RuntimeCapability::key_code, true},
    {"net/minecraft/unmapped/C_23708450", "m_37810647", "()Z", RuntimeCapability::key_pressed, true},
    {"net/minecraft/unmapped/C_23708450", "m_48437315", "(I)V", RuntimeCapability::key_tick, true, true},
};

void clear_exception(JNIEnv *env, const char *where) {
    if (!env || !(*env)->ExceptionCheck(env)) return;
    (*env)->ExceptionClear(env);
    slinky_logf("oneclient: JNI exception cleared at %s", where);
}

} // namespace

void OneClientCalamusBackend::initialize() {
    if (initialized_) return;
    initialized_ = true;
    lifecycle_ = RuntimeLifecycle::disabled;
    callbacks_ = {};
    diagnostics_ = {};
    diagnostics_.lifecycle = RuntimeLifecycle::disabled;
    diagnostics_.required_mappings = 14;
    diagnostics_.last_jni_error = "";
    diagnostics_.last_missing_mapping = "";
}

bool OneClientCalamusBackend::detect(JNIEnv *env) {
    lifecycle_ = RuntimeLifecycle::waiting_for_minecraft;
    diagnostics_.lifecycle = lifecycle_;
    if (!env) return false;
    jclass cls = (*env)->FindClass(env, "net/minecraft/client/Minecraft");
    if (!cls) {
        clear_exception(env, "detect Minecraft");
        return false;
    }
    (*env)->DeleteLocalRef(env, cls);
    return true;
}

const char *OneClientCalamusBackend::runtime_name() const { return kRuntimeName; }
const char *OneClientCalamusBackend::runtime_version() const { return kRuntimeVersion; }

bool OneClientCalamusBackend::resolve_class(JNIEnv *env, jobject loader, jmethodID load_class, const char *name, jclass *out) {
    if (!env || !loader || !load_class || !out) return false;
    char dotted[160];
    unsigned i = 0;
    for (; name[i] && i + 1 < sizeof(dotted); ++i) dotted[i] = name[i] == '/' ? '.' : name[i];
    dotted[i] = 0;
    jstring text = (*env)->NewStringUTF(env, dotted);
    if (!text) return false;
    jobject loaded = (*env)->CallObjectMethod(env, loader, load_class, text);
    (*env)->DeleteLocalRef(env, text);
    if (!loaded || (*env)->ExceptionCheck(env)) {
        clear_exception(env, name);
        return false;
    }
    *out = static_cast<jclass>((*env)->NewGlobalRef(env, loaded));
    (*env)->DeleteLocalRef(env, loaded);
    return *out != nullptr;
}

bool OneClientCalamusBackend::resolve_method(JNIEnv *env, jclass owner, const MethodSpec &spec, jmethodID *out) {
    if (!env || !owner || !out) return false;
    *out = spec.is_static ? (*env)->GetStaticMethodID(env, owner, spec.name, spec.descriptor)
                          : (*env)->GetMethodID(env, owner, spec.name, spec.descriptor);
    if (!*out) {
        clear_exception(env, spec.name);
        fail("required method missing", spec.name);
        return false;
    }
    diagnostics_.active_capabilities |= runtime_capability_bits(spec.capability);
    return true;
}

bool OneClientCalamusBackend::resolve_field(JNIEnv *env, jclass owner, const FieldSpec &spec, jfieldID *out) {
    if (!env || !owner || !out) return false;
    *out = (*env)->GetFieldID(env, owner, spec.name, spec.descriptor);
    if (!*out) {
        clear_exception(env, spec.name);
        fail("required field missing", spec.name);
        return false;
    }
    diagnostics_.active_capabilities |= runtime_capability_bits(spec.capability);
    return true;
}

void OneClientCalamusBackend::fail(const char *message, const char *mapping) {
    lifecycle_ = RuntimeLifecycle::failed;
    diagnostics_.lifecycle = lifecycle_;
    diagnostics_.last_jni_error = message;
    diagnostics_.last_missing_mapping = mapping;
    ++diagnostics_.missing_required_mappings;
    slinky_logf("oneclient: %s: %s", message, mapping ? mapping : "?");
}

bool OneClientCalamusBackend::resolve(JNIEnv *env, jobject loader, jmethodID load_class) {
    lifecycle_ = RuntimeLifecycle::resolving_mappings;
    diagnostics_.lifecycle = lifecycle_;
    diagnostics_.active_capabilities = 0;
    diagnostics_.missing_required_mappings = 0;

    jclass *classes[] = {&minecraft_, &entity_renderer_, &mouse_helper_, &gui_screen_, &gui_controls_, &key_binding_};
    const char *names[] = {"net/minecraft/client/Minecraft", "net/minecraft/unmapped/C_03140863",
                           "net/minecraft/unmapped/C_49760106", "net/minecraft/unmapped/C_85740840",
                           "net/minecraft/unmapped/C_67645866", "net/minecraft/unmapped/C_23708450"};
    for (unsigned i = 0; i < 6; ++i) {
        if (!resolve_class(env, loader, load_class, names[i], classes[i])) return false;
    }

    if (!resolve_field(env, minecraft_, kFields[0], &minecraft_player_) ||
        !resolve_field(env, minecraft_, kFields[1], &minecraft_screen_) ||
        !resolve_field(env, minecraft_, kFields[2], &minecraft_settings_) ||
        !resolve_field(env, minecraft_, kFields[3], &minecraft_mouse_)) return false;
    jmethodID *methods[] = {&minecraft_tick_, &entity_render_, &mouse_change_, &gui_action_, &controls_init_,
                            &key_set_state_, &key_is_down_, &key_code_, &key_pressed_, &key_tick_};
    jclass method_classes[] = {minecraft_, entity_renderer_, mouse_helper_, gui_screen_, gui_controls_, key_binding_,
                               key_binding_, key_binding_, key_binding_, key_binding_};
    for (unsigned i = 0; i < 10; ++i) {
        if (!resolve_method(env, method_classes[i], kMethods[i], methods[i])) return false;
    }
    lifecycle_ = RuntimeLifecycle::ready;
    diagnostics_.lifecycle = lifecycle_;
    accepting_callbacks_ = true;
    return true;
}

bool OneClientCalamusBackend::install_hooks() {
    if (lifecycle_ != RuntimeLifecycle::ready) {
        fail("hook boundary requested before mappings were ready", "lifecycle");
        return false;
    }
    if (hooks_installed_) return true;
    lifecycle_ = RuntimeLifecycle::installing_hooks;
    diagnostics_.lifecycle = lifecycle_;
    hooks_installed_ = true;
    accepting_callbacks_ = true;
    lifecycle_ = RuntimeLifecycle::ready;
    diagnostics_.lifecycle = lifecycle_;
    return true;
}

bool OneClientCalamusBackend::remove_hooks() {
    accepting_callbacks_ = false;
    hooks_installed_ = false;
    return true;
}

bool OneClientCalamusBackend::reload(JNIEnv *env, jobject loader, jmethodID load_class) {
    lifecycle_ = RuntimeLifecycle::reloading;
    diagnostics_.lifecycle = lifecycle_;
    accepting_callbacks_ = false;
    if (diagnostics_.callbacks_in_flight != 0) return false;
    remove_hooks();
    clear_references(env);
    ++diagnostics_.reload_count;
    return resolve(env, loader, load_class) && install_hooks();
}

bool OneClientCalamusBackend::stop(JNIEnv *env) {
    lifecycle_ = RuntimeLifecycle::stopping;
    diagnostics_.lifecycle = lifecycle_;
    accepting_callbacks_ = false;
    if (diagnostics_.callbacks_in_flight != 0) return false;
    hooks_installed_ = false;
    if (env) clear_references(env);
    lifecycle_ = RuntimeLifecycle::stopped;
    diagnostics_.lifecycle = lifecycle_;
    return true;
}

void OneClientCalamusBackend::clear_references(JNIEnv *env) {
    if (!env) return;
    jclass *classes[] = {&minecraft_, &entity_renderer_, &mouse_helper_, &gui_screen_, &gui_controls_, &key_binding_};
    for (jclass *cls : classes) {
        if (*cls) (*env)->DeleteGlobalRef(env, *cls);
        *cls = nullptr;
    }
    minecraft_player_ = nullptr; minecraft_screen_ = nullptr; minecraft_settings_ = nullptr; minecraft_mouse_ = nullptr;
    minecraft_tick_ = nullptr; entity_render_ = nullptr; mouse_change_ = nullptr; gui_action_ = nullptr;
    controls_init_ = nullptr; key_set_state_ = nullptr; key_is_down_ = nullptr; key_code_ = nullptr;
    key_pressed_ = nullptr; key_tick_ = nullptr;
}

RuntimeDiagnostics OneClientCalamusBackend::diagnostics() const { return diagnostics_; }

void OneClientCalamusBackend::set_callbacks(const RuntimeCallbacks *callbacks) {
    if (callbacks) callbacks_ = *callbacks;
}

bool OneClientCalamusBackend::enter_callback() {
    if (!accepting_callbacks_) return false;
    ++diagnostics_.callbacks_in_flight;
    return true;
}

void OneClientCalamusBackend::leave_callback() {
    if (diagnostics_.callbacks_in_flight) --diagnostics_.callbacks_in_flight;
}

void OneClientCalamusBackend::tick_begin() {
    if (!enter_callback()) return;
    ++tick_callback_depth_;
    if (callbacks_.on_tick_begin) callbacks_.on_tick_begin();
}
void OneClientCalamusBackend::tick_end() {
    if (!tick_callback_depth_) return;
    --tick_callback_depth_;
    if (callbacks_.on_tick_end) callbacks_.on_tick_end();
    leave_callback();
}
void OneClientCalamusBackend::render_begin(float pt, long long time, int width, int height) {
    if (!enter_callback()) return;
    ++render_callback_depth_;
    if (callbacks_.on_render_begin) callbacks_.on_render_begin(pt, time, width, height);
}
void OneClientCalamusBackend::render_end() {
    if (!render_callback_depth_) return;
    --render_callback_depth_;
    if (callbacks_.on_render_end) callbacks_.on_render_end();
    leave_callback();
}
void OneClientCalamusBackend::mouse(int dx, int dy, int focused, int cursor_owned) {
    if (enter_callback() && callbacks_.on_mouse) callbacks_.on_mouse(dx, dy, focused, cursor_owned);
    leave_callback();
}
void OneClientCalamusBackend::gui_action(jobject action) {
    if (enter_callback() && callbacks_.on_gui_action) callbacks_.on_gui_action(action);
    leave_callback();
}
void OneClientCalamusBackend::controls_init() {
    if (enter_callback() && callbacks_.on_controls_init) callbacks_.on_controls_init();
    leave_callback();
}

extern "C" OneClientCalamusBackend *oneclient_calamus_backend() {
    static OneClientCalamusBackend backend = {};
    backend.initialize();
    return &backend;
}

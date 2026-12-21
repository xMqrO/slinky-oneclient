#pragma once

#include "runtime_backend.hpp"

class OneClientCalamusBackend final {
public:
    void initialize();

    bool detect(JNIEnv *env);
    const char *runtime_name() const;
    const char *runtime_version() const;
    bool resolve(JNIEnv *env, jobject loader, jmethodID load_class);
    bool install_hooks();
    bool remove_hooks();
    bool reload(JNIEnv *env, jobject loader, jmethodID load_class);
    bool stop(JNIEnv *env = nullptr);
    RuntimeDiagnostics diagnostics() const;

    bool enter_callback();
    void leave_callback();
    void set_callbacks(const RuntimeCallbacks *callbacks);
    void tick_begin();
    void tick_end();
    void render_begin(float partial_tick, long long frame_time, int width, int height);
    void render_end();
    void mouse(int delta_x, int delta_y, int focused, int cursor_owned);
    void gui_action(jobject action);
    void controls_init();

private:
    bool resolve_class(JNIEnv *env, jobject loader, jmethodID load_class, const char *name, jclass *out);
    bool resolve_method(JNIEnv *env, jclass owner, const MethodSpec &spec, jmethodID *out);
    bool resolve_field(JNIEnv *env, jclass owner, const FieldSpec &spec, jfieldID *out);
    void fail(const char *message, const char *mapping);
    void clear_references(JNIEnv *env);

    RuntimeLifecycle lifecycle_;
    RuntimeCallbacks callbacks_;
    RuntimeDiagnostics diagnostics_;
    jclass minecraft_;
    jclass entity_renderer_;
    jclass mouse_helper_;
    jclass gui_screen_;
    jclass gui_controls_;
    jclass key_binding_;
    jfieldID minecraft_player_;
    jfieldID minecraft_screen_;
    jfieldID minecraft_settings_;
    jfieldID minecraft_mouse_;
    jmethodID minecraft_tick_;
    jmethodID entity_render_;
    jmethodID mouse_change_;
    jmethodID gui_action_;
    jmethodID controls_init_;
    jmethodID key_set_state_;
    jmethodID key_is_down_;
    jmethodID key_code_;
    jmethodID key_pressed_;
    jmethodID key_tick_;
    bool hooks_installed_;
    bool accepting_callbacks_;
    bool initialized_;
    unsigned tick_callback_depth_;
    unsigned render_callback_depth_;
};

extern "C" OneClientCalamusBackend *oneclient_calamus_backend();

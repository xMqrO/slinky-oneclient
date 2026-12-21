#include "calamus_runtime_translation.hpp"
#include "host_names.hpp"

namespace {

bool active;
bool display_methods;
char class_buffer[256];
char descriptor_buffer[1024];

bool same(const char *left, const char *right) {
    if (!left || !right) return false;
    while (*left && *right && *left == *right) { ++left; ++right; }
    return *left == 0 && *right == 0;
}

bool starts_with(const char *value, const char *prefix) {
    if (!value || !prefix) return false;
    while (*prefix) {
        if (*value++ != *prefix++) return false;
    }
    return true;
}

void normalize(const char *input, char *output, unsigned size) {
    if (!input || !output || !size) return;
    unsigned i = 0;
    for (; input[i] && i + 1 < size; ++i) output[i] = input[i] == '.' ? '/' : input[i];
    output[i] = 0;
}

const char *class_target(const char *input) {
    if (!active || !input) return input;
    normalize(input, class_buffer, sizeof(class_buffer));
    for (uint32_t i = 0; i < opendrip::kLegacyClassCount; ++i) {
        const auto &row = opendrip::kLegacyClasses[i];
        if (!same(class_buffer, row.notch) && !same(class_buffer, row.mcp)) continue;
        const char *target = opendrip::kCalamusClassNames[i];
        return target && *target ? target : input;
    }
    return input;
}

bool copy_descriptor(const char *input, char *output, unsigned size) {
    if (!input || !output || !size) return false;
    unsigned out = 0;
    for (unsigned i = 0; input[i] && out + 1 < size;) {
        if (input[i] != 'L') {
            output[out++] = input[i++];
            continue;
        }
        unsigned start = i++;
        while (input[i] && input[i] != ';') ++i;
        if (!input[i]) return false;
        char name[256];
        unsigned length = i - start - 1;
        if (length >= sizeof(name)) return false;
        for (unsigned j = 0; j < length; ++j) name[j] = input[start + 1 + j];
        name[length] = 0;
        const char *target = class_target(name);
        output[out++] = 'L';
        for (unsigned j = 0; target[j] && out + 1 < size; ++j) output[out++] = target[j];
        output[out++] = ';';
        ++i;
    }
    output[out] = 0;
    return true;
}

void copy_text(const char *input, char *output, unsigned size) {
    if (!output || !size) return;
    unsigned i = 0;
    if (input) {
        for (; input[i] && i + 1 < size; ++i) output[i] = input[i];
    }
    output[i] = 0;
}

int legacy_class_id(const char *owner) {
    if (!owner) return -1;
    char normalized[256];
    normalize(owner, normalized, sizeof(normalized));
    for (uint32_t i = 0; i < opendrip::kLegacyClassCount; ++i) {
        const auto &row = opendrip::kLegacyClasses[i];
        if (same(normalized, row.notch) || same(normalized, row.mcp)) return static_cast<int>(i);
    }
    return -1;
}

bool translate_hook_member(const char *owner, const char *name, const char *desc, int kind,
                           char *name_out, unsigned name_size, char *desc_out, unsigned desc_size) {
    const bool method = kind == 1 || kind == 2;
    const char *runtime_owner = class_target(owner);
    if (method) {
        auto set_method = [&](const char *runtime_name, const char *runtime_desc) {
            copy_text(runtime_name, name_out, name_size);
            copy_text(runtime_desc, desc_out, desc_size);
            return true;
        };
        if (same(runtime_owner, "net/minecraft/unmapped/C_34399650") && same(name, "func_72939_s"))
            return set_method("m_77531466", "()V");
        if (same(runtime_owner, "net/minecraft/unmapped/C_71252617")) {
            if (same(name, "func_177070_b"))
                return set_method("m_88630402", "(Lnet/minecraft/unmapped/C_74425583;)Z");
            if (same(name, "func_76986_a"))
                return set_method("m_91367739", "(Lnet/minecraft/unmapped/C_74425583;DDDFF)V");
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_34859172") && same(name, "func_76986_a"))
            return set_method("m_69546567", "(Lnet/minecraft/unmapped/C_23527099;DDDFF)V");
        if (same(runtime_owner, "net/minecraft/unmapped/C_74425583") && same(name, "func_70060_a"))
            return set_method("m_52468627", "(FFF)V");
    }
    const auto *rows = method ? opendrip::kLegacyMethods : opendrip::kLegacyFields;
    const auto *names = method ? opendrip::kCalamusMethodNames : opendrip::kCalamusFieldNames;
    const auto *descs = method ? opendrip::kCalamusMethodDescs : opendrip::kCalamusFieldDescs;
    const auto *offsets = method ? opendrip::kLegacyMethodOffsets : opendrip::kLegacyFieldOffsets;
    const int id = legacy_class_id(owner);
    if (id < 0 || !name || !desc) return false;

    char translated_desc[1024];
    if (!copy_descriptor(desc, translated_desc, sizeof(translated_desc))) return false;
    for (uint32_t i = offsets[id]; i < offsets[id + 1]; ++i) {
        const auto &row = rows[i];
        if (!same(name, row.notch) && !same(name, row.mcp) && !same(name, row.srg)) continue;
        if (!same(desc, row.desc) && !same(translated_desc, row.desc) && !same(desc, descs[i])) continue;
        const char *mapped_name = names[i];
        const char *mapped_desc = descs[i];
        if (!mapped_name || !*mapped_name) mapped_name = row.mcp && *row.mcp ? row.mcp : name;
        if (!mapped_desc || !*mapped_desc) mapped_desc = translated_desc;
        copy_text(mapped_name, name_out, name_size);
        copy_text(mapped_desc, desc_out, desc_size);
        return true;
    }
    return false;
}

bool owner_class(JNIEnv *env, jclass owner, char *out, unsigned size) {
    if (!env || !owner || !out || !size) return false;
    jclass class_class = (*env)->FindClass(env, "java/lang/Class");
    if (!class_class) { if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env); return false; }
    jmethodID get_name = (*env)->GetMethodID(env, class_class, "getName", "()Ljava/lang/String;");
    if (!get_name) { (*env)->DeleteLocalRef(env, class_class); if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env); return false; }
    jstring value = static_cast<jstring>((*env)->CallObjectMethod(env, owner, get_name));
    if ((*env)->ExceptionCheck(env) || !value) {
        (*env)->DeleteLocalRef(env, class_class);
        if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        return false;
    }
    const char *chars = (*env)->GetStringUTFChars(env, value, nullptr);
    if (!chars) { (*env)->DeleteLocalRef(env, value); (*env)->DeleteLocalRef(env, class_class); return false; }
    normalize(chars, out, size);
    (*env)->ReleaseStringUTFChars(env, value, chars);
    (*env)->DeleteLocalRef(env, value);
    (*env)->DeleteLocalRef(env, class_class);
    return true;
}

int owner_id(const char *runtime_name) {
    for (uint32_t i = 0; i < opendrip::kLegacyClassCount; ++i) {
        const char *target = opendrip::kCalamusClassNames[i];
        if (target && *target && same(runtime_name, target)) return static_cast<int>(i);
    }
    return -1;
}

template<bool Static, bool Method>
void *lookup(JNIEnv *env, jclass owner, const char *name, const char *desc) {
    if (!env || !owner || !name || !desc) return nullptr;
    char runtime_owner[256];
    char translated_desc[1024];
    if (!owner_class(env, owner, runtime_owner, sizeof(runtime_owner)) || !copy_descriptor(desc, translated_desc, sizeof(translated_desc))) {
        if constexpr (Method) {
        return Static ? (*env)->GetStaticMethodID(env, owner, name, desc) : (*env)->GetMethodID(env, owner, name, desc);
        }
        return Static ? (*env)->GetStaticFieldID(env, owner, name, desc) : (*env)->GetFieldID(env, owner, name, desc);
    }
    const int id = owner_id(runtime_owner);
    auto invoke = [&](const char *target_name, const char *target_desc) -> void * {
        void *value;
        if constexpr (Method) {
            value = Static ? (*env)->GetStaticMethodID(env, owner, target_name, target_desc)
                           : (*env)->GetMethodID(env, owner, target_name, target_desc);
        } else {
            value = Static ? (*env)->GetStaticFieldID(env, owner, target_name, target_desc)
                           : (*env)->GetFieldID(env, owner, target_name, target_desc);
        }
        return value;
    };
    auto invoke_super = [&](const char *target_name, const char *target_desc) -> void * {
        if constexpr (Method && !Static) {
            jclass super = (*env)->GetSuperclass(env, owner);
            if (super) {
                void *value = (*env)->GetMethodID(env, super, target_name, target_desc);
                (*env)->DeleteLocalRef(env, super);
                if (value) return value;
                if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
            }
        }
        return nullptr;
    };
    auto try_class = [&](uint32_t class_id) -> void * {
        const auto *rows = Method ? opendrip::kLegacyMethods : opendrip::kLegacyFields;
        const auto *names = Method ? opendrip::kCalamusMethodNames : opendrip::kCalamusFieldNames;
        const auto *descs = Method ? opendrip::kCalamusMethodDescs : opendrip::kCalamusFieldDescs;
        const auto *offsets = Method ? opendrip::kLegacyMethodOffsets : opendrip::kLegacyFieldOffsets;
        for (uint32_t i = offsets[class_id]; i < offsets[class_id + 1]; ++i) {
            const auto &row = rows[i];
            if (!same(name, row.notch) && !same(name, row.mcp) && !same(name, row.srg)) continue;
            if (!same(desc, row.desc) && !same(translated_desc, row.desc) && !same(desc, descs[i])) continue;
            const char *mapped_name = names[i];
            const char *mapped_desc = descs[i];
            if (!mapped_name || !*mapped_name) mapped_name = row.mcp && *row.mcp ? row.mcp : name;
            if (!mapped_desc || !*mapped_desc) mapped_desc = translated_desc;
            void *value = invoke(mapped_name, mapped_desc);
            if (value) return value;
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        }
        return nullptr;
    };
    if constexpr (Method) {
        if (same(runtime_owner, "net/minecraft/unmapped/C_95231345$C_25179823") && same(name, "func_150699_a")) {
            return invoke("m_70186969", translated_desc);
        }
    }
    if (id >= 0) {
        if (void *value = try_class(static_cast<uint32_t>(id))) return value;
        const uint32_t begin = Method ? opendrip::kLegacyMethodOffsets[id] : opendrip::kLegacyFieldOffsets[id];
        const uint32_t end = Method ? opendrip::kLegacyMethodOffsets[id + 1] : opendrip::kLegacyFieldOffsets[id + 1];
        (void)begin;
        (void)end;
        const uint32_t ancestor_begin = opendrip::kLegacyAncestorOffsets[id];
        const uint32_t ancestor_end = opendrip::kLegacyAncestorOffsets[id + 1];
        for (uint32_t i = ancestor_begin; i < ancestor_end; ++i) {
            if (void *value = try_class(opendrip::kLegacyAncestors[i])) return value;
        }
    }
    if constexpr (!Method) {
        if (same(runtime_owner, "net/minecraft/unmapped/C_32594356")) {
            const char *target = nullptr;
            if (same(name, "field_177962_a")) target = "f_39781383";
            if (same(name, "field_177960_b")) target = "f_62514677";
            if (same(name, "field_177961_c")) target = "f_38078371";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_05587068") && same(name, "field_150746_k")) {
            return invoke("f_32499547", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_20099658") && same(name, "field_149480_h")) {
            return invoke("f_28297836", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_20099658") && same(name, "field_149474_g")) {
            return invoke("f_21335956", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_20099658")) {
            const char *target = nullptr;
            if (same(name, "field_149479_a")) target = "f_10368271";
            if (same(name, "field_149477_b")) target = "f_17855840";
            if (same(name, "field_149478_c")) target = "f_05982420";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_98608386") && same(name, "field_149508_e")) {
            return invoke("f_91284961", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_18902094") && same(name, "field_149580_e")) {
            return invoke("f_66913551", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_27971442")) {
            const char *target = nullptr;
            if (same(name, "field_149417_a")) target = "f_60764831";
            if (same(name, "field_149415_b")) target = "f_90860806";
            if (same(name, "field_149416_c")) target = "f_24394355";
            if (same(name, "field_149414_d")) target = "f_70389458";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_48216712")) {
            const char *target = nullptr;
            if (same(name, "field_149074_a")) target = "f_07982948";
            if (same(name, "field_149072_b")) target = "f_97618032";
            if (same(name, "field_149073_c")) target = "f_41977547";
            if (same(name, "field_149070_d")) target = "f_94944364";
            if (same(name, "field_149071_e")) target = "f_66607760";
            if (same(name, "field_149068_f")) target = "f_14838797";
            if (same(name, "field_149069_g")) target = "f_86989131";
            if (same(name, "field_149075_h")) target = "f_16294085";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_14614014")) {
            const char *target = nullptr;
            if (same(name, "field_149458_a")) target = "f_01741962";
            if (same(name, "field_149456_b")) target = "f_99499911";
            if (same(name, "field_149457_c")) target = "f_10860240";
            if (same(name, "field_149454_d")) target = "f_84315661";
            if (same(name, "field_149455_e")) target = "f_08438658";
            if (same(name, "field_149453_f")) target = "f_70484552";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_11134548") && same(name, "field_149164_a")) {
            return invoke("f_56026007", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_54810664")) {
            const char *target = nullptr;
            if (same(name, "field_71184_b")) target = "f_00652100";
            if (same(name, "field_71185_c")) target = "f_13718234";
            if (same(name, "field_71182_d")) target = "f_98729689";
            if (same(name, "field_71183_e")) target = "f_25686687";
            if (same(name, "field_71180_f")) target = "f_97942722";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_39385348") && same(name, "field_149515_b")) {
            return invoke("f_00758356", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_04411667")) {
            const char *target = nullptr;
            if (same(name, "field_149152_f")) target = "f_21181371";
            if (same(name, "field_149153_g")) target = "f_01074667";
            if (same(name, "field_149159_h")) target = "f_37183581";
            if (target) return invoke(target, desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_26934808") && same(name, "field_76425_a")) {
            return invoke("f_21633586", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_84615110") && same(name, "field_77023_b")) {
            return invoke("f_33518325", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_30731159") && same(name, "field_73237_c")) {
            return invoke("f_53233841", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_96959155") && same(name, "field_149172_a")) {
            return invoke("f_32230462", desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_96959155") && same(name, "field_149171_b")) {
            return invoke("f_15231323", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_43232316") && same(name, "field_149437_a")) {
            return invoke("f_77975380", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_43232316$C_83211847") && same(name, "OPEN_INVENTORY_ACHIEVEMENT")) {
            return invoke("f_80764515", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_09553359") && same(name, "field_75181_e")) {
            return invoke("f_82848554", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_22967193") && same(name, "field_70483_a")) {
            return invoke("f_62483131", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_16198061") && same(name, "field_149440_a")) {
            return invoke("f_67509534", translated_desc);
        }
    }
    if constexpr (Method) {
        if (same(runtime_owner, "net/minecraft/client/Minecraft") && same(name, "func_152344_a")) {
            return invoke("m_78135006", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_76536438") && same(name, "func_74838_a")) {
            return invoke("m_79832914", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_04635774") &&
            (same(name, "readableBytes") || same(name, "readerIndex") || same(name, "getBytes"))) {
            if (void *value = invoke_super(name, desc)) return value;
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_05587068") && same(name, "func_179290_a")) {
            return invoke("m_48086380", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_64041439") && same(name, "func_180495_p")) {
            return invoke("m_77852500", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_42232651") && same(name, "func_145748_c_")) {
            return invoke("m_33641726", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_42232651") && same(name, "func_70005_c_")) {
            return invoke("m_98997855", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_40996800") && same(name, "func_98034_c")) {
            return invoke("m_49379374", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_40996800") && same(name, "func_110139_bj")) {
            return invoke("m_25185826", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_40996800") && same(name, "func_71124_b")) {
            return invoke("m_92665564", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_71252617") && same(name, "func_177067_a")) {
            return invoke("m_57999929", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_71252617") && same(name, "func_177070_b")) {
            return invoke("m_88630402", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_71252617") && same(name, "func_76986_a")) {
            return invoke("m_91367739", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_34859172") && same(name, "func_76986_a")) {
            return invoke("m_69546567", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_84615110") && same(name, "func_180450_b")) {
            return invoke("m_88764363", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_84615110") && same(name, "func_180453_a")) {
            return invoke("m_69117106", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_14999373") && same(name, "func_74519_b")) {
            return invoke("m_28358909", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_14999373") && same(name, "func_74518_a")) {
            return invoke("m_94129982", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_72103717") && same(name, "func_75619_a")) {
            return invoke("m_73828329", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_57778754") && same(name, "func_145747_a")) {
            return invoke("m_28323918", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_79370641") && same(name, "func_74745_c")) {
            return invoke("m_89439680", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_79370641") && same(name, "func_150305_b")) {
            return invoke("m_41419071", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_74087615") && same(name, "func_74765_d")) {
            return invoke("m_03599456", translated_desc);
        }
        if (same(runtime_owner, "net/minecraft/unmapped/C_30731159") && same(name, "func_73234_b")) {
            return invoke("m_48873348", translated_desc);
        }
    }
    if (id < 0 || !starts_with(runtime_owner, "net/minecraft/")) {
        return invoke(name, desc);
    }
    const auto *field_rows = opendrip::kLegacyFields;
    const auto *method_rows = opendrip::kLegacyMethods;
    const auto *field_names = opendrip::kCalamusFieldNames;
    const auto *method_names = opendrip::kCalamusMethodNames;
    const auto *field_descs = opendrip::kCalamusFieldDescs;
    const auto *method_descs = opendrip::kCalamusMethodDescs;
    const uint32_t count = Method ? opendrip::kLegacyMethodCount : opendrip::kLegacyFieldCount;
    for (uint32_t i = 0; id >= 0 && i < count; ++i) {
        const auto &row = Method ? method_rows[i] : field_rows[i];
        if (row.class_id != static_cast<uint32_t>(id)) continue;
        if (!same(name, row.notch) && !same(name, row.mcp) && !same(name, row.srg)) continue;
        if (!same(desc, row.desc) && !same(translated_desc, row.desc) && !same(desc, Method ? method_descs[i] : field_descs[i])) continue;
        const char *mapped_name = Method ? method_names[i] : field_names[i];
        const char *mapped_desc = Method ? method_descs[i] : field_descs[i];
        if (Method && (!mapped_name || !*mapped_name)) continue;
        if (!mapped_name || !*mapped_name) mapped_name = row.mcp && *row.mcp ? row.mcp : name;
        if (!mapped_desc || !*mapped_desc) mapped_desc = translated_desc;
        return invoke(mapped_name, mapped_desc);
    }
    if constexpr (Method) {
        for (uint32_t i = 0; i < count; ++i) {
            const auto &row = method_rows[i];
            const char *mapped_name = method_names[i];
            const char *mapped_desc = method_descs[i];
            if (!mapped_name || !*mapped_name) continue;
            if (!same(name, row.notch) && !same(name, row.mcp) && !same(name, row.srg)) continue;
            if (!same(desc, row.desc) && !same(translated_desc, row.desc) && !same(desc, mapped_desc)) continue;
            if (!mapped_desc || !*mapped_desc) mapped_desc = translated_desc;
            void *value = invoke(mapped_name, mapped_desc);
            if (value) return value;
            if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
        }
    }
    return invoke(name, translated_desc);
}

} // namespace

extern "C" void oneclient_calamus_set_active(int value) { active = value != 0; }
extern "C" int oneclient_calamus_is_active() { return active ? 1 : 0; }
extern "C" void oneclient_calamus_set_display_methods(int value) { display_methods = value != 0; }
extern "C" int oneclient_calamus_display_methods() { return display_methods ? 1 : 0; }
extern "C" const char *oneclient_calamus_class_name(const char *name) { return class_target(name); }
extern "C" int oneclient_calamus_translate_hook(const char *owner, const char *name, const char *desc, int kind,
                                                 char *owner_out, unsigned owner_size,
                                                 char *name_out, unsigned name_size,
                                                 char *desc_out, unsigned desc_size) {
    if (!active || !owner || !name || !desc || !owner_out || !name_out || !desc_out || !owner_size || !name_size || !desc_size)
        return 0;
    copy_text(class_target(owner), owner_out, owner_size);
    if (!copy_descriptor(desc, desc_out, desc_size)) {
        copy_text(desc, desc_out, desc_size);
    }
    copy_text(name, name_out, name_size);
    translate_hook_member(owner, name, desc, kind, name_out, name_size, desc_out, desc_size);
    return 1;
}
extern "C" jfieldID oneclient_calamus_get_field_id(JNIEnv *env, jclass owner, const char *name, const char *desc) {
    return static_cast<jfieldID>(lookup<false, false>(env, owner, name, desc));
}
extern "C" jfieldID oneclient_calamus_get_static_field_id(JNIEnv *env, jclass owner, const char *name, const char *desc) {
    return static_cast<jfieldID>(lookup<true, false>(env, owner, name, desc));
}
extern "C" jmethodID oneclient_calamus_get_method_id(JNIEnv *env, jclass owner, const char *name, const char *desc) {
    return static_cast<jmethodID>(lookup<false, true>(env, owner, name, desc));
}
extern "C" jmethodID oneclient_calamus_get_static_method_id(JNIEnv *env, jclass owner, const char *name, const char *desc) {
    return static_cast<jmethodID>(lookup<true, true>(env, owner, name, desc));
}

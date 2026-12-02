// rin_bbr_jni.cpp — جسر JNI لـ RinStudio: يعرض عمليات BBR على مستوى الملف لـ com.dlof.rinlang.RinBBR.
// الاستعمال التدريجي/المريح (أولوية، duty، بطارية، إيقاف) يتحكم به Kotlin؛ هنا وحدة عمل واحدة لكل نداء.
#define RIN_JNI_UTF_WITH_JNI 1
#include <jni.h>
#include "../rin_jni_utf.h"
#include "rin_bbr_file.h"

namespace F = rin::bbr::file;

// يُرجع البايتات الموفَّرة (>0)، 0 = تُرك، -1 = خطأ.
extern "C" JNIEXPORT jlong JNICALL
Java_com_dlof_rinlang_RinBBR_squeezeNative(JNIEnv* env, jobject, jstring path, jint level, jboolean all, jlong idleSec) {
    try {
        F::SqueezeOpts o; o.level = level; o.all = all == JNI_TRUE; o.idleSec = idleSec; o.threads = 1;   // خيط واحد: مريح للجهاز
        return F::squeeze(rin_jni::toStd(env, path), o);
    } catch (...) { return -1; }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_dlof_rinlang_RinBBR_expandNative(JNIEnv* env, jobject, jstring path) {
    try { return F::expand(rin_jni::toStd(env, path)) ? JNI_TRUE : JNI_FALSE; } catch (...) { return JNI_FALSE; }
}

extern "C" JNIEXPORT jboolean JNICALL
Java_com_dlof_rinlang_RinBBR_isBbrNative(JNIEnv* env, jobject, jstring path) {
    try { return F::isBBRFile(rin_jni::toStd(env, path)) ? JNI_TRUE : JNI_FALSE; } catch (...) { return JNI_FALSE; }
}

// يفحص ملفاً (all=false: RBC1/RVM1 فقط) ويُرجع حجمه إن كان مرشّحاً للضغط وإلا -1.
extern "C" JNIEXPORT jlong JNICALL
Java_com_dlof_rinlang_RinBBR_candidateSizeNative(JNIEnv* env, jobject, jstring path, jboolean all) {
    try { uint64_t sz = 0; return F::candidate(rin_jni::toStd(env, path), all == JNI_TRUE, &sz) ? (jlong)sz : -1; } catch (...) { return -1; }
}

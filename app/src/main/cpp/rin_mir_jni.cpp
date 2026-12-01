// ============================================================================
//  rin_mir_jni.cpp — جسر JNI لطبقة RinMIR (RinStudio)
// ============================================================================
#include <jni.h>
#include <string>
#include "rin_mir.h"

extern "C" JNIEXPORT jstring JNICALL
Java_com_dlof_rinlang_RinEngine_dumpMirNative(JNIEnv* env, jobject /* this */,
                                             jstring sourceJStr,
                                             jboolean optimize) {
    if (!sourceJStr) return env->NewStringUTF("ERROR: null source");
    const char* utf = env->GetStringUTFChars(sourceJStr, nullptr);
    if (!utf) return env->NewStringUTF("ERROR: failed to read source");
    std::string source(utf);
    env->ReleaseStringUTFChars(sourceJStr, utf);
    std::string mir = rin::mir::dumpMirFromSource(source, "<studio>", optimize == JNI_TRUE);
    return env->NewStringUTF(mir.c_str());
}

extern "C" JNIEXPORT jstring JNICALL
Java_com_dlof_rinlang_RinEngine_dumpMirWithStatsNative(JNIEnv* env, jobject /* this */,
                                                       jstring sourceJStr,
                                                       jboolean optimize) {
    if (!sourceJStr) return env->NewStringUTF("ERROR: null source");
    const char* utf = env->GetStringUTFChars(sourceJStr, nullptr);
    if (!utf) return env->NewStringUTF("ERROR: failed to read source");
    std::string source(utf);
    env->ReleaseStringUTFChars(sourceJStr, utf);
    std::string mir = rin::mir::dumpMirFromSourceWithStats(source, "<studio>", optimize == JNI_TRUE);
    return env->NewStringUTF(mir.c_str());
}

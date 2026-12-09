//
// Created by 荆荣 on 2025/8/10.
//
#include "JNIAdapt.h"
#include "Transmitter.h"
#include "AndroidOut.h"
#include <mutex>
#include <condition_variable>

#define LOG_TAG "IRC"


std::mutex mutexCfgPathReady;
std::condition_variable cvCfgPathReady;
bool gCfgPathReady=false;
std::string gCfgPath;
struct android_app *gApp = nullptr;

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_initNative(JNIEnv *env,
                                                                          jobject thiz,
                                                                          jstring path)
{
    const char* str = env->GetStringUTFChars(path, nullptr);
    {
        std::lock_guard<std::mutex> lock(mutexCfgPathReady);
        gCfgPath = str;
        gCfgPathReady = true;
    }
    env->ReleaseStringUTFChars(path, str);
    cvCfgPathReady.notify_one();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setLocalInterfaces(JNIEnv *env, jobject, jobjectArray interfaces)
{
    auto* transmitter = Transmitter::GetInstance();
    if (transmitter == nullptr) return;
    std::vector<std::string> names;
    if (interfaces != nullptr) {
        const jsize count = env->GetArrayLength(interfaces);
        for (jsize i = 0; i < count; ++i) {
            auto name = static_cast<jstring>(env->GetObjectArrayElement(interfaces, i));
            if (name == nullptr) continue;
            const char* value = env->GetStringUTFChars(name, nullptr);
            if (value == nullptr) {
                env->DeleteLocalRef(name);
                return;
            }
            names.emplace_back(value);
            env->ReleaseStringUTFChars(name, value);
            env->DeleteLocalRef(name);
        }
    }
    transmitter->SetLocalInterfaces(names);
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_libnas_irca_MainActivity_saveIPAddress(JNIEnv *env,
                                                                             jobject thiz,
                                                                             jstring input)
{
    const char* ip = env->GetStringUTFChars(input, nullptr);
    Transmitter::GetInstance()->SetCfgIP(ip);
    env->ReleaseStringUTFChars(input, ip);
    return env->NewStringUTF(Transmitter::GetInstance()->SaveConfig() == Transmitter::OK ? "Saved Successfully.":"Failed.");
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_libnas_irca_MainActivity_getCfgIP(JNIEnv *env,
                                                                                 jobject thiz)
{
    char ip[20]={0};
    Transmitter::GetInstance()->GetCfgIP(ip,20);
    ALOGD("%s: ip=%s", __FUNCTION__, ip);
    return env->NewStringUTF(ip);
}

static JNIEnv* getJniEnv()
{
    if(nullptr == gApp)
    {
        ALOGE(" gApp is nullptr");
        return nullptr;
    }
    JNIEnv * env = nullptr;
    if(0 != gApp->activity->vm->AttachCurrentThread(&env, nullptr))
    {
        ALOGE(" Failed to getJniEnv");
    }
    return env;
}

void updateUI()
{
    JNIEnv* env = getJniEnv();
    if(nullptr == env)
    {
        ALOGE("Failed to get JNI env.");
        return;
    }

    jobject mainActivity = gApp->activity->javaGameActivity;
    if(nullptr == mainActivity)
    {
        ALOGE("Failed to get activity.");
        return;
    }
    jclass main = env->GetObjectClass(mainActivity);
    if (env->ExceptionCheck() || main == nullptr)
    {
        ALOGE("Failed to get mainActivity");
        env->ExceptionClear();
        return;
    }
    jmethodID UIMethod = env->GetMethodID(main, "updateUI", "()V");
    if (env->ExceptionCheck() || UIMethod == nullptr)
    {
        ALOGE("Failed to find updateUI method");
        env->ExceptionClear();
        env->DeleteLocalRef(main);
        return;
    }
    env->CallVoidMethod(mainActivity, UIMethod);
    env->DeleteLocalRef(main);
}

void callOnCaptureResult(const char* n3dsName, const char* physName,
                         bool conflict, const char* conflictN3dsName)
{
    JNIEnv* env = getJniEnv();
    if(nullptr == env) return;

    jobject mainActivity = gApp->activity->javaGameActivity;
    if(nullptr == mainActivity) return;

    jclass main = env->GetObjectClass(mainActivity);
    if (env->ExceptionCheck() || main == nullptr)
    {
        env->ExceptionClear();
        return;
    }
    jmethodID method = env->GetMethodID(main, "onCaptureResult",
        "(Ljava/lang/String;Ljava/lang/String;ZLjava/lang/String;)V");
    if (env->ExceptionCheck() || method == nullptr)
    {
        env->ExceptionClear();
        env->DeleteLocalRef(main);
        return;
    }
    jstring jN3ds = env->NewStringUTF(n3dsName);
    jstring jPhys = env->NewStringUTF(physName);
    jstring jConflict = conflictN3dsName ? env->NewStringUTF(conflictN3dsName) : nullptr;
    env->CallVoidMethod(mainActivity, method, jN3ds, jPhys,
                        conflict ? JNI_TRUE : JNI_FALSE, jConflict);
    if(jN3ds) env->DeleteLocalRef(jN3ds);
    if(jPhys) env->DeleteLocalRef(jPhys);
    if(jConflict) env->DeleteLocalRef(jConflict);
    env->DeleteLocalRef(main);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setInvertAB(JNIEnv *env,
                                                                           jobject thiz,
                                                                           jboolean flg)
{
    Transmitter::GetInstance()->SetInvertAB(flg);
    Transmitter::GetInstance()->SaveConfig();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setInvertXY(JNIEnv *env,
                                                                           jobject thiz,
                                                                           jboolean flg)
{
    Transmitter::GetInstance()->SetInvertXY(flg);
    Transmitter::GetInstance()->SaveConfig();
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getInvertAB(JNIEnv *env,
                                                                           jobject thiz)
{
    return Transmitter::GetInstance()->GetInvertAB();
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getInvertXY(JNIEnv *env,
                                                                           jobject thiz)
{
    return Transmitter::GetInstance()->GetInvertXY();
}







extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setKeyMapMode(
        JNIEnv *env, jobject thiz, jint mode)
{
    Transmitter::GetInstance()->SetKeyMapMode(mode);
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getKeyMapMode(
        JNIEnv *env, jobject thiz)
{
    return Transmitter::GetInstance()->GetKeyMapMode();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setSwapJoysticks(
        JNIEnv *env, jobject thiz, jboolean flg)
{
    Transmitter::GetInstance()->SetSwapJoysticks(flg);
    Transmitter::GetInstance()->SaveConfig();
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getSwapJoysticks(
        JNIEnv *env, jobject thiz)
{
    return Transmitter::GetInstance()->GetSwapJoysticks();
}


extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getKeyMapping(
        JNIEnv *env, jobject thiz, jint inputIdx)
{
    return Transmitter::GetInstance()->GetKeyMapping(inputIdx);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_enterKeyCapture(
        JNIEnv *env, jobject thiz, jint n3dsKeyIndex)
{
    Transmitter::GetInstance()->EnterKeyCapture(n3dsKeyIndex);
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_exitKeyCapture(
        JNIEnv *env, jobject thiz)
{
    Transmitter::GetInstance()->ExitKeyCapture();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_resolveKeyConflict(
        JNIEnv *env, jobject thiz, jboolean accept, jint sessionId)
{
    Transmitter::GetInstance()->ResolveKeyConflict(accept, static_cast<int>(sessionId));
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getCaptureSessionId(
        JNIEnv *env, jobject thiz)
{
    return Transmitter::GetInstance()->GetCaptureSessionId();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_resetKeyMapping(
        JNIEnv *env, jobject thiz)
{
    Transmitter::GetInstance()->ResetKeyMapping();
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_libnas_irca_MainActivity_getInputKeyName(
        JNIEnv *env, jobject thiz, jint inputIdx)
{
    if (inputIdx < 0 || inputIdx >= MAX_INPUT_KEY_INDEX)
        return env->NewStringUTF("");
    return env->NewStringUTF(gInputKeyTab[inputIdx].name);
}

// Input settings are also queried while the native activity is starting.
// Return safe defaults until its transmitter has been created.

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setRightStickMode(
        JNIEnv *, jobject, jint value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetRightStickMode(value);
        transmitter->SaveConfig();
    }
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getRightStickMode(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetRightStickMode() : 0;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setDisableCStick(
        JNIEnv *, jobject, jboolean value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetDisableCStick(value == JNI_TRUE);
        transmitter->SaveConfig();
    }
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getDisableCStick(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetDisableCStick() : JNI_FALSE;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setInvertY(
        JNIEnv *, jobject, jboolean value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetInvertY(value == JNI_TRUE);
        transmitter->SaveConfig();
    }
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getInvertY(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetInvertY() : JNI_FALSE;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setInvertCppY(
        JNIEnv *, jobject, jboolean value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetInvertCppY(value == JNI_TRUE);
        transmitter->SaveConfig();
    }
}

extern "C"
JNIEXPORT jboolean JNICALL
Java_com_libnas_irca_MainActivity_getInvertCppY(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetInvertCppY() : JNI_FALSE;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setStickRangePercent(
        JNIEnv *, jobject, jint value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetStickRangePercent(value);
    }
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getStickRangePercent(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetStickRangePercent() : 1000;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_setCppRangePercent(
        JNIEnv *, jobject, jint value)
{
    if (auto *transmitter = Transmitter::GetInstance()) {
        transmitter->SetCppRangePercent(value);
    }
}

extern "C"
JNIEXPORT jint JNICALL
Java_com_libnas_irca_MainActivity_getCppRangePercent(
        JNIEnv *, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    return transmitter ? transmitter->GetCppRangePercent() : 1000;
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_saveInputSettings(
        JNIEnv *, jobject)
{
    if (auto *transmitter = Transmitter::GetInstance())
        transmitter->SaveConfig();
}

extern "C"
JNIEXPORT void JNICALL
Java_com_libnas_irca_MainActivity_selectKeyMapping(
        JNIEnv *, jobject, jint n3dsTarget, jint physicalIndex)
{
    if (auto *transmitter = Transmitter::GetInstance())
        transmitter->SelectKeyMapping(n3dsTarget, physicalIndex);
}

extern "C"
JNIEXPORT jstring JNICALL
Java_com_libnas_irca_MainActivity_getInputMonitor(
        JNIEnv *env, jobject)
{
    auto *transmitter = Transmitter::GetInstance();
    const std::string snapshot = transmitter ? transmitter->GetInputMonitor() : "{}";
    return env->NewStringUTF(snapshot.c_str());
}

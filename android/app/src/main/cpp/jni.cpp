// SPDX-License-Identifier: AGPL-3.0-only OR LicenseRef-SolidVNC-Commercial
//
// The functions of the Kotlin object Native. Each one calls one function of
// solidvnc_mobile.h or of PictureRenderer. Native.kt has the descriptions.
//
// Java changes texts to a special form of UTF-8. Thus all texts go between
// Kotlin and C++ as byte arrays with usual UTF-8.
#include <jni.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "picture_renderer.h"
#include "solidvnc_mobile.h"

using solidvnc::android::PictureRenderer;

namespace {

JavaVM* javaVm = nullptr;
jclass bytesClass = nullptr;  ///< byte[]
jclass objectClass = nullptr;
jclass errorClass = nullptr;
jmethodID wakeMethod = nullptr;
jmethodID heldMethod = nullptr;

/** Connects a thread of C++ with Java until the thread ends. */
class JavaThread {
public:
    /** Get the environment of the current thread. */
    static JNIEnv* env() {
        thread_local const JavaThread thread;
        return thread.env_;
    }

private:
    JavaThread() {
        if (javaVm->GetEnv(reinterpret_cast<void**>(&env_), JNI_VERSION_1_6) == JNI_OK) return;
        attached_ = javaVm->AttachCurrentThread(&env_, nullptr) == JNI_OK;
    }
    ~JavaThread() {
        if (attached_) javaVm->DetachCurrentThread();
    }

    JNIEnv* env_ = nullptr;
    bool attached_ = false;
};

/** One connection, and the Kotlin object that receives its calls. */
struct Connection {
    jobject callbacks;
    sv_viewer* viewer;
};

/** Get an object from its number in Kotlin. */
template <class T>
T* from(jlong handle) {
    return reinterpret_cast<T*>(handle);
}

/** Get the connection from its number in Kotlin. */
sv_viewer* viewerOf(jlong handle) { return from<Connection>(handle)->viewer; }

/** Read a text. @param env  The environment. @param bytes  The UTF-8 bytes, or null. */
std::string text(JNIEnv* env, jbyteArray bytes) {
    if (bytes == nullptr) return {};
    std::string result(static_cast<std::size_t>(env->GetArrayLength(bytes)), '\0');
    env->GetByteArrayRegion(bytes, 0, static_cast<jsize>(result.size()), reinterpret_cast<jbyte*>(result.data()));
    return result;
}

/** Make a text for Kotlin. @param env  The environment. @param value  The text, or null. */
jbyteArray bytes(JNIEnv* env, const char* value) {
    if (value == nullptr) return nullptr;
    const auto length = static_cast<jsize>(std::strlen(value));
    const jbyteArray result = env->NewByteArray(length);
    env->SetByteArrayRegion(result, 0, length, reinterpret_cast<const jbyte*>(value));
    return result;
}

/** Make a text for Kotlin, and release it. */
jbyteArray takeBytes(JNIEnv* env, char* value) {
    const jbyteArray result = bytes(env, value);
    sv_free(value);
    return result;
}

/** Throw an IllegalArgumentException if there is an error, and release its text. */
void check(JNIEnv* env, char* error) {
    if (error == nullptr) return;
    const jmethodID make = env->GetMethodID(errorClass, "<init>", "([B)V");
    const jbyteArray message = takeBytes(env, error);
    env->Throw(static_cast<jthrowable>(env->NewObject(errorClass, make, message)));
}

/** Make an array of texts. */
jobjectArray arrayOf(JNIEnv* env, const std::vector<const char*>& texts) {
    const jobjectArray result = env->NewObjectArray(static_cast<jsize>(texts.size()), bytesClass, nullptr);
    for (std::size_t i = 0; i < texts.size(); ++i) {
        const jbyteArray item = bytes(env, texts[i]);
        env->SetObjectArrayElement(result, static_cast<jsize>(i), item);
        env->DeleteLocalRef(item);
    }
    return result;
}

/** Read a class that the functions use later. */
jclass globalClass(JNIEnv* env, const char* name) {
    return static_cast<jclass>(env->NewGlobalRef(env->FindClass(name)));
}

/** Call a function of the Kotlin object of a connection. */
void call(void* context, jmethodID method) {
    JavaThread::env()->CallVoidMethod(static_cast<jobject>(context), method);
}

}  // namespace

jint JNI_OnLoad(JavaVM* vm, void*) {
    javaVm = vm;
    JNIEnv* env = nullptr;
    vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6);
    bytesClass = globalClass(env, "[B");
    objectClass = globalClass(env, "java/lang/Object");
    errorClass = globalClass(env, "org/solidvnc/app/NativeError");
    const jclass callbacks = env->FindClass("org/solidvnc/app/NativeCallbacks");
    wakeMethod = env->GetMethodID(callbacks, "onWake", "()V");
    heldMethod = env->GetMethodID(callbacks, "onHeld", "()V");
    return JNI_VERSION_1_6;
}

/** Define one function of the Kotlin object Native. */
#define NATIVE(type, name, ...) \
    extern "C" JNIEXPORT type JNICALL Java_org_solidvnc_app_Native_##name([[maybe_unused]] JNIEnv* env, jobject __VA_OPT__(, ) __VA_ARGS__)

NATIVE(jbyteArray, version) { return bytes(env, sv_version()); }
NATIVE(jbyteArray, notices) { return bytes(env, sv_notices()); }
NATIVE(jbyteArray, addressExamples) { return bytes(env, sv_address_examples()); }
NATIVE(void, checkAddress, jbyteArray address) { check(env, sv_check_address(text(env, address).c_str())); }

NATIVE(jbyteArray, parseLink, jbyteArray link) {
    char* error = nullptr;
    char* const address = sv_parse_link(text(env, link).c_str(), &error);
    const jbyteArray result = takeBytes(env, address);
    check(env, error);
    return result;
}

NATIVE(jlong, appOpen, jbyteArray directory) {
    char* error = nullptr;
    sv_app* const app = sv_app_open(text(env, directory).c_str(), &error);
    check(env, error);
    return reinterpret_cast<jlong>(app);
}

NATIVE(jint, appFind, jlong app, jbyteArray words) {
    return static_cast<jint>(sv_app_find(from<sv_app>(app), text(env, words).c_str()));
}

NATIVE(jobjectArray, appComputerTexts, jlong app, jint index) {
    const sv_computer computer = sv_app_computer(from<sv_app>(app), static_cast<std::size_t>(index));
    return arrayOf(env, {computer.name, computer.address, computer.group});
}

NATIVE(jint, appComputerOptions, jlong app, jint index) {
    return static_cast<jint>(sv_app_computer(from<sv_app>(app), static_cast<std::size_t>(index)).options);
}

NATIVE(jbyteArray, appTarget, jlong app, jbyteArray words) {
    return bytes(env, sv_app_target(from<sv_app>(app), text(env, words).c_str()));
}

NATIVE(void, appPut, jlong app, jbyteArray name, jbyteArray address, jbyteArray group, jint options, jbyteArray oldName) {
    const std::string values[] = {text(env, name), text(env, address), text(env, group)};
    const sv_computer computer{values[0].c_str(), values[1].c_str(), values[2].c_str(), static_cast<std::uint32_t>(options)};
    check(env, sv_app_put(from<sv_app>(app), &computer, text(env, oldName).c_str()));
}

NATIVE(void, appRemove, jlong app, jbyteArray name) {
    check(env, sv_app_remove(from<sv_app>(app), text(env, name).c_str()));
}

NATIVE(jbyteArray, appRecent, jlong app, jint index) {
    return bytes(env, sv_app_recent(from<sv_app>(app), static_cast<std::size_t>(index)));
}

NATIVE(void, appClearRecent, jlong app) { check(env, sv_app_clear_recent(from<sv_app>(app))); }

NATIVE(jboolean, appPicture, jlong app, jbyteArray address, jintArray pixels) {
    std::vector<std::uint32_t> picture(SV_PICTURE_WIDTH * SV_PICTURE_HEIGHT);
    if (!sv_app_picture(from<sv_app>(app), text(env, address).c_str(), picture.data())) return false;
    env->SetIntArrayRegion(pixels, 0, static_cast<jsize>(picture.size()), reinterpret_cast<const jint*>(picture.data()));
    return true;
}

NATIVE(jlong, viewerOpen, jlong app, jbyteArray target, jint width, jint height, jobject callbacks) {
    auto connection = std::make_unique<Connection>(Connection{env->NewGlobalRef(callbacks), nullptr});
    const sv_callbacks functions{connection->callbacks, [](void* context) { call(context, wakeMethod); },
                                 [](void* context) { call(context, heldMethod); }};
    char* error = nullptr;
    connection->viewer = sv_viewer_open(from<sv_app>(app), text(env, target).c_str(), width, height, functions, &error);
    if (connection->viewer == nullptr) {
        env->DeleteGlobalRef(connection->callbacks);
        check(env, error);
        return 0;
    }
    return reinterpret_cast<jlong>(connection.release());
}

NATIVE(void, viewerClose, jlong viewer) {
    const std::unique_ptr<Connection> connection(from<Connection>(viewer));
    sv_viewer_close(connection->viewer);
    env->DeleteGlobalRef(connection->callbacks);
}

NATIVE(jobjectArray, viewerNextEvent, jlong viewer) {
    sv_event event;
    if (!sv_viewer_next_event(viewerOf(viewer), &event)) return nullptr;
    const jint numbers[] = {static_cast<jint>(event.kind), event.value};
    const jintArray numberArray = env->NewIntArray(2);
    env->SetIntArrayRegion(numberArray, 0, 2, numbers);
    const auto count = static_cast<jsize>(event.question_count);
    const jbooleanArray secret = env->NewBooleanArray(count);
    for (jsize i = 0; i < count; ++i) {
        const jboolean value = event.secret[i];
        env->SetBooleanArrayRegion(secret, i, 1, &value);
    }
    const jobjectArray result = env->NewObjectArray(4, objectClass, nullptr);
    env->SetObjectArrayElement(result, 0, numberArray);
    env->SetObjectArrayElement(result, 1, bytes(env, event.text));
    env->SetObjectArrayElement(result, 2, arrayOf(env, {event.questions, event.questions + count}));
    env->SetObjectArrayElement(result, 3, secret);
    return result;
}

NATIVE(jobjectArray, viewerSecurityTexts, jlong viewer) {
    const sv_security security = sv_viewer_security(viewerOf(viewer));
    return arrayOf(env, {security.method, security.catchphrase, security.fingerprint});
}

NATIVE(jint, viewerSecurityBits, jlong viewer) { return sv_viewer_security(viewerOf(viewer)).bits; }
NATIVE(void, viewerAnswerTrust, jlong viewer, jboolean accept) { sv_viewer_answer_trust(viewerOf(viewer), accept); }

NATIVE(void, viewerSignIn, jlong viewer, jbyteArray user, jbyteArray password) {
    const std::string secret = text(env, password);
    sv_viewer_sign_in(viewerOf(viewer), text(env, user).c_str(), password == nullptr ? nullptr : secret.c_str());
}

NATIVE(void, viewerAnswerQuestions, jlong viewer, jobjectArray answers) {
    if (answers == nullptr) {
        sv_viewer_answer_questions(viewerOf(viewer), nullptr, 0);
        return;
    }
    std::vector<std::string> texts;
    for (jsize i = 0; i < env->GetArrayLength(answers); ++i) {
        texts.push_back(text(env, static_cast<jbyteArray>(env->GetObjectArrayElement(answers, i))));
    }
    std::vector<const char*> pointers;
    for (const std::string& item : texts) pointers.push_back(item.c_str());
    // An empty vector can have a null pointer, which would stop the connection.
    const char* const none = "";
    sv_viewer_answer_questions(viewerOf(viewer), pointers.empty() ? &none : pointers.data(), pointers.size());
}

NATIVE(void, viewerSetViewOnly, jlong viewer, jboolean on) { sv_viewer_set_view_only(viewerOf(viewer), on); }
NATIVE(jboolean, viewerOption, jlong viewer, jint option) {
    return sv_viewer_option(viewerOf(viewer), static_cast<std::uint32_t>(option));
}
NATIVE(void, viewerSendClipboard, jlong viewer, jbyteArray value) {
    sv_viewer_send_clipboard(viewerOf(viewer), text(env, value).c_str());
}

NATIVE(void, viewerLayout, jlong viewer, jfloatArray result) {
    const sv_layout layout = sv_viewer_layout(viewerOf(viewer));
    const jfloat values[] = {layout.scale, layout.x, layout.y, layout.pointer_x, layout.pointer_y};
    env->SetFloatArrayRegion(result, 0, 5, values);
}

NATIVE(void, viewerSetView, jlong viewer, jfloat width, jfloat height, jfloat covered, jfloat unit) {
    sv_viewer_set_view(viewerOf(viewer), width, height, covered, unit);
}
NATIVE(void, viewerSetTrackpad, jlong viewer, jboolean on) { sv_viewer_set_trackpad(viewerOf(viewer), on); }
NATIVE(jint, viewerTouch, jlong viewer, jint step, jint finger, jfloat x, jfloat y, jlong time) {
    return sv_viewer_touch(viewerOf(viewer), static_cast<sv_touch_step>(step), finger, x, y, time);
}
NATIVE(jint, viewerTick, jlong viewer, jlong time) { return sv_viewer_tick(viewerOf(viewer), time); }
NATIVE(void, viewerMouse, jlong viewer, jfloat x, jfloat y, jint buttons) {
    sv_viewer_mouse(viewerOf(viewer), x, y, static_cast<std::uint8_t>(buttons));
}
NATIVE(void, viewerScroll, jlong viewer, jfloat dx, jfloat dy) { sv_viewer_scroll(viewerOf(viewer), dx, dy); }
NATIVE(void, viewerType, jlong viewer, jbyteArray value) { sv_viewer_type(viewerOf(viewer), text(env, value).c_str()); }
NATIVE(void, viewerCompose, jlong viewer, jbyteArray value) {
    sv_viewer_compose(viewerOf(viewer), text(env, value).c_str());
}
NATIVE(void, viewerEndComposition, jlong viewer) { sv_viewer_end_composition(viewerOf(viewer)); }
NATIVE(void, viewerPress, jlong viewer, jbyteArray keys) { sv_viewer_press(viewerOf(viewer), text(env, keys).c_str()); }
NATIVE(void, viewerToggle, jlong viewer, jint modifier) {
    sv_viewer_toggle(viewerOf(viewer), static_cast<sv_modifier>(modifier));
}
NATIVE(jint, viewerModifier, jlong viewer, jint modifier) {
    return sv_viewer_modifier(viewerOf(viewer), static_cast<sv_modifier>(modifier));
}
NATIVE(jboolean, viewerKey, jlong viewer, jint key, jbyteArray name, jboolean down) {
    return sv_viewer_key(viewerOf(viewer), key, text(env, name).c_str(), down);
}
NATIVE(void, viewerReleaseKeys, jlong viewer) { sv_viewer_release_keys(viewerOf(viewer)); }

NATIVE(jlong, rendererCreate) { return reinterpret_cast<jlong>(new PictureRenderer); }
NATIVE(void, rendererDelete, jlong renderer) { delete from<PictureRenderer>(renderer); }
NATIVE(void, rendererSetViewer, jlong renderer, jlong viewer) {
    from<PictureRenderer>(renderer)->setViewer(viewer == 0 ? nullptr : viewerOf(viewer));
}
NATIVE(void, rendererUpdateCursor, jlong renderer) { from<PictureRenderer>(renderer)->updateCursor(); }
NATIVE(void, rendererSurfaceCreated, jlong renderer) { from<PictureRenderer>(renderer)->surfaceCreated(); }
NATIVE(void, rendererSurfaceDraw, jlong renderer, jint width, jint height, jfloatArray layout, jfloat cursorScale) {
    jfloat values[5];
    env->GetFloatArrayRegion(layout, 0, 5, values);
    from<PictureRenderer>(renderer)->surfaceDraw(width, height, {values[0], values[1], values[2], values[3], values[4]},
                                                 cursorScale);
}

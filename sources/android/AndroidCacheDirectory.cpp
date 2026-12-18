/*
** ETIB PROJECT, 2026
** evan
** File description:
** AndroidCacheDirectory
*/

#include "evan/android/AndroidCacheDirectory.hpp"

#ifdef __ANDROID__
	#include <jni.h>

namespace
{
	/**
	 * @brief Calls a storage directory getter on a Java activity.
	 *
	 * The caller must have pushed a local frame beforehand: every local
	 * reference created here is released by the matching `PopLocalFrame`.
	 *
	 * @param environment JNI environment of the calling thread.
	 * @param activity The Java activity object.
	 * @param getterName Name of the Java getter to call.
	 * @param getterSignature JNI signature of the getter.
	 * @return The absolute path of the directory, or an empty path when the
	 * Java method is unavailable.
	 */
	std::filesystem::path queryJavaDirectory(JNIEnv *environment,
											 jobject activity,
											 const char *getterName,
											 const char *getterSignature)
	{
		jclass contextClass = environment->GetObjectClass(activity);
		if (contextClass == nullptr) {
			return {};
		}

		jmethodID getter =
			environment->GetMethodID(contextClass, getterName, getterSignature);
		if (getter == nullptr || environment->ExceptionCheck()) {
			return {};
		}

		jobject directoryFile = environment->CallObjectMethod(activity, getter);
		if (directoryFile == nullptr) {
			return {};
		}

		jclass fileClass = environment->GetObjectClass(directoryFile);
		if (fileClass == nullptr) {
			return {};
		}

		jmethodID getAbsolutePath = environment->GetMethodID(
			fileClass, "getAbsolutePath", "()Ljava/lang/String;");
		if (getAbsolutePath == nullptr || environment->ExceptionCheck()) {
			return {};
		}

		auto path = reinterpret_cast<jstring>(
			environment->CallObjectMethod(directoryFile, getAbsolutePath));
		if (path == nullptr) {
			return {};
		}

		const char *characters = environment->GetStringUTFChars(path, nullptr);
		if (characters == nullptr) {
			return {};
		}

		std::filesystem::path directory =
			evan::android::composeStorageDirectoryPath(characters);
		environment->ReleaseStringUTFChars(path, characters);
		return directory;
	}
}	 // namespace

std::filesystem::path evan::android::detail::queryStorageDirectory(
	void *applicationVM, void *activity, StorageDirectory directory)
{
	if (applicationVM == nullptr || activity == nullptr) {
		return {};
	}

	auto *vm			= static_cast<JavaVM *>(applicationVM);
	auto *instance		= static_cast<jobject>(activity);
	JNIEnv *environment = nullptr;
	bool attached		= false;

	if (vm->GetEnv(reinterpret_cast<void **>(&environment), JNI_VERSION_1_6)
		!= JNI_OK) {
		if (vm->AttachCurrentThread(&environment, nullptr) != JNI_OK) {
			return {};
		}
		attached = true;
	}

	std::filesystem::path result;
	if (environment->PushLocalFrame(16) == JNI_OK) {
		result = queryJavaDirectory(environment, instance,
									storageDirectoryGetterName(directory),
									storageDirectoryGetterSignature());
		environment->PopLocalFrame(nullptr);
	}

	if (environment->ExceptionCheck()) {
		environment->ExceptionClear();
		result.clear();
	}

	if (attached) {
		vm->DetachCurrentThread();
	}

	return result;
}
#endif

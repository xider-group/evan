/*
** ETIB PROJECT, 2026
** evan
** File description:
** AndroidCacheDirectory
*/

#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace evan::android
{
	/**
	 * @brief Storage directory exposed by an Android activity.
	 */
	enum class StorageDirectory {
		/**
		 * @brief Directory returned by `Context.getCacheDir()`.
		 */
		Cache,

		/**
		 * @brief Directory returned by `Context.getFilesDir()`.
		 */
		Files,
	};

	/**
	 * @brief Name of the Java getter returning a storage directory.
	 *
	 * @param directory Storage directory to query.
	 * @return `getCacheDir` or `getFilesDir`.
	 */
	[[nodiscard]] inline const char *
		storageDirectoryGetterName(StorageDirectory directory) noexcept
	{
		switch (directory) {
			case StorageDirectory::Cache:
				return "getCacheDir";
			case StorageDirectory::Files:
				return "getFilesDir";
		}
		return "getCacheDir";
	}

	/**
	 * @brief JNI signature shared by the storage directory getters.
	 *
	 * @return The JNI method signature returning a `java.io.File`.
	 */
	[[nodiscard]] inline const char *storageDirectoryGetterSignature() noexcept
	{
		return "()Ljava/io/File;";
	}

	/**
	 * @brief Composes a directory path from a path reported by Java.
	 *
	 * The raw path is the result of `File.getAbsolutePath()`. An empty raw
	 * path yields an empty path so callers fall back to no persistence.
	 *
	 * @param rawPath Absolute path reported by the Java activity.
	 * @return The composed directory path, or an empty path.
	 */
	[[nodiscard]] inline std::filesystem::path
		composeStorageDirectoryPath(std::string_view rawPath)
	{
		if (rawPath.empty()) {
			return {};
		}
		return std::filesystem::path(std::string(rawPath));
	}

	namespace detail
	{
#ifdef __ANDROID__
		/**
		 * @brief Queries a storage directory of an Android activity via JNI.
		 *
		 * @param applicationVM Pointer to the Java VM (`JavaVM *`).
		 * @param activity Pointer to the Java activity object (`jobject`).
		 * @param directory Storage directory to query.
		 * @return The absolute directory path, or an empty path.
		 */
		[[nodiscard]] std::filesystem::path
			queryStorageDirectory(void *applicationVM, void *activity,
								  StorageDirectory directory);
#endif
	}	 // namespace detail

	/**
	 * @brief Resolves a storage directory of an Android activity.
	 *
	 * The activity is asked for its files or cache directory through JNI.
	 * Every failure (unusable VM, missing activity, pending Java exception)
	 * returns an empty path so the caller falls back to not persisting.
	 *
	 * @param applicationVM Pointer to the Java VM (`JavaVM *`).
	 * @param activity Pointer to the Java activity object (`jobject`).
	 * @param directory Storage directory to query.
	 * @return The absolute directory path, or an empty path.
	 */
	[[nodiscard]] inline std::filesystem::path
		getStorageDirectory(void *applicationVM, void *activity,
							StorageDirectory directory)
	{
#ifdef __ANDROID__
		return detail::queryStorageDirectory(applicationVM, activity,
											 directory);
#else
		(void)applicationVM;
		(void)activity;
		(void)directory;
		return {};
#endif
	}

	/**
	 * @brief Resolves the application cache directory of an Android activity.
	 *
	 * @param applicationVM Pointer to the Java VM (`JavaVM *`).
	 * @param activity Pointer to the Java activity object (`jobject`).
	 * @return The absolute cache directory path, or an empty path.
	 */
	[[nodiscard]] inline std::filesystem::path
		getCacheDirectory(void *applicationVM, void *activity)
	{
		return getStorageDirectory(applicationVM, activity,
								   StorageDirectory::Cache);
	}

	/**
	 * @brief Resolves the application files directory of an Android activity.
	 *
	 * @param applicationVM Pointer to the Java VM (`JavaVM *`).
	 * @param activity Pointer to the Java activity object (`jobject`).
	 * @return The absolute files directory path, or an empty path.
	 */
	[[nodiscard]] inline std::filesystem::path
		getFilesDirectory(void *applicationVM, void *activity)
	{
		return getStorageDirectory(applicationVM, activity,
								   StorageDirectory::Files);
	}
}	 // namespace evan::android

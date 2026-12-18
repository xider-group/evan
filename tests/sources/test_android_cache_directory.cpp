/*
 Copyright (c) 2026 ETIB Corporation

 Permission is hereby granted, free of charge, to any person obtaining a copy of
 this software and associated documentation files (the "Software"), to deal in
 the Software without restriction, including without limitation the rights to
 use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
 of the Software, and to permit persons to whom the Software is furnished to do
 so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include "evan/android/AndroidCacheDirectory.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <string>

namespace xider::tests
{
	TEST(AndroidCacheDirectoryTest, EmptyPathStaysEmpty)
	{
		EXPECT_TRUE(
			evan::android::composeStorageDirectoryPath(std::string_view())
				.empty());
	}

	TEST(AndroidCacheDirectoryTest, AbsolutePathIsPreserved)
	{
		const std::filesystem::path directory =
			evan::android::composeStorageDirectoryPath(
				"/data/user/0/com.example/files");

		EXPECT_EQ(directory, "/data/user/0/com.example/files");
	}

	TEST(AndroidCacheDirectoryTest, NestedCachePathIsPreserved)
	{
		const std::filesystem::path directory =
			evan::android::composeStorageDirectoryPath(
				"/data/user/0/com.example/cache/evan");

		EXPECT_EQ(directory.filename(), "evan");
		EXPECT_EQ(directory.parent_path().filename(), "cache");
	}

	TEST(AndroidCacheDirectoryTest, StorageGettersNameTheJavaMethods)
	{
		EXPECT_STREQ(evan::android::storageDirectoryGetterName(
						 evan::android::StorageDirectory::Cache),
					 "getCacheDir");
		EXPECT_STREQ(evan::android::storageDirectoryGetterName(
						 evan::android::StorageDirectory::Files),
					 "getFilesDir");
		EXPECT_STREQ(evan::android::storageDirectoryGetterSignature(),
					 "()Ljava/io/File;");
	}

	TEST(AndroidCacheDirectoryTest, MissingActivityYieldsEmptyPath)
	{
		EXPECT_TRUE(evan::android::getCacheDirectory(nullptr, nullptr).empty());
		EXPECT_TRUE(evan::android::getFilesDirectory(nullptr, nullptr).empty());
		EXPECT_TRUE(
			evan::android::getStorageDirectory(
				nullptr, nullptr, evan::android::StorageDirectory::Cache)
				.empty());
	}
}	 // namespace xider::tests

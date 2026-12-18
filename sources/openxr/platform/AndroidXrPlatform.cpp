/*
** ETIB PROJECT, 2026
** evan
** File description:
** AndroidXrPlatform
*/

#include "evan/openxr/platform/AndroidXrPlatform.hpp"

#include "evan/android/AndroidCacheDirectory.hpp"
#include "evan/openxr/XrDeviceBackend.hpp"
#include "evan/openxr/XrExtensions.hpp"

evan::AndroidXrPlatform::AndroidXrPlatform(
	const AndroidPlatformData &platformData)
{
	this->getLogger().info() << "Initializing AndroidXrPlatform with provided "
								"Android platform data.";
	_platformData = platformData;
#ifdef __ANDROID__
	PFN_xrInitializeLoaderKHR initializeLoader = nullptr;

	if (xrGetInstanceProcAddr(
			XR_NULL_HANDLE, "xrInitializeLoaderKHR",
			reinterpret_cast<PFN_xrVoidFunction *>(&initializeLoader))
		== XR_SUCCESS) {
		XrLoaderInitInfoAndroidKHR loaderInitInfoAndroid = {};
		loaderInitInfoAndroid.type = XR_TYPE_LOADER_INIT_INFO_ANDROID_KHR;
		loaderInitInfoAndroid.next = nullptr;
		loaderInitInfoAndroid.applicationVM = platformData.applicationVM;
		loaderInitInfoAndroid.applicationContext =
			platformData.applicationActivity;
		initializeLoader(
			reinterpret_cast<const XrLoaderInitInfoBaseHeaderKHR *>(
				&loaderInitInfoAndroid));
	}
	_instanceCreateInfoAndroid = { XR_TYPE_INSTANCE_CREATE_INFO_ANDROID_KHR };
	_instanceCreateInfoAndroid.applicationVM = platformData.applicationVM;
	_instanceCreateInfoAndroid.applicationActivity =
		platformData.applicationActivity;
#endif
}

////////////////////
// Public Methods //
////////////////////

std::vector<std::string>
	evan::AndroidXrPlatform::getRequiredInstanceExtensions() const
{
	const std::vector<std::string> baseline = {
		XR_KHR_VULKAN_ENABLE2_EXTENSION_NAME,
#ifdef XR_USE_PLATFORM_ANDROID
		XR_KHR_ANDROID_CREATE_INSTANCE_EXTENSION_NAME
#endif
	};

	ArFeature features = ArFeature::None;
	if (_options.enableArExtensions) {
		features = _options.minimumArFeatures;
	}
	if (_options.enableHandTracking) {
		features = features | ArFeature::HandTracking;
	}
	if (features == ArFeature::None) {
		return baseline;
	}

	const auto available = XrExtensions::enumerateInstanceExtensions();
	if (available.empty()) {
		this->getLogger().warning()
			<< "Could not enumerate OpenXR instance extensions; AR "
			   "extensions stay off.";
		return baseline;
	}

	for (const auto name: XrExtensions::extensionsForFeatures(features)) {
		if (!XrExtensions::isExtensionSupported(available, name)) {
			this->getLogger().info() << "OpenXR AR extension " << name
									 << " is not available; skipping.";
		}
	}

	return XrExtensions::composeRequiredInstanceExtensions(baseline, true,
														   features, available);
}

std::vector<std::shared_ptr<utility::event::Event>>
	evan::AndroidXrPlatform::pollEvents(ADeviceBackend &deviceBackend)
{
	auto events = IXrPlatform::pollEvents(deviceBackend);

	if (_appState._resumed && !_wasResumed) {
		if (auto backend = _deviceBackend.lock()) {
			(void)backend->applyARPreference();
		}
	}
	_wasResumed = _appState._resumed;
	return events;
}

const XrBaseInStructure *evan::AndroidXrPlatform::getInstanceCreateInfo() const
{
#ifdef __ANDROID__
	return reinterpret_cast<const XrBaseInStructure *>(
		&_instanceCreateInfoAndroid);
#else
	return nullptr;
#endif
}

std::filesystem::path evan::AndroidXrPlatform::getCacheRoot() const
{
	return evan::android::getCacheDirectory(_platformData.applicationVM,
											_platformData.applicationActivity);
}

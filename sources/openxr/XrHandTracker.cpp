/*
** ETIB PROJECT, 2026
** evan
** File description:
** XrHandTracker
*/

#include "evan/openxr/XrHandTracker.hpp"

evan::XrHandTracker::XrHandTracker(
	XrSession session, const XrInstanceFunctions::HandTracking &functions,
	bool deviceSupportsHandTracking)
	: _session(session)
	, _functions(functions)
	, _deviceSupportsHandTracking(deviceSupportsHandTracking)
{
}

evan::XrHandTracker::~XrHandTracker()
{
	if (_running) {
		this->stop();
	}
}

bool evan::XrHandTracker::isSupported() const noexcept
{
	return _session != XR_NULL_HANDLE && _deviceSupportsHandTracking
		&& _functions.isComplete();
}

evan::Error evan::XrHandTracker::start()
{
	if (_running) {
		return Error::Ok;
	}
	if (!isSupported()) {
		return Error::Unsupported;
	}

	if (_localSpace == XR_NULL_HANDLE) {
		XrReferenceSpaceCreateInfo spaceInfo {
			XR_TYPE_REFERENCE_SPACE_CREATE_INFO
		};
		spaceInfo.referenceSpaceType   = XR_REFERENCE_SPACE_TYPE_LOCAL;
		spaceInfo.poseInReferenceSpace = { { 0.0f, 0.0f, 0.0f, 1.0f },
										   { 0.0f, 0.0f, 0.0f } };
		const XrResult result =
			xrCreateReferenceSpace(_session, &spaceInfo, &_localSpace);
		if (result != XR_SUCCESS) {
			this->getLogger().error()
				<< "Failed to create hand tracking local space: " << result;
			return mapXrResult(result);
		}
	}

	for (std::size_t i = 0; i < _trackers.size(); ++i) {
		if (_trackers[i] != XR_NULL_HANDLE) {
			continue;
		}
		XrHandTrackerCreateInfoEXT createInfo {
			XR_TYPE_HAND_TRACKER_CREATE_INFO_EXT
		};
		createInfo.hand			= i == 0 ? XR_HAND_LEFT_EXT : XR_HAND_RIGHT_EXT;
		createInfo.handJointSet = XR_HAND_JOINT_SET_DEFAULT_EXT;
		const XrResult result =
			_functions.createTracker(_session, &createInfo, &_trackers[i]);
		if (result != XR_SUCCESS) {
			this->getLogger().error()
				<< "Failed to create hand tracker: " << result;
			this->stop();
			return mapXrResult(result);
		}
	}

	_running = true;
	return Error::Ok;
}

evan::Error evan::XrHandTracker::stop()
{
	for (auto &tracker: _trackers) {
		if (tracker != XR_NULL_HANDLE) {
			_functions.destroyTracker(tracker);
			tracker = XR_NULL_HANDLE;
		}
	}
	if (_localSpace != XR_NULL_HANDLE) {
		xrDestroySpace(_localSpace);
		_localSpace = XR_NULL_HANDLE;
	}

	_hands	 = {};
	_running = false;

	return Error::Ok;
}

bool evan::XrHandTracker::isRunning() const noexcept
{
	return _running;
}

evan::Error evan::XrHandTracker::sample(XrTime displayTime)
{
	if (!_running) {
		return Error::NotReady;
	}

	for (std::size_t i = 0; i < _trackers.size(); ++i) {
		if (_trackers[i] == XR_NULL_HANDLE) {
			_hands[i] = {};
			continue;
		}

		std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT>
			locations {};
		XrHandJointsLocateInfoEXT locateInfo {
			XR_TYPE_HAND_JOINTS_LOCATE_INFO_EXT
		};
		locateInfo.baseSpace = _localSpace;
		locateInfo.time		 = displayTime;

		XrHandJointLocationsEXT joints { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		joints.jointCount	  = XR_HAND_JOINT_COUNT_EXT;
		joints.jointLocations = locations.data();

		const XrResult result =
			_functions.locateJoints(_trackers[i], &locateInfo, &joints);
		if (result != XR_SUCCESS) {
			_hands[i] = {};
			continue;
		}
		_hands[i] = mapJointLocations(joints);
	}
	return Error::Ok;
}

const evan::XrHandTracker::HandState &
	evan::XrHandTracker::getHand(Hand hand) const noexcept
{
	return _hands[static_cast<std::size_t>(hand)];
}

const evan::XrHandTracker::HandState &
	evan::XrHandTracker::getLeftHand() const noexcept
{
	return this->getHand(Hand::Left);
}

const evan::XrHandTracker::HandState &
	evan::XrHandTracker::getRightHand() const noexcept
{
	return this->getHand(Hand::Right);
}

evan::XrHandTracker::HandState evan::XrHandTracker::mapJointLocations(
	const XrHandJointLocationsEXT &locations)
{
	HandState state;

	if (locations.jointLocations == nullptr) {
		return state;
	}

	state.active		 = locations.isActive == XR_TRUE;
	const uint32_t count = std::min(
		locations.jointCount, static_cast<uint32_t>(XR_HAND_JOINT_COUNT_EXT));

	for (uint32_t i = 0; i < count; ++i) {
		const XrHandJointLocationEXT &src = locations.jointLocations[i];
		Joint &dst						  = state.joints[i];
		const bool valid =
			(src.locationFlags & XR_SPACE_LOCATION_POSITION_VALID_BIT) != 0
			&& (src.locationFlags & XR_SPACE_LOCATION_ORIENTATION_VALID_BIT)
				!= 0;
		dst.tracked = valid;
		dst.radius	= src.radius;
		if (!valid) {
			continue;
		}
		dst.pose = utility::graphic::PoseF(
			utility::graphic::PositionF(
				src.pose.position.x, src.pose.position.y, src.pose.position.z),
			utility::graphic::OrientationF(
				src.pose.orientation.x, src.pose.orientation.y,
				src.pose.orientation.z, src.pose.orientation.w));
	}
	return state;
}

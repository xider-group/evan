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

#ifdef __OPENXR__

	#include <evan/openxr/XrHandTracker.hpp>

	#include <gtest/gtest.h>

	#include <array>

namespace xider::tests
{
	namespace
	{
		XrHandJointLocationEXT makeJoint(float x, float y, float z,
										 float radius,
										 XrSpaceLocationFlags flags)
		{
			XrHandJointLocationEXT joint {};
			joint.locationFlags	   = flags;
			joint.pose.position	   = { x, y, z };
			joint.pose.orientation = { 0.0f, 0.0f, 0.0f, 1.0f };
			joint.radius		   = radius;
			return joint;
		}
	}	 // namespace

	TEST(HandTrackerTest, MapsPoseAndRadius)
	{
		std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> raw {};
		raw[0] = makeJoint(1.0f, 2.0f, -3.0f, 0.02f,
						   XR_SPACE_LOCATION_POSITION_VALID_BIT
							   | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);
		raw[1] = makeJoint(-0.5f, 0.25f, 0.75f, 0.01f,
						   XR_SPACE_LOCATION_POSITION_VALID_BIT
							   | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);

		XrHandJointLocationsEXT locations { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		locations.isActive		 = XR_TRUE;
		locations.jointCount	 = XR_HAND_JOINT_COUNT_EXT;
		locations.jointLocations = raw.data();

		const auto state = evan::XrHandTracker::mapJointLocations(locations);

		EXPECT_TRUE(state.active);
		EXPECT_TRUE(state.joints[0].tracked);
		EXPECT_FLOAT_EQ(state.joints[0].radius, 0.02f);
		EXPECT_FLOAT_EQ(state.joints[0].pose.getPosition().getX(), 1.0f);
		EXPECT_FLOAT_EQ(state.joints[0].pose.getPosition().getY(), 2.0f);
		EXPECT_FLOAT_EQ(state.joints[0].pose.getPosition().getZ(), -3.0f);
		EXPECT_TRUE(state.joints[1].tracked);
		EXPECT_FLOAT_EQ(state.joints[1].radius, 0.01f);
		EXPECT_FALSE(state.joints[2].tracked);
	}

	TEST(HandTrackerTest, UntrackedWithoutValidFlags)
	{
		std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> raw {};
		raw[0] = makeJoint(1.0f, 2.0f, 3.0f, 0.02f,
						   XR_SPACE_LOCATION_POSITION_VALID_BIT);
		raw[1] = makeJoint(1.0f, 2.0f, 3.0f, 0.02f,
						   XR_SPACE_LOCATION_ORIENTATION_VALID_BIT);

		XrHandJointLocationsEXT locations { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		locations.isActive		 = XR_TRUE;
		locations.jointCount	 = XR_HAND_JOINT_COUNT_EXT;
		locations.jointLocations = raw.data();

		const auto state = evan::XrHandTracker::mapJointLocations(locations);

		EXPECT_FALSE(state.joints[0].tracked);
		EXPECT_FALSE(state.joints[1].tracked);
	}

	TEST(HandTrackerTest, CopiesActiveFlag)
	{
		std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> raw {};
		XrHandJointLocationsEXT locations { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		locations.isActive		 = XR_FALSE;
		locations.jointCount	 = XR_HAND_JOINT_COUNT_EXT;
		locations.jointLocations = raw.data();

		const auto state = evan::XrHandTracker::mapJointLocations(locations);

		EXPECT_FALSE(state.active);
	}

	TEST(HandTrackerTest, IgnoresJointsBeyondJointCount)
	{
		std::array<XrHandJointLocationEXT, XR_HAND_JOINT_COUNT_EXT> raw {};
		const auto validFlags = XR_SPACE_LOCATION_POSITION_VALID_BIT
			| XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
		raw[0] = makeJoint(1.0f, 0.0f, 0.0f, 0.02f, validFlags);
		raw[1] = makeJoint(2.0f, 0.0f, 0.0f, 0.02f, validFlags);
		raw[2] = makeJoint(3.0f, 0.0f, 0.0f, 0.02f, validFlags);

		XrHandJointLocationsEXT locations { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		locations.isActive		 = XR_TRUE;
		locations.jointCount	 = 2;
		locations.jointLocations = raw.data();

		const auto state = evan::XrHandTracker::mapJointLocations(locations);

		EXPECT_TRUE(state.joints[0].tracked);
		EXPECT_TRUE(state.joints[1].tracked);
		EXPECT_FALSE(state.joints[2].tracked);
	}

	TEST(HandTrackerTest, NullLocationsKeepsEmptyState)
	{
		XrHandJointLocationsEXT locations { XR_TYPE_HAND_JOINT_LOCATIONS_EXT };
		locations.isActive		 = XR_TRUE;
		locations.jointCount	 = XR_HAND_JOINT_COUNT_EXT;
		locations.jointLocations = nullptr;

		const auto state = evan::XrHandTracker::mapJointLocations(locations);

		EXPECT_FALSE(state.active);
		for (const auto &joint: state.joints) {
			EXPECT_FALSE(joint.tracked);
		}
	}

	TEST(HandTrackerTest, UnsupportedWithoutSession)
	{
		evan::XrHandTracker tracker(
			XR_NULL_HANDLE, evan::XrInstanceFunctions::HandTracking {}, true);

		EXPECT_FALSE(tracker.isSupported());
		EXPECT_FALSE(tracker.isRunning());
	}

	TEST(HandTrackerTest, UnsupportedWhenDeviceHasNoHandTracking)
	{
		evan::XrHandTracker tracker(
			XR_NULL_HANDLE, evan::XrInstanceFunctions::HandTracking {}, false);

		EXPECT_FALSE(tracker.isSupported());
	}
}	 // namespace xider::tests

#endif

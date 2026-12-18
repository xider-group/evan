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

	#include <evan/openxr/actions/XrHandsMotionActions.hpp>

	#include <glm/gtc/quaternion.hpp>
	#include <glm/vec3.hpp>

	#include <gtest/gtest.h>

namespace xider::tests
{
	namespace
	{
		utility::graphic::PoseF makePose(float x, float y, float z)
		{
			return utility::graphic::PoseF(
				utility::graphic::PositionF(x, y, z),
				utility::graphic::OrientationF(0.0f, 0.0f, 0.0f, 1.0f));
		}

		evan::XrHandTracker::HandState
			makeHand(bool active, bool palmTracked, bool middleTracked,
					 const utility::graphic::PoseF &palm,
					 const utility::graphic::PoseF &middle)
		{
			evan::XrHandTracker::HandState hand;
			hand.active									= active;
			hand.joints[XR_HAND_JOINT_PALM_EXT].tracked = palmTracked;
			hand.joints[XR_HAND_JOINT_PALM_EXT].pose	= palm;
			hand.joints[XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT].tracked =
				middleTracked;
			hand.joints[XR_HAND_JOINT_MIDDLE_PROXIMAL_EXT].pose = middle;
			return hand;
		}
	}	 // namespace

	TEST(HandPoseParityTest, GripIsPalmPose)
	{
		const auto hand = makeHand(true, true, true, makePose(0.1f, 0.2f, 0.3f),
								   makePose(0.1f, 0.2f, -0.7f));

		const auto grip = evan::XrHandsMotionActions::deriveGripPose(hand);

		ASSERT_TRUE(grip.has_value());
		EXPECT_FLOAT_EQ(grip->getPosition().getX(), 0.1f);
		EXPECT_FLOAT_EQ(grip->getPosition().getY(), 0.2f);
		EXPECT_FLOAT_EQ(grip->getPosition().getZ(), 0.3f);
	}

	TEST(HandPoseParityTest, AimPointsFromPalmToMiddleProximal)
	{
		// Middle finger in front of the palm along -Z: the aim forward is -Z.
		const auto hand = makeHand(true, true, true, makePose(0.0f, 0.0f, 0.0f),
								   makePose(0.0f, 0.0f, -1.0f));

		const auto aim = evan::XrHandsMotionActions::deriveAimPose(hand);

		ASSERT_TRUE(aim.has_value());
		EXPECT_FLOAT_EQ(aim->getPosition().getX(), 0.0f);
		EXPECT_FLOAT_EQ(aim->getPosition().getY(), 0.0f);
		EXPECT_FLOAT_EQ(aim->getPosition().getZ(), 0.0f);

		const auto &o = aim->getOrientation();
		const glm::quat q(o.w, o.x, o.y, o.z);
		const glm::vec3 forward = q * glm::vec3(0.0f, 0.0f, -1.0f);
		EXPECT_NEAR(forward.x, 0.0f, 1e-4f);
		EXPECT_NEAR(forward.y, 0.0f, 1e-4f);
		EXPECT_NEAR(forward.z, -1.0f, 1e-4f);
	}

	TEST(HandPoseParityTest, AimFollowsMiddleFingerDirection)
	{
		const auto hand = makeHand(true, true, true, makePose(0.0f, 0.0f, 0.0f),
								   makePose(1.0f, 0.0f, 0.0f));

		const auto aim = evan::XrHandsMotionActions::deriveAimPose(hand);

		ASSERT_TRUE(aim.has_value());
		const auto &o = aim->getOrientation();
		const glm::quat q(o.w, o.x, o.y, o.z);
		const glm::vec3 forward = q * glm::vec3(0.0f, 0.0f, -1.0f);
		EXPECT_NEAR(forward.x, 1.0f, 1e-4f);
		EXPECT_NEAR(forward.y, 0.0f, 1e-4f);
		EXPECT_NEAR(forward.z, 0.0f, 1e-4f);
	}

	TEST(HandPoseParityTest, InactiveHandHasNoPose)
	{
		const auto hand =
			makeHand(false, true, true, makePose(0, 0, 0), makePose(0, 0, -1));

		EXPECT_FALSE(
			evan::XrHandsMotionActions::deriveAimPose(hand).has_value());
		EXPECT_FALSE(
			evan::XrHandsMotionActions::deriveGripPose(hand).has_value());
	}

	TEST(HandPoseParityTest, UntrackedJointsGiveNoPose)
	{
		const auto noPalm =
			makeHand(true, false, true, makePose(0, 0, 0), makePose(0, 0, -1));
		EXPECT_FALSE(
			evan::XrHandsMotionActions::deriveAimPose(noPalm).has_value());
		EXPECT_FALSE(
			evan::XrHandsMotionActions::deriveGripPose(noPalm).has_value());

		const auto noMiddle =
			makeHand(true, true, false, makePose(0, 0, 0), makePose(0, 0, -1));
		EXPECT_FALSE(
			evan::XrHandsMotionActions::deriveAimPose(noMiddle).has_value());
		EXPECT_TRUE(
			evan::XrHandsMotionActions::deriveGripPose(noMiddle).has_value());
	}

	TEST(HandPoseParityTest, DegenerateDirectionFallsBackToPalmOrientation)
	{
		const auto palm = makePose(0.5f, 0.5f, 0.5f);
		const auto hand = makeHand(true, true, true, palm, palm);

		const auto aim = evan::XrHandsMotionActions::deriveAimPose(hand);

		ASSERT_TRUE(aim.has_value());
		EXPECT_FLOAT_EQ(aim->getPosition().getX(), 0.5f);
		EXPECT_FLOAT_EQ(aim->getPosition().getY(), 0.5f);
		EXPECT_FLOAT_EQ(aim->getPosition().getZ(), 0.5f);
		EXPECT_FLOAT_EQ(aim->getOrientation().w, 1.0f);
	}
}	 // namespace xider::tests

#endif

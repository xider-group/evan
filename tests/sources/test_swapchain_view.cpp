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

#include <evan/ASwapchainContext.hpp>

#include <utility/graphic/view.hpp>

#include <gtest/gtest.h>

#include <cmath>
#include <numbers>
#include <stdexcept>

namespace xider::tests
{
	TEST(SwapchainViewTest, UpdateViewForExtentPreservesVerticalFovAndPose)
	{
		utility::graphic::ViewF view;
		view.setClippingPlanes(1.0f, 100.0f);
		view.setPerspective(1.0f, 16.0f / 9.0f);
		const auto poseBefore = view.getPose();

		VkExtent2D extent { 1280, 720 };
		evan::ASwapchainContext::updateViewForExtent(view, extent);

		EXPECT_FLOAT_EQ(view.getVerticalFovRadians(), 1.0f);
		EXPECT_EQ(view.getPose(), poseBefore);
		EXPECT_FLOAT_EQ(view.getViewportSize().x, 1280.0f);
		EXPECT_FLOAT_EQ(view.getViewportSize().y, 720.0f);
	}

	TEST(SwapchainViewTest, UpdateViewForExtentAppliesDefaultFovWhenUnset)
	{
		utility::graphic::ViewF view;
		VkExtent2D extent { 800, 600 };

		evan::ASwapchainContext::updateViewForExtent(view, extent);

		EXPECT_FLOAT_EQ(view.getVerticalFovRadians(),
						std::numbers::pi_v<float> / 3.0f);
		EXPECT_FLOAT_EQ(view.getVerticalFovRadians(),
						evan::ASwapchainContext::kDefaultVerticalFovRadians);
		EXPECT_FLOAT_EQ(view.getViewportSize().x, 800.0f);
		EXPECT_FLOAT_EQ(view.getViewportSize().y, 600.0f);
	}

	TEST(SwapchainViewTest, UpdateViewForExtentUsesFullExtentNotHalf)
	{
		utility::graphic::ViewF view;
		VkExtent2D extent { 1920, 1080 };

		evan::ASwapchainContext::updateViewForExtent(view, extent);

		EXPECT_FLOAT_EQ(view.getViewportSize().x, 1920.0f);
		EXPECT_FLOAT_EQ(view.getViewportSize().y, 1080.0f);
	}

	TEST(SwapchainViewTest, UpdateViewForExtentFollowsAspectChanges)
	{
		utility::graphic::ViewF view;
		view.setPerspective(1.0f, 1.0f);
		const auto poseBefore = view.getPose();

		evan::ASwapchainContext::updateViewForExtent(view, { 800, 600 });
		EXPECT_NEAR(view.getAspectRatio(), 4.0f / 3.0f, 1e-5f);
		EXPECT_FLOAT_EQ(view.getVerticalFovRadians(), 1.0f);
		EXPECT_EQ(view.getPose(), poseBefore);

		// Rotation swaps the dimensions; the pose and chosen FOV survive.
		evan::ASwapchainContext::updateViewForExtent(view, { 600, 800 });
		EXPECT_NEAR(view.getAspectRatio(), 3.0f / 4.0f, 1e-5f);
		EXPECT_FLOAT_EQ(view.getVerticalFovRadians(), 1.0f);
		EXPECT_EQ(view.getPose(), poseBefore);
		EXPECT_FLOAT_EQ(view.getViewportSize().x, 600.0f);
		EXPECT_FLOAT_EQ(view.getViewportSize().y, 800.0f);
	}

	TEST(SwapchainViewTest, UpdateViewForExtentHandlesDegenerateExtent)
	{
		utility::graphic::ViewF view;

		EXPECT_NO_THROW(
			evan::ASwapchainContext::updateViewForExtent(view, { 0, 600 }));

		EXPECT_NEAR(view.getAspectRatio(), 1.0f, 1e-5f);
		EXPECT_FLOAT_EQ(view.getViewportSize().x, 0.0f);
		EXPECT_FLOAT_EQ(view.getViewportSize().y, 600.0f);
	}

	TEST(SwapchainViewTest, UpdateViewForExtentLeavesCameraPoseToApplication)
	{
		utility::graphic::ViewF view;
		const auto poseBefore = view.getPose();

		evan::ASwapchainContext::updateViewForExtent(view, { 800, 600 });

		EXPECT_EQ(view.getPose(), poseBefore);
		EXPECT_EQ(view.getPose(), utility::graphic::PoseF {});
	}

	TEST(SwapchainViewTest, ViewPointToRayMatchesSurfacePixelSpace)
	{
		utility::graphic::ViewF view;
		evan::ASwapchainContext::updateViewForExtent(view, { 800, 600 });

		const auto centerRay = view.viewPointToRay({ 400.0f, 300.0f });
		EXPECT_NEAR(centerRay.getDirection().x, 0.0f, 1e-5f);
		EXPECT_NEAR(centerRay.getDirection().y, 0.0f, 1e-5f);
		EXPECT_NEAR(centerRay.getDirection().z, -1.0f, 1e-5f);

		const auto topLeftRay = view.viewPointToRay({ 0.0f, 0.0f });
		const auto fov		  = view.getFieldOfView();
		EXPECT_NEAR(topLeftRay.getDirection().x / -topLeftRay.getDirection().z,
					-std::tan(fov.getRight()), 1e-5f);
		EXPECT_NEAR(topLeftRay.getDirection().y / -topLeftRay.getDirection().z,
					std::tan(fov.getUp()), 1e-5f);

		EXPECT_THROW(view.viewPointToRay({ 800.0f, 300.0f }),
					 std::out_of_range);
		EXPECT_THROW(view.viewPointToRay({ 400.0f, 600.0f }),
					 std::out_of_range);
	}
}	 // namespace xider::tests

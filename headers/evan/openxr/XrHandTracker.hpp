/*
** ETIB PROJECT, 2026
** evan
** File description:
** XrHandTracker
*/

#pragma once

#include "evan/Error.hpp"

#include "evan/openxr/XrError.hpp"
#include "evan/openxr/XrExtensions.hpp"

#include <utility/graphic/pose.hpp>
#include <utility/logging/loggable.hpp>
#include <utility/logging/default_logger.hpp>

#include <algorithm>
#include <array>
#include <cstddef>


namespace evan
{
	class XrHandTracker:
		protected utility::logging::Loggable<XrHandTracker,
											 utility::logging::DefaultLogger>
	{
		public:

		enum class Hand {
			Left = 0,
			Right = 1
		};

		struct Joint {
			utility::graphic::PoseF pose;	 // LOCAL space
			float radius = 0.0f;
			bool tracked = false;	 // position + orientation valid
		};

		struct HandState {
			bool active = false;	// XrHandJointLocationsEXT::isActive
			std::array<Joint, XR_HAND_JOINT_COUNT_EXT> joints {};
		};

		XrHandTracker(XrSession session,
					  const XrInstanceFunctions::HandTracking &functions,
					  bool deviceSupportsHandTracking);
		XrHandTracker(const XrHandTracker &)			= delete;
		XrHandTracker &operator=(const XrHandTracker &) = delete;
		~XrHandTracker() override;

		[[nodiscard]] bool isSupported() const noexcept;
		Error start();
		Error stop();
		[[nodiscard]] bool isRunning() const noexcept;

		Error sample(XrTime displayTime);

		[[nodiscard]] const HandState &getHand(Hand hand) const noexcept;
		[[nodiscard]] const HandState &getLeftHand() const noexcept;
		[[nodiscard]] const HandState &getRightHand() const noexcept;

		/**
		 * @brief Maps raw OpenXR joint locations into the engine state.
		 *
		 * Pure: no OpenXR call, exposed for unit tests.
		 *
		 * @param locations The joint locations returned by
		 * xrLocateHandJointsEXT().
		 * @return The mapped state: per-joint pose and radius in LOCAL space.
		 */
		[[nodiscard]] static HandState
			mapJointLocations(const XrHandJointLocationsEXT &locations);

		private:
		XrSession _session = XR_NULL_HANDLE;
		XrInstanceFunctions::HandTracking _functions;
		std::array<XrHandTrackerEXT, 2> _trackers { XR_NULL_HANDLE,
													XR_NULL_HANDLE };
		XrSpace _localSpace = XR_NULL_HANDLE;
		std::array<HandState, 2> _hands {};
		bool _deviceSupportsHandTracking = false;
		bool _running = false;
	};
}	 // namespace evan

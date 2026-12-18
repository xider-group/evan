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
	/**
	 * @brief Hand-joint tracking subsystem built on XR_EXT_hand_tracking.
	 *
	 * Owns one OpenXR hand tracker per hand. Joint poses are reported in the
	 * reference space passed to sample(), which is the backend reference
	 * space, so they share the frame of the action poses. The subsystem is
	 * independent from AR and passthrough: the backend starts and stops it
	 * with the OpenXR session.
	 *
	 * The raw joint data is exposed as Joint (pose + radius) in HandState;
	 * XrHandsMotionActions derives aim/grip poses from it when a hand is the
	 * input source (AR-202).
	 */
	class XrHandTracker:
		protected utility::logging::Loggable<XrHandTracker,
											 utility::logging::DefaultLogger>
	{
		public:
		/**
		 * @brief Side of a tracked hand.
		 */
		enum class Hand {
			Left  = 0, /**< Left hand. */
			Right = 1, /**< Right hand. */
		};

		/**
		 * @brief State of one hand joint.
		 */
		struct Joint {
			utility::graphic::PoseF pose; /**< Joint pose in the reference space
											 passed to sample(). */
			float radius = 0.0f;		  /**< Joint radius, in meters. */
			bool tracked = false;		  /**< True when position and
											 orientation are valid. */
		};

		/**
		 * @brief State of one hand for the last sampled frame.
		 */
		struct HandState {
			bool active = false; /**< True when the runtime reports the hand as
									active. */
			std::array<Joint, XR_HAND_JOINT_COUNT_EXT>
				joints {}; /**
							* Joints of the hand, indexed by XrHandJointEXT.
							*/
		};

		/**
		 * @brief Creates the subsystem for the given session and device.
		 *
		 * @param session OpenXR session owning the hand trackers. Not owned by
		 * this subsystem.
		 * @param functions Loaded XR_EXT_hand_tracking function pointers.
		 * @param deviceSupportsHandTracking Result of the
		 * XrSystemHandTrackingPropertiesEXT capability query.
		 */
		XrHandTracker(XrSession session,
					  const XrInstanceFunctions::HandTracking &functions,
					  bool deviceSupportsHandTracking);

		XrHandTracker(const XrHandTracker &)			= delete;
		XrHandTracker &operator=(const XrHandTracker &) = delete;

		/**
		 * @brief Stops tracking and releases the OpenXR handles.
		 */
		~XrHandTracker() override;

		/**
		 * @brief Whether hand tracking can run on this session and device.
		 *
		 * Requires a valid session, a device reporting hand tracking support
		 * and every XR_EXT_hand_tracking function loaded.
		 *
		 * @return True when start() can succeed.
		 */
		[[nodiscard]] bool isSupported() const noexcept;

		/**
		 * @brief Creates one hand tracker per hand.
		 *
		 * Idempotent: calling start() while running returns Error::Ok.
		 *
		 * @return Error::Ok on success, Error::Unsupported when hand tracking
		 * is not supported, or a mapped OpenXR error.
		 */
		Error start();

		/**
		 * @brief Destroys the hand trackers.
		 *
		 * Idempotent: calling stop() while stopped returns Error::Ok.
		 *
		 * @return Error::Ok.
		 */
		Error stop();

		/**
		 * @brief Whether start() succeeded and stop() was not called since.
		 *
		 * @return True while hand tracking is running.
		 */
		[[nodiscard]] bool isRunning() const noexcept;

		/**
		 * @brief Samples both hands at @p displayTime relative to @p baseSpace.
		 *
		 * Calls xrLocateHandJointsEXT() for each hand and stores the result so
		 * getHand() returns the joints of this frame. A hand that cannot be
		 * located is cleared to an inactive state.
		 *
		 * @param displayTime Predicted display time of the frame.
		 * @param baseSpace Reference space the joint poses are expressed in;
		 * the backend passes its own reference space so joints share the frame
		 * of the action poses.
		 * @return Error::Ok on success, Error::NotReady when not running or
		 * @p baseSpace is null.
		 */
		Error sample(XrTime displayTime, XrSpace baseSpace);

		/**
		 * @brief State of one hand from the last sample().
		 *
		 * @param hand Hand to read.
		 * @return The hand state.
		 */
		[[nodiscard]] const HandState &getHand(Hand hand) const noexcept;

		/**
		 * @brief State of the left hand from the last sample().
		 * @return The left hand state.
		 */
		[[nodiscard]] const HandState &getLeftHand() const noexcept;

		/**
		 * @brief State of the right hand from the last sample().
		 * @return The right hand state.
		 */
		[[nodiscard]] const HandState &getRightHand() const noexcept;

		/**
		 * @brief Maps raw OpenXR joint locations into the engine state.
		 *
		 * Pure: no OpenXR call, exposed for unit tests. Joints without both
		 * position and orientation valid bits are marked untracked; entries
		 * beyond jointCount are ignored; a null jointLocations pointer yields
		 * an inactive empty state.
		 *
		 * @param locations The joint locations returned by
		 * xrLocateHandJointsEXT().
		 * @return The mapped state: per-joint pose and radius in the caller's
		 * reference space.
		 */
		[[nodiscard]] static HandState
			mapJointLocations(const XrHandJointLocationsEXT &locations);

		private:
		/**
		 * @brief OpenXR session owning the hand tracker handles.
		 *
		 * Not owned by this subsystem; the backend keeps it alive.
		 */
		XrSession _session = XR_NULL_HANDLE;

		/**
		 * @brief Loaded XR_EXT_hand_tracking function pointers.
		 *
		 * All pointers are null when the extension is unavailable.
		 */
		XrInstanceFunctions::HandTracking _functions;

		/**
		 * @brief Hand trackers for the left and right hand.
		 *
		 * XR_NULL_HANDLE while stopped; created by start().
		 */
		std::array<XrHandTrackerEXT, 2> _trackers { XR_NULL_HANDLE,
													XR_NULL_HANDLE };

		/**
		 * @brief Last sampled state for each hand, indexed by Hand.
		 */
		std::array<HandState, 2> _hands {};

		/**
		 * @brief Whether the device reported hand tracking support.
		 */
		bool _deviceSupportsHandTracking = false;

		/**
		 * @brief Whether the hand trackers are alive.
		 */
		bool _running = false;
	};
}	 // namespace evan
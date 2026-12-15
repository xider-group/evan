/*
** ETIB PROJECT, 2026
** evan
** File description:
** AndroidNativePlatform
*/

#include "evan/android/platform/AndroidNativePlatform.hpp"

#include <android/input.h>
#include <android_native_app_glue.h>

#include <utility/event/keyboard_event.hpp>

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <time.h>

namespace
{
	constexpr std::uint64_t NANOSECONDS_PER_MILLISECOND = 1000000;

	/**
	 * @brief Convert an Android event time from nanoseconds to milliseconds.
	 *
	 * @param nanoseconds Event time reported by Android.
	 * @return Milliseconds on the same monotonic clock.
	 */
	std::uint64_t nanosecondsToMilliseconds(std::int64_t nanoseconds)
	{
		if (nanoseconds <= 0) {
			return 0;
		}
		return static_cast<std::uint64_t>(nanoseconds)
			/ NANOSECONDS_PER_MILLISECOND;
	}

	/**
	 * @brief Read the current monotonic clock in milliseconds.
	 *
	 * Uses the same clock as the input events so the timestamps of synthetic
	 * cancel events are comparable with the events that follow.
	 *
	 * @return Monotonic time in milliseconds.
	 */
	std::uint64_t monotonicMilliseconds()
	{
		struct timespec now = {};
		if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) {
			return 0;
		}
		return static_cast<std::uint64_t>(now.tv_sec) * 1000
			+ static_cast<std::uint64_t>(now.tv_nsec) / 1000000;
	}

	/**
	 * @brief Map an Android tool type to a pointer device kind.
	 *
	 * @param toolType Value returned by AMotionEvent_getToolType().
	 * @return The matching pointer kind.
	 */
	utility::event::PointerEvent::Kind convertToolType(int32_t toolType)
	{
		using Kind = utility::event::PointerEvent::Kind;
		switch (toolType) {
			case AMOTION_EVENT_TOOL_TYPE_FINGER:
			case AMOTION_EVENT_TOOL_TYPE_PALM:
				return Kind::Touch;
			case AMOTION_EVENT_TOOL_TYPE_STYLUS:
			case AMOTION_EVENT_TOOL_TYPE_ERASER:
				return Kind::Pen;
			case AMOTION_EVENT_TOOL_TYPE_MOUSE:
				return Kind::Mouse;
			default:
				return Kind::Unknown;
		}
	}

	/**
	 * @brief Clamp a reported pressure to the pointer event range.
	 *
	 * @param pressure Pressure returned by AMotionEvent_getPressure().
	 * @return Pressure in [0, 1], or 0 when not reported.
	 */
	float normalizePressure(float pressure)
	{
		if (!(pressure > 0.0f)) {
			return 0.0f;
		}
		return std::min(pressure, 1.0f);
	}

	/**
	 * @brief Map an Android key code to a keyboard event key code.
	 *
	 * @param keyCode Value returned by AKeyEvent_getKeyCode().
	 * @return The matching key code, or KeyCode::Unknown when unmapped.
	 */
	utility::event::KeyboardEvent::KeyCode convertKeyCode(int32_t keyCode)
	{
		using KeyCode = utility::event::KeyboardEvent::KeyCode;
		switch (keyCode) {
			case AKEYCODE_BACK:
			case AKEYCODE_ESCAPE:
				return KeyCode::Escape;
			case AKEYCODE_DPAD_UP:
				return KeyCode::Up;
			case AKEYCODE_DPAD_DOWN:
				return KeyCode::Down;
			case AKEYCODE_DPAD_LEFT:
				return KeyCode::Left;
			case AKEYCODE_DPAD_RIGHT:
				return KeyCode::Right;
			case AKEYCODE_DPAD_CENTER:
			case AKEYCODE_ENTER:
				return KeyCode::Enter;
			case AKEYCODE_NUMPAD_ENTER:
				return KeyCode::KeyPadEnter;
			case AKEYCODE_DEL:
				return KeyCode::Backspace;
			case AKEYCODE_FORWARD_DEL:
				return KeyCode::Delete;
			case AKEYCODE_TAB:
				return KeyCode::Tab;
			case AKEYCODE_SPACE:
				return KeyCode::Space;
			default:
				return KeyCode::Unknown;
		}
	}

	/**
	 * @brief Map an Android meta state to keyboard event modifiers.
	 *
	 * @param metaState Value returned by AKeyEvent_getMetaState().
	 * @return The matching modifier flags.
	 */
	utility::event::KeyboardEvent::KeyModifiers
		convertMetaState(int32_t metaState)
	{
		using KeyModifiers		= utility::event::KeyboardEvent::KeyModifiers;
		std::uint16_t modifiers = 0;

		if (metaState & AMETA_SHIFT_LEFT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::LeftShift);
		} else if (metaState & AMETA_SHIFT_RIGHT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::RightShift);
		} else if (metaState & AMETA_SHIFT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::Shift);
		}

		if (metaState & AMETA_CTRL_LEFT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::LeftCtrl);
		} else if (metaState & AMETA_CTRL_RIGHT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::RightCtrl);
		} else if (metaState & AMETA_CTRL_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::Ctrl);
		}

		if (metaState & AMETA_ALT_LEFT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::LeftAlt);
		} else if (metaState & AMETA_ALT_RIGHT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::RightAlt);
		} else if (metaState & AMETA_ALT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::Alt);
		}

		if (metaState & AMETA_META_LEFT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::LeftGUI);
		} else if (metaState & AMETA_META_RIGHT_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::RightGUI);
		} else if (metaState & AMETA_META_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::Gui);
		}

		if (metaState & AMETA_CAPS_LOCK_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::CapsLock);
		}
		if (metaState & AMETA_NUM_LOCK_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::NumLock);
		}
		if (metaState & AMETA_SCROLL_LOCK_ON) {
			modifiers |= static_cast<std::uint16_t>(KeyModifiers::ScrollLock);
		}

		return static_cast<KeyModifiers>(modifiers);
	}

	/**
	 * @brief Extract the pointer index carried by a pointer action.
	 *
	 * @param action Raw action returned by AMotionEvent_getAction().
	 * @return The pointer index that changed.
	 */
	std::size_t actionPointerIndex(int32_t action)
	{
		return static_cast<std::size_t>(
			(action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
			>> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT);
	}

	/**
	 * @brief Reads the window of a glue application structure.
	 *
	 * Used to seed the base Android surface platform, which needs the window
	 * before the platform members are initialized.
	 *
	 * @param androidApp Pointer to an `android_app` (`void *`), possibly null.
	 * @return The window of the application, or nullptr.
	 */
	ANativeWindow *windowOf(void *androidApp)
	{
		auto *app = static_cast<struct android_app *>(androidApp);
		return app != nullptr ? app->window : nullptr;
	}

	/**
	 * @brief Reads the writable files directory of a glue application.
	 *
	 * Used to seed the cache root of the base Android surface platform. The
	 * files directory is exposed by the activity without JNI and persists
	 * across launches, unlike the system cache directory.
	 *
	 * @param androidApp Pointer to an `android_app` (`void *`), possibly null.
	 * @return The application files directory, or an empty path.
	 */
	std::filesystem::path cacheRootOf(void *androidApp)
	{
		const auto *app = static_cast<const struct android_app *>(androidApp);
		if (app == nullptr || app->activity == nullptr
			|| app->activity->internalDataPath == nullptr) {
			return {};
		}
		return std::filesystem::path(app->activity->internalDataPath);
	}
}	 // namespace

evan::AndroidNativePlatform::AndroidNativePlatform(
	const AndroidPlatformData &platformData)
	: AndroidSurfacePlatform(windowOf(platformData.androidApp),
							 cacheRootOf(platformData.androidApp))
	, _platformData(platformData)
{
	struct android_app *app = application();
	if (app == nullptr) {
		throw std::invalid_argument(
			"AndroidNativePlatform requires an android_app");
	}

	this->getLogger().info()
		<< "Initializing AndroidNativePlatform with application "
		<< static_cast<const void *>(app);

	app->userData	  = this;
	app->onAppCmd	  = &AndroidNativePlatform::onAppCommand;
	app->onInputEvent = &AndroidNativePlatform::onInputEvent;

	_appState.NativeWindow = app->window;
	_appState._inputQueue  = app->inputQueue;
	this->setNativeWindow(app->window);
}

evan::AndroidNativePlatform::~AndroidNativePlatform()
{
	struct android_app *app = application();
	if (app == nullptr || app->userData != this) {
		return;
	}

	this->getLogger().info()
		<< "Destroying AndroidNativePlatform and detaching from the "
		   "application";

	app->userData = nullptr;
	if (app->onAppCmd == &AndroidNativePlatform::onAppCommand) {
		app->onAppCmd = nullptr;
	}
	if (app->onInputEvent == &AndroidNativePlatform::onInputEvent) {
		app->onInputEvent = nullptr;
	}
}

////////////////////
// Public Methods //
////////////////////

bool evan::AndroidNativePlatform::shouldClose() const
{
	if (AndroidSurfacePlatform::shouldClose()) {
		return true;
	}

	const struct android_app *app = application();
	return app != nullptr && app->destroyRequested != 0;
}

std::vector<std::shared_ptr<utility::event::Event>>
	evan::AndroidNativePlatform::pollEvents(ADeviceBackend &deviceBackend)
{
	(void)deviceBackend;
	_lastError = Error::Ok;

	struct android_app *app = application();
	if (app == nullptr) {
		_lastError = Error::NotReady;
		return {};
	}

	for (;;) {
		// Blocking while the activity is not resumed, or has no window left to
		// present to, parks the engine loop instead of spinning on an empty
		// looper and keeps it from presenting to a destroyed surface. The
		// timeout is recomputed every round because processing a command
		// changes the state it depends on.
		const bool canRender =
			_appState._resumed && _appState.NativeWindow != nullptr;
		const int timeout = (!canRender && app->destroyRequested == 0) ? -1 : 0;

		int events					= 0;
		android_poll_source *source = nullptr;
		const int result = ALooper_pollOnce(timeout, nullptr, &events,
											reinterpret_cast<void **>(&source));

		if (result == ALOOPER_POLL_ERROR) {
			this->getLogger().error() << "Android looper polling failed";
			_lastError = Error::RuntimeError;
			break;
		}
		if (result < 0) {
			// Timeout, wake-up or callback without data: nothing left to do.
			break;
		}
		if (source != nullptr) {
			source->process(app, source);
		}
	}

	// The glue drains the input queue through the input poll source, which
	// calls onInputEvent() and appends the translated events in arrival order.
	std::vector<std::shared_ptr<utility::event::Event>> events;
	events.swap(_pendingEvents);
	return events;
}

///////////////////////
// Protected Methods //
///////////////////////

std::filesystem::path evan::AndroidNativePlatform::getCacheRoot() const
{
	const struct android_app *app = application();
	if (app == nullptr || app->activity == nullptr
		|| app->activity->internalDataPath == nullptr) {
		return {};
	}
	return std::filesystem::path(app->activity->internalDataPath);
}

void evan::AndroidNativePlatform::handleAppCommand(std::int32_t command)
{
	struct android_app *app = application();
	if (app == nullptr) {
		return;
	}

	switch (command) {
		case APP_CMD_INIT_WINDOW:
			if (app->window == nullptr) {
				this->getLogger().warning()
					<< "APP_CMD_INIT_WINDOW without a native window";
				break;
			}
			this->getLogger().info()
				<< "APP_CMD_INIT_WINDOW: adopting the native window";
			_appState.NativeWindow = app->window;
			this->setNativeWindow(app->window);
			break;
		case APP_CMD_TERM_WINDOW:
			this->getLogger().info()
				<< "APP_CMD_TERM_WINDOW: releasing the native window";
			_appState.NativeWindow = nullptr;
			this->setNativeWindow(nullptr);
			cancelActivePointers(monotonicMilliseconds());
			break;
		case APP_CMD_WINDOW_RESIZED:
		case APP_CMD_CONTENT_RECT_CHANGED: {
			// The extent is read from the window on demand, so the swapchain
			// notices the change on its own; the command is only traced.
			const VkExtent2D extent = this->getFramebufferExtent();
			this->getLogger().info()
				<< "Android window changed, framebuffer is now " << extent.width
				<< "x" << extent.height;
			break;
		}
		case APP_CMD_GAINED_FOCUS:
			_appState._focused = true;
			break;
		case APP_CMD_LOST_FOCUS:
			_appState._focused = false;
			cancelActivePointers(monotonicMilliseconds());
			break;
		case APP_CMD_RESUME:
			_appState._resumed = true;
			_appState._paused  = false;
			break;
		case APP_CMD_PAUSE:
			_appState._resumed = false;
			_appState._paused  = true;
			cancelActivePointers(monotonicMilliseconds());
			break;
		case APP_CMD_INPUT_CHANGED:
			_appState._inputQueue = app->inputQueue;
			cancelActivePointers(monotonicMilliseconds());
			break;
		case APP_CMD_DESTROY:
			this->getLogger().info() << "APP_CMD_DESTROY: application exiting";
			_appState._resumed = false;
			_appState._paused  = true;
			cancelActivePointers(monotonicMilliseconds());
			break;
		default:
			this->getLogger().debug()
				<< "Unhandled Android application command: " << command;
			break;
	}
}

/////////////////////
// Private Methods //
/////////////////////

void evan::AndroidNativePlatform::onAppCommand(struct android_app *app,
											   std::int32_t command)
{
	if (app == nullptr || app->userData == nullptr) {
		return;
	}

	static_cast<AndroidNativePlatform *>(app->userData)
		->handleAppCommand(command);
}

std::int32_t evan::AndroidNativePlatform::onInputEvent(struct android_app *app,
													   AInputEvent *event)
{
	if (app == nullptr || app->userData == nullptr) {
		return 0;
	}

	return static_cast<AndroidNativePlatform *>(app->userData)
			   ->handleInputEvent(event)
		? 1
		: 0;
}

bool evan::AndroidNativePlatform::handleInputEvent(const AInputEvent *event)
{
	if (event == nullptr) {
		return false;
	}

	switch (AInputEvent_getType(event)) {
		case AINPUT_EVENT_TYPE_MOTION:
			return handleMotionEvent(event);
		case AINPUT_EVENT_TYPE_KEY:
			return handleKeyEvent(event);
		default:
			return false;
	}
}

bool evan::AndroidNativePlatform::handleMotionEvent(const AInputEvent *event)
{
	using Phase = utility::event::PointerEvent::Phase;

	const int32_t action		   = AMotionEvent_getAction(event);
	const int32_t actionMasked	   = action & AMOTION_EVENT_ACTION_MASK;
	const std::size_t pointerCount = AMotionEvent_getPointerCount(event);
	const std::uint64_t timestamp =
		nanosecondsToMilliseconds(AMotionEvent_getEventTime(event));

	switch (actionMasked) {
		case AMOTION_EVENT_ACTION_DOWN:
		case AMOTION_EVENT_ACTION_POINTER_DOWN: {
			const std::size_t index =
				actionMasked == AMOTION_EVENT_ACTION_POINTER_DOWN
				? actionPointerIndex(action)
				: 0;
			if (index >= pointerCount) {
				return false;
			}
			appendPointerEvent(event, index, Phase::Down, timestamp);
			return true;
		}
		case AMOTION_EVENT_ACTION_MOVE:
			for (std::size_t i = 0; i < pointerCount; ++i) {
				appendPointerEvent(event, i, Phase::Move, timestamp);
			}
			return pointerCount > 0;
		case AMOTION_EVENT_ACTION_UP:
		case AMOTION_EVENT_ACTION_POINTER_UP: {
			const std::size_t index =
				actionMasked == AMOTION_EVENT_ACTION_POINTER_UP
				? actionPointerIndex(action)
				: 0;
			if (index >= pointerCount) {
				return false;
			}
			appendPointerEvent(event, index, Phase::Up, timestamp);
			return true;
		}
		case AMOTION_EVENT_ACTION_CANCEL:
			cancelActivePointers(timestamp);
			return true;
		case AMOTION_EVENT_ACTION_HOVER_MOVE:
		case AMOTION_EVENT_ACTION_HOVER_ENTER:
		case AMOTION_EVENT_ACTION_HOVER_EXIT:
		case AMOTION_EVENT_ACTION_OUTSIDE:
		case AMOTION_EVENT_ACTION_SCROLL:
		case AMOTION_EVENT_ACTION_BUTTON_PRESS:
		case AMOTION_EVENT_ACTION_BUTTON_RELEASE:
		default:
			// There is no hover on a phone: ignore hover and non-contact
			// actions instead of synthesizing mouse events.
			return false;
	}
}

bool evan::AndroidNativePlatform::handleKeyEvent(const AInputEvent *event)
{
	const auto keyCode = convertKeyCode(AKeyEvent_getKeyCode(event));
	if (keyCode == utility::event::KeyboardEvent::KeyCode::Unknown) {
		return false;
	}

	const int32_t action = AKeyEvent_getAction(event);
	if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP
		&& action != AKEY_EVENT_ACTION_MULTIPLE) {
		return false;
	}

	auto keyboardEvent = std::make_shared<utility::event::KeyboardEvent>();
	keyboardEvent->setKeycode(keyCode)
		.setModifiers(convertMetaState(AKeyEvent_getMetaState(event)))
		.setIsDownEvent(action != AKEY_EVENT_ACTION_UP)
		.setIsRepeatEvent(action == AKEY_EVENT_ACTION_MULTIPLE
						  || (action == AKEY_EVENT_ACTION_DOWN
							  && AKeyEvent_getRepeatCount(event) > 0));
	_pendingEvents.push_back(std::move(keyboardEvent));
	return true;
}

void evan::AndroidNativePlatform::appendPointerEvent(
	const AInputEvent *event, std::size_t index,
	utility::event::PointerEvent::Phase phase, std::uint64_t timestamp)
{
	using PointerEvent = utility::event::PointerEvent;

	const auto pointerId = static_cast<PointerEvent::PointerId>(
		AMotionEvent_getPointerId(event, index));
	const auto kind = convertToolType(AMotionEvent_getToolType(event, index));

	// AMotionEvent_getX/Y are already surface pixels with the origin at the
	// top-left, the coordinate space PointerEvent uses; copy them verbatim.
	const PointerEvent::SurfacePosition position {
		AMotionEvent_getX(event, index), AMotionEvent_getY(event, index)
	};
	const float pressure =
		normalizePressure(AMotionEvent_getPressure(event, index));

	auto pointerEvent = std::make_shared<PointerEvent>();
	pointerEvent->setPointerId(pointerId)
		.setPhase(phase)
		.setKind(kind)
		.setPosition(position)
		.setPressure(pressure)
		.setTimestamp(timestamp);
	_pendingEvents.push_back(std::move(pointerEvent));

	switch (phase) {
		case PointerEvent::Phase::Down:
		case PointerEvent::Phase::Move:
			_activePointers[pointerId] = ActivePointer { kind, position };
			break;
		case PointerEvent::Phase::Up:
		case PointerEvent::Phase::Cancel:
			_activePointers.erase(pointerId);
			break;
		default:
			break;
	}
}

void evan::AndroidNativePlatform::cancelActivePointers(std::uint64_t timestamp)
{
	for (const auto &[pointerId, pointer]: _activePointers) {
		auto cancelEvent = std::make_shared<utility::event::PointerEvent>();
		cancelEvent->setPointerId(pointerId)
			.setPhase(utility::event::PointerEvent::Phase::Cancel)
			.setKind(pointer.kind)
			.setPosition(pointer.position)
			.setPressure(0.0f)
			.setTimestamp(timestamp);
		_pendingEvents.push_back(std::move(cancelEvent));
	}
	_activePointers.clear();
}

struct android_app *evan::AndroidNativePlatform::application() const
{
	return static_cast<struct android_app *>(_platformData.androidApp);
}

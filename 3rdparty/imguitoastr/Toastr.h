//	Toastr - A notification system for Dear ImGui.
//	Copyright (c) 2026 Johan A. Goossens. All rights reserved.
//
//	This work is licensed under the terms of the MIT license.
//	For a copy, see <https://opensource.org/licenses/MIT>.


#pragma once


//
//	Include files
//

#include <array>
#include <functional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "imgui.h"


//
//	Toastr
//
//	This class provides a "toast-like" notification system. Users only have to
//	call Success, Warning, Error or Info to add a notification to the stack.
//
//	The user also must call the Render method every frame with the anchor point
//	in viewport space and the desired direction of the stack. Render will update
//	the lifecycle of each notification and will render the stack accordingly.
//

class Toastr {
public:
	// singleton implementation
	static inline Toastr& Instance() {
		static Toastr singleton;
		return singleton;
	}

	// constructor
	Toastr();

	// add a notifications (by type) and return an ID
	inline size_t Success(const std::string_view& message, float displayTime=4.0f) {
		const auto& notification = notifications.emplace_back(ctx, NotificationType::success, message, displayTime);
		return notification.id;
	}

	inline size_t Warning(const std::string_view& message, float displayTime=4.0f) {
		const auto& notification = notifications.emplace_back(ctx, NotificationType::warning, message, displayTime);
		return notification.id;
	}

	inline size_t Error(const std::string_view& message, float displayTime=4.0f) {
		const auto& notification = notifications.emplace_back(ctx, NotificationType::error, message, displayTime);
		return notification.id;
	}

	inline size_t Info(const std::string_view& message, float displayTime=4.0f) {
		const auto& notification = notifications.emplace_back(ctx, NotificationType::info, message, displayTime);
		return notification.id;
	}

	// anchor types
	enum class AnchorType : char {
		topLeft,
		topRight,
		bottomLeft,
		bottomRight
	};

	// render notifications as a stack
	void Render(ImVec2 anchorPos, AnchorType anchorType);

	// access options
	inline void SetWindowRounding(float rounding) { ctx.windowRounding = rounding; }
	inline float GetWindowRounding() const { return ctx.windowRounding; }
	inline void SetWindowBorder(bool border) { ctx.windowBorder = border; }
	inline bool HasWindowBorder() const { return ctx.windowBorder; }
	inline void SetIconVisible(bool visible) { ctx.iconVisible = visible; }
	inline bool IsIconVisible() const { return ctx.iconVisible; }
	inline void SetProgressVisible(bool visible) { ctx.progressVisible = visible; }
	inline bool IsProgressVisible() const { return ctx.progressVisible; }
	inline void SetTextWidth(size_t glyphs) { ctx.textWidth = glyphs; }
	inline size_t GetTextWidth() const { return ctx.textWidth; }
	inline void SetFadeInDuration(float duration) { ctx.fadeInDuration = duration; }
	inline float GetFadeInDuration() const { return ctx.fadeInDuration; }
	inline void SetFadeOuDuration(float duration) { ctx.fadeOutDuration = duration; }
	inline float GetFadeOutDuration() const { return ctx.fadeOutDuration; }
	inline void SetGhostDuration(float duration) { ctx.ghostDuration = duration; }
	inline float GetGhostDuration() const { return ctx.ghostDuration; }

	// delete specified notification (does nothing if specified ID is already gone or never existed)
	void Delete(size_t id);

	// delete all notifications
	inline void DeleteAll() { notifications.clear(); }

	// palette support
	enum class Color : char {
		successBackground,
		warningBackground,
		errorBackground,
		infoBackground,
		messageColor,
		successIcon,
		warningIcon,
		errorIcon,
		infoIcon,
		iconColor,
		count
	};

	struct Palette : public std::array<ImU32, static_cast<size_t>(Color::count)> {
		inline ImU32 get(Color color) const { return at(static_cast<size_t>(color)); }
		inline void set(Color color, ImU32 code) { at(static_cast<size_t>(color)) = code; }
	};

	inline void SetPalette(const Palette& newPalette) { ctx.palette = newPalette; }
	inline const Palette& GetPalette() const { return ctx.palette; }

	static const Palette& GetDarkPalette();
	static const Palette& GetSaturatedPalette();
	static const Palette& GetPastelPalette();

	// render a sample at the current position (only used in example application)
	inline void RenderSuccessSample() { renderSample(NotificationType::success); }
	inline void RenderWarningSample() { renderSample(NotificationType::warning); }
	inline void RenderErrorSample() { renderSample(NotificationType::error); }
	inline void RenderInfoSample() { renderSample(NotificationType::info); }

	// notification types
	enum class NotificationType : char {
		success,
		warning,
		error,
		info
	};

	// custom icon support
	struct CustomIcon {
		ImDrawList* drawList;
		ImVec2 center;
		float size;
		NotificationType type;
		const Palette* palette;
		float alpha;
	};

	// set custom icon rendering callback
	inline void SetCustomIconRenderer(std::function<void(CustomIcon& data)> callback) { ctx.iconRenderer = std::move(callback); }
	inline void ClearCustomIconRenderer() { ctx.iconRenderer = nullptr; }
	inline bool HasCustomIconRenderer() { return ctx.iconRenderer != nullptr; }

private:
	// context = configuration + per frame settings
	struct Context {
		// configuration
		float windowRounding = 6.0f;
		bool windowBorder = false;
		bool iconVisible = true;
		bool progressVisible = false;
		size_t textWidth = 0;
		Palette palette;

		float fadeInDuration = 0.4f;
		float fadeOutDuration = 0.4f;
		float ghostDuration = 0.3f;

		std::function<void(CustomIcon& data)> iconRenderer;

		// per frame settings
		float now = 0.0f;
		ImVec2 anchorPos;
		AnchorType anchorType;
		float stackDirection;

		ImFont* font;
		ImVec2 glyphSize;
		float highDpiScale;
		ImVec2 itemSpacing;
		ImVec2 framePadding;
		ImVec2 windowPadding;
		float iconSize;
	} ctx;

	// render a sample notification
	void renderSample(NotificationType type);

	// a single notification
	class Notification {
	public:
		// constructor
		Notification(Context& ctx, NotificationType type, const std::string_view& message, float displayTime);

		// update the notification state
		void update(const Context& ctx);

		// render a notification
		void render(const Context& ctx, float& offset);

	private:
		friend class Toastr;

		// render functions
		void renderIcon(const Context& ctx);
		void renderLeftBar(const Context& ctx);
		void renderMessage(const Context& ctx, float width);
		void renderButton(const Context& ctx, ImVec2 right);
		void renderProgressBar(const Context& ctx);

		//	support functions
		void cancel(const Context& ctx);
		ImVec2 getTextSize(const Context& ctx);
		ImVec2 getWindowPivot(const Context& ctx);
		ImU32 getBackgroundColor(const Context& ctx);
		ImU32 getIconBackgroundColor(const Context& ctx);

		// properties
		size_t id;

		enum class Phase : char {
			fadeIn,
			display,
			fadeOut,
			ghost,
			expired
		};

		NotificationType type;
		std::string name;
		Phase phase;
		std::string message;
		float alpha;
		float height;
		float ghostHeight;

		float fadeInStart;
		float displayStart;
		float fadeOutStart;
		float ghostStart;
		float expiredStart;
	};

	// list of active notifications
	std::vector<Notification> notifications;
};

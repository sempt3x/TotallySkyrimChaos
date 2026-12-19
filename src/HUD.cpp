#include "HUD.h"

#include "Config.h"
#include "Lang.h"

#include <imgui.h>

namespace Chaos
{
	namespace
	{
		constexpr float kAppearTime = 0.35f;
		constexpr float kFadeOutTime = 0.5f;
		constexpr float kFlashTime = 0.9f;

		struct Color
		{
			float r, g, b;
		};

		// Skyrim's menus are monochrome: white for what matters, grey for the rest, black gradients behind.
		constexpr Color kWhite{ 255.0f, 255.0f, 255.0f };
		constexpr Color kText{ 238.0f, 236.0f, 230.0f };
		constexpr Color kGrey{ 192.0f, 190.0f, 184.0f };
		constexpr Color kDim{ 112.0f, 110.0f, 106.0f };
		constexpr Color kBlack{ 0.0f, 0.0f, 0.0f };
		constexpr Color kRed{ 214.0f, 92.0f, 76.0f };  // Skyrim's health red, for problems

		Color Accent()
		{
			const auto rgb = Config::Get().accentColor;
			return { static_cast<float>((rgb >> 16) & 0xFF), static_cast<float>((rgb >> 8) & 0xFF), static_cast<float>(rgb & 0xFF) };
		}

		Color Scale(Color a_color, float a_factor)
		{
			return { a_color.r * a_factor, a_color.g * a_factor, a_color.b * a_factor };
		}

		Color Mix(Color a_from, Color a_to, float a_t)
		{
			return { a_from.r + (a_to.r - a_from.r) * a_t, a_from.g + (a_to.g - a_from.g) * a_t, a_from.b + (a_to.b - a_from.b) * a_t };
		}

		ImU32 Col(Color a_color, float a_alpha)
		{
			const auto c = [](float v) { return static_cast<int>(std::clamp(v, 0.0f, 255.0f)); };
			return IM_COL32(c(a_color.r), c(a_color.g), c(a_color.b), c(a_alpha * 255.0f));
		}

		float Clamp01(float a_value) { return std::clamp(a_value, 0.0f, 1.0f); }

		float EaseOutCubic(float a_t)
		{
			const float t = 1.0f - Clamp01(a_t);
			return 1.0f - t * t * t;
		}

		// Upper-case for UTF-8 text incl. German umlauts (Latin-1 range), ß -> SS.
		std::string ToUpper(std::string_view a_text)
		{
			std::string result;
			result.reserve(a_text.size() + 4);
			for (std::size_t i = 0; i < a_text.size(); ++i) {
				const auto c = static_cast<unsigned char>(a_text[i]);
				if (c < 0x80) {
					result.push_back(static_cast<char>(std::toupper(c)));
				} else if (c == 0xC3 && i + 1 < a_text.size()) {
					const auto next = static_cast<unsigned char>(a_text[i + 1]);
					if (next == 0x9F) {  // ß
						result += "SS";
					} else if (next >= 0xA0 && next <= 0xBE && next != 0xB7) {  // à..þ (without ÷)
						result.push_back(static_cast<char>(c));
						result.push_back(static_cast<char>(next - 0x20));
					} else {
						result.push_back(static_cast<char>(c));
						result.push_back(static_cast<char>(next));
					}
					++i;
				} else {
					result.push_back(static_cast<char>(c));
				}
			}
			return result;
		}

		std::size_t Utf8Length(unsigned char a_lead)
		{
			if (a_lead < 0x80) {
				return 1;
			}
			if ((a_lead >> 5) == 0x6) {
				return 2;
			}
			if ((a_lead >> 4) == 0xE) {
				return 3;
			}
			if ((a_lead >> 3) == 0x1E) {
				return 4;
			}
			return 1;
		}

		template <class F>
		void ForEachGlyph(std::string_view a_text, F&& a_fn)
		{
			for (std::size_t i = 0; i < a_text.size();) {
				const auto length = std::min(Utf8Length(static_cast<unsigned char>(a_text[i])), a_text.size() - i);
				a_fn(a_text.data() + i, a_text.data() + i + length);
				i += length;
			}
		}

		float SpacedTextWidth(ImFont* a_font, float a_size, std::string_view a_text, float a_spacing)
		{
			float width = 0.0f;
			ForEachGlyph(a_text, [&](const char* a_begin, const char* a_end) {
				width += a_font->CalcTextSizeA(a_size, FLT_MAX, 0.0f, a_begin, a_end).x + a_spacing;
			});
			return a_text.empty() ? 0.0f : width - a_spacing;
		}

		// Letter-spaced text with a soft dark halo and a drop shadow, like the texts of Skyrim's HUD:
		// readable on snow and in dungeons without a hard outline.
		void DrawSpacedText(ImDrawList* a_drawList, ImFont* a_font, float a_size, ImVec2 a_pos, ImU32 a_color,
			float a_alpha, std::string_view a_text, float a_spacing, float a_halo)
		{
			const ImU32 shadow = Col(kBlack, 0.60f * a_alpha);
			const ImU32 halo = Col(kBlack, 0.32f * a_alpha);
			static constexpr std::array<ImVec2, 8> kDirs{ ImVec2{ -1, 0 }, ImVec2{ 1, 0 }, ImVec2{ 0, -1 }, ImVec2{ 0, 1 },
				ImVec2{ -0.7f, -0.7f }, ImVec2{ 0.7f, -0.7f }, ImVec2{ -0.7f, 0.7f }, ImVec2{ 0.7f, 0.7f } };

			float x = a_pos.x;
			ForEachGlyph(a_text, [&](const char* a_begin, const char* a_end) {
				const float advance = a_font->CalcTextSizeA(a_size, FLT_MAX, 0.0f, a_begin, a_end).x;
				a_drawList->AddText(a_font, a_size, { x + a_halo * 0.6f, a_pos.y + a_halo * 1.5f }, shadow, a_begin, a_end);
				for (const auto& dir : kDirs) {
					a_drawList->AddText(a_font, a_size, { x + dir.x * a_halo, a_pos.y + dir.y * a_halo }, halo, a_begin, a_end);
				}
				a_drawList->AddText(a_font, a_size, { x, a_pos.y }, a_color, a_begin, a_end);
				x += advance + a_spacing;
			});
		}

		void Diamond(ImDrawList* a_drawList, ImVec2 a_center, float a_radius, ImU32 a_color)
		{
			a_drawList->AddQuadFilled(
				{ a_center.x, a_center.y - a_radius },
				{ a_center.x + a_radius, a_center.y },
				{ a_center.x, a_center.y + a_radius },
				{ a_center.x - a_radius, a_center.y },
				a_color);
		}

		// Horizontal gradient of one color: a_alphaA at a_xa, a_alphaB at a_xb (either order).
		void HGradient(ImDrawList* a_drawList, float a_xa, float a_xb, float a_y0, float a_y1, Color a_color, float a_alphaA, float a_alphaB)
		{
			if (a_xa > a_xb) {
				std::swap(a_xa, a_xb);
				std::swap(a_alphaA, a_alphaB);
			}
			const ImU32 a = Col(a_color, a_alphaA);
			const ImU32 b = Col(a_color, a_alphaB);
			a_drawList->AddRectFilledMultiColor({ a_xa, a_y0 }, { a_xb, a_y1 }, a, b, b, a);
		}

		// Skyrim's separator: a thin line that fades out at both ends.
		void FadeLine(ImDrawList* a_drawList, float a_x0, float a_x1, float a_y, float a_thickness, Color a_color, float a_alpha)
		{
			const float mid = (a_x0 + a_x1) * 0.5f;
			const float half = a_thickness * 0.5f;
			HGradient(a_drawList, a_x0, mid, a_y - half, a_y + half, a_color, 0.0f, a_alpha);
			HGradient(a_drawList, mid, a_x1, a_y - half, a_y + half, a_color, a_alpha, 0.0f);
		}

		// A line that is solid at a_xSolid and fades out toward a_xClear.
		void FadeLineFrom(ImDrawList* a_drawList, float a_xSolid, float a_xClear, float a_y, float a_thickness, Color a_color, float a_alpha)
		{
			HGradient(a_drawList, a_xSolid, a_xClear, a_y - a_thickness * 0.5f, a_y + a_thickness * 0.5f, a_color, a_alpha, 0.0f);
		}

		// Black panel without hard edges, like the backdrop of Skyrim's item lists:
		// a_alphaLeft at the left edge, a_alphaRight at the right, fading out over a_fade at the top and bottom.
		void SoftPanel(ImDrawList* a_drawList, float a_x0, float a_x1, float a_y0, float a_y1, float a_alphaLeft, float a_alphaRight, float a_fade)
		{
			const float fade = std::min(a_fade, (a_y1 - a_y0) * 0.5f);
			a_drawList->AddRectFilledMultiColor({ a_x0, a_y0 + fade }, { a_x1, a_y1 - fade },
				Col(kBlack, a_alphaLeft), Col(kBlack, a_alphaRight), Col(kBlack, a_alphaRight), Col(kBlack, a_alphaLeft));

			// The top and bottom fades change in both directions. A rectangle is two triangles, so one
			// gradient over the whole width would show a diagonal seam: draw them in narrow columns instead.
			constexpr int kColumns = 16;
			const ImU32   clear = Col(kBlack, 0.0f);
			for (int i = 0; i < kColumns; ++i) {
				const float t0 = static_cast<float>(i) / kColumns;
				const float t1 = static_cast<float>(i + 1) / kColumns;
				const float x0 = a_x0 + (a_x1 - a_x0) * t0;
				const float x1 = a_x0 + (a_x1 - a_x0) * t1;
				const ImU32 c0 = Col(kBlack, a_alphaLeft + (a_alphaRight - a_alphaLeft) * t0);
				const ImU32 c1 = Col(kBlack, a_alphaLeft + (a_alphaRight - a_alphaLeft) * t1);
				a_drawList->AddRectFilledMultiColor({ x0, a_y0 }, { x1, a_y0 + fade }, clear, clear, c1, c0);
				a_drawList->AddRectFilledMultiColor({ x0, a_y1 - fade }, { x1, a_y1 }, c0, c1, clear, clear);
			}
		}

		// The outline of a Skyrim meter: flat top and bottom, pointed ends.
		void MeterShape(std::array<ImVec2, 6>& a_points, float a_left, float a_right, float a_cy, float a_height)
		{
			const float half = a_height * 0.5f;
			const float tip = std::min(a_height * 0.9f, (a_right - a_left) * 0.25f);
			a_points = { ImVec2{ a_left, a_cy }, ImVec2{ a_left + tip, a_cy - half }, ImVec2{ a_right - tip, a_cy - half },
				ImVec2{ a_right, a_cy }, ImVec2{ a_right - tip, a_cy + half }, ImVec2{ a_left + tip, a_cy + half } };
		}

		// Skyrim's meter (health, magicka, stamina): dark inside, thin light frame with small spikes at both tips,
		// and a fill with a lighter upper half. Only [a_fillLeft, a_fillRight] is filled.
		void DrawMeter(ImDrawList* a_drawList, float a_left, float a_right, float a_cy, float a_height,
			float a_fillLeft, float a_fillRight, Color a_fill, float a_alpha, float a_scale, float a_frameAlpha = 0.55f)
		{
			const float line = std::max(1.0f, a_scale);
			std::array<ImVec2, 6> shape;
			MeterShape(shape, a_left, a_right, a_cy, a_height);
			a_drawList->AddConvexPolyFilled(shape.data(), static_cast<int>(shape.size()), Col(kBlack, 0.55f * a_alpha));

			if (a_fillRight - a_fillLeft > 0.5f) {
				const float inset = std::max(1.5f, 1.6f * a_scale);
				std::array<ImVec2, 6> inner;
				MeterShape(inner, a_left + inset, a_right - inset, a_cy, a_height - 2.0f * inset);
				const float innerHalf = (a_height - 2.0f * inset) * 0.5f;

				a_drawList->PushClipRect({ a_fillLeft, a_cy - a_height }, { a_fillRight, a_cy + a_height }, true);
				a_drawList->AddConvexPolyFilled(inner.data(), static_cast<int>(inner.size()), Col(Scale(a_fill, 0.70f), 0.95f * a_alpha));
				a_drawList->PushClipRect({ a_fillLeft, a_cy - a_height }, { a_fillRight, a_cy - innerHalf * 0.1f }, true);
				a_drawList->AddConvexPolyFilled(inner.data(), static_cast<int>(inner.size()), Col(Mix(a_fill, kWhite, 0.2f), 0.9f * a_alpha));
				a_drawList->PopClipRect();
				a_drawList->AddLine({ a_left, a_cy - innerHalf * 0.45f }, { a_right, a_cy - innerHalf * 0.45f }, Col(kWhite, 0.40f * a_alpha), line);
				a_drawList->PopClipRect();
			}

			const ImU32 frame = Col(kText, a_frameAlpha * a_alpha);
			a_drawList->AddPolyline(shape.data(), static_cast<int>(shape.size()), frame, ImDrawFlags_Closed, line);
			const float spike = std::max(4.0f, a_height * 1.1f);
			const ImU32 spikeColor = Col(kText, a_frameAlpha * 0.8f * a_alpha);
			a_drawList->AddLine({ a_left - spike, a_cy }, { a_left, a_cy }, spikeColor, line);
			a_drawList->AddLine({ a_right, a_cy }, { a_right + spike, a_cy }, spikeColor, line);
		}

		// A key like in Skyrim's button hints: dark rounded square, thin frame, the label inside.
		void KeyIcon(ImDrawList* a_drawList, ImFont* a_font, ImVec2 a_center, float a_size, std::string_view a_label,
			Color a_frame, float a_alpha, float a_scale)
		{
			const float  half = a_size * 0.5f;
			const float  rounding = 3.0f * a_scale;
			const ImVec2 min{ a_center.x - half, a_center.y - half };
			const ImVec2 max{ a_center.x + half, a_center.y + half };
			a_drawList->AddRectFilled(min, max, Col(kBlack, 0.70f * a_alpha), rounding);
			a_drawList->AddRect(min, max, Col(a_frame, 0.90f * a_alpha), rounding, 0, std::max(1.0f, 1.2f * a_scale));

			const float labelSize = a_size * 0.70f;
			const auto  extent = a_font->CalcTextSizeA(labelSize, FLT_MAX, 0.0f, a_label.data(), a_label.data() + a_label.size());
			a_drawList->AddText(a_font, labelSize, { a_center.x - extent.x * 0.5f, a_center.y - extent.y * 0.5f },
				Col(a_frame, a_alpha), a_label.data(), a_label.data() + a_label.size());
		}

		std::string PathToUtf8(const std::filesystem::path& a_path)
		{
			const auto text = a_path.u8string();
			return { reinterpret_cast<const char*>(text.data()), text.size() };
		}
	}

	void HUD::LoadFonts()
	{
		auto&      io = ImGui::GetIO();
		const auto plugins = std::filesystem::current_path() / "Data" / "SKSE" / "Plugins";

		const auto load = [&](const std::filesystem::path& a_path) -> ImFont* {
			std::error_code ec;
			if (a_path.empty() || !std::filesystem::exists(a_path, ec)) {
				return nullptr;
			}
			return io.Fonts->AddFontFromFileTTF(PathToUtf8(a_path).c_str(), 32.0f);
		};

		// sFontFile: the player's own font for everything (a relative path starts at Data/SKSE/Plugins)
		if (const auto& custom = Config::Get().fontFile; !custom.empty()) {
			auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(custom.c_str()));
			if (path.is_relative()) {
				path = plugins / path;
			}
			if ((_font = load(path))) {
				_fontHeader = _font;
				logger::info("HUD font: {}", PathToUtf8(path));
			} else {
				logger::warn("Font '{}' not found, using the mod's own font", custom);
			}
		}

		// the mod's own font: Barlow Condensed (SIL Open Font License), close to Skyrim's Futura Condensed
		if (!_font) {
			const auto fonts = plugins / "TotallySkyrimChaos" / "Fonts";
			_font = load(fonts / "BarlowCondensed-Regular.ttf");
			_fontHeader = load(fonts / "BarlowCondensed-Medium.ttf");
			if (_font) {
				logger::info("HUD font: Barlow Condensed ({})", PathToUtf8(fonts));
			}
		}
		if (!_font) {
			logger::warn("The mod's font is missing (SKSE/Plugins/TotallySkyrimChaos/Fonts), using Bahnschrift");
			_font = load("C:\\Windows\\Fonts\\bahnschrift.ttf");
		}
		if (!_font) {
			logger::warn("No font found, using ImGui's default font");
			_font = io.Fonts->AddFontDefault();
		}
		if (!_fontHeader) {
			_fontHeader = _font;
		}
	}

	void HUD::Hide()
	{
		// Effects may expire while OBS is showing the HUD. Don't replay them on the next switch.
		_visuals.clear();
		_voteRound = 0;
		_lastTrigger = 0;
		_flash = 0.0f;
	}

	void HUD::Draw(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_height, float a_delta)
	{
		_time += a_delta;
		if (!_font || !a_snapshot.InGame()) {
			Hide();
			return;
		}

		const auto& config = Config::Get();
		const float scale = (a_height / 1080.0f) * config.uiScale;

		if (a_snapshot.triggerCount != _lastTrigger) {
			if (_lastTrigger != 0) {
				_flash = 1.0f;
			}
			_lastTrigger = a_snapshot.triggerCount;
		}
		_flash = std::max(0.0f, _flash - a_delta / kFlashTime);

		if (config.showTimerBar) {
			DrawTimerBar(a_drawList, a_snapshot, a_width, scale);
		}
		if (!a_snapshot.chaosEnabled) {
			DrawPausedBanner(a_drawList, a_width, scale);
		}
		if (config.showEffectList) {
			DrawEntries(a_drawList, a_snapshot, a_width, scale, a_delta);
		}
		if (a_snapshot.vote.shown) {
			DrawVotePanel(a_drawList, a_snapshot, scale, a_delta);
		} else {
			_voteRound = 0;
		}
	}

	void HUD::DrawTimerBar(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_scale)
	{
		const float s = a_scale;
		const float height = std::max(7.0f, 10.0f * s);
		const float cy = 8.0f * s + height * 0.5f;
		const float left = 30.0f * s;
		const float right = a_width - 30.0f * s;
		const float dim = a_snapshot.gamePaused ? 0.75f : 1.0f;
		const Color fill = a_snapshot.chaosEnabled ? Accent() : kDim;

		// dark band along the top edge, so the meter reads in front of a bright sky
		a_drawList->AddRectFilledMultiColor({ 0.0f, 0.0f }, { a_width, cy + height * 2.2f },
			Col(kBlack, 0.50f * dim), Col(kBlack, 0.50f * dim), Col(kBlack, 0.0f), Col(kBlack, 0.0f));

		const float fillRight = left + (right - left) * a_snapshot.progress;
		DrawMeter(a_drawList, left, right, cy, height, left, fillRight, fill, dim, s);

		// leading edge: a bright notch
		if (a_snapshot.progress > 0.002f) {
			const float pulse = 0.7f + 0.3f * std::sin(_time * 4.0f);
			a_drawList->AddLine({ fillRight, cy - height * 0.5f + s }, { fillRight, cy + height * 0.5f - s },
				Col(kWhite, 0.9f * pulse * dim), std::max(1.5f, 2.0f * s));
		}

		// a new effect: the frame lights up and a soft glow falls from the meter
		if (_flash > 0.0f) {
			std::array<ImVec2, 6> shape;
			MeterShape(shape, left, right, cy, height);
			a_drawList->AddPolyline(shape.data(), static_cast<int>(shape.size()), Col(kWhite, 0.85f * _flash), ImDrawFlags_Closed, std::max(1.5f, 2.0f * s));
			a_drawList->AddRectFilledMultiColor({ 0.0f, cy }, { a_width, cy + 70.0f * s },
				Col(fill, 0.16f * _flash), Col(fill, 0.16f * _flash), Col(fill, 0.0f), Col(fill, 0.0f));
		}
	}

	void HUD::DrawPausedBanner(ImDrawList* a_drawList, float a_width, float a_scale)
	{
		const float s = a_scale;
		const auto  text = ToUpper(Tr("Chaos pausiert", "Chaos paused"));
		const float size = 25.0f * s;
		const float spacing = 4.0f * s;
		const float textWidth = SpacedTextWidth(_fontHeader, size, text, spacing);
		const float cx = a_width * 0.5f;
		const float x = cx - textWidth * 0.5f;
		const float y = 42.0f * s;
		const float pulse = 0.75f + 0.25f * std::sin(_time * 2.5f);

		// dark band like behind Skyrim's centered messages ("Quest started", "Location discovered")
		const float bandHalf = textWidth * 0.5f + 230.0f * s;
		SoftPanel(a_drawList, cx - bandHalf, cx, y - 16.0f * s, y + size + 44.0f * s, 0.0f, 0.55f, 16.0f * s);
		SoftPanel(a_drawList, cx, cx + bandHalf, y - 16.0f * s, y + size + 44.0f * s, 0.55f, 0.0f, 16.0f * s);

		DrawSpacedText(a_drawList, _fontHeader, size, { x, y }, Col(kWhite, pulse), pulse, text, spacing, 1.2f * s);

		// lines on both sides that fade outward, a small diamond next to the text
		const float lineY = y + size * 0.55f;
		const float gap = 18.0f * s;
		const float lineLength = 150.0f * s;
		const float thickness = std::max(1.0f, 1.2f * s);
		FadeLineFrom(a_drawList, x - gap, x - gap - lineLength, lineY, thickness, kText, 0.75f * pulse);
		FadeLineFrom(a_drawList, x + textWidth + gap, x + textWidth + gap + lineLength, lineY, thickness, kText, 0.75f * pulse);
		Diamond(a_drawList, { x - gap, lineY }, 3.5f * s, Col(kText, 0.9f * pulse));
		Diamond(a_drawList, { x + textWidth + gap, lineY }, 3.5f * s, Col(kText, 0.9f * pulse));

		const auto& hotkey = Config::Get().hotkeyToggle;
		if (hotkey.IsBound()) {
			const auto  hint = ToUpper(TrFormat("[{}] zum Fortsetzen", "[{}] to resume", hotkey.DisplayName(IsEnglish())));
			const float hintSize = 15.0f * s;
			const float hintSpacing = 1.5f * s;
			const float hintWidth = SpacedTextWidth(_font, hintSize, hint, hintSpacing);
			DrawSpacedText(a_drawList, _font, hintSize, { cx - hintWidth * 0.5f, y + size + 10.0f * s },
				Col(kGrey, 0.95f), 0.95f, hint, hintSpacing, 1.0f * s);
		}
	}

	void HUD::DrawVotePanel(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_scale, float a_delta)
	{
		const auto& vote = a_snapshot.vote;
		if (vote.options.empty()) {
			return;
		}
		if (vote.round != _voteRound) {
			_voteRound = vote.round;
			_voteAge = 0.0f;
			_voteShare.fill(0.0f);
		}
		_voteAge += a_delta;

		const Color accent = Accent();
		const float dim = a_snapshot.gamePaused ? 0.8f : 1.0f;
		const float s = a_scale;

		// left side, below the area where Skyrim shows quest and item notifications
		const float panelX = 40.0f * s;
		const float panelY = 215.0f * s;
		const float panelW = 430.0f * s;
		const float headerSize = 20.0f * s;
		const float rowH = 40.0f * s;
		const float rowGap = 4.0f * s;
		const float statusSize = 14.0f * s;
		const bool  showAuth = vote.auth != HUDAuth::kNone && !vote.authText.empty();
		const auto  count = std::min(vote.options.size(), _voteShare.size());

		// footer texts: how to vote (left) and the connection state (right, on the same line if both fit)
		std::string numbers;
		for (std::size_t i = 0; i < count; ++i) {
			const bool last = i + 1 == count;
			numbers += std::format("{}{}", i == 0 ? "" : (last ? std::string(Tr(" oder ", " or ")) : ", "s), vote.options[i].number);
		}
		const auto  hint = ToUpper(TrFormat("Schreibe {} in den Chat", "Type {} in chat", numbers));
		const float hintSize = 16.0f * s;
		const float hintSpacing = 1.5f * s;

		Color       statusColor = kGrey;
		Color       markColor = kGrey;
		float       statusAlpha = 0.9f;
		std::string status;
		switch (vote.link) {
		case HUDLink::kConnected:
			markColor = accent;
			status = std::format("Twitch · #{}", vote.channel);
			break;
		case HUDLink::kRetrying:
			statusColor = kRed;
			markColor = kRed;
			status = TrFormat("Keine Verbindung zu Twitch · neuer Versuch in {} s", "No connection to Twitch · retrying in {} s", vote.retryIn);
			break;
		case HUDLink::kConnecting:
		default:
			statusAlpha = 0.5f + 0.4f * (0.5f + 0.5f * std::sin(_time * 5.0f));
			status = Tr("Verbinde mit Twitch …", "Connecting to Twitch …");
			break;
		}
		status = ToUpper(status);
		const float statusSpacing = 1.4f * s;
		const float statusMarkW = 16.0f * s;  // diamond + gap before the text
		const float statusWidth = statusMarkW + SpacedTextWidth(_font, statusSize, status, statusSpacing);
		const float hintWidth = SpacedTextWidth(_font, hintSize, hint, hintSpacing);
		const bool  footerOneLine = hintWidth + 24.0f * s + statusWidth <= panelW;

		const float lineY = panelY + headerSize + 9.0f * s;
		const float listTop = lineY + 12.0f * s;
		const float footerTop = listTop + static_cast<float>(count) * (rowH + rowGap) + 4.0f * s;
		const float footerBottom = footerOneLine ? footerTop + hintSize : footerTop + 26.0f * s + statusSize;
		const float panelBottom = footerBottom + (showAuth ? 10.0f * s + statusSize : 0.0f);

		const float headerAlpha = EaseOutCubic(_voteAge / 0.3f) * dim;

		// black backdrop like Skyrim's item lists: dark behind the text, fading out to the right after it
		const float backdropTop = panelY - 24.0f * s;
		const float backdropBottom = panelBottom + 18.0f * s;
		const float solidRight = panelX + panelW * 0.75f;
		SoftPanel(a_drawList, 0.0f, solidRight, backdropTop, backdropBottom, 0.74f * headerAlpha, 0.64f * headerAlpha, 24.0f * s);
		SoftPanel(a_drawList, solidRight, panelX + panelW + 150.0f * s, backdropTop, backdropBottom, 0.64f * headerAlpha, 0.0f, 24.0f * s);

		// --- header -----------------------------------------------------------
		const auto header = ToUpper(Tr("Abstimmung", "Vote"));
		DrawSpacedText(a_drawList, _fontHeader, headerSize, { panelX, panelY }, Col(kWhite, headerAlpha), headerAlpha, header, 3.5f * s, 1.0f * s);

		const auto votesText = ToUpper(vote.totalVotes == 1 ? std::string(Tr("1 Stimme", "1 vote")) :
		                                                      TrFormat("{} Stimmen", "{} votes", vote.totalVotes));
		const float votesSize = 15.0f * s;
		const float votesWidth = SpacedTextWidth(_font, votesSize, votesText, 1.5f * s);
		DrawSpacedText(a_drawList, _font, votesSize, { panelX + panelW - votesWidth, panelY + (headerSize - votesSize) * 0.6f },
			Col(kGrey, headerAlpha), headerAlpha, votesText, 1.5f * s, 1.0f * s);

		FadeLineFrom(a_drawList, panelX, panelX + panelW + 40.0f * s, lineY, std::max(1.0f, 1.2f * s), kText, 0.65f * headerAlpha);
		Diamond(a_drawList, { panelX, lineY }, 3.0f * s, Col(kText, 0.9f * headerAlpha));

		// --- options ----------------------------------------------------------
		int maxVotes = 0;
		for (const auto& option : vote.options) {
			maxVotes = std::max(maxVotes, option.votes);
		}

		float y = listTop;
		for (std::size_t i = 0; i < count; ++i) {
			const auto& option = vote.options[i];
			const float appear = EaseOutCubic((_voteAge - 0.08f * static_cast<float>(i)) / 0.35f);
			const float alpha = appear * dim;
			const float x = panelX - (1.0f - appear) * 60.0f * s;

			const float share = vote.totalVotes > 0 ? static_cast<float>(option.votes) / static_cast<float>(vote.totalVotes) : 0.0f;
			_voteShare[i] += (share - _voteShare[i]) * std::min(1.0f, a_delta * 8.0f);
			const bool leader = option.votes > 0 && option.votes == maxVotes;

			// the leading option looks like the selected entry of a Skyrim list
			if (leader) {
				HGradient(a_drawList, x - 14.0f * s, x + panelW + 30.0f * s, y, y + rowH, kWhite, 0.15f * alpha, 0.0f);
				FadeLineFrom(a_drawList, x - 14.0f * s, x + panelW + 30.0f * s, y, std::max(1.0f, s), kWhite, 0.45f * alpha);
				FadeLineFrom(a_drawList, x - 14.0f * s, x + panelW + 30.0f * s, y + rowH, std::max(1.0f, s), kWhite, 0.45f * alpha);
			}

			const Color textColor = leader ? kWhite : kGrey;
			KeyIcon(a_drawList, _fontHeader, { x + 13.0f * s, y + rowH * 0.5f - 1.0f * s }, 26.0f * s, std::to_string(option.number),
				leader ? kWhite : kGrey, alpha, s);

			// percentage on the right
			const auto  percent = std::format("{}%", static_cast<int>(std::lround(share * 100.0f)));
			const float percentSize = 18.0f * s;
			const float percentWidth = SpacedTextWidth(_font, percentSize, percent, 1.0f * s);
			const float percentX = x + panelW - percentWidth;
			DrawSpacedText(a_drawList, _font, percentSize, { percentX, y + 7.0f * s }, Col(textColor, alpha), alpha, percent, 1.0f * s, 1.0f * s);

			// effect name, shrunk to fit between key and percentage
			const auto  name = ToUpper(option.name);
			const float nameX = x + 40.0f * s;
			const float available = percentX - nameX - 12.0f * s;
			float       size = 20.0f * s;
			const float width = SpacedTextWidth(_font, size, name, 1.2f * s);
			if (width > available && width > 0.0f) {
				size = std::max(12.0f * s, size * available / width);
			}
			DrawSpacedText(a_drawList, _font, size, { nameX, y + 6.0f * s + (20.0f * s - size) * 0.5f }, Col(textColor, alpha), alpha, name, 1.2f * s, 1.1f * s);

			// vote share as a thin bar under the name
			const float barY = y + rowH - 8.0f * s;
			const float barH = std::max(2.0f, 3.0f * s);
			const float barRight = x + panelW;
			a_drawList->AddRectFilled({ nameX, barY }, { barRight, barY + barH }, Col(kWhite, 0.10f * alpha));
			if (_voteShare[i] > 0.002f) {
				const float fillRight = nameX + (barRight - nameX) * Clamp01(_voteShare[i]);
				a_drawList->AddRectFilled({ nameX, barY }, { fillRight, barY + barH }, Col(leader ? accent : kGrey, (leader ? 0.95f : 0.6f) * alpha));
			}

			y += rowH + rowGap;
		}

		// --- footer: how to vote + connection state -------------------------------
		const float footerAlpha = headerAlpha;
		DrawSpacedText(a_drawList, _font, hintSize, { panelX, footerTop }, Col(kText, 0.9f * footerAlpha), footerAlpha, hint, hintSpacing, 1.0f * s);

		// same line, right-aligned like the vote count in the header; below the hint if it does not fit
		const float statusX = footerOneLine ? panelX + panelW - statusWidth : panelX;
		const float statusY = footerOneLine ? footerTop + (hintSize - statusSize) * 0.6f : footerTop + 26.0f * s;
		Diamond(a_drawList, { statusX + 5.0f * s, statusY + statusSize * 0.55f }, 4.0f * s, Col(markColor, statusAlpha * footerAlpha));
		DrawSpacedText(a_drawList, _font, statusSize, { statusX + statusMarkW, statusY }, Col(statusColor, statusAlpha * footerAlpha),
			footerAlpha, status, statusSpacing, 1.0f * s);

		// Twitch login for chat messages (only when enabled)
		if (showAuth) {
			y = footerBottom + 10.0f * s;
			Color authColor = kGrey;
			float authAlpha = 0.8f;
			switch (vote.auth) {
			case HUDAuth::kBusy:
				authColor = kText;
				authAlpha = 0.5f + 0.4f * (0.5f + 0.5f * std::sin(_time * 4.0f));
				break;
			case HUDAuth::kProblem:
				authColor = kRed;
				authAlpha = 0.95f;
				break;
			default:
				break;
			}
			Diamond(a_drawList, { panelX + 5.0f * s, y + statusSize * 0.55f }, 4.0f * s, Col(vote.auth == HUDAuth::kOk ? accent : authColor, authAlpha * footerAlpha));
			DrawSpacedText(a_drawList, _font, statusSize, { panelX + 16.0f * s, y }, Col(authColor, authAlpha * footerAlpha),
				footerAlpha, ToUpper(vote.authText), 1.4f * s, 1.0f * s);
		}
	}

	void HUD::SyncVisuals(const HUDSnapshot& a_snapshot, float a_delta)
	{
		for (auto& visual : _visuals) {
			visual.present = false;
		}

		// new entries only ever appear at the front (snapshot is newest first)
		std::vector<Visual> added;
		for (const auto& entry : a_snapshot.entries) {
			const auto it = std::ranges::find_if(_visuals, [&](const Visual& v) { return v.entry.serial == entry.serial; });
			if (it != _visuals.end()) {
				it->entry = entry;
				it->present = true;
			} else {
				added.push_back(Visual{ entry });
			}
		}
		_visuals.insert(_visuals.begin(), added.begin(), added.end());

		for (auto& visual : _visuals) {
			visual.age += a_delta;
			if (!visual.present) {
				visual.fadeOut += a_delta;
			}
		}
		std::erase_if(_visuals, [](const Visual& v) { return v.fadeOut >= kFadeOutTime; });
	}

	void HUD::DrawEntries(ImDrawList* a_drawList, const HUDSnapshot& a_snapshot, float a_width, float a_scale, float a_delta)
	{
		SyncVisuals(a_snapshot, a_delta);

		const float s = a_scale;
		const float fontSize = 24.0f * s;
		const float spacing = 1.5f * s;
		const float rightX = a_width - 46.0f * s;
		const float startY = 48.0f * s;
		const float rowHeight = fontSize + 30.0f * s;
		const float meterHeight = std::max(5.0f, 7.0f * s);
		const Color accent = Accent();

		for (std::size_t i = 0; i < _visuals.size(); ++i) {
			auto&       visual = _visuals[i];
			const float targetY = startY + static_cast<float>(i) * rowHeight;
			visual.y = visual.y < 0.0f ? targetY : visual.y + (targetY - visual.y) * std::min(1.0f, a_delta * 12.0f);

			const float appear = EaseOutCubic(visual.age / kAppearTime);
			const float leaving = Clamp01(visual.fadeOut / kFadeOutTime);
			const float alpha = appear * (1.0f - leaving) * (a_snapshot.gamePaused ? 0.8f : 1.0f);
			if (alpha <= 0.01f) {
				continue;
			}
			const float slide = (1.0f - appear) * 90.0f * s + leaving * 60.0f * s;
			const float fresh = 1.0f - Clamp01((visual.age - 0.3f) / 1.4f);  // 1 right after the start

			const auto  text = ToUpper(visual.entry.name);
			const float textWidth = SpacedTextWidth(_font, fontSize, text, spacing);
			const float barWidth = std::max(textWidth, 170.0f * s);
			const float x = rightX - textWidth + slide;
			const float y = visual.y;

			// soft dark band behind the entry, fading out to the left (like the backdrop of Skyrim's compass)
			const float bandLeft = rightX - barWidth - 80.0f * s + slide;
			const float bandTop = y - 7.0f * s;
			const float bandBottom = y + fontSize + 24.0f * s;
			SoftPanel(a_drawList, bandLeft, a_width, bandTop, bandBottom, 0.0f, 0.45f * alpha, 10.0f * s);
			if (fresh > 0.0f) {
				// a new effect lights up like the selected entry of a Skyrim list, then settles
				HGradient(a_drawList, bandLeft, a_width, bandTop + 3.0f * s, bandBottom - 3.0f * s, kWhite, 0.0f, 0.16f * fresh * alpha);
			}

			DrawSpacedText(a_drawList, _font, fontSize, { x, y }, Col(Mix(kText, kWhite, fresh), alpha), alpha, text, spacing, 1.3f * s);

			const float barLeft = rightX - barWidth + slide;
			const float barRight = rightX + slide;
			const float barY = y + fontSize + 10.0f * s;

			if (visual.entry.timed) {
				// remaining time: the meter shrinks toward its middle, like Skyrim's health bar
				const float fraction = Clamp01(visual.entry.remaining / std::max(0.01f, visual.entry.total));
				const float middle = (barLeft + barRight) * 0.5f;
				const float half = (barRight - barLeft) * 0.5f * fraction;
				DrawMeter(a_drawList, barLeft, barRight, barY, meterHeight, middle - half, middle + half, accent, alpha, s, 0.5f);
			} else {
				// instant effects: a separator that fades while the entry is shown
				const float life = Clamp01(visual.entry.remaining / std::max(0.01f, visual.entry.total));
				const float lineAlpha = alpha * (0.25f + 0.6f * life);
				FadeLine(a_drawList, barLeft, barRight, barY, std::max(1.0f, 1.2f * s), kText, lineAlpha);
				Diamond(a_drawList, { (barLeft + barRight) * 0.5f, barY }, 3.0f * s, Col(kText, lineAlpha));
			}

			if (fresh > 0.0f) {
				// a glint that runs out from the middle, like the line under Skyrim's "Quest started"
				const float reach = (barRight - barLeft) * 0.5f * EaseOutCubic(visual.age / 0.5f) + 30.0f * s;
				const float middle = (barLeft + barRight) * 0.5f;
				FadeLine(a_drawList, middle - reach, middle + reach, barY - 1.0f * s, std::max(1.5f, 2.0f * s), kWhite, fresh * alpha);
			}
		}
	}
}

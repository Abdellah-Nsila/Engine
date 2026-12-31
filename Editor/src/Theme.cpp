// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Theme.h"

#include <glm/glm.hpp>

using namespace Engine;

namespace Editor
{

	namespace
	{

		ThemeColors s_Colors;

		// 0xRRGGBB, as in a color picker
		ImVec4 Hex(uint32_t rgb, float alpha = 1.0f)
		{
			const auto getByte = [&](int shift) { return static_cast<float>((rgb >> shift) & 0xFF) / 255.0f; };
			return { getByte(16), getByte(8), getByte(0), alpha };
		}

		ImVec4 WithAlpha(ImVec4 color, float alpha)
		{
			color.w = alpha;
			return color;
		}

		ImVec4 Mix(const ImVec4& a, const ImVec4& b, float part)
		{
			return { glm::mix(a.x, b.x, part), glm::mix(a.y, b.y, part), glm::mix(a.z, b.z, part),
					 glm::mix(a.w, b.w, part) };
		}

		ThemeColors GetDarkColors()
		{
			return {
				.Background = Hex(0x131417),
				.Panel = Hex(0x1C1D21),
				.Popup = Hex(0x232529),
				.Field = Hex(0x2A2C32),
				.FieldHovered = Hex(0x34373E),
				.FieldActive = Hex(0x3E424A),
				.Border = Hex(0x2F3239),
				.Text = Hex(0xE3E5EA),
				.TextDim = Hex(0x8F95A1),
				.Accent = {},
				.AccentText = {},
				.ActiveIcon = {},
				.Selection = {},
				.Good = Hex(0x6CC788),
				.Warning = Hex(0xF2C14E),
				.Error = Hex(0xF2706A),
			};
		}

		ThemeColors GetLightColors()
		{
			return {
				.Background = Hex(0xD8DBE1),
				.Panel = Hex(0xF4F5F7),
				.Popup = Hex(0xFFFFFF),
				.Field = Hex(0xE3E6EB),
				.FieldHovered = Hex(0xD7DBE2),
				.FieldActive = Hex(0xC8CED8),
				.Border = Hex(0xC3C8D1),
				.Text = Hex(0x1D2026),
				.TextDim = Hex(0x606775),
				.Accent = {},
				.AccentText = {},
				.ActiveIcon = {},
				.Selection = {},
				.Good = Hex(0x1E7F3E),
				.Warning = Hex(0x946200),
				.Error = Hex(0xC23A34),
			};
		}

		void SetColors(ImGuiStyle& style, const ThemeColors& c)
		{
			const ImVec4 none = { 0.0f, 0.0f, 0.0f, 0.0f };
			const auto set = [&](ImGuiCol index, const ImVec4& color) { style.Colors[index] = color; };
			set(ImGuiCol_Text, c.Text);
			set(ImGuiCol_TextDisabled, c.TextDim);
			set(ImGuiCol_WindowBg, c.Panel);
			set(ImGuiCol_ChildBg, none);
			set(ImGuiCol_PopupBg, c.Popup);
			set(ImGuiCol_Border, c.Border);
			set(ImGuiCol_BorderShadow, none);
			set(ImGuiCol_FrameBg, c.Field);
			set(ImGuiCol_FrameBgHovered, c.FieldHovered);
			set(ImGuiCol_FrameBgActive, c.FieldActive);
			set(ImGuiCol_TitleBg, c.Background);
			set(ImGuiCol_TitleBgActive, c.Background);
			set(ImGuiCol_TitleBgCollapsed, c.Background);
			set(ImGuiCol_MenuBarBg, c.Background);
			set(ImGuiCol_ScrollbarBg, none);
			set(ImGuiCol_ScrollbarGrab, c.FieldActive);
			set(ImGuiCol_ScrollbarGrabHovered, Mix(c.FieldActive, c.TextDim, 0.4f));
			set(ImGuiCol_ScrollbarGrabActive, c.TextDim);
			set(ImGuiCol_CheckMark, c.AccentText);
			set(ImGuiCol_CheckboxSelectedBg, c.Accent);
			set(ImGuiCol_SliderGrab, c.Accent);
			set(ImGuiCol_SliderGrabActive, c.Accent);
			set(ImGuiCol_Button, c.Field);
			set(ImGuiCol_ButtonHovered, c.FieldHovered);
			set(ImGuiCol_ButtonActive, c.FieldActive);
			set(ImGuiCol_Header, c.Selection);
			set(ImGuiCol_HeaderHovered, c.FieldHovered);
			set(ImGuiCol_HeaderActive, c.FieldActive);
			set(ImGuiCol_Separator, c.Border);
			set(ImGuiCol_SeparatorHovered, WithAlpha(c.Accent, 0.6f));
			set(ImGuiCol_SeparatorActive, c.Accent);
			set(ImGuiCol_ResizeGrip, none);
			set(ImGuiCol_ResizeGripHovered, WithAlpha(c.Accent, 0.6f));
			set(ImGuiCol_ResizeGripActive, c.Accent);
			set(ImGuiCol_InputTextCursor, c.Text);
			set(ImGuiCol_TabHovered, c.FieldHovered);
			set(ImGuiCol_Tab, c.Background);
			set(ImGuiCol_TabSelected, c.Panel);
			set(ImGuiCol_TabSelectedOverline, c.Accent);
			set(ImGuiCol_TabDimmed, c.Background);
			set(ImGuiCol_TabDimmedSelected, c.Panel);
			set(ImGuiCol_TabDimmedSelectedOverline, none);
			set(ImGuiCol_DockingPreview, WithAlpha(c.Accent, 0.4f));
			set(ImGuiCol_DockingEmptyBg, c.Background);
			set(ImGuiCol_PlotLines, c.Accent);
			set(ImGuiCol_PlotLinesHovered, c.Text);
			set(ImGuiCol_PlotHistogram, c.Accent);
			set(ImGuiCol_PlotHistogramHovered, c.Text);
			set(ImGuiCol_TableHeaderBg, c.Field);
			set(ImGuiCol_TableBorderStrong, c.Border);
			set(ImGuiCol_TableBorderLight, c.Border);
			set(ImGuiCol_TableRowBg, none);
			set(ImGuiCol_TableRowBgAlt, WithAlpha(c.Text, 0.03f));
			set(ImGuiCol_TextLink, c.Accent);
			set(ImGuiCol_TextSelectedBg, WithAlpha(c.Accent, 0.4f));
			set(ImGuiCol_TreeLines, c.Border);
			set(ImGuiCol_DragDropTarget, c.Accent);
			set(ImGuiCol_DragDropTargetBg, WithAlpha(c.Accent, 0.15f));
			set(ImGuiCol_UnsavedMarker, c.Accent);
			set(ImGuiCol_NavCursor, c.Accent);
			set(ImGuiCol_NavWindowingHighlight, c.Accent);
			set(ImGuiCol_NavWindowingDimBg, Hex(0x000000, 0.3f));
			set(ImGuiCol_ModalWindowDimBg, Hex(0x000000, 0.45f));
		}

		void SetSizes(ImGuiStyle& style)
		{
			style.WindowPadding = { 8.0f, 8.0f };
			style.FramePadding = { 8.0f, 4.0f };
			style.CellPadding = { 4.0f, 3.0f };
			style.ItemSpacing = { 8.0f, 6.0f };
			style.ItemInnerSpacing = { 6.0f, 4.0f };
			style.IndentSpacing = 16.0f;
			style.ScrollbarSize = 12.0f;
			style.GrabMinSize = 10.0f;
			style.WindowMinSize = { 80.0f, 60.0f };

			style.WindowRounding = 6.0f;
			style.ChildRounding = 4.0f;
			style.FrameRounding = 4.0f;
			style.PopupRounding = 6.0f;
			style.ScrollbarRounding = 6.0f;
			style.GrabRounding = 3.0f;
			style.TabRounding = 4.0f;
			style.SelectableRounding = 4.0f;
			style.MenuItemRounding = 4.0f;
			style.ImageRounding = 4.0f;

			style.WindowBorderSize = 1.0f;
			style.PopupBorderSize = 1.0f;
			style.FrameBorderSize = 0.0f;
			style.TabBarBorderSize = 0.0f;
			style.TabBarOverlineSize = 2.0f;
			style.DockingSeparatorSize = 2.0f;
			style.SeparatorTextBorderSize = 1.0f;
			style.WindowTitleAlign = { 0.5f, 0.5f };
			style.WindowMenuButtonPosition = ImGuiDir_None;
			style.DockingNodeHasCloseButton = false;
			style.HoverDelayNormal = 0.5f;
		}

	}

	void Theme::LoadFonts()
	{
		ImFontAtlas& fonts = *ImGui::GetIO().Fonts;
		const std::string text = FileSystem::GetAssetPath("engine/fonts/Roboto-Medium.ttf").string();
		const std::string icons = FileSystem::GetAssetPath("editor/fonts/Lucide.ttf").string();
		if (!fonts.AddFontFromFileTTF(text.c_str()))
			fonts.AddFontDefault();
		ImFontConfig config;
		config.MergeMode = true;
		config.GlyphOffset = { 0.0f, FontSize::Normal * 0.17f }; // The icons stand on the line, so they are too high.
		config.GlyphMinAdvanceX = FontSize::Normal * 1.1f; // Texts after the icons start at the same place.
		fonts.AddFontFromFileTTF(icons.c_str(), FontSize::Normal, &config);
	}

	void Theme::Apply(const EditorSettings& settings, float displayScale)
	{
		s_Colors = settings.Theme == ThemeType::Light ? GetLightColors() : GetDarkColors();
		const glm::vec3 accent = Color::LinearToSrgb(settings.AccentColor);
		s_Colors.Accent = { accent.x, accent.y, accent.z, 1.0f };
		const float brightness = glm::dot(settings.AccentColor, glm::vec3(0.2126f, 0.7152f, 0.0722f));
		s_Colors.AccentText = brightness > 0.25f ? Hex(0x131417) : Hex(0xFFFFFF);
		s_Colors.ActiveIcon =
			settings.Theme == ThemeType::Light ? Mix(s_Colors.Accent, Hex(0x000000), 0.45f) : s_Colors.Accent;
		s_Colors.Selection = WithAlpha(s_Colors.Accent, settings.Theme == ThemeType::Light ? 0.3f : 0.25f);

		ImGuiStyle& style = ImGui::GetStyle();
		style = ImGuiStyle();
		SetSizes(style);
		SetColors(style, s_Colors);
		style.ScaleAllSizes(settings.Scale * displayScale);
		style.FontSizeBase = FontSize::Normal;
		style.FontScaleMain = settings.Scale;
		style.FontScaleDpi = displayScale;
	}

	const ThemeColors& Theme::GetColors()
	{
		return s_Colors;
	}

	float Theme::Scaled(float pixels)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		return pixels * style.FontScaleMain * style.FontScaleDpi;
	}

}

// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "Panels/LogPanel.h"
#include "Icons.h"
#include "Theme.h"
#include "Widgets.h"

#include <imgui.h>

#include <algorithm>

using namespace Engine;

namespace Editor
{

	namespace
	{

		constexpr float NewsSeconds = 8.0f;
		constexpr size_t MaxMessages = 5000;

		size_t GetGroup(LogLevel level)
		{
			return level >= LogLevel::Error ? 2 : level == LogLevel::Warn ? 1 : 0;
		}

		const char* GetIcon(LogLevel level)
		{
			constexpr std::array icons = { Icon::Info, Icon::Warning, Icon::Error };
			return icons[GetGroup(level)];
		}

		ImVec4 GetColor(LogLevel level)
		{
			const ThemeColors& colors = Theme::GetColors();
			return std::array{ colors.TextDim, colors.Warning, colors.Error }[GetGroup(level)];
		}

	}

	void LogPanel::Update()
	{
		const size_t oldCount = m_Messages.size();
		m_NextNumber = Log::CopyMessages(m_NextNumber, m_Messages);
		for (size_t i = oldCount; i < m_Messages.size(); i++)
		{
			const LogMessage& message = m_Messages[i];
			m_Counts[GetGroup(message.Level)]++;
			if (message.Level >= LogLevel::Warn)
			{
				m_News = message;
				m_NewsAge.Reset();
			}
		}
		if (m_Messages.size() > MaxMessages)
			m_Messages.erase(m_Messages.begin(), m_Messages.end() - static_cast<std::ptrdiff_t>(MaxMessages));
	}

	const LogMessage* LogPanel::GetNews() const
	{
		return m_News && m_NewsAge.GetSeconds() < NewsSeconds ? &*m_News : nullptr;
	}

	void LogPanel::FindVisible()
	{
		m_Visible.clear();
		for (size_t i = 0; i < m_Messages.size(); i++)
		{
			if (m_IsShown[GetGroup(m_Messages[i].Level)] && Widgets::MatchesSearch(m_Messages[i].Text, m_Search))
				m_Visible.push_back(i);
		}
	}

	void LogPanel::ShowLevel(size_t group, const char* icon, const char* name)
	{
		const ThemeColors& colors = Theme::GetColors();
		ImGui::PushStyleColor(ImGuiCol_Button, m_IsShown[group] ? colors.Selection : ImVec4());
		if (ImGui::Button(std::format("{} {}###{}", icon, m_Counts[group], name).c_str()))
			m_IsShown[group] = !m_IsShown[group];
		ImGui::PopStyleColor();
		ImGui::SetItemTooltip("%s", name);
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
	}

	void LogPanel::Draw(bool& isOpen)
	{
		if (!ImGui::Begin(Name, &isOpen, ImGuiWindowFlags_NoFocusOnAppearing))
		{
			ImGui::End();
			return;
		}
		ShowLevel(2, Icon::Error, "Errors");
		ShowLevel(1, Icon::Warning, "Warnings");
		ShowLevel(0, Icon::Info, "Information");
		Widgets::SearchField("Search", m_Search, ImGui::GetFrameHeight() + ImGui::GetStyle().ItemInnerSpacing.x);
		ImGui::SameLine(0.0f, ImGui::GetStyle().ItemInnerSpacing.x);
		if (Widgets::IconButton(Icon::Delete, "Clear the log"))
		{
			m_Messages.clear();
			m_Counts = {};
			m_News.reset();
		}

		FindVisible();
		ImGui::BeginChild("Messages");
		if (m_Visible.empty())
			Widgets::EmptyHint(Icon::Log, "No messages");
		ImGuiListClipper clipper;
		clipper.Begin(static_cast<int>(m_Visible.size()), ImGui::GetTextLineHeightWithSpacing());
		while (clipper.Step())
		{
			for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++)
			{
				const LogMessage& message = m_Messages[m_Visible[static_cast<size_t>(i)]];
				ImGui::PushID(i);
				// Selectable, because people want to copy messages.
				if (ImGui::Selectable("##Message", false, ImGuiSelectableFlags_AllowOverlap))
					ImGui::SetClipboardText(message.Text.c_str());
				ImGui::SetItemTooltip("%s\n\nClick to copy", message.Text.c_str());
				ImGui::SameLine(0.0f, 0.0f);
				ImGui::TextColored(GetColor(message.Level), "%s", GetIcon(message.Level));
				ImGui::SameLine();
				Widgets::TextDim(message.Time.c_str());
				ImGui::SameLine();
				// A message can have several lines, but a row has only one.
				const std::string_view text = message.Text;
				const std::string_view line = text.substr(0, text.find('\n'));
				ImGui::TextUnformatted(line.data(), line.data() + line.size());
				ImGui::PopID();
			}
		}
		// Stay at the end, except if the user has scrolled up to read something.
		if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - 1.0f)
			ImGui::SetScrollHereY(1.0f);
		ImGui::EndChild();
		ImGui::End();
	}

}

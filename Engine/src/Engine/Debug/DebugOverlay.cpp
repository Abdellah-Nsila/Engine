// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Debug/DebugOverlay.h"
#include "Engine/Core/Platform.h"
#include "Engine/RHI/Device.h"

#include <imgui.h>

namespace Engine
{

	static double ToMegabytes(uint64_t bytes)
	{
		return static_cast<double>(bytes) / (1024.0 * 1024.0);
	}

	void DebugOverlay::Draw(const FrameStatistics& statistics)
	{
		constexpr float updateInterval = 0.25f;
		constexpr size_t firstFrames = 30;
		if (statistics.GetCount() < firstFrames || m_LastUpdate.GetSeconds() > updateInterval)
		{
			m_LastUpdate.Reset();
			m_Times = statistics.GetMedians();
			m_LongestFrame = statistics.GetLongestFrame();
			m_Memory = Platform::GetMemoryUsage();
		}

		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float margin = ImGui::GetFontSize() * 0.5f;
		ImGui::SetNextWindowPos({ viewport->WorkPos.x + margin, viewport->WorkPos.y + margin });
		ImGui::SetNextWindowBgAlpha(0.75f);
		constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
										   ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
										   ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoFocusOnAppearing;
		if (ImGui::Begin("Debug overlay", nullptr, flags))
		{
			const Device& device = Device::Get();
			const RenderStatistics& rendering = device.GetStatistics();
			ImGui::Text(
				"%.0f FPS  %.2f ms  (longest %.1f)", static_cast<double>(1000.0f / std::max(m_Times.Frame, 0.001f)),
				static_cast<double>(m_Times.Frame), static_cast<double>(m_LongestFrame));
			ImGui::Text("CPU %.2f ms", static_cast<double>(m_Times.Cpu));
			ImGui::Text("GPU %.2f ms", static_cast<double>(m_Times.Gpu));
			ImGui::Text("%u draw calls, %u passes", rendering.DrawCalls, rendering.RenderPasses);
			ImGui::Text("%llu triangles", static_cast<unsigned long long>(rendering.Triangles));
			ImGui::Text("Memory %.0f MB, GPU %.0f MB", ToMegabytes(m_Memory), ToMegabytes(device.GetMemoryUsage()));

			ImGui::Separator();
			for (const PassTiming& pass : device.GetPassTimings())
				ImGui::Text("%6.2f ms  %s", static_cast<double>(pass.Milliseconds), pass.Name.c_str());
		}
		ImGui::End();
	}

}

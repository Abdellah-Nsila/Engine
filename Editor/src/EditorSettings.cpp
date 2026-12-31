// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "EditorSettings.h"

#include <array>

using namespace Engine;

namespace Editor
{

	void EditorSettings::VisitFields(FieldVisitor& fields)
	{
		static constexpr std::array<std::string_view, 2> themes = { "Dark", "Light" };
		static constexpr std::array<std::string_view, 3> qualities = { "Low", "Medium", "High" };
		fields.Visit("Theme", Theme, themes);
		fields.Visit("AccentColor", AccentColor, { .IsColor = true });
		fields.Visit("Scale", Scale);
		fields.Visit("Quality", Quality, qualities);
		fields.Visit("ShowsGrid", ShowsGrid);
		fields.Visit("ShowsIcons", ShowsIcons);
		fields.Visit("ShowsColliders", ShowsColliders);
		fields.Visit("CameraSpeed", CameraSpeed);
		fields.Visit("MouseSpeed", MouseSpeed);
		fields.Visit("IsMouseInverted", IsMouseInverted);
		fields.Visit("Snaps", Snaps);
		fields.Visit("MoveStep", MoveStep);
		fields.Visit("RotateStep", RotateStep);
		fields.Visit("ScaleStep", ScaleStep);
		fields.Visit("OpensLastScene", OpensLastScene);
		fields.Visit("SavesPowerWhenIdle", SavesPowerWhenIdle);
		fields.Visit("RecentScenes", RecentScenes);
		fields.Visit("ShowsSceneTree", ShowsSceneTree);
		fields.Visit("ShowsInspector", ShowsInspector);
		fields.Visit("ShowsAssets", ShowsAssets);
		fields.Visit("ShowsLog", ShowsLog);

		// The file can contain anything. Nobody could repair a scale of zero with the mouse.
		Scale = glm::clamp(Scale, 0.75f, 2.0f);
		CameraSpeed = glm::clamp(CameraSpeed, 0.1f, 500.0f);
		MouseSpeed = glm::clamp(MouseSpeed, 0.1f, 5.0f);
		MoveStep = glm::clamp(MoveStep, 0.001f, 1000.0f);
		RotateStep = glm::clamp(RotateStep, 0.1f, 180.0f);
		ScaleStep = glm::clamp(ScaleStep, 0.001f, 10.0f);
	}

	void EditorSettings::AddRecentScene(const std::string& name)
	{
		constexpr size_t maxCount = 8;
		std::erase(RecentScenes, name);
		RecentScenes.insert(RecentScenes.begin(), name);
		if (RecentScenes.size() > maxCount)
			RecentScenes.resize(maxCount);
	}

	RenderSettings EditorSettings::GetRenderSettings() const
	{
		switch (Quality)
		{
			case ViewQuality::Low: return RenderSettings::Low();
			case ViewQuality::High: return RenderSettings::High();
			case ViewQuality::Medium: break;
		}
		return RenderSettings::Medium();
	}

	std::filesystem::path EditorSettings::GetFolder()
	{
		return FileSystem::GetAssetDirectory().parent_path() / ".editor";
	}

}

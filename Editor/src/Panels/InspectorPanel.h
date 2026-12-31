// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Document.h"
#include "EditorActions.h"
#include "FieldEditor.h"
#include "Thumbnails.h"

#include <Engine.h>

#include <functional>
#include <string>

namespace Editor
{

	// Shows and changes the values of what is selected: an entity, a file, or the whole scene.
	class InspectorPanel
	{
		public:
			static constexpr const char* Name = "Inspector";

			InspectorPanel(Document& document, EditorActions& actions, Thumbnails& thumbnails);

			void Draw(bool& isOpen);

		private:
			void DrawEntity(Engine::Entity entity);
			void DrawComponent(Engine::Entity entity, const Engine::ComponentType& type);
			void DrawUnknownComponents(Engine::Entity entity);
			void DrawAddComponent(Engine::Entity entity);
			void DrawSceneSettings();
			void DrawAsset(Engine::AssetHandle asset);
			void DrawSound(Engine::AssetHandle asset);
			void DrawMaterial(Engine::AssetHandle asset, const Engine::MaterialFile& file);
			// Returns true if it is open. The menu has more things to do with the section.
			bool DrawSection(const char* icon, const std::string& name, const std::function<void()>& drawMenu);

			Document& m_Document;
			EditorActions& m_Actions;
			Thumbnails& m_Thumbnails;
			FieldEditor m_Fields;
			Engine::UUID m_ShownId = Engine::UUID::Null();
			std::string m_Search; // For a new component
			// Components must not disappear while they are being drawn.
			std::function<void()> m_Action;
	};

}

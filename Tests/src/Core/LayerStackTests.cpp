// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include <doctest/doctest.h>

#include "Engine/Core/LayerStack.h"

#include <string>
#include <vector>

using namespace Engine;

namespace
{

	using Journal = std::vector<std::string>;

	class RecordingLayer : public Layer
	{
		public:
			RecordingLayer(std::string name, Journal& journal) : Layer(std::move(name)), m_Journal(journal) {}
			~RecordingLayer() override { m_Journal.push_back("delete " + GetName()); }

			void OnAttach() override { m_Journal.push_back("attach " + GetName()); }
			void OnDetach() override { m_Journal.push_back("detach " + GetName()); }

		private:
			Journal& m_Journal;
	};

	Journal GetNames(const LayerStack& stack)
	{
		Journal names;
		for (const Scope<Layer>& layer : stack)
			names.push_back(layer->GetName());
		return names;
	}

}

TEST_CASE("Layer: GetName returns the name given at creation")
{
	// The first version called itself forever.
	CHECK(Layer("Game").GetName() == "Game");
	CHECK(Layer().GetName() == "Layer");
}

TEST_CASE("LayerStack: layers keep their order and overlays stay on top")
{
	Journal journal;
	LayerStack stack;
	// Many layers, so the storage has to grow several times between the calls. The first
	// version kept an iterator, which became invalid at that point.
	stack.PushOverlay(CreateScope<RecordingLayer>("overlay 1", journal));
	stack.PushLayer(CreateScope<RecordingLayer>("layer 1", journal));
	stack.PushOverlay(CreateScope<RecordingLayer>("overlay 2", journal));
	stack.PushLayer(CreateScope<RecordingLayer>("layer 2", journal));
	stack.PushOverlay(CreateScope<RecordingLayer>("overlay 3", journal));
	stack.PushLayer(CreateScope<RecordingLayer>("layer 3", journal));

	CHECK(GetNames(stack) == Journal{ "layer 1", "layer 2", "layer 3", "overlay 1", "overlay 2", "overlay 3" });
}

TEST_CASE("LayerStack: popping detaches and deletes the layer")
{
	Journal journal;
	LayerStack stack;
	Layer& first = stack.PushLayer(CreateScope<RecordingLayer>("first", journal));
	Layer& overlay = stack.PushOverlay(CreateScope<RecordingLayer>("overlay", journal));
	stack.PushLayer(CreateScope<RecordingLayer>("second", journal));
	journal.clear();

	CHECK(stack.Pop(first));
	CHECK(journal == Journal{ "detach first", "delete first" });
	CHECK(stack.Pop(overlay));
	CHECK(GetNames(stack) == Journal{ "second" });

	// New layers still go below new overlays.
	stack.PushOverlay(CreateScope<RecordingLayer>("new overlay", journal));
	stack.PushLayer(CreateScope<RecordingLayer>("third", journal));
	CHECK(GetNames(stack) == Journal{ "second", "third", "new overlay" });

	const Layer unknown;
	CHECK_FALSE(stack.Pop(unknown));
}

TEST_CASE("LayerStack: destroying the stack detaches every layer from top to bottom")
{
	Journal journal;
	{
		LayerStack stack;
		stack.PushLayer(CreateScope<RecordingLayer>("game", journal));
		stack.PushOverlay(CreateScope<RecordingLayer>("menu", journal));
	}
	CHECK(
		journal == Journal{ "attach game", "attach menu", "detach menu", "delete menu", "detach game", "delete game" });
}

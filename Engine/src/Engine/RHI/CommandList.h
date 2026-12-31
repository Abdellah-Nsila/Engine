// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/BindGroup.h"
#include "Engine/RHI/Framebuffer.h"
#include "Engine/RHI/Pipeline.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <type_traits>

#include <glm/vec4.hpp>

namespace Engine
{

	// What happens to the old content of an image when a pass starts.
	enum class LoadOperation : uint8_t
	{
		Clear,
		Keep,
		Discard // The pass draws over everything, so the old content does not matter.
	};

	struct RenderPassDescription
	{
			// Shown in the profiler and in graphics debuggers.
			std::string_view Name = "Pass";
			// Null draws to the window.
			const Framebuffer* Target = nullptr;

			LoadOperation Color = LoadOperation::Clear;
			// For the first image. Any other image is cleared to zero.
			glm::vec4 ClearColor = { 0.0f, 0.0f, 0.0f, 1.0f };

			LoadOperation Depth = LoadOperation::Clear;
			float ClearDepth = 0.0f; // Depth is reversed, so 0 is infinitely far away.
	};

	enum class IndexFormat : uint8_t
	{
		UInt16,
		UInt32
	};

	// The layout that the GPU expects in an indirect buffer.
	struct DrawIndexedArguments
	{
			uint32_t IndexCount = 0;
			uint32_t InstanceCount = 1;
			uint32_t FirstIndex = 0;
			int32_t VertexOffset = 0;
			uint32_t FirstInstance = 0;
	};

	// Tells the GPU what to do. Everything that draws goes between BeginRenderPass and
	// EndRenderPass:
	//
	//   commands.BeginRenderPass({ .Name = "Scene", .Target = framebuffer.get() });
	//   commands.SetPipeline(*pipeline);
	//   commands.SetBindGroup(material);
	//   commands.SetVertexBuffer(0, vertices);
	//   commands.Draw(3);
	//   commands.EndRenderPass();
	//
	// The pipeline and all buffers and textures must exist until EndRenderPass.
	class CommandList
	{
		public:
			virtual ~CommandList() = default;

			// The viewport covers the whole target after this call.
			virtual void BeginRenderPass(const RenderPassDescription& pass) = 0;
			virtual void EndRenderPass() = 0;

			// In pixels, from the top left corner of the target.
			virtual void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) = 0;
			virtual void SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height) = 0;

			virtual void SetPipeline(const Pipeline& pipeline) = 0;
			virtual void SetBindGroup(const BindGroup& group) = 0;
			virtual void SetVertexBuffer(uint32_t slot, const BufferRange& range) = 0;
			virtual void SetIndexBuffer(const BufferRange& range, IndexFormat format) = 0;

			// Copies a small struct and connects it to a uniform slot. The struct must follow
			// the std140 rules: vec3 is aligned to 16 bytes.
			template <typename T>
				requires std::is_trivially_copyable_v<T>
			void SetUniforms(uint32_t slot, const T& data)
			{
				SetUniformData(slot, std::as_bytes(std::span(&data, 1)));
			}
			virtual void SetUniformData(uint32_t slot, std::span<const std::byte> data) = 0;

			virtual void Draw(
				uint32_t vertexCount, uint32_t instanceCount = 1, uint32_t firstVertex = 0,
				uint32_t firstInstance = 0) = 0;
			virtual void DrawIndexed(const DrawIndexedArguments& arguments) = 0;
			// Reads several DrawIndexedArguments from a buffer. The total number of triangles
			// is only used for the statistics.
			virtual void DrawIndexedIndirect(const BufferRange& arguments, uint32_t drawCount, uint64_t triangles) = 0;

			// Call this after a library, such as Dear ImGui, used the graphics driver directly.
			virtual void InvalidateState() = 0;
	};

}

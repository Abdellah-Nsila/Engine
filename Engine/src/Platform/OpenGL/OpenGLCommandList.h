// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/CommandList.h"
#include "Engine/RHI/Device.h"

#include "Platform/OpenGL/OpenGLCommon.h"

#include <array>
#include <optional>

namespace Engine
{

	class OpenGLDevice;

	// OpenGL draws immediately, so this is not a real list. It remembers the state of the
	// driver and skips calls that would change nothing.
	class OpenGLCommandList final : public CommandList
	{
		public:
			explicit OpenGLCommandList(OpenGLDevice& device) : m_Device(device) {}

			void BeginRenderPass(const RenderPassDescription& pass) override;
			void EndRenderPass() override;

			void SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;
			void SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height) override;

			void SetPipeline(const Pipeline& pipeline) override;
			void SetBindGroup(const BindGroup& group) override;
			void SetVertexBuffer(uint32_t slot, const BufferRange& range) override;
			void SetIndexBuffer(const BufferRange& range, IndexFormat format) override;
			void SetUniformData(uint32_t slot, std::span<const std::byte> data) override;

			void Draw(
				uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance) override;
			void DrawIndexed(const DrawIndexedArguments& arguments) override;
			void DrawIndexedIndirect(const BufferRange& arguments, uint32_t drawCount, uint64_t triangles) override;

			void InvalidateState() override;

			[[nodiscard]] bool IsInPass() const { return m_IsInPass; }
			// Returns what was drawn since the last call.
			[[nodiscard]] RenderStatistics TakeStatistics();

		private:
			struct BoundBuffer
			{
					OpenGLId Id = 0;
					uint64_t Offset = 0;
					uint64_t Size = 0;

					bool operator==(const BoundBuffer&) const = default;
			};

			struct BoundTexture
			{
					OpenGLId Id = 0;
					OpenGLId Sampler = 0;

					bool operator==(const BoundTexture&) const = default;
			};

			// What the driver currently uses. An empty value means that we do not know.
			struct State
			{
					std::optional<OpenGLId> Program;
					std::optional<OpenGLId> VertexArray;
					std::optional<bool> UpperLeftOrigin;
					std::optional<bool> SrgbTarget;
					std::optional<bool> Scissor;
					std::optional<Engine::Cull> Cull;
					std::optional<bool> Wireframe;
					std::optional<bool> DepthTest;
					std::optional<bool> DepthWrite;
					std::optional<Compare> DepthCompare;
					std::optional<std::pair<float, float>> DepthBias;
					std::optional<bool> DepthClamp;
					std::optional<Engine::Blend> Blend;
					std::array<std::optional<BoundTexture>, BindGroup::MaxTextures> Textures;
					std::array<std::optional<BoundBuffer>, BindGroup::MaxBuffers> UniformBuffers;
					std::array<std::optional<BoundBuffer>, BindGroup::MaxBuffers> StorageBuffers;
			};

			void Clear(const RenderPassDescription& pass);
			void ForgetDeletedObjects();
			void SetCapability(std::optional<bool>& current, GLenum capability, bool enabled);
			void SetDepthWrite(bool enabled);
			void SetBuffer(GLenum target, std::optional<BoundBuffer>& current, uint32_t slot, const BufferRange& range);
			// Returns false if nothing can be drawn.
			[[nodiscard]] bool PrepareDraw(bool isIndexed);
			void CountTriangles(uint64_t vertices, uint64_t instances);

			OpenGLDevice& m_Device;
			RenderStatistics m_Statistics;
			State m_State;
			uint64_t m_SeenDeletions = 0;

			bool m_IsInPass = false;
			bool m_IsWindow = false;
			uint32_t m_TargetHeight = 0;

			// Copied from the pipeline, which may be destroyed before the next draw call.
			bool m_CanDraw = false;
			Engine::Topology m_Topology = Topology::Triangles;
			OpenGLId m_VertexArray = 0;
			size_t m_VertexBufferCount = 0;
			std::array<uint32_t, Pipeline::MaxVertexBuffers> m_Strides = {};

			// OpenGL stores these in the vertex array of the pipeline. Here they are independent,
			// so they are sent right before drawing.
			std::array<BoundBuffer, Pipeline::MaxVertexBuffers> m_VertexBuffers;
			uint32_t m_ChangedVertexBuffers = 0; // One bit per slot
			BoundBuffer m_IndexBuffer;
			IndexFormat m_IndexFormat = IndexFormat::UInt32;
			bool m_IsIndexBufferChanged = false;
	};

}

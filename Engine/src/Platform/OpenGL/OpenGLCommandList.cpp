// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Platform/OpenGL/OpenGLCommandList.h"
#include "Engine/Core/Assert.h"
#include "Platform/OpenGL/OpenGLDevice.h"

namespace Engine
{

	// Stores the new value and returns true if it is different from the old one.
	template <typename T>
	static bool Change(std::optional<T>& current, const T& value)
	{
		if (current == value)
			return false;
		current = value;
		return true;
	}

	static OpenGLId GetId(const BufferRange& range)
	{
		return range.Buffer ? static_cast<const OpenGLBuffer&>(*range.Buffer).GetId() : 0;
	}

	static uint64_t GetSize(const BufferRange& range)
	{
		if (!range.Buffer)
			return 0;
		return range.Size == BufferRange::WholeBuffer ? range.Buffer->GetSize() - range.Offset : range.Size;
	}

	void OpenGLCommandList::InvalidateState()
	{
		m_State = {};
		m_ChangedVertexBuffers = ~0u;
		m_IsIndexBufferChanged = true;
		m_CanDraw = false; // The pipeline must be set again.
	}

	void OpenGLCommandList::ForgetDeletedObjects()
	{
		const uint64_t deletions = m_Device.GetTracker().Deletions;
		if (deletions == m_SeenDeletions)
			return;
		m_SeenDeletions = deletions;
		m_State.Program.reset();
		m_State.VertexArray.reset();
		m_State.Textures = {};
		m_State.UniformBuffers = {};
		m_State.StorageBuffers = {};
		m_ChangedVertexBuffers = ~0u;
		m_IsIndexBufferChanged = true;
	}

	RenderStatistics OpenGLCommandList::TakeStatistics()
	{
		return std::exchange(m_Statistics, {});
	}

	void OpenGLCommandList::BeginRenderPass(const RenderPassDescription& pass)
	{
		ENGINE_CORE_ASSERT(!m_IsInPass, "Call EndRenderPass before the pass '{}' starts.", pass.Name);
		m_IsInPass = true;
		m_CanDraw = false;
		m_Statistics.RenderPasses++;
		m_Device.BeginPassTiming(pass.Name);
		glPushDebugGroup(GL_DEBUG_SOURCE_APPLICATION, 0, static_cast<GLsizei>(pass.Name.size()), pass.Name.data());

		const auto* target = static_cast<const OpenGLFramebuffer*>(pass.Target);
		m_IsWindow = !target;
		const glm::uvec2 size = target ? glm::uvec2(target->GetWidth(), target->GetHeight()) : m_Device.GetWindowSize();
		m_TargetHeight = size.y;
		glBindFramebuffer(GL_DRAW_FRAMEBUFFER, target ? target->GetId() : 0);

		// Our textures start with the top row, so that is how we draw into them. The window of
		// OpenGL starts with the bottom row. Depth goes from 0 to 1, as in all newer APIs.
		if (Change(m_State.UpperLeftOrigin, !m_IsWindow))
			glClipControl(m_IsWindow ? GL_LOWER_LEFT : GL_UPPER_LEFT, GL_ZERO_TO_ONE);
		// Shaders write linear colors. The GPU converts them if the image wants sRGB. The window
		// never does, because the last pass of the renderer already writes sRGB.
		SetCapability(m_State.SrgbTarget, GL_FRAMEBUFFER_SRGB, target && target->HasSrgbColor());
		SetCapability(m_State.Scissor, GL_SCISSOR_TEST, false);
		SetViewport(0, 0, size.x, size.y);
		Clear(pass);
	}

	void OpenGLCommandList::Clear(const RenderPassDescription& pass)
	{
		const auto* target = static_cast<const OpenGLFramebuffer*>(pass.Target);
		if (!target)
		{
			// Mesa ignores glClearNamedFramebuffer for the window in headless mode, where the
			// window has only one buffer.
			if (pass.Color == LoadOperation::Clear)
			{
				glClearColor(pass.ClearColor.r, pass.ClearColor.g, pass.ClearColor.b, pass.ClearColor.a);
				glClear(GL_COLOR_BUFFER_BIT);
			}
			return;
		}

		const OpenGLId id = target->GetId();
		const size_t colorCount = target->GetDescription().Colors.size();
		const bool hasDepth = target->GetDepth() != nullptr;

		if (pass.Color == LoadOperation::Clear)
		{
			for (size_t i = 0; i < colorCount; i++)
			{
				const auto index = static_cast<GLint>(i);
				if (target->GetColor(i)->GetFormat() == TextureFormat::R32UI)
				{
					constexpr std::array<GLuint, 4> zero = {};
					glClearNamedFramebufferuiv(id, GL_COLOR, index, zero.data());
				}
				else
				{
					const glm::vec4 color = i == 0 ? pass.ClearColor : glm::vec4(0.0f);
					glClearNamedFramebufferfv(id, GL_COLOR, index, &color.x);
				}
			}
		}
		else if (pass.Color == LoadOperation::Discard && colorCount > 0)
		{
			std::array<GLenum, Framebuffer::MaxColors> attachments = {};
			for (size_t i = 0; i < colorCount; i++)
				attachments[i] = GL_COLOR_ATTACHMENT0 + static_cast<GLenum>(i);
			glInvalidateNamedFramebufferData(id, static_cast<GLsizei>(colorCount), attachments.data());
		}

		if (hasDepth && pass.Depth == LoadOperation::Clear)
		{
			// OpenGL clears only what the current state may write.
			SetDepthWrite(true);
			glClearNamedFramebufferfv(id, GL_DEPTH, 0, &pass.ClearDepth);
		}
		else if (hasDepth && pass.Depth == LoadOperation::Discard)
		{
			constexpr GLenum attachment = GL_DEPTH_ATTACHMENT;
			glInvalidateNamedFramebufferData(id, 1, &attachment);
		}
	}

	void OpenGLCommandList::EndRenderPass()
	{
		ENGINE_CORE_ASSERT(m_IsInPass, "BeginRenderPass is missing.");
		m_IsInPass = false;
		m_CanDraw = false;
		glPopDebugGroup();
		m_Device.EndPassTiming();
	}

	void OpenGLCommandList::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
	{
		const uint32_t bottom = m_IsWindow ? m_TargetHeight - y - height : y;
		glViewport(
			static_cast<GLint>(x), static_cast<GLint>(bottom), static_cast<GLsizei>(width),
			static_cast<GLsizei>(height));
	}

	void OpenGLCommandList::SetScissor(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
	{
		SetCapability(m_State.Scissor, GL_SCISSOR_TEST, true);
		const uint32_t bottom = m_IsWindow ? m_TargetHeight - y - height : y;
		glScissor(
			static_cast<GLint>(x), static_cast<GLint>(bottom), static_cast<GLsizei>(width),
			static_cast<GLsizei>(height));
	}

	void OpenGLCommandList::SetCapability(std::optional<bool>& current, GLenum capability, bool enabled)
	{
		if (!Change(current, enabled))
			return;
		if (enabled)
			glEnable(capability);
		else
			glDisable(capability);
	}

	void OpenGLCommandList::SetDepthWrite(bool enabled)
	{
		if (Change(m_State.DepthWrite, enabled))
			glDepthMask(static_cast<GLboolean>(enabled));
	}

	void OpenGLCommandList::SetPipeline(const Pipeline& pipeline)
	{
		ENGINE_CORE_ASSERT(m_IsInPass, "SetPipeline works only inside a render pass.");
		ForgetDeletedObjects();

		const auto& next = static_cast<const OpenGLPipeline&>(pipeline);
		const PipelineDescription& description = next.GetDescription();
		m_CanDraw = next.GetShader().IsValid();
		if (!m_CanDraw)
			return; // The log already has the error of the compiler.

		bool isChanged = Change(m_State.Program, next.GetShader().GetProgram());
		if (isChanged)
			glUseProgram(next.GetShader().GetProgram());
		if (Change(m_State.VertexArray, next.GetVertexArray()))
		{
			glBindVertexArray(next.GetVertexArray());
			m_VertexArray = next.GetVertexArray();
			m_ChangedVertexBuffers = ~0u;
			m_IsIndexBufferChanged = true;
			isChanged = true;
		}
		m_Statistics.PipelineChanges += isChanged ? 1 : 0;

		m_Topology = description.Topology;
		m_VertexBufferCount = description.VertexBuffers.size();
		for (size_t i = 0; i < m_VertexBufferCount; i++)
			m_Strides[i] = description.VertexBuffers[i].Stride;

		if (Change(m_State.Cull, description.Cull))
		{
			if (description.Cull == Cull::None)
				glDisable(GL_CULL_FACE);
			else
			{
				glEnable(GL_CULL_FACE);
				glCullFace(description.Cull == Cull::Back ? GL_BACK : GL_FRONT);
			}
		}
		if (Change(m_State.Wireframe, description.IsWireframe))
			glPolygonMode(GL_FRONT_AND_BACK, description.IsWireframe ? GL_LINE : GL_FILL);

		// OpenGL writes depth only while the test is on.
		const bool needsDepth = description.DepthTest || description.DepthWrite;
		SetCapability(m_State.DepthTest, GL_DEPTH_TEST, needsDepth);
		if (needsDepth)
		{
			SetDepthWrite(description.DepthWrite);
			const Compare compare = description.DepthTest ? description.DepthCompare : Compare::Always;
			if (Change(m_State.DepthCompare, compare))
				glDepthFunc(ToOpenGL(compare));
		}

		SetCapability(m_State.DepthClamp, GL_DEPTH_CLAMP, description.DepthClamp);
		if (Change(m_State.DepthBias, std::pair(description.DepthBias, description.DepthBiasSlope)))
		{
			const bool hasBias = description.DepthBias != 0.0f || description.DepthBiasSlope != 0.0f;
			for (const GLenum mode : { GL_POLYGON_OFFSET_FILL, GL_POLYGON_OFFSET_LINE })
			{
				if (hasBias)
					glEnable(mode);
				else
					glDisable(mode);
			}
			// Far is 0, so moving away from the camera means a smaller depth.
			glPolygonOffset(-description.DepthBiasSlope, -description.DepthBias);
		}

		if (Change(m_State.Blend, description.Blend))
		{
			if (description.Blend == Blend::None)
				glDisable(GL_BLEND);
			else
				glEnable(GL_BLEND);

			if (description.Blend == Blend::Alpha)
				glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
			else if (description.Blend == Blend::PremultipliedAlpha)
				glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
			else if (description.Blend == Blend::Additive)
				glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE, GL_ZERO, GL_ONE);
		}
	}

	void OpenGLCommandList::SetBindGroup(const BindGroup& group)
	{
		ForgetDeletedObjects();
		for (const BindGroup::TextureBinding& binding : group.GetTextures())
		{
			const auto* texture = static_cast<const OpenGLTexture*>(binding.Texture.get());
			const BoundTexture next = {
				texture ? texture->GetId() : 0,
				static_cast<const OpenGLSampler*>(binding.Sampler)->GetId(),
			};
			if (Change(m_State.Textures[binding.Slot], next))
			{
				glBindTextureUnit(binding.Slot, next.Id);
				glBindSampler(binding.Slot, next.Sampler);
			}
		}
		for (const BindGroup::BufferBinding& binding : group.GetUniformBuffers())
			SetBuffer(GL_UNIFORM_BUFFER, m_State.UniformBuffers[binding.Slot], binding.Slot, binding.Range);
		for (const BindGroup::BufferBinding& binding : group.GetStorageBuffers())
			SetBuffer(GL_SHADER_STORAGE_BUFFER, m_State.StorageBuffers[binding.Slot], binding.Slot, binding.Range);
	}

	void OpenGLCommandList::SetBuffer(
		GLenum target, std::optional<BoundBuffer>& current, uint32_t slot, const BufferRange& range)
	{
		const BoundBuffer next = { GetId(range), range.Offset, GetSize(range) };
		ENGINE_CORE_ASSERT(
			target != GL_UNIFORM_BUFFER || next.Size % 16 == 0,
			"The uniform buffer in slot {} has {} bytes, which is not a multiple of 16.", slot, next.Size);
		if (!Change(current, next))
			return;
		if (next.Id == 0)
			glBindBufferBase(target, slot, 0);
		else
			glBindBufferRange(
				target, slot, next.Id, static_cast<GLintptr>(next.Offset), static_cast<GLsizeiptr>(next.Size));
	}

	void OpenGLCommandList::SetUniformData(uint32_t slot, std::span<const std::byte> data)
	{
		ENGINE_CORE_ASSERT(slot < BindGroup::MaxBuffers);
		ForgetDeletedObjects();
		// A uniform block in a shader has a multiple of 16 bytes, and the range that we bind must
		// not be smaller.
		const TransientAllocation allocation = m_Device.AllocateTransient((data.size() + 15) / 16 * 16);
		const auto padding = std::ranges::copy(data, allocation.Data.begin()).out;
		std::fill(padding, allocation.Data.end(), std::byte(0));
		SetBuffer(GL_UNIFORM_BUFFER, m_State.UniformBuffers[slot], slot, allocation.Range);
	}

	void OpenGLCommandList::SetVertexBuffer(uint32_t slot, const BufferRange& range)
	{
		ENGINE_CORE_ASSERT(slot < Pipeline::MaxVertexBuffers);
		ForgetDeletedObjects();
		const BoundBuffer next = { GetId(range), range.Offset, GetSize(range) };
		if (m_VertexBuffers[slot] != next)
		{
			m_VertexBuffers[slot] = next;
			m_ChangedVertexBuffers |= 1u << slot;
		}
	}

	void OpenGLCommandList::SetIndexBuffer(const BufferRange& range, IndexFormat format)
	{
		ForgetDeletedObjects();
		const BoundBuffer next = { GetId(range), range.Offset, GetSize(range) };
		m_IsIndexBufferChanged |= m_IndexBuffer.Id != next.Id;
		m_IndexBuffer = next;
		m_IndexFormat = format;
	}

	bool OpenGLCommandList::PrepareDraw(bool isIndexed)
	{
		ENGINE_CORE_ASSERT(m_IsInPass, "Drawing works only inside a render pass.");
		if (!m_CanDraw)
			return false;

		for (uint32_t slot = 0; slot < m_VertexBufferCount; slot++)
		{
			if (!(m_ChangedVertexBuffers & (1u << slot)))
				continue;
			const BoundBuffer& buffer = m_VertexBuffers[slot];
			ENGINE_CORE_ASSERT(buffer.Id != 0, "The pipeline needs a vertex buffer in slot {}.", slot);
			glVertexArrayVertexBuffer(
				m_VertexArray, slot, buffer.Id, static_cast<GLintptr>(buffer.Offset),
				static_cast<GLsizei>(m_Strides[slot]));
			m_ChangedVertexBuffers &= ~(1u << slot);
		}
		if (isIndexed && m_IsIndexBufferChanged)
		{
			ENGINE_CORE_ASSERT(m_IndexBuffer.Id != 0, "DrawIndexed needs an index buffer.");
			glVertexArrayElementBuffer(m_VertexArray, m_IndexBuffer.Id);
			m_IsIndexBufferChanged = false;
		}
		m_Statistics.DrawCalls++;
		return true;
	}

	void OpenGLCommandList::CountTriangles(uint64_t vertices, uint64_t instances)
	{
		if (m_Topology == Topology::Triangles)
			m_Statistics.Triangles += vertices / 3 * instances;
		else if (m_Topology == Topology::TriangleStrip && vertices > 2)
			m_Statistics.Triangles += (vertices - 2) * instances;
	}

	void OpenGLCommandList::Draw(
		uint32_t vertexCount, uint32_t instanceCount, uint32_t firstVertex, uint32_t firstInstance)
	{
		if (vertexCount == 0 || instanceCount == 0 || !PrepareDraw(false))
			return;
		glDrawArraysInstancedBaseInstance(
			ToOpenGL(m_Topology), static_cast<GLint>(firstVertex), static_cast<GLsizei>(vertexCount),
			static_cast<GLsizei>(instanceCount), firstInstance);
		CountTriangles(vertexCount, instanceCount);
	}

	void OpenGLCommandList::DrawIndexed(const DrawIndexedArguments& arguments)
	{
		if (arguments.IndexCount == 0 || arguments.InstanceCount == 0 || !PrepareDraw(true))
			return;
		const bool isShort = m_IndexFormat == IndexFormat::UInt16;
		const uint64_t offset = m_IndexBuffer.Offset + arguments.FirstIndex * (isShort ? 2ull : 4ull);
		glDrawElementsInstancedBaseVertexBaseInstance(
			ToOpenGL(m_Topology), static_cast<GLsizei>(arguments.IndexCount),
			isShort ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT, reinterpret_cast<const void*>(offset),
			static_cast<GLsizei>(arguments.InstanceCount), arguments.VertexOffset, arguments.FirstInstance);
		CountTriangles(arguments.IndexCount, arguments.InstanceCount);
	}

	void OpenGLCommandList::DrawIndexedIndirect(const BufferRange& arguments, uint32_t drawCount, uint64_t triangles)
	{
		if (drawCount == 0 || !PrepareDraw(true))
			return;
		ENGINE_CORE_ASSERT(m_IndexBuffer.Offset == 0, "Put the offset of the index buffer into FirstIndex.");
		glBindBuffer(GL_DRAW_INDIRECT_BUFFER, GetId(arguments));
		glMultiDrawElementsIndirect(
			ToOpenGL(m_Topology), m_IndexFormat == IndexFormat::UInt16 ? GL_UNSIGNED_SHORT : GL_UNSIGNED_INT,
			reinterpret_cast<const void*>(arguments.Offset), static_cast<GLsizei>(drawCount), 0);
		m_Statistics.Triangles += triangles;
	}

}

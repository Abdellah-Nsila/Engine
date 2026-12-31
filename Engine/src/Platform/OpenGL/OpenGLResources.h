// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#pragma once

#include "Engine/RHI/Buffer.h"
#include "Engine/RHI/Framebuffer.h"
#include "Engine/RHI/Pipeline.h"
#include "Engine/RHI/Shader.h"
#include "Engine/RHI/Texture.h"

#include "Platform/OpenGL/OpenGLCommon.h"

namespace Engine
{

	// Shared by the device and everything that it created.
	struct OpenGLTracker
	{
			int64_t Objects = 0;
			int64_t Bytes = 0;
			// OpenGL gives the numbers of deleted objects to new ones. When this counter
			// changes, a remembered number may mean something else.
			uint64_t Deletions = 0;
			bool IsDeviceAlive = true;

			void Add(uint64_t bytes = 0)
			{
				Objects++;
				Bytes += static_cast<int64_t>(bytes);
			}

			// Returns false if the device is gone. Its objects are gone too, and calling the
			// driver would crash.
			[[nodiscard]] bool Remove(uint64_t bytes = 0)
			{
				Objects--;
				Bytes -= static_cast<int64_t>(bytes);
				Deletions++;
				return IsDeviceAlive;
			}
	};

	class OpenGLBuffer final : public Buffer
	{
		public:
			// A mapped buffer stays visible to the processor, for data that changes every frame.
			OpenGLBuffer(
				BufferDescription description, std::span<const std::byte> data, bool isMapped,
				Ref<OpenGLTracker> tracker);
			~OpenGLBuffer() override;

			void Write(std::span<const std::byte> data, uint64_t offset) override;
			void Read(std::span<std::byte> data, uint64_t offset) const override;

			[[nodiscard]] OpenGLId GetId() const { return m_Id; }
			[[nodiscard]] std::span<std::byte> GetMappedMemory() const { return m_Mapped; }

		private:
			OpenGLId m_Id = 0;
			std::span<std::byte> m_Mapped;
			Ref<OpenGLTracker> m_Tracker;
	};

	class OpenGLTexture final : public Texture
	{
		public:
			OpenGLTexture(TextureDescription description, Ref<OpenGLTracker> tracker);
			~OpenGLTexture() override;

			void Write(std::span<const std::byte> pixels, uint32_t mip, uint32_t layer) override;
			void GenerateMipmaps() override;
			std::vector<std::byte> Read(uint32_t mip, uint32_t layer) const override;
			uint64_t GetNativeHandle() const override;

			[[nodiscard]] OpenGLId GetId() const { return m_Id; }

		private:
			OpenGLId m_Id = 0;
			mutable OpenGLId m_EncodedView = 0; // Created when it is needed.
			Ref<OpenGLTracker> m_Tracker;
	};

	class OpenGLSampler final : public Sampler
	{
		public:
			explicit OpenGLSampler(const SamplerDescription& description);
			~OpenGLSampler() override;

			[[nodiscard]] OpenGLId GetId() const { return m_Id; }

		private:
			OpenGLId m_Id = 0;
	};

	class OpenGLShader final : public Shader
	{
		public:
			OpenGLShader(const ShaderSource& source, Ref<OpenGLTracker> tracker);
			~OpenGLShader() override;

			bool Compile(const ShaderSource& source) override;
			bool IsValid() const override { return m_Program != 0; }

			[[nodiscard]] OpenGLId GetProgram() const { return m_Program; }

		private:
			OpenGLId m_Program = 0;
			Ref<OpenGLTracker> m_Tracker;
	};

	class OpenGLPipeline final : public Pipeline
	{
		public:
			OpenGLPipeline(PipelineDescription description, Ref<OpenGLTracker> tracker);
			~OpenGLPipeline() override;

			[[nodiscard]] const OpenGLShader& GetShader() const
			{
				return static_cast<const OpenGLShader&>(*m_Description.Shader);
			}
			[[nodiscard]] OpenGLId GetVertexArray() const { return m_VertexArray; }

		private:
			OpenGLId m_VertexArray = 0;
			Ref<OpenGLTracker> m_Tracker;
	};

	class OpenGLFramebuffer final : public Framebuffer
	{
		public:
			// Returns null if the driver cannot draw into this combination of images.
			static Ref<OpenGLFramebuffer> Create(const FramebufferDescription& description, Ref<OpenGLTracker> tracker);
			~OpenGLFramebuffer() override;

			[[nodiscard]] OpenGLId GetId() const { return m_Id; }
			[[nodiscard]] bool HasSrgbColor() const { return m_HasSrgbColor; }

		private:
			OpenGLFramebuffer(const FramebufferDescription& description, Ref<OpenGLTracker> tracker);

			OpenGLId m_Id = 0;
			bool m_HasSrgbColor = false;
			Ref<OpenGLTracker> m_Tracker;
	};

}

#include "enginepch.h"
#include "Engine/Core/Assert.h"
#include "Platform/OpenGL/OpenGLResources.h"

namespace Engine
{

	OpenGLPipeline::OpenGLPipeline(PipelineDescription description, Ref<OpenGLTracker> tracker)
		: Pipeline(std::move(description)), m_Tracker(std::move(tracker))
	{
		ENGINE_CORE_ASSERT(m_Description.Shader, "The pipeline '{}' has no shader.", m_Description.Name);

		// OpenGL needs a vertex array even when the shader reads no vertices.
		glCreateVertexArrays(1, &m_VertexArray);
		for (GLuint slot = 0; slot < m_Description.VertexBuffers.size(); slot++)
		{
			const VertexBufferLayout& layout = m_Description.VertexBuffers[slot];
			for (const VertexAttribute& attribute : layout.Attributes)
			{
				const OpenGLVertexFormat format = ToOpenGL(attribute.Format);
				glEnableVertexArrayAttrib(m_VertexArray, attribute.Location);
				if (format.IsInteger)
					glVertexArrayAttribIFormat(
						m_VertexArray, attribute.Location, format.Count, format.Type, attribute.Offset);
				else
					glVertexArrayAttribFormat(
						m_VertexArray, attribute.Location, format.Count, format.Type,
						static_cast<GLboolean>(format.IsNormalized), attribute.Offset);
				glVertexArrayAttribBinding(m_VertexArray, attribute.Location, slot);
			}
			glVertexArrayBindingDivisor(m_VertexArray, slot, layout.IsPerInstance ? 1 : 0);
		}
		SetDebugName(GL_VERTEX_ARRAY, m_VertexArray, m_Description.Name);
		m_Tracker->Add();
	}

	OpenGLPipeline::~OpenGLPipeline()
	{
		if (m_Tracker->Remove())
			glDeleteVertexArrays(1, &m_VertexArray);
	}

}

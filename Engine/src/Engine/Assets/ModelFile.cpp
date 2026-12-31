// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Abdellah Nsila

#include "enginepch.h"
#include "Engine/Assets/ModelFile.h"
#include "Engine/Core/Log.h"
#include "Engine/Debug/Profile.h"

#include <map>
#include <unordered_set>

#include <fastgltf/core.hpp>
#include <fastgltf/glm_element_traits.hpp>
#include <fastgltf/tools.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>
#include <simdjson.h>

namespace Engine
{

	namespace
	{

		// Blender's file has the power of a lamp as watts per steradian. A white surface spreads
		// the light over a half sphere, which divides it by pi.
		constexpr float LightScale = glm::one_over_pi<float>();

		class ModelReader
		{
			public:
				ModelReader(
					const std::filesystem::path& path, fastgltf::Asset asset, std::vector<std::string> properties)
					: m_Folder(path.parent_path()), m_FileName(path.filename().string()), m_Asset(std::move(asset)),
					  m_Properties(std::move(properties))
				{
				}

				ModelFile Read()
				{
					ReportMissingFeatures();
					for (const fastgltf::Material& material : m_Asset.materials)
						m_Model.Surfaces.push_back(ReadMaterial(material));
					for (const fastgltf::Mesh& mesh : m_Asset.meshes)
						ReadMesh(mesh);
					if (!m_Asset.scenes.empty())
					{
						const size_t scene = m_Asset.defaultScene.value_or(0);
						for (const size_t node : m_Asset.scenes[scene].nodeIndices)
							ReadNode(node, ModelFile::None);
					}
					return std::move(m_Model);
				}

			private:
				// The arguments of AddPicture
				using PictureKey = std::tuple<size_t, bool, size_t, bool>;
				static constexpr size_t NoImage = ~size_t(0);

				template <typename... Args>
				void Warn([[maybe_unused]] std::format_string<Args...> format, [[maybe_unused]] Args&&... args) const
				{
					ENGINE_CORE_WARN("'{}': {}", m_FileName, std::format(format, std::forward<Args>(args)...));
				}

				void ReportMissingFeatures() const
				{
					if (!m_Asset.skins.empty())
						Warn("skeletons are not supported yet. The mesh keeps its first pose.");
					else if (!m_Asset.animations.empty())
						Warn("animations are not supported yet.");
				}

				// Two objects with the same name would be the same asset.
				std::string MakeUnique(std::string name, const char* fallback, std::unordered_set<std::string>& names)
				{
					if (name.empty())
						name = fallback;
					std::ranges::replace(name, '/', '_'); // The handles use it as a separator.
					std::string result = name;
					for (int i = 2; !names.insert(result).second; i++)
						result = std::format("{} {}", name, i);
					return result;
				}

				// ---- Images ----------------------------------------------------------------

				std::optional<Image> DecodeImage(size_t index)
				{
					const fastgltf::Image& image = m_Asset.images[index];
					// A file next to the model. If it is missing, everything else still works.
					const auto* file = std::get_if<fastgltf::sources::URI>(&image.data);
					if (file && file->uri->isLocalPath())
						return Image::Load(m_Folder / file->uri->fspath(), 4);

					const std::string name = std::format("{}/{}", m_FileName, image.name);
					std::span<const std::byte> bytes;
					if (const auto* view = std::get_if<fastgltf::sources::BufferView>(&image.data))
						bytes = fastgltf::DefaultBufferDataAdapter()(m_Asset, view->bufferViewIndex);
					else if (const auto* array = std::get_if<fastgltf::sources::Array>(&image.data))
						bytes = { array->bytes.data(), array->bytes.size() };
					else if (const auto* vector = std::get_if<fastgltf::sources::Vector>(&image.data))
						bytes = vector->bytes;
					if (bytes.empty())
					{
						Warn("the image '{}' is missing.", image.name);
						return std::nullopt;
					}
					return Image::Decode(bytes, name, 4);
				}

				// The red channel of a surface image says how much light reaches corners. It can be
				// in an image of its own.
				void AddOcclusion(Image& image, size_t occlusionIndex)
				{
					const std::optional<Image> occlusion = DecodeImage(occlusionIndex);
					if (!occlusion)
						return;
					for (uint32_t y = 0; y < image.GetHeight(); y++)
					{
						for (uint32_t x = 0; x < image.GetWidth(); x++)
						{
							const uint32_t fromX = x * occlusion->GetWidth() / image.GetWidth();
							const uint32_t fromY = y * occlusion->GetHeight() / image.GetHeight();
							image.GetPixel(x, y)[0] = occlusion->GetPixel(fromX, fromY)[0];
						}
					}
				}

				int AddPicture(
					size_t imageIndex, bool isColor, size_t occlusionIndex = NoImage, bool isOnlyOcclusion = false)
				{
					const PictureKey key = { imageIndex, isColor, occlusionIndex, isOnlyOcclusion };
					if (const auto found = m_PictureNumbers.find(key); found != m_PictureNumbers.end())
						return found->second;
					std::optional<Image> image = DecodeImage(imageIndex);
					int number = ModelFile::None;
					if (image)
					{
						if (occlusionIndex != NoImage && occlusionIndex != imageIndex)
							AddOcclusion(*image, occlusionIndex);
						if (isOnlyOcclusion) // Green and blue would change the roughness and the metal.
						{
							for (size_t i = 0; i < image->GetPixels().size(); i += 4)
								image->GetPixels()[i + 1] = image->GetPixels()[i + 2] = 255;
						}
						number = static_cast<int>(m_Model.Pictures.size());
						m_Model.Pictures.push_back(
							{ std::string(m_Asset.images[imageIndex].name), std::move(*image), isColor });
					}
					m_PictureNumbers.emplace(key, number);
					return number;
				}

				size_t FindImage(const fastgltf::TextureInfo& info)
				{
					if (info.texCoordIndex != 0)
						Warn("an image uses the second UV map, but the engine has only one.");
					const fastgltf::Texture& texture = m_Asset.textures[info.textureIndex];
					if (texture.imageIndex)
						return *texture.imageIndex;
					Warn("an image has an unknown format. Use PNG or JPEG.");
					return NoImage;
				}

				// ---- Materials -------------------------------------------------------------

				ModelFile::Surface ReadMaterial(const fastgltf::Material& source)
				{
					ModelFile::Surface surface;
					Material& material = surface.Values;
					const auto toVec3 = [](const auto& v) { return glm::vec3(v.x(), v.y(), v.z()); };
					const fastgltf::PBRData& pbr = source.pbrData;

					material.Name = MakeUnique(std::string(source.name), "Material", m_MaterialNames);
					material.BaseColor = glm::vec4(
						pbr.baseColorFactor.x(), pbr.baseColorFactor.y(), pbr.baseColorFactor.z(),
						pbr.baseColorFactor.w());
					material.Metallic = pbr.metallicFactor;
					material.Roughness = pbr.roughnessFactor;
					material.Emissive = toVec3(source.emissiveFactor) * float(source.emissiveStrength);
					material.AlphaCutoff = source.alphaCutoff;
					material.IsDoubleSided = source.doubleSided;
					material.IsUnlit = source.unlit;
					switch (source.alphaMode)
					{
						case fastgltf::AlphaMode::Opaque: material.Alpha = AlphaMode::Opaque; break;
						case fastgltf::AlphaMode::Mask: material.Alpha = AlphaMode::Mask; break;
						case fastgltf::AlphaMode::Blend: material.Alpha = AlphaMode::Blend; break;
					}
					if (source.clearcoat)
					{
						material.Clearcoat = source.clearcoat->clearcoatFactor;
						material.ClearcoatRoughness = source.clearcoat->clearcoatRoughnessFactor;
					}

					if (pbr.baseColorTexture)
					{
						const fastgltf::TextureInfo& info = *pbr.baseColorTexture;
						surface.BaseColorImage = AddPictureOf(info, true);
						if (info.transform)
						{
							material.UVScale = { info.transform->uvScale.x(), info.transform->uvScale.y() };
							material.UVOffset = { info.transform->uvOffset.x(), info.transform->uvOffset.y() };
						}
					}
					if (source.emissiveTexture)
						surface.EmissiveImage = AddPictureOf(*source.emissiveTexture, true);
					if (source.normalTexture)
					{
						surface.NormalImage = AddPictureOf(*source.normalTexture, false);
						material.NormalStrength = source.normalTexture->scale;
					}
					ReadSurfaceImage(source, surface);
					return surface;
				}

				int AddPictureOf(const fastgltf::TextureInfo& info, bool isColor)
				{
					const size_t image = FindImage(info);
					return image == NoImage ? ModelFile::None : AddPicture(image, isColor);
				}

				void ReadSurfaceImage(const fastgltf::Material& source, ModelFile::Surface& surface)
				{
					const size_t occlusion = source.occlusionTexture ? FindImage(*source.occlusionTexture) : NoImage;
					surface.Values.OcclusionStrength =
						occlusion == NoImage ? 0.0f : float(source.occlusionTexture->strength);
					if (source.pbrData.metallicRoughnessTexture)
					{
						const size_t image = FindImage(*source.pbrData.metallicRoughnessTexture);
						if (image != NoImage)
							surface.SurfaceImage = AddPicture(image, false, occlusion);
					}
					else if (occlusion != NoImage)
						surface.SurfaceImage = AddPicture(occlusion, false, occlusion, true);
				}

				// ---- Meshes ----------------------------------------------------------------

				// Damaged files can point outside of their data.
				bool IsReadable(const fastgltf::Accessor& accessor) const
				{
					if (!accessor.bufferViewIndex)
						return accessor.sparse.has_value();
					const fastgltf::BufferView& view = m_Asset.bufferViews[*accessor.bufferViewIndex];
					const size_t size = fastgltf::getElementByteSize(accessor.type, accessor.componentType);
					const size_t stride = view.byteStride.value_or(size);
					return accessor.count > 0 &&
						   accessor.byteOffset + stride * (accessor.count - 1) + size <= view.byteLength &&
						   view.byteOffset + view.byteLength <= m_Asset.buffers[view.bufferIndex].byteLength;
				}

				// Calls function(vertex, value) for each vertex. False if the mesh has no such values.
				template <typename T, typename Function>
				bool ReadAttribute(
					const fastgltf::Primitive& primitive, std::string_view name, std::span<MeshVertex> vertices,
					Function&& function)
				{
					const auto attribute = primitive.findAttribute(name);
					if (attribute == primitive.attributes.cend())
						return false;
					const fastgltf::Accessor& accessor = m_Asset.accessors[attribute->accessorIndex];
					if (accessor.type != fastgltf::ElementTraits<T>::type || !IsReadable(accessor) ||
						accessor.count != vertices.size())
						return false;
					fastgltf::iterateAccessorWithIndex<T>(
						m_Asset, accessor, [&](const T& value, size_t index) { function(vertices[index], value); });
					return true;
				}

				void ReadMesh(const fastgltf::Mesh& source)
				{
					ModelFile::Shape shape;
					shape.Name = MakeUnique(std::string(source.name), "Mesh", m_MeshNames);
					for (const fastgltf::Primitive& primitive : source.primitives)
						ReadPrimitive(primitive, shape);
					if (shape.Data.Indices.empty())
						Warn("the mesh '{}' has no triangles.", shape.Name);
					m_Model.Shapes.push_back(std::move(shape));
				}

				void ReadPrimitive(const fastgltf::Primitive& primitive, ModelFile::Shape& shape)
				{
					const auto position = primitive.findAttribute("POSITION");
					if (primitive.type != fastgltf::PrimitiveType::Triangles || !primitive.indicesAccessor ||
						position == primitive.attributes.cend())
					{
						Warn("a part of the mesh '{}' has no triangles and is left out.", shape.Name);
						return;
					}
					const fastgltf::Accessor& indices = m_Asset.accessors[*primitive.indicesAccessor];
					const size_t vertexCount = m_Asset.accessors[position->accessorIndex].count;

					MeshData part;
					part.Vertices.resize(vertexCount);
					const std::span<MeshVertex> vertices = part.Vertices;
					bool isValid = IsReadable(indices) && indices.type == fastgltf::AccessorType::Scalar &&
								   indices.componentType != fastgltf::ComponentType::Float &&
								   ReadAttribute<glm::vec3>(
									   primitive, "POSITION", vertices,
									   [](MeshVertex& vertex, const glm::vec3& value) { vertex.Position = value; });
					if (isValid)
					{
						fastgltf::iterateAccessor<uint32_t>(
							m_Asset, indices, [&](uint32_t index) { part.Indices.push_back(index); });
						isValid = std::ranges::all_of(part.Indices, [&](uint32_t i) { return i < vertexCount; });
					}
					part.Indices.resize(part.Indices.size() / 3 * 3);
					if (!isValid || part.Indices.empty())
					{
						Warn("a part of the mesh '{}' is damaged and is left out.", shape.Name);
						return;
					}

					ReadAttribute<glm::vec2>(
						primitive, "TEXCOORD_0", vertices,
						[](MeshVertex& vertex, const glm::vec2& value) { vertex.UV = value; });
					if (!ReadAttribute<glm::vec4>(
							primitive, "COLOR_0", vertices,
							[](MeshVertex& vertex, const glm::vec4& value) { vertex.Color = value; }))
						ReadAttribute<glm::vec3>(
							primitive, "COLOR_0", vertices,
							[](MeshVertex& vertex, const glm::vec3& value) { vertex.Color = glm::vec4(value, 1.0f); });
					if (!ReadAttribute<glm::vec3>(
							primitive, "NORMAL", vertices,
							[](MeshVertex& vertex, const glm::vec3& value) { vertex.Normal = value; }))
						part.CalculateNormals();
					if (!ReadAttribute<glm::vec4>(
							primitive, "TANGENT", vertices,
							[](MeshVertex& vertex, const glm::vec4& value) { vertex.Tangent = value; }))
						part.CalculateTangents();

					const int surface =
						primitive.materialIndex ? static_cast<int>(*primitive.materialIndex) : ModelFile::None;
					const auto found = std::ranges::find(shape.Surfaces, surface);
					const auto material = static_cast<uint32_t>(found - shape.Surfaces.begin());
					if (found == shape.Surfaces.end())
						shape.Surfaces.push_back(surface);
					shape.Data.Append(part, glm::mat4(1.0f), material);
				}

				// ---- Objects ---------------------------------------------------------------

				void ReadNode(size_t index, int parent)
				{
					// A damaged file could contain an object that is its own parent.
					if (!m_ReadNodes.insert(index).second)
						return;
					const fastgltf::Node& node = m_Asset.nodes[index];
					ModelFile::Object object;
					object.Name = node.name.empty() ? std::format("Object {}", index) : std::string(node.name);
					object.Parent = parent;
					if (const auto* place = std::get_if<fastgltf::TRS>(&node.transform))
					{
						const auto& [position, rotation, scale] = *place;
						object.Transform.Position = { position.x(), position.y(), position.z() };
						object.Transform.Rotation =
							glm::normalize(glm::quat(rotation.w(), rotation.x(), rotation.y(), rotation.z()));
						object.Transform.Scale = { scale.x(), scale.y(), scale.z() };
					}
					if (node.meshIndex && !m_Model.Shapes[*node.meshIndex].Data.Indices.empty())
						object.Shape = static_cast<int>(*node.meshIndex);
					if (node.lightIndex)
						ReadLight(m_Asset.lights[*node.lightIndex], object);
					if (node.cameraIndex)
					{
						const auto& camera = m_Asset.cameras[*node.cameraIndex].camera;
						if (const auto* view = std::get_if<fastgltf::Camera::Perspective>(&camera))
							object.Camera = CameraComponent{ .FieldOfView = view->yfov,
															 .NearPlane = std::max(view->znear, 0.001f) };
						else
							Warn("the camera '{}' is orthographic, which the engine only has in 2D.", object.Name);
					}
					if (index < m_Properties.size())
						object.Properties = m_Properties[index];

					const auto number = static_cast<int>(m_Model.Objects.size());
					m_Model.Objects.push_back(std::move(object));
					for (const size_t child : node.children)
						ReadNode(child, number);
				}

				static void ReadLight(const fastgltf::Light& light, ModelFile::Object& object)
				{
					const glm::vec3 color = { light.color.x(), light.color.y(), light.color.z() };
					const float intensity = light.intensity * LightScale;
					// Without a limit, the light ends where it is too weak to see.
					const float range =
						light.range ? float(*light.range) : std::max(std::sqrt(intensity / 0.02f), 1.0f);
					switch (light.type)
					{
						case fastgltf::LightType::Directional:
							object.SunLight = SunLightComponent{ .Color = color, .Intensity = intensity };
							break;
						case fastgltf::LightType::Point:
							object.PointLight =
								PointLightComponent{ .Color = color, .Intensity = intensity, .Range = range };
							break;
						case fastgltf::LightType::Spot:
							object.SpotLight = SpotLightComponent{
								.Color = color,
								.Intensity = intensity,
								.Range = range,
								.InnerAngle = light.innerConeAngle ? float(*light.innerConeAngle) : 0.0f,
								.OuterAngle =
									light.outerConeAngle ? float(*light.outerConeAngle) : glm::quarter_pi<float>(),
							};
							break;
					}
				}

				std::filesystem::path m_Folder;
				std::string m_FileName;
				fastgltf::Asset m_Asset;
				std::vector<std::string> m_Properties; // For each node
				ModelFile m_Model;
				std::map<PictureKey, int> m_PictureNumbers;
				std::unordered_set<size_t> m_ReadNodes;
				std::unordered_set<std::string> m_MeshNames;
				std::unordered_set<std::string> m_MaterialNames;
		};

		void SaveProperties(
			simdjson::dom::object* extras, std::size_t index, fastgltf::Category category, void* userPointer)
		{
			if (category != fastgltf::Category::Nodes)
				return;
			auto& properties = *static_cast<std::vector<std::string>*>(userPointer);
			properties.resize(std::max(properties.size(), index + 1));
			properties[index] = simdjson::to_string(*extras);
		}

	}

	std::optional<ModelFile> ModelFile::Read(const std::filesystem::path& path)
	{
		ENGINE_PROFILE_FUNCTION();
		using fastgltf::Extensions;
		using fastgltf::Options;
		auto data = fastgltf::GltfDataBuffer::FromPath(path);
		if (data.error() != fastgltf::Error::None)
		{
			ENGINE_CORE_ERROR("Could not open '{}'.", path.string());
			return std::nullopt;
		}

		std::vector<std::string> properties;
		fastgltf::Parser parser(
			Extensions::KHR_texture_transform | Extensions::KHR_lights_punctual | Extensions::KHR_materials_clearcoat |
			Extensions::KHR_materials_emissive_strength | Extensions::KHR_materials_unlit |
			Extensions::KHR_materials_ior | Extensions::KHR_materials_specular | Extensions::KHR_mesh_quantization);
		parser.setUserPointer(&properties);
		parser.setExtrasParseCallback(SaveProperties);
		auto asset = parser.loadGltf(
			data.get(), path.parent_path(),
			Options::LoadExternalBuffers | Options::GenerateMeshIndices | Options::DecomposeNodeMatrices);
		fastgltf::Error error = asset.error();
		if (error == fastgltf::Error::None)
			error = fastgltf::validate(asset.get());
		if (error != fastgltf::Error::None)
		{
			ENGINE_CORE_ERROR("Could not read the model '{}': {}", path.string(), fastgltf::getErrorMessage(error));
			return std::nullopt;
		}
		return ModelReader(path, std::move(asset.get()), std::move(properties)).Read();
	}

}

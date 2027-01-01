/*
 * src/Scenes/SceneMetaData.cpp
 * This file is part of Emeraude-Engine
 *
 * Copyright (C) 2010-2026 - Sébastien Léon Claude Christian Bémelmans "LondNoir" <londnoir@gmail.com>
 *
 * Emeraude-Engine is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 3 of the License, or (at your option) any later version.
 *
 * Emeraude-Engine is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with Emeraude-Engine; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 *
 * Complete project and additional information can be found at :
 * https://github.com/EmeraudeEngine/emeraude-engine
 *
 * --- THIS IS AUTOMATICALLY GENERATED, DO NOT CHANGE ---
 */

#include "SceneMetaData.hpp"

/* STL inclusions. */
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <span>
#include <unordered_map>
#include <utility>

/* Local inclusions. */
#include "BindlessTextureSet.hpp"
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "GPUMeshMetaData.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Material/GPURTMaterialData.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/SkinnedGeometryProcessor.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "RayTableLayout.hpp"
#include "Scenes/RenderBatch.hpp"
#include "Tracer.hpp"
#include "Vulkan/AccelerationStructure.hpp"
#include "Vulkan/AccelerationStructureBuilder.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/ShaderStorageBufferObject.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace EmEn::Scenes
{
	using namespace Graphics;
	using namespace Vulkan;

	namespace
	{
		/* What the float of a slot holds for a texture the table of textures has not got: the bits of
		 * BindlessTextureSet's refusal, and of ViewSea::NoTexture. */
		constexpr uint32_t NoArraySlot{0xFFFFFFFFU};

		/* The ray tables in floats. */
		constexpr size_t MaxRayTableFloats{RayTableLayout::MaxWords * 4};
	}

	SceneMetaData::SceneMetaData (const std::shared_ptr< Device > & device, AccelerationStructureBuilder * accelerationStructureBuilder, DeferredDestructor * deferredDestructor) noexcept
		: m_device(device),
		m_accelerationStructureBuilder(accelerationStructureBuilder),
		m_deferredDestructor(deferredDestructor)
	{
		/* NOTE: The acceleration structure builder is owned by the Renderer (single shared
		 * instance) and is null when RT is unavailable/disabled. SceneMetaData only borrows it for
		 * TLAS building and buffer device addresses; it does NOT own it and must not destroy it. */
	}

	SceneMetaData::~SceneMetaData ()
	{
		/* NOTE: A scene can be destroyed at runtime (scene switch) while frames are
		 * still in flight: route GPU-visible objects through the deferred destructor. */
		if ( m_deferredDestructor != nullptr )
		{
			for ( auto & meshSSBO : m_meshMetaDataSSBOs )
			{
				m_deferredDestructor->retireObject(std::move(meshSSBO));
			}

			for ( auto & materialSSBO : m_materialDataSSBOs )
			{
				m_deferredDestructor->retireObject(std::move(materialSSBO));
			}

			for ( auto & subGeometrySSBO : m_subGeometryDataSSBOs )
			{
				m_deferredDestructor->retireObject(std::move(subGeometrySSBO));
			}

			for ( auto & rayTableSSBO : m_rayTableSSBOs )
			{
				m_deferredDestructor->retireObject(std::move(rayTableSSBO));
			}
		}

		this->releaseAccelerationStructures();

		m_meshMetaDataSSBOs.clear();
		m_materialDataSSBOs.clear();
		m_subGeometryDataSSBOs.clear();
		m_rayTableSSBOs.clear();
	}

	bool
	SceneMetaData::initializePerFrameBuffers (uint32_t frameCount) noexcept
	{
		if ( m_accelerationStructureBuilder == nullptr )
		{
			return false;
		}

		const auto & device = m_device;

		m_meshMetaDataSSBOs.resize(frameCount);
		m_materialDataSSBOs.resize(frameCount);
		m_subGeometryDataSSBOs.resize(frameCount);
		m_rayTableSSBOs.resize(frameCount);

		for ( uint32_t i = 0; i < frameCount; ++i )
		{
			m_rayTableSSBOs[i] = std::make_unique< ShaderStorageBufferObject >(device, MaxRayTableFloats * sizeof(float));
			m_meshMetaDataSSBOs[i] = std::make_unique< ShaderStorageBufferObject >(device, MaxRTInstances * sizeof(GPUMeshMetaData));
			m_materialDataSSBOs[i] = std::make_unique< ShaderStorageBufferObject >(device, MaxRTMaterials * sizeof(Material::GPURTMaterialData));
			m_subGeometryDataSSBOs[i] = std::make_unique< ShaderStorageBufferObject >(device, MaxRTSubGeometries * sizeof(GPUSubGeometryData));

			if ( !m_meshMetaDataSSBOs[i]->createOnHardware() || !m_materialDataSSBOs[i]->createOnHardware() || !m_subGeometryDataSSBOs[i]->createOnHardware() || !m_rayTableSSBOs[i]->createOnHardware() )
			{
				Tracer::error(ClassId, "Failed to create RT SSBOs for frame-in-flight, mesh metadata and material data will be unavailable.");

				m_meshMetaDataSSBOs.clear();
				m_materialDataSSBOs.clear();
				m_subGeometryDataSSBOs.clear();
				m_rayTableSSBOs.clear();

				return false;
			}
		}

		return true;
	}

	void
	SceneMetaData::rebuild (const RenderBatch::List & opaqueList, const RenderBatch::List & opaqueLightedList, BindlessTextureSet * bindlessTextureSet, uint32_t frameIndex, uint32_t readStateIndex, const Base::Math::Vector< 3, float > & cameraPosition, const Graphics::ViewSea & sea) noexcept
	{
		if ( m_accelerationStructureBuilder == nullptr )
		{
			return;
		}

		/* Reuse persistent collection structures (clear but keep allocated memory). */
		m_rebuildInstances.clear();
		m_rebuildMeshEntries.clear();
		m_rebuildSubGeometryEntries.clear();
		m_rebuildMaterialMap.clear();
		m_rebuildMaterialEntries.clear();
		m_pendingSkinnedInstances.clear();
		m_pendingReadStateIndex = readStateIndex;

		this->beginRayTables(sea);

		auto & instances = m_rebuildInstances;
		auto & meshEntries = m_rebuildMeshEntries;
		auto & subGeometryEntries = m_rebuildSubGeometryEntries;
		auto & materialMap = m_rebuildMaterialMap;
		auto & materialEntries = m_rebuildMaterialEntries;

		/* Compute vertex attribute byte offsets from the flags of the buffer RAY TRACING reads — a
		 * heightfield's dedicated proxy, not its flat rendering patch (Geometry::Interface::rtVertexFlags()).
		 * Layout order: Position(3) → TangentSpace(9) or Normal(3) → PrimaryUV(2/3) → ... */
		const auto computeNormalByteOffset = [] (const Geometry::Interface * geometry) -> uint32_t {
			const auto flags = geometry->rtVertexFlags();

			/* Position = 3 floats. */
			uint32_t offset = 3;

			/* When tangent space is enabled, layout is Position(3) → Tangent(3) → Bitangent(3) → Normal(3).
			 * Skip Tangent + Bitangent to reach Normal. */
			if ( (flags & Geometry::EnableTangentSpace) != 0U )
			{
				offset += 6;
			}

			return offset * static_cast< uint32_t >(sizeof(float));
		};

		const auto computeUVByteOffset = [] (const Geometry::Interface * geometry) -> uint32_t {
			const auto flags = geometry->rtVertexFlags();

			/* Position = 3 floats. */
			uint32_t offset = 3;

			/* TangentSpace (9 floats) overrides Normal (3 floats). */
			if ( (flags & Geometry::EnableTangentSpace) != 0U )
			{
				offset += 9;
			}
			else if ( (flags & Geometry::EnableNormal) != 0U )
			{
				offset += 3;
			}

			return offset * static_cast< uint32_t >(sizeof(float));
		};

		/* Collect instances from a render list. */
		const auto collectFromList = [&] (const RenderBatch::List & renderList) {
			for ( const auto & batch : renderList.batches() )
			{
				const auto * renderable = batch.renderableInstance().renderable();

				if ( renderable == nullptr )
				{
					continue;
				}

				const auto * geometry = renderable->geometry(0);

				if ( geometry == nullptr )
				{
					continue;
				}

				/* Skinned geometry takes the per-INSTANCE path: a static BLAS would freeze
				 * the bind pose at the mesh node's scale (see the guard in
				 * Geometry::Interface::buildAccelerationStructure()), so each instance owns
				 * a refit-able BLAS fed by its compute-skinned mirror buffer — two instances
				 * sharing the mesh have different poses, hence per instance, like the bone
				 * matrices SSBO. The refit itself is recorded by recordTLASBuild(). */
				const bool isSkinned = geometry->influenceEnabled();
				const AccelerationStructure * blas = nullptr;

				if ( isSkinned )
				{
					auto * mutableInstance = const_cast< RenderableInstance::Abstract * >(&batch.renderableInstance());

					if ( !mutableInstance->createRTSkinnedGeometryResources(*m_accelerationStructureBuilder, *geometry) )
					{
						/* Not refit-able (no bone matrices SSBO yet, strip topology...):
						 * keep it OUT of the TLAS rather than showing a bind-pose statue. */
						continue;
					}

					blas = mutableInstance->rtSkinnedBLAS();

					m_pendingSkinnedInstances.emplace_back(batch.renderableInstance().shared_from_this());
				}
				else
				{
					blas = geometry->accelerationStructure();

					/* Build the BLAS on-demand for a geometry loaded before the RT builder was set,
					 * and REBUILD it for one that has replaced its vertex data since — an adaptive
					 * terrain whose sub-grid slid under the camera. The geometry cannot do it where
					 * the data changes (a worker thread), so it raises a flag and the rebuild lands
					 * here, on the frame path, where the old structure is retired. */
					if ( blas == nullptr || geometry->isAccelerationStructureStale() )
					{
						const_cast< Geometry::Interface * >(geometry)->buildAccelerationStructure();

						blas = geometry->accelerationStructure();

						if ( blas == nullptr )
						{
							continue;
						}
					}
				}

				/* Enforce instance limit. */
				if ( meshEntries.size() >= MaxRTInstances )
				{
					break;
				}

				/* --- Per-sub-geometry table ---
				 * One row per geometry OF THE BLAS, in BLAS order, so a hit's
				 * rayQueryGetIntersectionGeometryIndexEXT addresses it directly. The count and
				 * the order are the BLAS's, never the renderable's layer count: the two differ
				 * whenever a partition was declined (single sub-geometry, TriangleStrip CPU-index
				 * fallback) or whenever the geometry carries more groups than the renderable has
				 * materials.
				 * ⚠️ Every group is TRACED: a geometry never carries a group the rasterizer alone
				 * selects (until 2026-12-24 an animated sprite baked 120 coincident quads, one per
				 * frame slot, and a ray crossing it was handed up to 120 alpha-test candidates;
				 * Graphics::Renderable::SpriteResource::prepareGeometry()).
				 *
				 * Each row carries the geometry's FIRST INDEX — the BLAS was built with a
				 * primitiveOffset per geometry, so a hit shader must add it back before indexing
				 * the SHARED index buffer — and the material of that layer, which keeps a
				 * multi-layer mesh (palm trunk + alpha-test leaves) from aliasing its materials.
				 *
				 * Also tracks whether ANY sub-geometry is alpha-test, which triggers the
				 * FORCE_NO_OPAQUE TLAS instance flag (so the ray query receives candidate
				 * hits and the shader can sample the opacity texture). */
				const auto & skinnedRefitInputs = batch.renderableInstance().rtRefitInputs();
				const auto & staticFirstIndices = geometry->BLASGeometryFirstIndices();

				const auto BLASGeometryCount = std::max(1U, isSkinned ?
					static_cast< uint32_t >(skinnedRefitInputs.size()) :
					static_cast< uint32_t >(staticFirstIndices.size())
				);

				if ( subGeometryEntries.size() + BLASGeometryCount > MaxRTSubGeometries )
				{
					break;
				}

				const auto materialSlotCount = renderable->subGeometryCount();
				bool anyNonOpaque = false;

				/* --- Mesh metadata --- */
				const auto instanceIndex = static_cast< uint32_t >(meshEntries.size());

				GPUMeshMetaData meshMeta{};

				if ( const auto * VBO = geometry->rtVertexBufferObject(); VBO != nullptr )
				{
					/* Skinned instances: hit shading must fetch the CURRENT pose (normals,
					 * UVs at skinned positions), i.e. the mirror buffer — not the bind-pose
					 * VBO. Same layout, same stride, same attribute offsets. */
					meshMeta.vertexBufferAddress = isSkinned ?
						batch.renderableInstance().rtMirrorBufferAddress() :
						m_accelerationStructureBuilder->getBufferDeviceAddress(VBO->handle());
					meshMeta.vertexStride = VBO->vertexElementCount() * static_cast< uint32_t >(sizeof(float));
				}

				/* Use RT-specific triangle-list IBO when available (e.g. TriangleStrip converted),
				 * otherwise fall back to the native IBO. */
				const auto * RayTracingIBO = geometry->rtIndexBufferObject();

				if ( const auto * IBO = RayTracingIBO != nullptr ? RayTracingIBO : geometry->indexBufferObject(); IBO != nullptr )
				{
					meshMeta.indexBufferAddress = m_accelerationStructureBuilder->getBufferDeviceAddress(IBO->handle());
				}

				meshMeta.normalByteOffset = computeNormalByteOffset(geometry);
				meshMeta.primaryUVByteOffset = computeUVByteOffset(geometry);
				meshMeta.subGeometryCount = BLASGeometryCount;
				meshMeta.subGeometryTableOffset = static_cast< uint32_t >(subGeometryEntries.size());
				meshMeta.surfaceMasksOffset = this->surfaceMasksOffset(*geometry);

				for ( uint32_t subGeo = 0; subGeo < BLASGeometryCount; ++subGeo )
				{
					GPUSubGeometryData row{};

					if ( isSkinned )
					{
						row.firstIndex = subGeo < skinnedRefitInputs.size() ? skinnedRefitInputs[subGeo].firstIndex : 0;
					}
					else
					{
						row.firstIndex = subGeo < staticFirstIndices.size() ? staticFirstIndices[subGeo] : 0;
					}

					/* A BLAS geometry past the renderable's last material slot takes the first
					 * material. */
					const auto * subMaterial = renderable->material(subGeo < materialSlotCount ? subGeo : 0);

					if ( subMaterial != nullptr )
					{
						if ( auto it = materialMap.find(subMaterial); it != materialMap.end() )
						{
							row.materialIndex = it->second;
						}
						else if ( materialEntries.size() < MaxRTMaterials )
						{
							row.materialIndex = static_cast< uint32_t >(materialEntries.size());
							materialMap.emplace(subMaterial, row.materialIndex);

							Material::GPURTMaterialData rtMat{};
							subMaterial->exportRTMaterialData(rtMat);

							this->placeMaterialTable(rtMat, *subMaterial);

							materialEntries.emplace_back(rtMat);
						}

						/* ⚠️ A BLEND material counts too. A ray query cannot blend — it confirms a
						 * candidate or it does not — so a blended instance left OPAQUE reflects,
						 * shadows and occludes with its whole triangle, transparent texels
						 * included. Sponza's tree leaves are `alphaMode = BLEND`: its canopy
						 * reflected as a solid sheet and supplied 60 % of the foliage's luminance
						 * from the Reflections slot, against 4.5 % on the stone. Flagged
						 * FORCE_NO_OPAQUE, the shared rtCandidateIsSolid() cuts them out at
						 * RTBlendedCutoff. */
						if ( subMaterial->isAlphaTest() || subMaterial->isFlagEnabled(Material::BlendingEnabled) )
						{
							anyNonOpaque = true;
						}
					}

					subGeometryEntries.emplace_back(row);
				}

				meshEntries.emplace_back(meshMeta);

				/* --- TLAS instance --- */
				VkTransformMatrixKHR transform{};

				{
					/* Build the TLAS instance transform by combining the entity's world
					 * coordinates (position + rotation) with the renderable instance's LOCAL
					 * transform — the author's transformation matrix, then the mesh's uniform
					 * scale (RenderableInstance::Abstract::applyLocalTransformation(), the one
					 * composition the rasterizer uses too).
					 *
					 * Without this, the BLAS geometry remains at its raw object-space size
					 * in the acceleration structure, causing RT effects to trace against
					 * un-scaled geometry while the rasterizer renders the scaled version. */
					Base::Math::Matrix< 4, float > finalMatrix;

					if ( const auto * worldCoordinates = batch.worldCoordinates(); worldCoordinates != nullptr )
					{
						finalMatrix = worldCoordinates->getModelMatrix();
					}

					batch.renderableInstance().applyLocalTransformation(finalMatrix, readStateIndex);

					const auto * m = finalMatrix.data();

					/* Column-major 4x4 → Row-major 3x4 transpose. */
					transform.matrix[0][0] = m[0]; transform.matrix[0][1] = m[4]; transform.matrix[0][2] = m[8];  transform.matrix[0][3] = m[12];
					transform.matrix[1][0] = m[1]; transform.matrix[1][1] = m[5]; transform.matrix[1][2] = m[9];  transform.matrix[1][3] = m[13];
					transform.matrix[2][0] = m[2]; transform.matrix[2][1] = m[6]; transform.matrix[2][2] = m[10]; transform.matrix[2][3] = m[14];
				}

				TLASInstanceInput instance{};
				instance.blasDeviceAddress = blas->deviceAddress();
				instance.transform = transform;
				instance.instanceCustomIndex = instanceIndex;
				instance.mask = 0xFF;
				instance.shaderBindingTableRecordOffset = 0;
				instance.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;

				/* Force this instance non-opaque when ANY of its sub-geometry materials
				 * uses alpha-test, so the ray query receives candidate intersections
				 * (instead of auto-confirmed). The shader then samples the opacity
				 * texture per hit, and the alpha-test per-material flag determines
				 * whether to actually run the test or auto-accept. Materials without
				 * alpha-test on any sub-geometry keep the BLAS default opacity. */
				if ( anyNonOpaque )
				{
					instance.flags |= VK_GEOMETRY_INSTANCE_FORCE_NO_OPAQUE_BIT_KHR;
				}

				/* Sprite billboard rotation (CPU-side, per frame): the sprite's BLAS quad
				 * is a flat XY plane in object space — the rasterizer billboards it via
				 * vertex shader, but the RT pipeline only sees the BLAS geometry, so we
				 * must bake the face-camera rotation into the TLAS instance transform.
				 * Cylindrical billboard: only rotates around the vertical (Y) axis so the
				 * sprite stays upright regardless of camera elevation. Uniform scale and
				 * translation are preserved from the original transform. */
				if ( renderable->isSprite() )
				{
					auto & rm = instance.transform.matrix;

					/* Recover uniform scale from the first column's magnitude — sprites
					 * are always uniformly scaled via SpriteResource's UniformScale. */
					const float scale = std::sqrt((rm[0][0] * rm[0][0]) + (rm[1][0] * rm[1][0]) + (rm[2][0] * rm[2][0]));

					const float dx = cameraPosition[0] - rm[0][3];
					const float dz = cameraPosition[2] - rm[2][3];
					const float horizLen = std::sqrt((dx * dx) + (dz * dz));

					float fx = 0.0F;
					float fz = 0.0F;

					if ( horizLen > 0.0001F )
					{
						fx = dx / horizLen;
						fz = dz / horizLen;
					}
					else
					{
						/* Camera directly above/below the sprite — fall back to a default
						 * facing so the rotation matrix stays well-defined. */
						fx = 0.0F;
						fz = 1.0F;
					}

					/* RHS basis: col 1 (local +Y) preserved as world up axis,
					 * col 2 (local +Z, the sprite's normal) = forward_horiz,
					 * col 0 (local +X) = col 1 × col 2 = (fz, 0, -fx). */
					rm[0][0] = scale * fz;   rm[0][1] = 0.0F;	rm[0][2] = scale * fx;
					rm[1][0] = 0.0F;		  rm[1][1] = scale;	rm[1][2] = 0.0F;
					rm[2][0] = -scale * fx;  rm[2][1] = 0.0F;	rm[2][2] = scale * fz;
					/* Translation (column 3) intentionally preserved. */
				}

				instances.emplace_back(instance);
			}
		};

		collectFromList(opaqueList);
		collectFromList(opaqueLightedList);

		/* Log the TLAS content whenever the instance count changes — catches async-loaded
		 * renderables arriving late, and instantly answers "is X in the TLAS, where, at
		 * what scale?" (the exact questions of any missing-reflection investigation).
		 * The rebuild runs once PER RENDER TARGET and per-target exclusion lists make the
		 * count OSCILLATE (main view with the probe's subject, probe without it): comparing
		 * against the last TWO counts keeps the log silent on that steady A-B-A pattern
		 * while still firing on genuinely new content (measured: 8500+ spam lines in 25 s
		 * with a single-value comparison on ReflexionDebug's camera modes). */
		if ( instances.size() != m_lastTLASInstanceCounts[0] && instances.size() != m_lastTLASInstanceCounts[1] )
		{
			m_lastTLASInstanceCounts[1] = m_lastTLASInstanceCounts[0];
			m_lastTLASInstanceCounts[0] = instances.size();
		}
		else if ( instances.size() != m_lastTLASInstanceCounts[0] )
		{
			/* Known alternate value: keep the pair ordered (most recent first), silently. */
			std::swap(m_lastTLASInstanceCounts[0], m_lastTLASInstanceCounts[1]);
		}

		/* --- Resolve bindless texture indices for RT materials --- */
		if ( bindlessTextureSet != nullptr && !materialMap.empty() )
		{
			/* Reuse persistent set (clear but keep allocated memory). */
			m_rebuildActiveTextures.clear();

			auto & activeTextures = m_rebuildActiveTextures;

			for ( auto & [material, matIndex] : materialMap )
			{
				std::vector< Material::RTTextureSlot > slots;
				material->collectRTTextures(slots);

				auto & rtMat = materialEntries[matIndex];

				for ( const auto & [role, channel, texture] : slots )
				{
					if ( texture == nullptr )
					{
						continue;
					}

					const auto * texturePtr = texture.get();
					activeTextures.insert(texturePtr);

					/* Look up or register in the bindless texture manager. */
					uint32_t bindlessIndex = 0;

					if ( auto cacheIt = m_textureRegistrationCache.find(texturePtr); cacheIt != m_textureRegistrationCache.end() )
					{
						bindlessIndex = cacheIt->second;
					}
					else
					{
						bindlessIndex = bindlessTextureSet->registerTexture2D(texture);

						if ( bindlessIndex == UINT32_MAX )
						{
							continue;
						}

						m_textureRegistrationCache.emplace(texturePtr, bindlessIndex);
					}

					/* An animated texture holds one slot per frame in flight (BindlessTextureManager::texture2DSlotCount()):
					 * THIS frame's material block names THIS frame's slot, the only one syncTextureSet() writes for it. */
					if ( BindlessTextureManager::texture2DSlotCount(*texture) > 1 && frameIndex < MaxFramesInFlight )
					{
						bindlessIndex += frameIndex;
					}

					/* Fill the appropriate index and flag in the RT material. */
					switch ( role )
					{
						case Material::RTTextureRole::Albedo :
							rtMat.albedoTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasAlbedoTexture;
							break;

						case Material::RTTextureRole::Normal :
							rtMat.normalTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasNormalTexture;
							break;

						case Material::RTTextureRole::Roughness :
							rtMat.roughnessTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasRoughnessTexture;
							/* Pack the texel source channel (2 bits) — the RTR shader reads it back. */
							rtMat.flags |= (static_cast< uint32_t >(channel) & Material::GPURTMaterialData::ChannelMask) << Material::GPURTMaterialData::RoughnessChannelShift;
							break;

						case Material::RTTextureRole::Metalness :
							rtMat.metalnessTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasMetalnessTexture;
							/* Pack the texel source channel (2 bits) — the RTR shader reads it back. */
							rtMat.flags |= (static_cast< uint32_t >(channel) & Material::GPURTMaterialData::ChannelMask) << Material::GPURTMaterialData::MetalnessChannelShift;
							break;

						case Material::RTTextureRole::Emission :
							rtMat.emissionTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasEmissionTexture;
							break;

						case Material::RTTextureRole::Opacity :
							rtMat.opacityTextureIndex = static_cast< int32_t >(bindlessIndex);
							rtMat.flags |= Material::GPURTMaterialData::HasOpacityTexture;
							/* Pack the texel source channel (2 bits) — the shared RT alpha test reads it back (a packed
							 * albedo carries the opacity in its A). */
							rtMat.flags |= (static_cast< uint32_t >(channel) & Material::GPURTMaterialData::ChannelMask) << Material::GPURTMaterialData::OpacityChannelShift;
							break;
					}
				}
			}

			/* Unregister textures that are no longer in use. */
			for ( auto it = m_textureRegistrationCache.begin(); it != m_textureRegistrationCache.end(); )
			{
				if ( !activeTextures.contains(it->first) )
				{
					bindlessTextureSet->unregisterTexture2D(it->first);
					it = m_textureRegistrationCache.erase(it);
				}
				else
				{
					++it;
				}
			}
		}

		this->resolveArrayTextures(bindlessTextureSet);

		if ( instances.empty() )
		{
			this->releaseAccelerationStructures();

			m_instanceCount = 0;
			m_materialCount = 0;

			return;
		}

		/* --- Upload mesh metadata SSBO for the current frame --- */
		if ( frameIndex < m_meshMetaDataSSBOs.size() && m_meshMetaDataSSBOs[frameIndex] != nullptr && !meshEntries.empty() )
		{
			if ( auto * dst = m_meshMetaDataSSBOs[frameIndex]->mapMemoryAs< GPUMeshMetaData >(); dst != nullptr )
			{
				std::memcpy(dst, meshEntries.data(), meshEntries.size() * sizeof(GPUMeshMetaData));
				m_meshMetaDataSSBOs[frameIndex]->unmapMemory();
				m_meshMetaDataSSBOs[frameIndex]->noteHostWritten(meshEntries.size() * sizeof(GPUMeshMetaData));
			}
		}

		/* --- Upload material data SSBO for the current frame --- */
		if ( frameIndex < m_materialDataSSBOs.size() && m_materialDataSSBOs[frameIndex] != nullptr && !materialEntries.empty() )
		{
			if ( auto * dst = m_materialDataSSBOs[frameIndex]->mapMemoryAs< Material::GPURTMaterialData >(); dst != nullptr )
			{
				std::memcpy(dst, materialEntries.data(), materialEntries.size() * sizeof(Material::GPURTMaterialData));
				m_materialDataSSBOs[frameIndex]->unmapMemory();
				m_materialDataSSBOs[frameIndex]->noteHostWritten(materialEntries.size() * sizeof(Material::GPURTMaterialData));
			}
		}

		/* --- Upload the sub-geometry table for the current frame --- */
		if ( frameIndex < m_subGeometryDataSSBOs.size() && m_subGeometryDataSSBOs[frameIndex] != nullptr && !subGeometryEntries.empty() )
		{
			if ( auto * dst = m_subGeometryDataSSBOs[frameIndex]->mapMemoryAs< GPUSubGeometryData >(); dst != nullptr )
			{
				std::memcpy(dst, subGeometryEntries.data(), subGeometryEntries.size() * sizeof(GPUSubGeometryData));
				m_subGeometryDataSSBOs[frameIndex]->unmapMemory();
				m_subGeometryDataSSBOs[frameIndex]->noteHostWritten(subGeometryEntries.size() * sizeof(GPUSubGeometryData));
			}
		}

		this->uploadRayTables(frameIndex);

		m_instanceCount = meshEntries.size();
		m_materialCount = materialEntries.size();

		/* Prepare the TLAS build (CPU-side only). The GPU build commands will be
		 * recorded into the main render command buffer by recordTLASBuild(). */
		m_pendingTLASBuild = m_accelerationStructureBuilder->prepareTLAS(instances);
	}

	void
	SceneMetaData::releaseAccelerationStructures () noexcept
	{
		/* NOTE: In-flight frames may still trace rays through the current TLAS:
		 * retire it instead of destroying it in place (GPU use-after-free,
		 * Xid 109 device loss). The pending build was never recorded, but its
		 * buffers may be referenced if a record slipped in — retire it too. */
		if ( m_deferredDestructor != nullptr )
		{
			m_deferredDestructor->retireObject(std::move(m_pendingTLASBuild));
			m_deferredDestructor->retireObject(std::move(m_TLAS));
		}
		else
		{
			m_pendingTLASBuild.reset();
			m_TLAS.reset();
		}
	}

	void
	SceneMetaData::beginRayTables (const ViewSea & sea) noexcept
	{
		static_assert(RayTableLayout::WaveWords == ViewSea::WaveWordCount, "The head of the ray tables holds the waves of a view block.");
		static_assert(RayTableLayout::SeaWord == 0 && RayTableLayout::WavesWord == 1, "The sea, then its waves.");

		m_rebuildRayTable.clear();
		m_rebuildSurfaceMasks.clear();
		m_rebuildArrayRequests.clear();

		/* The head: the sea, as a view block holds it. A record or a table never begins at word 0, which lets an
		 * offset of 0 say "none". */
		const auto waves = sea.waveWords();

		m_rebuildRayTable.insert(m_rebuildRayTable.end(), {sea.level, sea.present ? 1.0F : 0.0F, 0.0F, 0.0F});
		m_rebuildRayTable.insert(m_rebuildRayTable.end(), waves.cbegin(), waves.cend());
	}

	void
	SceneMetaData::placeMaterialTable (Material::GPURTMaterialData & record, const Material::Interface & material) noexcept
	{
		if ( (record.flags & Material::GPURTMaterialData::IsLayered) == 0U )
		{
			return;
		}

		record.tableOffset = this->materialTableOffset(material);

		/* Without a table (no room), the material is traced as its record alone describes it. */
		if ( record.tableOffset == 0 )
		{
			record.flags &= ~Material::GPURTMaterialData::IsLayered;
		}
	}

	void
	SceneMetaData::uploadRayTables (uint32_t frameIndex) noexcept
	{
		if ( frameIndex >= m_rayTableSSBOs.size() || m_rebuildRayTable.empty() )
		{
			return;
		}

		const auto & buffer = m_rayTableSSBOs[frameIndex];

		if ( buffer == nullptr )
		{
			return;
		}

		if ( auto * destination = buffer->mapMemoryAs< float >(); destination != nullptr )
		{
			/* NOTE: Never above MaxRayTableFloats: surfaceMasksOffset() and materialTableOffset() refuse what does not fit. */
			std::memcpy(destination, m_rebuildRayTable.data(), m_rebuildRayTable.size() * sizeof(float));
			buffer->unmapMemory();
			buffer->noteHostWritten(m_rebuildRayTable.size() * sizeof(float));
		}
	}

	uint32_t
	SceneMetaData::surfaceMasksOffset (const Geometry::Interface & geometry) noexcept
	{
		if ( const auto it = m_rebuildSurfaceMasks.find(&geometry); it != m_rebuildSurfaceMasks.end() )
		{
			return it->second;
		}

		auto & table = m_rebuildRayTable;
		const auto before = table.size();
		uint32_t offset = 0;

		auto texture = geometry.exportRTSurfaceMasks(table);

		if ( texture != nullptr && table.size() - before == RayTableLayout::SurfaceMasksWords * 4 && table.size() <= MaxRayTableFloats )
		{
			offset = static_cast< uint32_t >(before / 4);

			/* The first float of the record: the slot of the clipmap. */
			m_rebuildArrayRequests.push_back({.texture = std::move(texture), .slotFloat = before});
		}
		else
		{
			if ( table.size() > MaxRayTableFloats && !m_rayTableOverflowTraced )
			{
				m_rayTableOverflowTraced = true;

				TraceWarning{ClassId} << "The ray tables of the scene are full (" << RayTableLayout::MaxWords << " words): the rays read no masks for a surface !";
			}

			table.resize(before);
		}

		m_rebuildSurfaceMasks.emplace(&geometry, offset);

		return offset;
	}

	uint32_t
	SceneMetaData::materialTableOffset (const Material::Interface & material) noexcept
	{
		auto & table = m_rebuildRayTable;
		const auto before = table.size();

		material.exportRTTable(table);

		const auto appended = table.size() - before;

		if ( appended < 4 || appended % 4 != 0 || table.size() > MaxRayTableFloats )
		{
			if ( table.size() > MaxRayTableFloats && !m_rayTableOverflowTraced )
			{
				m_rayTableOverflowTraced = true;

				TraceWarning{ClassId} << "The ray tables of the scene are full (" << RayTableLayout::MaxWords << " words): the rays see a material by its record alone !";
			}

			table.resize(before);

			return 0;
		}

		/* The first word of a table is the scene's: the slots of the array textures the material gives, in its
		 * order, "none" until resolveArrayTextures() names them. */
		m_rebuildArrayTextures.clear();

		material.collectRTArrayTextures(m_rebuildArrayTextures);

		for ( size_t index = 0; index < 4; ++index )
		{
			table[before + index] = std::bit_cast< float >(NoArraySlot);

			if ( index < m_rebuildArrayTextures.size() && m_rebuildArrayTextures[index] != nullptr )
			{
				m_rebuildArrayRequests.push_back({.texture = m_rebuildArrayTextures[index], .slotFloat = before + index});
			}
		}

		m_rebuildArrayTextures.clear();

		return static_cast< uint32_t >(before / 4);
	}

	void
	SceneMetaData::resolveArrayTextures (BindlessTextureSet * bindlessTextureSet) noexcept
	{
		m_rebuildActiveArrayTextures.clear();

		for ( const auto & request : m_rebuildArrayRequests )
		{
			uint32_t slot = NoArraySlot;

			/* NOTE: A texture not on the device yet keeps "none": its table reads the means until it is. */
			if ( bindlessTextureSet != nullptr && request.texture->isCreated() )
			{
				const auto * key = request.texture.get();

				m_rebuildActiveArrayTextures.insert(key);

				if ( const auto cached = m_arrayTextureRegistrationCache.find(key); cached != m_arrayTextureRegistrationCache.end() )
				{
					slot = cached->second;
				}
				else
				{
					/* A refusal (the table of textures is full) is NoArraySlot itself. */
					slot = bindlessTextureSet->registerTexture2DArray(request.texture);

					if ( slot != NoArraySlot )
					{
						m_arrayTextureRegistrationCache.emplace(key, slot);
					}
				}
			}

			/* request.slotFloat < m_rebuildRayTable.size(): it was taken where the table was written. */
			m_rebuildRayTable[request.slotFloat] = std::bit_cast< float >(slot);
		}

		/* The requests hold the textures: nothing is kept past the frame. */
		m_rebuildArrayRequests.clear();

		if ( bindlessTextureSet == nullptr )
		{
			return;
		}

		for ( auto it = m_arrayTextureRegistrationCache.begin(); it != m_arrayTextureRegistrationCache.end(); )
		{
			if ( !m_rebuildActiveArrayTextures.contains(it->first) )
			{
				bindlessTextureSet->unregisterTexture2DArray(it->first);
				it = m_arrayTextureRegistrationCache.erase(it);
			}
			else
			{
				++it;
			}
		}
	}

	void
	SceneMetaData::recordTLASBuild (VkCommandBuffer cmdBuf, const SkinnedGeometryProcessor * skinnedGeometryProcessor) noexcept
	{
		if ( m_accelerationStructureBuilder == nullptr )
		{
			return;
		}

		/* ⚠️ A structure is traced by the frame which built it, and by no other: it names its bottom levels by address and keeps
		 * none of them alive. Kept by a frame which builds none, it was traced after their geometry was freed: a device
		 * lost without a validation error (2027-01-01). Such a frame traces nothing (RayTracing::bindFrame()). */
		if ( m_pendingTLASBuild == nullptr )
		{
			this->releaseAccelerationStructures();

			return;
		}

		/* Skinned instances: mirror this frame's pose (compute skinning) then refit each
		 * per-instance BLAS, BEFORE the TLAS build that references them. */
		if ( skinnedGeometryProcessor != nullptr && skinnedGeometryProcessor->usable() && !m_pendingSkinnedInstances.empty() )
		{
			/* Barrier A: the previous frame may still be ray-querying through the OLD TLAS
			 * into these same BLAS (refit is in-place), and its AS builds read the mirror
			 * buffers this pass overwrites. A pipeline barrier orders against ALL earlier
			 * commands on the queue, across submissions.
			 * NOTE: ray queries run in fragment/compute shaders — never use the RT-pipeline
			 * stage bit here (VK_KHR_ray_query only, no RT pipeline on this engine). */
			{
				VkMemoryBarrier barrier{};
				barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
				barrier.srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR | VK_ACCESS_SHADER_READ_BIT;
				barrier.dstAccessMask = VK_ACCESS_SHADER_WRITE_BIT | VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;

				vkCmdPipelineBarrier(
					cmdBuf,
					VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
					VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT | VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
					0,
					1, &barrier,
					0, nullptr,
					0, nullptr
				);
			}

			for ( const auto & instance : m_pendingSkinnedInstances )
			{
				/* Uploads the published pose into this frame's section (if not already done)
				 * and returns its descriptor set — the raster passes will bind the SAME
				 * section, so RT and raster skin with the exact same pose. */
				const auto * bonesDescriptorSet = instance->flushSkinningMatrices(m_pendingReadStateIndex);

				if ( bonesDescriptorSet == nullptr )
				{
					continue;
				}

				skinnedGeometryProcessor->recordDispatch(cmdBuf, instance->rtSkinningPushConstants(), bonesDescriptorSet->handle());
			}

			/* Barrier B: mirror writes -> BLAS refit reads. */
			{
				VkMemoryBarrier barrier{};
				barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
				barrier.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
				barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;

				vkCmdPipelineBarrier(
					cmdBuf,
					VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
					VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
					0,
					1, &barrier,
					0, nullptr,
					0, nullptr
				);
			}

			for ( const auto & instance : m_pendingSkinnedInstances )
			{
				m_accelerationStructureBuilder->recordBLASRefit(cmdBuf, *instance->rtSkinnedBLAS(), instance->rtRefitInputs(), instance->rtRefitScratchAddress());
			}

			/* Barrier C: BLAS refit writes -> TLAS build reads. */
			{
				VkMemoryBarrier barrier{};
				barrier.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
				barrier.srcAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
				barrier.dstAccessMask = VK_ACCESS_ACCELERATION_STRUCTURE_READ_BIT_KHR;

				vkCmdPipelineBarrier(
					cmdBuf,
					VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
					VK_PIPELINE_STAGE_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
					0,
					1, &barrier,
					0, nullptr,
					0, nullptr
				);
			}
		}

		m_accelerationStructureBuilder->recordTLASBuild(cmdBuf, *m_pendingTLASBuild);

		/* Swap the old TLAS into the retiring request so it stays alive alongside
		 * the instance/scratch buffers, then retire the whole request: it is destroyed
		 * only after framesInFlight ticks, once no in-flight command buffer references it. */
		auto oldTLAS = std::move(m_TLAS);
		m_TLAS = std::move(m_pendingTLASBuild->tlas);
		m_pendingTLASBuild->tlas = std::move(oldTLAS);

		if ( m_deferredDestructor != nullptr )
		{
			m_deferredDestructor->retireObject(std::move(m_pendingTLASBuild));
		}
		else
		{
			m_pendingTLASBuild.reset();
		}
	}
}

/*
 * src/Graphics/DeferredLightResolve.directional.cpp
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

#include "DeferredLightResolve.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Effects/Shared/DeferredGeometryGLSL.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/SceneRenderTarget.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/ViewMatricesInterface.hpp"
#include "Math/Matrix.hpp"
#include "Mutex.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/LightGenerator.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/LightSet.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"

/* Forward declarations. */
namespace EmEn::Vulkan
{
	class DescriptorSet;
	class GraphicsPipeline;
}

/* The directional lights of the resolve: which ones, their pipelines, their draws. */

namespace EmEn::Graphics
{
	using namespace Vulkan;
	using Saphir::DeferredDirectionalShadow;

	void
	DeferredLightResolve::selectDirectionalLights (const Scenes::LightSet & lightSet, uint32_t readStateIndex, const ViewMatricesInterface & viewMatrices, bool shadowMapsEnabled) noexcept
	{
		const auto & projection = viewMatrices.projectionMatrix(readStateIndex);
		const auto worldFromView = viewMatrices.viewMatrix(readStateIndex, false, 0).inverse();

		m_directionalGeometry = DeferredGeometryGLSL::constants({
			.projection = std::span< const float, 16 >{projection.data(), 16},
			.worldFromView = std::span< const float, 16 >{worldFromView.data(), 16}
		});

		if ( !m_directionalGeometry )
		{
			return;
		}

		const Base::MutexLock lock{lightSet.mutex()};

		for ( const auto & light : lightSet.directionalLights() )
		{
			if ( m_directionalCandidates.full() )
			{
				break;
			}

			if ( !light->publishedEnabled(readStateIndex) || !light->isCreated() )
			{
				continue;
			}

			/* The same choice as the forward pass's (Scenes::Scene::renderLightedSelection()), whose colour projection is the
			 * one thing this resolve leaves to it. */
			if ( light->publishedColorProjection(readStateIndex) && !light->usesCSM() )
			{
				continue;
			}

			const bool useShadow = shadowMapsEnabled && light->publishedShadowCasting(readStateIndex) && light->hasShadowDescriptorSet();

			if ( light->descriptorSet(useShadow) == nullptr )
			{
				continue;
			}

			auto shadow = DeferredDirectionalShadow::None;

			if ( useShadow )
			{
				shadow = light->usesCSM() ? DeferredDirectionalShadow::Cascades : DeferredDirectionalShadow::Classic;
			}

			m_directionalCandidates.emplace_back(DirectionalCandidate{.light = light, .shadow = shadow});
		}
	}

	void
	DeferredLightResolve::prepareDirectionalPipelines () noexcept
	{
		for ( const auto & candidate : m_directionalCandidates )
		{
			/* ⚠️ Published to the forward skip ONLY with its pipeline: a light skipped and not resolved is a sun that goes out. */
			if ( this->directionalPipeline(candidate.shadow) != nullptr )
			{
				m_directionalLights.emplace_back(candidate.light.get());
			}
		}

		std::ranges::sort(m_directionalLights);

		m_statisticDirectional.store(static_cast< uint32_t >(m_directionalLights.size()), std::memory_order_relaxed);
	}

	const GraphicsPipeline *
	DeferredLightResolve::directionalPipeline (DeferredDirectionalShadow shadow) noexcept
	{
		static_assert(static_cast< size_t >(DeferredDirectionalShadow::Cascades) + 1 == DirectionalShadowCount, "One pipeline per kind of shadow map.");

		constexpr std::array< const char *, DirectionalShadowCount > Names{
			"DeferredDirectional",
			"DeferredDirectionalClassicShadow",
			"DeferredDirectionalCascades"
		};

		const auto index = static_cast< std::ptrdiff_t >(shadow);
		auto & pipeline = *std::next(m_directionalPipelines.begin(), index);
		auto & failed = *std::next(m_directionalPipelineFailures.begin(), index);

		if ( pipeline == nullptr && !failed )
		{
			const auto * name = *std::next(Names.begin(), index);
			const auto source = Saphir::LightGenerator::deferredDirectionalFragmentShader(m_renderer.primaryServices().settings(), shadow, m_hasReactiveAttachment);

			pipeline = this->createResolvePipeline(name, m_renderer.shaderManager().getShaderModuleFromSourceCode(m_renderer.device(), std::string{name} + "FS", Saphir::ShaderType::FragmentShader, source), m_directionalPipelineLayout, true);

			if ( pipeline == nullptr )
			{
				failed = true;

				TraceError{ClassId} << "The directional lights which need the pipeline '" << name << "' keep their forward passes.";
			}
		}

		return pipeline.get();
	}

	void
	DeferredLightResolve::recordDirectionalLights (const CommandBuffer & commandBuffer, const DescriptorSet & geometrySet, const DescriptorSet & bindlessSet, const SceneRenderTarget & sceneTarget, const ViewMatricesInterface & viewMatrices, const SmokeShadow & smokeShadow) noexcept
	{
		if ( m_directionalLights.empty() || !m_directionalGeometry )
		{
			m_directionalCandidates.clear();

			return;
		}

		const auto & extent = sceneTarget.extent();

		auto constants = *m_directionalGeometry;
		constants.inverseExtent = {1.0F / static_cast< float >(extent.width), 1.0F / static_cast< float >(extent.height)};
		constants.preExposure = viewMatrices.preExposure();
		constants.smokeCasters = smokeShadow.casters;
		constants.smokeSlots = smokeShadow.densitySlot | (smokeShadow.boxesSlot << 16U);

		for ( const auto & candidate : m_directionalCandidates )
		{
			const auto * pipeline = this->directionalPipeline(candidate.shadow);
			const auto * lightSet = candidate.light->descriptorSet(candidate.shadow != DeferredDirectionalShadow::None);

			/* No pipeline: the light kept its forward passes (prepareDirectionalPipelines()). No set: the scene removed the light
			 * since prepare(). */
			if ( pipeline == nullptr || lightSet == nullptr )
			{
				continue;
			}

			commandBuffer.bind(*pipeline);
			commandBuffer.pushConstants(*m_directionalPipelineLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(constants), &constants);
			commandBuffer.bind(geometrySet, *m_directionalPipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 0);
			commandBuffer.bind(*lightSet, *m_directionalPipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 1, candidate.light->UBOOffset());
			commandBuffer.bind(bindlessSet, *m_directionalPipelineLayout, VK_PIPELINE_BIND_POINT_GRAPHICS, 2);
			commandBuffer.draw(3, 1);
		}

		/* The lights are held no longer than their commands need to be recorded. The addresses stay with the forward skip,
		 * which reads them no more this frame. */
		m_directionalCandidates.clear();
	}
}

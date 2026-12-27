/*
 * src/Scenes/MediumVolumeSet.cpp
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

#include "MediumVolumeSet.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <ranges>
#include <span>
#include <string>
#include <utility>

/* Local inclusions. */
#include "BindlessTextureSet.hpp"
#include "BlobTrait.hpp"
#include "Component/AbstractMediumVolume.hpp"
#include "Component/DirectionalLight.hpp"
#include "Graphics/CloudShadowMap.hpp"
#include "Graphics/Effects/Atmosphere/VolumetricMedia.hpp"
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "Graphics/Renderer.hpp"
#include "Math/Matrix.hpp"
#include "PrimaryServices.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes
{
	constexpr auto TracerTag{"MediumVolumeSet"};

	MediumVolumeSet::MediumVolumeSet () noexcept = default;

	MediumVolumeSet::~MediumVolumeSet ()
	{
		if ( m_shadowMap != nullptr )
		{
			if ( m_shadowMapBindlessSet != nullptr )
			{
				m_shadowMapBindlessSet->unregisterTexture2D(m_shadowMap->target().get());
			}

			m_shadowMap->destroy();
		}
	}

	void
	MediumVolumeSet::recordShadowMap (const Vulkan::CommandBuffer & commandBuffer, Graphics::Renderer & renderer, BindlessTextureSet & bindlessTextureSet, const Component::DirectionalLight & sun, uint32_t readStateIndex, const Base::Math::Vector< 3, float > & viewPosition) noexcept
	{
		if ( this->cloudCount() == 0 )
		{
			return;
		}

		/* The clouds as the view march reads them: the map sizes itself and searches along the light on them. In view or
		 * not: the shadow of a cloud behind the camera falls in front of it. */
		std::array< Graphics::MediumVolumeBlock, Graphics::MaxCloudVolumes > blocks{};

		const auto census = Graphics::Effects::Atmosphere::VolumetricMedia::gatherClouds(*this, readStateIndex, std::chrono::nanoseconds{0}, {.viewPosition = viewPosition}, blocks);

		/* The mean HORIZONTAL width of the drawn clouds: a shadow is as wide as the cloud seen from above. */
		const auto automaticCoverage = [&blocks, &census] (float minimum) noexcept {
			if ( census.drawn == 0 )
			{
				return minimum;
			}

			auto widthSum = 0.0F;

			for ( uint32_t index = 0; index < census.drawn; ++index )
			{
				widthSum += 2.0F * std::max(blocks[index].axisX[3], blocks[index].axisZ[3]);
			}

			return std::max(minimum, AutomaticCoverageFactor * widthSum / static_cast< float >(census.drawn));
		};

		/* ⚠️ The map is created once the first cloud is DRAWN (its coverage is measured on the clouds), but once
		 * it exists it is recorded every frame, drawn clouds or not: an empty record clears it, a skipped one would
		 * leave last frame's shadows under a sun that still casts. */
		if ( !m_shadowMapResolved && census.drawn > 0 )
		{
			m_shadowMapResolved = true;

			auto & settings = renderer.primaryServices().settings();

			if ( !settings.getOrSetDefault< bool >(GraphicsPPCloudsShadowsEnabledKey, DefaultGraphicsPPCloudsShadowsEnabled) )
			{
				TraceInfo{TracerTag} << "'" << GraphicsPPCloudsShadowsEnabledKey << "' is false: the clouds cast no shadow.";

				return;
			}

			const auto resolution = std::clamp(settings.getOrSetDefault< uint32_t >(GraphicsPPCloudsShadowResolutionKey, DefaultGraphicsPPCloudsShadowResolution), 64U, 4096U);

			m_shadowMapMinimumCoverage = std::max(settings.getOrSetDefault< float >(GraphicsPPCloudsShadowCoverageKey, DefaultGraphicsPPCloudsShadowCoverage), 16.0F);
			m_shadowMapCoverageCloudCount = census.drawn;

			const auto coverage = automaticCoverage(m_shadowMapMinimumCoverage);

			auto shadowMap = std::make_unique< Graphics::CloudShadowMap >(renderer, resolution, coverage);

			if ( !shadowMap->create(resolution, resolution) )
			{
				TraceError{TracerTag} << "Unable to create the clouds' shadow map: the clouds cast no shadow.";

				return;
			}

			const auto index = bindlessTextureSet.registerTexture2D(shadowMap->target());

			if ( index == UINT32_MAX )
			{
				TraceError{TracerTag} << "The bindless 2D array is full: the clouds cast no shadow.";

				shadowMap->destroy();

				return;
			}

			m_shadowMap = std::move(shadowMap);
			m_shadowMapBindlessSet = &bindlessTextureSet;
			m_shadowMapCoverage.store(coverage, std::memory_order_release);
			m_shadowMapResolution.store(resolution, std::memory_order_release);
			m_shadowMapBindlessIndex.store(index, std::memory_order_release);
		}

		if ( m_shadowMap == nullptr )
		{
			return;
		}

		/* Clouds still growing on the thread pool join the census one by one: the coverage follows the set, not
		 * the frame. The sun reads the new value at its next update, the map at the frame that publishes it. */
		if ( census.drawn > 0 && census.drawn != m_shadowMapCoverageCloudCount )
		{
			m_shadowMapCoverageCloudCount = census.drawn;

			const auto coverage = automaticCoverage(m_shadowMapMinimumCoverage);

			if ( coverage != m_shadowMapCoverage.load(std::memory_order_acquire) )
			{
				m_shadowMap->setCoverage(coverage);
				m_shadowMapCoverage.store(coverage, std::memory_order_release);

				TraceInfo{TracerTag} << "The clouds' shadow map now covers " << coverage << " m for " << census.drawn << " clouds (" << (coverage / static_cast< float >(m_shadowMapResolution.load(std::memory_order_acquire))) << " m per texel).";
			}
		}

		/* ⚠️ Only once the sun's PUBLISHED block reads this map: before that (the first ticks) its
		 * matrix is not the map's, and no lit shader samples the map anyway. */
		if ( sun.cloudShadowIndex(readStateIndex) != m_shadowMapBindlessIndex.load(std::memory_order_acquire) )
		{
			return;
		}

		const auto & worldToMap = sun.cloudShadowMatrix(readStateIndex);

		/* How far along the light the clouds sit from the camera's plane: the third ROW of the matrix is
		 * depth = light . P - camera depth (column-major, elements 2, 6, 10, 14); a box reaches |light . axis| x
		 * its half extent on each of its axes. */
		const auto * matrix = worldToMap.data();
		auto depthRange = 0.0F;

		for ( uint32_t index = 0; index < census.drawn; ++index )
		{
			const auto & cloud = blocks[index];
			const auto depth = (matrix[2] * cloud.centerAndExtinction[0]) + (matrix[6] * cloud.centerAndExtinction[1]) + (matrix[10] * cloud.centerAndExtinction[2]) + matrix[14];
			const auto reach =
				(std::abs((matrix[2] * cloud.axisX[0]) + (matrix[6] * cloud.axisX[1]) + (matrix[10] * cloud.axisX[2])) * cloud.axisX[3]) +
				(std::abs((matrix[2] * cloud.axisY[0]) + (matrix[6] * cloud.axisY[1]) + (matrix[10] * cloud.axisY[2])) * cloud.axisY[3]) +
				(std::abs((matrix[2] * cloud.axisZ[0]) + (matrix[6] * cloud.axisZ[1]) + (matrix[10] * cloud.axisZ[2])) * cloud.axisZ[3]);

			depthRange = std::max(depthRange, std::abs(depth) + reach);
		}

		static_cast< void >(m_shadowMap->record(commandBuffer, blocks, census.drawn, worldToMap, depthRange));
	}

	void
	MediumVolumeSet::updateCounts () noexcept
	{
		const auto clouds = std::ranges::count_if(m_volumes, [] (const auto & volume) {
			return volume->family() == Component::AbstractMediumVolume::Family::Cloud;
		});

		m_cloudCount.store(static_cast< size_t >(clouds), std::memory_order_release);
		m_combustionCount.store(m_volumes.size() - static_cast< size_t >(clouds), std::memory_order_release);
		m_count.store(m_volumes.size(), std::memory_order_release);
	}

	void
	MediumVolumeSet::add (Scene & scene, const std::shared_ptr< Component::AbstractMediumVolume > & volume) noexcept
	{
		if ( volume == nullptr )
		{
			return;
		}

		/* Outside the lock: the registration may observe the shape resource, which takes its own. */
		volume->createOnHardware(scene);

		const Base::MutexLock lock{m_access};

		if ( std::ranges::find(m_volumes, volume) != m_volumes.end() )
		{
			return;
		}

		m_volumes.emplace_back(volume);
		this->updateCounts();
	}

	void
	MediumVolumeSet::remove (const std::shared_ptr< Component::AbstractMediumVolume > & volume) noexcept
	{
		if ( volume == nullptr )
		{
			return;
		}

		{
			const Base::MutexLock lock{m_access};

			std::erase(m_volumes, volume);
			this->updateCounts();
		}

		volume->destroyFromHardware();
	}

	void
	MediumVolumeSet::expectBlast (const std::shared_ptr< const BlastPresetResource > & preset) noexcept
	{
		this->expectCombustion();

		if ( preset == nullptr )
		{
			return;
		}

		const Base::MutexLock lock{m_access};

		if ( std::ranges::find(m_expectedBlasts, preset) == m_expectedBlasts.end() )
		{
			m_expectedBlasts.emplace_back(preset);
		}
	}

	void
	MediumVolumeSet::clear () noexcept
	{
		std::vector< std::shared_ptr< Component::AbstractMediumVolume > > volumes;

		{
			const Base::MutexLock lock{m_access};

			volumes.swap(m_volumes);
			this->updateCounts();
		}

		for ( const auto & volume : volumes )
		{
			volume->destroyFromHardware();
		}
	}
}

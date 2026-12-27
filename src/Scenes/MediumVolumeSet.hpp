/*
 * src/Scenes/MediumVolumeSet.hpp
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

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <atomic>
#include <cstdint>
#include <memory>
#include <type_traits>
#include <vector>

/* Local inclusions for usages. */
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class CloudShadowMap;
		class Renderer;
	}

	namespace Vulkan
	{
		class CommandBuffer;
	}

	namespace Scenes
	{
		class BindlessTextureSet;
		class BlastPresetResource;
		class Scene;

		namespace Component
		{
			class AbstractMediumVolume;
			class DirectionalLight;
		}
	}
}

namespace EmEn::Scenes
{
	/**
	 * @brief The participating media placed in a scene by its entities, its clouds, its flames and its explosions — what Graphics::Effects::Atmosphere::VolumetricMedia draws.
	 * @note Filled by the scene from its entities' notifications (AbstractEntity::CloudVolumeCreated /
	 * CloudVolumeDestroyed, FlameVolumeCreated / FlameVolumeDestroyed, BlastVolumeCreated / BlastVolumeDestroyed), the way the LightSet is. It is also the switch of the whole feature: the
	 * post-process stack files and materializes the cloud pass only while this set is not empty
	 * (PostProcessStack::syncSceneEffects()), so a scene with no cloud pays nothing.
	 * @note [THREAD] Mutated on the logic thread, walked on the render thread: every access goes
	 * through the mutex, and forEach() holds it for the whole walk — the callback must take no lock
	 * that the logic thread could hold while adding a volume.
	 */
	class EMEN_API MediumVolumeSet final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MediumVolumeSet"};

			/**
			 * @brief The automatic coverage: the side of the shadow map as a multiple of the clouds' mean width.
			 * @note Never below `Core/Graphics/PostProcessing/Clouds/ShadowCoverage` (1024 m by default), which keeps
			 * a scene of small clouds exactly where it was (`forest`: 70-130 m clouds, 1024 m) and lets a landscape of
			 * cumulus cast over kilometres (`terrain`: 300-1000 m clouds, ~5 km).
			 */
			static constexpr float AutomaticCoverageFactor{8.0F};

			/** @brief The bindless slot of a shadow map that does not exist (yet). */
			static constexpr uint32_t NoShadowMap{UINT32_MAX};

			/**
			 * @brief Constructs an empty set.
			 */
			MediumVolumeSet () noexcept;

			/**
			 * @brief Destructs the set, and releases the shadow map's bindless slot.
			 */
			~MediumVolumeSet ();

			MediumVolumeSet (const MediumVolumeSet & copy) noexcept = delete;
			MediumVolumeSet (MediumVolumeSet && copy) noexcept = delete;
			MediumVolumeSet & operator= (const MediumVolumeSet & copy) noexcept = delete;
			MediumVolumeSet & operator= (MediumVolumeSet && copy) noexcept = delete;

			/**
			 * @brief Records this frame's Beer shadow map of the clouds, seen from the main sun [RENDER THREAD].
			 * @note Created the first time it is needed (settings `Core/Graphics/PostProcessing/Clouds/Shadow*`,
			 * read once), registered in the scene's bindless 2D array, and recorded only on a frame whose
			 * published sun block already reads it — the matrix the pass uses must be the one the lit
			 * shaders use. Called by Scene::recordCloudShadowMap(), before the scene pass.
			 * The map SIZES ITSELF on the clouds: its side is AutomaticCoverageFactor times their mean width (the
			 * `ShadowCoverage` setting is the floor), re-evaluated when the number of drawn clouds changes — never
			 * every frame, a texel size that breathes would make the shadows crawl; and the range it searches
			 * along the light encloses every cloud, every frame (CloudShadowMap::MinimumDepthRange is the floor).
			 * @param commandBuffer A reference to the frame's command buffer, outside any render pass.
			 * @param renderer A reference to the graphics renderer.
			 * @param bindlessTextureSet A reference to the scene's bindless set.
			 * @param sun A reference to the scene's main directional light.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @param viewPosition A reference to the position of the frame's view: past the quota, the nearest clouds cast.
			 */
			void recordShadowMap (const Vulkan::CommandBuffer & commandBuffer, Graphics::Renderer & renderer, BindlessTextureSet & bindlessTextureSet, const Component::DirectionalLight & sun, uint32_t readStateIndex, const Base::Math::Vector< 3, float > & viewPosition) noexcept;

			/**
			 * @brief Returns the shadow map's bindless 2D slot, or NoShadowMap [THREAD-SAFE].
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			shadowMapBindlessIndex () const noexcept
			{
				return m_shadowMapBindlessIndex.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the side of the shadow map, in metres [THREAD-SAFE].
			 * @return float
			 */
			[[nodiscard]]
			float
			shadowMapCoverage () const noexcept
			{
				return m_shadowMapCoverage.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the side of the shadow map, in texels [THREAD-SAFE].
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			shadowMapResolution () const noexcept
			{
				return m_shadowMapResolution.load(std::memory_order_acquire);
			}

			/**
			 * @brief Adds a volume and joins it to the scene (AbstractMediumVolume::createOnHardware()).
			 * @param scene A reference to the scene.
			 * @param volume A reference to the volume smart pointer.
			 */
			void add (Scene & scene, const std::shared_ptr< Component::AbstractMediumVolume > & volume) noexcept;

			/**
			 * @brief Removes a volume, which leaves the scene.
			 * @param volume A reference to the volume smart pointer.
			 */
			void remove (const std::shared_ptr< Component::AbstractMediumVolume > & volume) noexcept;

			/**
			 * @brief Removes every volume.
			 */
			void clear () noexcept;

			/**
			 * @brief Returns whether the scene holds no medium volume [THREAD-SAFE, lock-free].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				return m_count.load(std::memory_order_acquire) == 0;
			}

			/**
			 * @brief Returns the number of volumes [THREAD-SAFE, lock-free].
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			count () const noexcept
			{
				return m_count.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the number of clouds [THREAD-SAFE, lock-free].
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			cloudCount () const noexcept
			{
				return m_cloudCount.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the number of volumes which burn [THREAD-SAFE, lock-free].
			 * @return size_t
			 */
			[[nodiscard]]
			size_t
			combustionCount () const noexcept
			{
				return m_combustionCount.load(std::memory_order_acquire);
			}

			/**
			 * @brief Announces that something will burn in the scene [THREAD-SAFE, lock-free].
			 * @note The pass which draws it is then built from the next frame on, on the thread pool, while the scene loads
			 * (PostProcessStack::syncSceneEffects()). Without it, nothing freezes either, but the first explosion is not drawn until the pass is
			 * ready. The pass stays out of the frame while nothing burns, but its two images at the size of the frame are there.
			 */
			void
			expectCombustion () noexcept
			{
				m_isCombustionExpected.store(true, std::memory_order_release);
			}

			/**
			 * @brief Announces the explosions of a preset: expectCombustion(), and the film of one on the ground is taken once the preset is loaded,
			 * before the first explosion needs it [THREAD-SAFE] (Graphics::Effects::Atmosphere::BlastFilms).
			 * @note The film of one in the air, or against a wall, is taken at its first explosion.
			 * @param preset A reference to the preset resource smart pointer, loaded or not. A null one announces what burns alone.
			 */
			void expectBlast (const std::shared_ptr< const BlastPresetResource > & preset) noexcept;

			/**
			 * @brief Returns whether something burns in the scene, or was announced [THREAD-SAFE, lock-free].
			 * @return bool
			 */
			[[nodiscard]]
			bool
			needsCombustion () const noexcept
			{
				return m_isCombustionExpected.load(std::memory_order_acquire) || this->combustionCount() > 0;
			}

			/**
			 * @brief Calls a function on every volume, under the set mutex.
			 * @tparam function_t The type of the callable, `void (const Component::AbstractMediumVolume &)`.
			 * @param function The callable.
			 */
			template< typename function_t >
			void
			forEach (const function_t & function) const noexcept requires (std::is_invocable_v< const function_t &, const Component::AbstractMediumVolume & >)
			{
				const Base::MutexLock lock{m_access};

				for ( const auto & volume : m_volumes )
				{
					function(*volume);
				}
			}

			/**
			 * @brief Calls a function on every announced preset, loaded or not, under the set mutex.
			 * @tparam function_t The type of the callable, `void (const BlastPresetResource &)`.
			 * @param function The callable.
			 */
			template< typename function_t >
			void
			forEachExpectedBlast (const function_t & function) const noexcept requires (std::is_invocable_v< const function_t &, const BlastPresetResource & >)
			{
				const Base::MutexLock lock{m_access};

				for ( const auto & preset : m_expectedBlasts )
				{
					function(*preset);
				}
			}

		private:

			/**
			 * @brief Counts the volumes again, family by family, after the list changed.
			 */
			void updateCounts () noexcept EMEN_REQUIRES(m_access);

			mutable Base::Mutex m_access;
			std::vector< std::shared_ptr< Component::AbstractMediumVolume > > m_volumes EMEN_GUARDED_BY(m_access);
			/* The presets which were announced, each one once. */
			std::vector< std::shared_ptr< const BlastPresetResource > > m_expectedBlasts EMEN_GUARDED_BY(m_access);
			std::atomic< size_t > m_count{0};
			std::atomic< size_t > m_cloudCount{0};
			std::atomic< size_t > m_combustionCount{0};
			std::atomic_bool m_isCombustionExpected{false};
			/* The shadow map — RENDER THREAD only, created on first use. */
			std::unique_ptr< Graphics::CloudShadowMap > m_shadowMap;
			BindlessTextureSet * m_shadowMapBindlessSet{nullptr};
			std::atomic< uint32_t > m_shadowMapBindlessIndex{NoShadowMap};
			std::atomic< float > m_shadowMapCoverage{0.0F};
			std::atomic< uint32_t > m_shadowMapResolution{0};
			/* RENDER THREAD only: the floor of the automatic coverage (the setting), and the drawn cloud count the
			 * current coverage was computed for. */
			float m_shadowMapMinimumCoverage{0.0F};
			uint32_t m_shadowMapCoverageCloudCount{0};
			/* The creation was attempted (or declined by the settings): never retried every frame. */
			bool m_shadowMapResolved{false};
	};
}

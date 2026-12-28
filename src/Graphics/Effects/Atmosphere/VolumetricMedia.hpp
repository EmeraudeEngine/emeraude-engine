/*
 * src/Graphics/Effects/Atmosphere/VolumetricMedia.hpp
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
#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions for inheritances. */
#include "Graphics/IndirectPostProcessEffect.hpp"

/* Local inclusions for usages. */
#include "Graphics/Effects/Atmosphere/BlastFilms.hpp"
#include "Graphics/Effects/Atmosphere/BlastLevels.hpp"
#include "Graphics/Effects/Atmosphere/SmokeLightGrid.hpp"
#include "Graphics/Effects/Atmosphere/SmokeShadowGrid.hpp"
#include "Graphics/Effects/Shared/BlastFieldGLSL.hpp" // IWYU pragma: keep (sizeof(BlastBlock): the complete type)
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/Effects/Shared/SparkFieldGLSL.hpp"
#include "Graphics/EffectSlot.hpp"
#include "Graphics/IntermediateRenderTarget.hpp"
#include "Math/Vector.hpp"
#include "StaticVector.hpp"
#include "ThreadPool.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Base::PixelFactory
	{
		struct VolumeView;
	}

	namespace Graphics
	{
		class EmissionRampResource;
		class Frustum;
		class Renderer;
	}

	namespace Vulkan
	{
		class CommandBuffer;
		class Framebuffer;
		class GraphicsPipeline;
		class Image;
		class ImageView;
		class PipelineLayout;
		class RenderPass;
		class Sampler;
	}

	namespace Scenes
	{
		class MediumVolumeSet;

		namespace Component
		{
			class AbstractLightEmitter;
		}
	}
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	/**
	 * @brief Draws the scene's local media, its volumetric clouds, its flames and its explosions: ONE world-space ray march through
	 * every Scenes::Component::AbstractMediumVolume a pixel's view ray crosses.
	 * @note A flame (Scenes::Component::FlameVolume, December 2026) EMITS: its procedural field (FlameFieldGLSL.hpp) gives a
	 * density and a heat, the emission ramp gives the light of that heat, and its luminous power scales it. It scatters nothing.
	 * The march of a frame without a flame is the clouds' alone: another shader, the one it was before.
	 * @note An explosion (Scenes::Component::BlastVolume, December 2026) is marched WITH the flames: its field (BlastFieldGLSL.hpp)
	 * also gives a smoke and a dust, lit by the sun, the sky, the ground, the lamps and its own fire, and shaded by themselves: a small grid
	 * of light for each explosion (SmokeLightGrid, owner decision 2026-12-26).
	 * @note The sparks of an explosion (SparkFieldGLSL.hpp) are drawn over the march, in its render pass: a strip of four vertices each, one
	 * draw call per explosion. A spark reads by itself how much smoke stands in front of it.
	 * @note SCENE-DRIVEN (owner decision, 2026-09-24): an application never adds it. The stack files
	 * it the first frame the scene holds a cloud or a fire, or announces a fire (PostProcessStack::syncSceneEffects()), and
	 * requiresMediumVolumes() keeps it out of the frame while there is nothing to march.
	 * @note Its pipelines and its noises are built ON THE THREAD POOL (December 2026): the frame which files it goes on without it, and
	 * so do the next ones until they are there (updateReadiness()). A scene which holds a fire from its start shows it a moment
	 * later; a scene where the first explosion was not announced (Scenes::Scene::expectCombustion()) does not show its first instants.
	 * @note It composites `scene · T + L` inside its own pass (the VolumetricScattering pattern), so
	 * it emits no combine snippet. A pixel whose ray crosses no cloud box pays the box tests and
	 * nothing else.
	 * @note The march, per cloud crossed (front to back, up to 8 per pixel):
	 * - the shape's density (Graphics::CloudShapeResource, bindless 3D array) eroded at its shell by
	 *   a tileable billowy cellular noise that DRIFTS UPWARD — a boiling cumulus (Schneider & Vos,
	 *   *The Real-time Volumetric Cloudscapes of Horizon Zero Dawn*, SIGGRAPH 2015, for the remap);
	 * - empty air skipped by the shape's conservative distance channel;
	 * - the sun: an optical depth marched toward it INSIDE the cloud, times the cascaded shadow map
	 *   (the trees shadow the inside of a cloud), through a dual-lobe Henyey-Greenstein phase;
	 * - multiple scattering by the octave approximation (M. Wrenninge, C. Kulla & V. Lundqvist,
	 *   *Oz: The Great and Volumetric*, SIGGRAPH 2013 Talks): each octave halves the extinction seen
	 *   toward the sun, the energy and the anisotropy;
	 * - the ambient: the sky irradiance on top, the Lambertian ground bounce underneath, blended by
	 *   the height in the cloud (the HZD / Frostbite approximation);
	 * - the energy-conserving integration of the source over each step (S. Hillaire, *Physically
	 *   Based Sky, Atmosphere and Cloud Rendering in Frostbite*, SIGGRAPH 2016).
	 * @note Photometry: nits directly, like VolumetricScattering — the sun enters as its illuminance
	 * in lux times a phase in 1/sr, the sky as the irradiance cubemap times the sky luminance. There
	 * is no exposure or gain knob, deliberately.
	 * @note ⚠️ Stage 1 limits, by owner decision (2026-09-24): the clouds do NOT shadow the world yet
	 * (stage 2: a transmittance map read by the sun term), a cloud does not shadow another one, and
	 * the ray-traced lanes do not see them.
	 * @extends EmEn::Graphics::IndirectPostProcessEffect This is a single-pass post-process effect.
	 */
	class EMEN_API VolumetricMedia final : public IndirectPostProcessEffect
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VolumetricMediaEffect"};

			/** @brief The most clouds one frame draws; the others are skipped, with one warning. */
			static constexpr uint32_t MaxClouds{MaxCloudVolumes};

			/** @brief The most flames and blasts one frame draws; the others are skipped, with one warning. */
			static constexpr uint32_t MaxCombustions{MaxCombustionVolumes};

			/** @brief The most flames and blasts out of view a frame keeps for its reflections, the nearest ones: they fade before they give way. */
			static constexpr uint32_t MaxReflectedOnly{8};

			/** @brief The rows of the ramps' texture: the black body, then one per artist's ramp. */
			static constexpr uint32_t MaxRampRows{MaxCombustionVolumes + 1};

			/** @brief The edge of the tileable detail noise texture, in voxels. */
			static constexpr uint32_t DetailNoiseSize{32};

			/** @brief Cellular cells per period of the detail noise texture. */
			static constexpr uint32_t DetailNoiseCells{4};

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::slot() */
			[[nodiscard]]
			EffectSlot
			slot () const noexcept override
			{
				return EffectSlot::LocalMedia;
			}

			/** @copydoc EmEn::Graphics::PostProcessEffect::label() */
			[[nodiscard]]
			const char *
			label () const noexcept override
			{
				return ClassId;
			}

			/**
			 * @brief The TECHNIQUE knobs of the march.
			 * @note The look of a cloud belongs to its component (Scenes::Component::CloudVolume::Look).
			 */
			struct EMEN_API Parameters
			{
				/** @brief View-ray steps across the diagonal of a cloud box. */
				uint32_t stepCount{64};
				/** @brief Steps toward the sun, per view step. */
				uint32_t lightStepCount{6};
				/** @brief Lambertian albedo of the ground under the clouds, in [0, 1]. */
				float groundAlbedo{0.2F};
				/** @brief View-ray steps across the width of a flame. */
				uint32_t combustionStepCount{192};
				/** @brief How many explosions are marched at once, the largest ones on screen: their film stands for the others (BlastLevels).
				 * MaxCombustions: every one, and none is filmed. */
				uint32_t combustionVolumeCount{4};
				/** @brief A near flame, whose folds span many pixels, marches one pixel out of this many both ways, at most; 1 = never
				 * less than every pixel. The frame chooses, from the size of the flames on screen. */
				uint32_t greatestCombustionReduction{4};
				/** @brief Whether the clouds are drawn. */
				bool drawClouds{true};
				/** @brief Whether what burns is drawn. */
				bool drawCombustion{true};
				/** @brief Whether the smoke of the explosions shades the scene (SmokeShadowGrid). */
				bool castSmokeShadows{true};
				/** @brief Whether what burns shows in the reflections (recordReflectedMedia()). */
				bool drawInReflections{true};
			};

			/** @brief The per-frame uniform block (std140). */
			struct EMEN_API FrameBlock
			{
				/**
				 * @brief Column-major inverse of projection × view ROTATION (the infinity view) of the
				 * frame that produced the depth: it unprojects to EYE-RELATIVE offsets, never to world
				 * positions (the translation, in float, made the rays swim by up to 13 px).
				 */
				std::array< float, 16 > inverseRelativeViewProjection{};
				/** @brief xyz = camera world position, w = cloud count. */
				std::array< float, 4 > cameraPosition{};
				/** @brief xyz = camera forward axis, w = step count. */
				std::array< float, 4 > cameraForward{};
				/** @brief xyz = direction of PROPAGATION of the sun's light, w = light step count. */
				std::array< float, 4 > sunDirection{};
				/** @brief rgb = sun colour × illuminance in lux (0 = no sun), w = shadow bias. */
				std::array< float, 4 > sunIlluminance{};
				/** @brief x = sky luminance (nits, scale of the irradiance cubemap), y = ground albedo, z = cascade count, w = the
				 * frame's IBL group in the bindless table as the bits of a uint (BindlessTextureManager::iblSlotBase()). */
				std::array< float, 4 > ambient{};
				/** @brief x = 1 when the media are written apart, for the fog to lay them (IndirectPostProcessEffect::MediaLayer), y = where a
				 * pixel stands which holds sparks alone, in metres, z = 1 when a film stands for some of the explosions, wholly or partly, w = how far the largest film in view
				 * reaches, in metres, 0 = none. */
				std::array< float, 4 > layer{};
				/** @brief The clouds, then what burns from MaxClouds on. */
				std::array< MediumVolumeBlock, MaxMediumVolumes > volumes{};
				/** @brief x = combustion volume count, y = their step count, z = how many of them, the first ones, the reduced pass marches,
				 * w = its reduction. Read by the shaders of a frame with a flame only, like the next one. */
				std::array< float, 4 > combustion{};
				/** @brief x = the width of a pixel, in metres per metre of distance, yz = its size, as a share of the image, w = how many
				 * combustion volumes a reflected ray may cross: those in view, then the nearest ones out of it. */
				std::array< float, 4 > view{};
				/** @brief The one inverted above: what the sparks are placed on the image with. */
				std::array< float, 16 > relativeViewProjection{};
				/** @brief What the volumes from MaxClouds on hold more when they are explosions, at the same index. */
				std::array< BlastBlock, MaxCombustions > blasts{};
			};

			static_assert(sizeof(FrameBlock) == (2 * 64) + (8 * 16) + (MaxMediumVolumes * 112) + (MaxCombustions * 176), "FrameBlock must match the GLSL std140 block !");
			static_assert(sizeof(FrameBlock) <= 16384, "FrameBlock must fit the uniform range every device gives !");

			/** @brief Why the clouds of a frame were drawn or not — the census the pass traces. */
			struct EMEN_API Census
			{
				/** @brief The clouds written to the blocks. */
				uint32_t drawn{0};
				/** @brief The clouds which could be drawn, before the view and the quota: it does not follow the camera. */
				uint32_t ready{0};
				uint32_t withoutShapeSlot{0};
				uint32_t shapeNotOnGPU{0};
				uint32_t degenerateBox{0};
				/** @brief More clouds were in view than the quota holds: the farthest are not drawn. */
				bool overflow{false};
			};

			/** @brief Which clouds a gather keeps. */
			struct EMEN_API Selection
			{
				/** @brief The world position the distances are taken from: past the quota, the NEAREST clouds are kept. */
				Base::Math::Vector< 3, float > viewPosition;
				/** @brief The frustum of the view, RELATIVE to viewPosition (projection × view rotation), or nullptr to keep the
				 * clouds out of view too (their shadow falls in it). Its near and far planes are not read: the march
				 * starts at the eye and draws a cloud past the far plane over the sky. */
				const Frustum * relativeFrustum{nullptr};
			};

			/**
			 * @brief Fills the shader description of the clouds of a scene a frame draws, from their PUBLISHED state.
			 * @note [RENDER THREAD] The ONE translation of a Scenes::Component::CloudVolume into a
			 * Graphics::MediumVolumeBlock, shared by this pass and Graphics::CloudShadowMap — the "keep the look"
			 * extinction (optical thickness over the current world height) is computed here and nowhere else.
			 * @param clouds A reference to the scene's clouds.
			 * @param readStateIndex The render state slot latched by the frame.
			 * @param time The animation time of the frame (the boiling offset).
			 * @param selection A reference to what the gather keeps. As long as they all fit, the kept clouds stay in the
			 * order of their registration.
			 * @param blocks A reference to the blocks to fill.
			 * @return Census
			 */
			[[nodiscard]]
			static Census gatherClouds (const Scenes::MediumVolumeSet & clouds, uint32_t readStateIndex, std::chrono::nanoseconds time, const Selection & selection, std::span< MediumVolumeBlock, MaxClouds > blocks) noexcept;

			/**
			 * @brief Constructs a volumetric clouds effect with the default technique parameters.
			 * @param renderer A reference to the graphics renderer.
			 */
			explicit
			VolumetricMedia (Renderer & renderer) noexcept
				: IndirectPostProcessEffect{renderer},
				m_smokeLight{renderer},
				m_smokeShadow{renderer},
				m_blastFilms{renderer}
			{

			}

			/**
			 * @brief Constructs a volumetric clouds effect.
			 * @note ⚠️ Two constructors, not a `= {}` default: a default argument of a NESTED type with
			 * member initializers is refused by GCC while the enclosing class is incomplete.
			 * @param renderer A reference to the graphics renderer.
			 * @param parameters The technique parameters.
			 */
			VolumetricMedia (Renderer & renderer, const Parameters & parameters) noexcept
				: IndirectPostProcessEffect{renderer},
				m_parameters{parameters},
				m_smokeLight{renderer},
				m_smokeShadow{renderer},
				m_blastFilms{renderer}
			{

			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::create() */
			[[nodiscard]]
			bool create (uint32_t width, uint32_t height) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::destroy() */
			void destroy () noexcept override;

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::resize()
			 * @note Only the images follow the size: the pipelines and the noises stay, so nothing leaves the frame.
			 */
			[[nodiscard]]
			bool resize (uint32_t width, uint32_t height) noexcept override;

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::updateReadiness()
			 * @note Ready once the clouds can be drawn. What burns has its own readiness: until then, or if its shaders failed, the clouds
			 * are drawn alone.
			 */
			[[nodiscard]]
			Readiness updateReadiness () noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::execute() */
			[[nodiscard]]
			const Vulkan::TextureInterface & execute (const Vulkan::CommandBuffer & commandBuffer, const Vulkan::TextureInterface & inputColor, const FrameContext & context) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresDepth() */
			[[nodiscard]]
			bool
			requiresDepth () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresHDR() */
			[[nodiscard]]
			bool
			requiresHDR () const noexcept override
			{
				return true;
			}

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::mediaTransmittanceTexture()
			 * @note The view transmittance through the clouds, written by the same pass as the colour
			 * (a second render target, RG16F): R = 1 where no cloud is crossed, G = what the flames ask of the temporal
			 * anti-aliasing (0 = keep the history, 1 = clip it to what this frame shows).
			 */
			[[nodiscard]]
			const Vulkan::TextureInterface *
			mediaTransmittanceTexture () const noexcept override
			{
				return m_framebuffer != nullptr ? &m_transmittanceTarget : nullptr;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::mediaStandingTexture() */
			[[nodiscard]]
			const Vulkan::TextureInterface *
			mediaStandingTexture () const noexcept override
			{
				return m_framebuffer != nullptr ? &m_outputTarget : nullptr;
			}

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::recordReflectedMedia()
			 * @note It runs before execute(), and prepares the frame for both. The flames and the explosions only: neither the clouds nor the
			 * sparks.
			 */
			[[nodiscard]]
			const Vulkan::TextureInterface * recordReflectedMedia (const Vulkan::CommandBuffer & commandBuffer, const ReflectedRays & rays, const FrameContext & context) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::setMediaLayerConsumer() */
			void
			setMediaLayerConsumer (IndirectPostProcessEffect * consumer) noexcept override
			{
				m_layerConsumer = consumer;
			}

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::prepareSmokeShadow() */
			[[nodiscard]]
			SmokeShadowSource prepareSmokeShadow (const Scenes::MediumVolumeSet & volumes, const FrameView & frameView) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::recordSmokeShadow() */
			void recordSmokeShadow (const Vulkan::CommandBuffer & commandBuffer) noexcept override;

			/**
			 * @copydoc EmEn::Graphics::IndirectPostProcessEffect::recordAhead()
			 * @note One image of a film (BlastFilms), when there is one to take.
			 */
			void recordAhead (const Vulkan::CommandBuffer & commandBuffer, const Scenes::MediumVolumeSet & volumes) noexcept override;

			/** @copydoc EmEn::Graphics::IndirectPostProcessEffect::requiresMediumVolumes() */
			[[nodiscard]]
			bool
			requiresMediumVolumes () const noexcept override
			{
				return true;
			}

			/**
			 * @brief Sets the technique parameters.
			 * @param parameters A reference to the parameters.
			 */
			void
			setParameters (const Parameters & parameters) noexcept
			{
				m_parameters = parameters;
			}

			/**
			 * @brief Returns the technique parameters.
			 * @return const Parameters &
			 */
			[[nodiscard]]
			const Parameters &
			parameters () const noexcept
			{
				return m_parameters;
			}

		private:

			/** @brief Where the volumes which burn are described: the entries of one stand at the same index. */
			struct CombustionBlocks
			{
				std::span< MediumVolumeBlock, MaxCombustions > volumes;
				/** @brief All zero for a flame. */
				std::span< BlastBlock, MaxCombustions > blasts;
				/** @brief The own light of each, if any: to tell it from the others, never read through. */
				std::span< const Scenes::Component::AbstractLightEmitter *, MaxCombustions > lights;
			};

			/** @brief What the gather of the volumes which burn needs of the frame. */
			struct CombustionView
			{
				/** @brief The render state slot latched by the frame. */
				uint32_t readStateIndex{0};
				/** @brief The animation time of the frame. */
				std::chrono::nanoseconds time{0};
				/** @brief The scale of the scene colour. */
				float preExposure{1.0F};
				/** @brief The width of a pixel, in metres per metre of distance. */
				float pixelWidth{0.0F};
				/** @brief Whether the nearest volumes out of view are kept too, for the reflections. */
				bool withReflections{false};
			};

			/** @brief The flames and the explosions of a frame. */
			struct CombustionCensus
			{
				/** @brief The volumes in view written to the blocks. */
				uint32_t drawn{0};
				/** @brief The same with those the reflections alone show, which come last. */
				uint32_t marched{0};
				/** @brief The flames which could be drawn, before the view and the quota: an explosion comes and goes. */
				uint32_t readyFlames{0};
				/** @brief The volumes the reduced pass marches, the first ones of the blocks. */
				uint32_t reduced{0};
				/** @brief The reduction of that pass: one pixel out of this many, both ways. */
				uint32_t reduction{1};
				/** @brief The explosions their film stands for, wholly or partly. */
				uint32_t filmed{0};
				/** @brief How far the largest film in view reaches, in metres; 0 without any. */
				float filmReach{0.0F};
				/** @brief More were in view than the quota holds: the farthest are not drawn. */
				bool overflow{false};
			};

			/** @brief What a frame holds, once its volumes are written and the light of its smoke is recorded. */
			struct PreparedFrame
			{
				/** @brief The rendered frame it is for. */
				std::optional< uint64_t > serial;
				/** @brief The volumes a reflected ray may cross. */
				uint32_t marched{0};
				/** @brief Its uniform block is written: without it nothing is drawn. */
				bool isWritten{false};
				bool withCascades{false};
				bool withCombustion{false};
				bool withReduction{false};
				/** @brief The media are written apart: the fog lays them. */
				bool isApart{false};
			};

			/** @brief The push constants of the reflected pass. */
			struct ReflectedRaysBlock
			{
				/** @brief xyz = the first column of the way back from the view, w = the distance past which a ray met nothing. */
				std::array< float, 4 > viewToWorldX;
				/** @brief xyz = the second one, w = the channel of the rays holding their length. */
				std::array< float, 4 > viewToWorldY;
				/** @brief xyz = the third one, w = the texels of the pass per radian. */
				std::array< float, 4 > viewToWorldZ;
				/** @brief xy = the roughness over which the image of a fire fades, z = how many pixels of the frame a texel of the pass spans,
				 * w = 1 in the last pass of the blur, which weights what it blurred. */
				std::array< float, 4 > lobe;
			};

			/** @brief The sparks of one explosion: a draw call. */
			struct SparkDraw
			{
				SparkBlock block;
				uint32_t firstSpark{0};
				uint32_t sparkCount{0};
			};

			/** @brief What a pipeline of the effect marches. */
			enum class March : uint8_t
			{
				Clouds,
				/** @brief The clouds, and what burns. */
				Media,
				/** @brief What burns and stands near, at a reduced resolution. */
				Reduced,
				/** @brief What burns, along the reflected rays. */
				Reflected
			};

			/** @brief One pipeline and its descriptor sets. There are two per March: with or without the cascaded shadow map. */
			struct Variant
			{
				std::shared_ptr< Vulkan::PipelineLayout > layout;
				/** @brief Written by the job: never read before readiness() answers Ready. */
				std::shared_ptr< Vulkan::GraphicsPipeline > pipeline;
				std::vector< std::unique_ptr< Vulkan::DescriptorSet > > perFrame;
				/** @brief Builds the pipeline. The last member: its destruction stops and waits for the job, which writes the others. */
				Base::TaskHandle job;

				/** @brief Returns whether the job gave the pipeline. */
				[[nodiscard]]
				Readiness readiness () const noexcept;
			};

			/** @brief A tileable noise as a 3D texture. */
			struct NoiseTexture
			{
				/** @brief Written by the job, both at once: never read before readiness() answers Ready. */
				std::shared_ptr< Vulkan::Image > image;
				std::shared_ptr< Vulkan::ImageView > view;
				/** @brief Grows the noise and uploads it. The last member, as in Variant. */
				Base::TaskHandle job;

				/** @brief Returns whether the job gave the texture. */
				[[nodiscard]]
				Readiness readiness () const noexcept;

				/** @brief Stops and waits for the job, then destroys the texture. */
				void destroy () noexcept;
			};

			/**
			 * @brief Does what create() does, and leaves behind what it built when it fails.
			 * @param width The width of the frame.
			 * @param height The height of the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool createResources (uint32_t width, uint32_t height) noexcept;

			/**
			 * @brief Creates what follows the size of the frame: the images, their render passes and framebuffers.
			 * @param width The width of the frame.
			 * @param height The height of the frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool createTargets (uint32_t width, uint32_t height) noexcept;

			/** @brief Destroys what createTargets() creates. */
			void destroyTargets () noexcept;

			/**
			 * @brief Runs a job on the thread pool; right here if there is none.
			 * @param job A reference to the handle of the job, a member of this effect: it stops and waits for the job.
			 * @param work The job. It may use this effect, and what it alone writes.
			 */
			void runInBackground (Base::TaskHandle & job, std::function< void (const std::stop_token &) > work) const noexcept;

			/**
			 * @brief Creates the layout and the descriptor sets of a variant, and starts the job which builds its pipeline.
			 * @pre The targets exist (createTargets()).
			 * @param variant A reference to the variant to fill, a member of this effect.
			 * @param march What it marches.
			 * @param withCascades Whether it samples the cascaded shadow map.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareVariant (Variant & variant, March march, bool withCascades) noexcept;

			/** @brief Grows the tileable billowy noise which erodes the clouds, and uploads it [THREAD POOL]. */
			void buildDetailNoise () noexcept;

			/** @brief Uploads the noise of the flames (FlameField::noiseVoxels()) [THREAD POOL]. */
			void buildFlameNoise () noexcept;

			/**
			 * @brief Uploads a noise with its mip levels as a 3D texture.
			 * @param noise A reference to the texture, left empty when it fails.
			 * @param name The name of the texture.
			 * @param format The format of its voxels.
			 * @param volume A reference to the voxels, a cube.
			 */
			void uploadNoise (NoiseTexture & noise, const char * name, VkFormat format, const Base::PixelFactory::VolumeView & volume) noexcept;

			/**
			 * @brief Writes the emission ramps into their texture, one row each, the black body first.
			 * @note [RENDER THREAD] A new image each time: the one before may be read by a frame in flight, it is retired.
			 * @return bool
			 */
			[[nodiscard]]
			bool createRamps () noexcept;

			/**
			 * @brief Returns the row of a ramp, and gives it one if it has none.
			 * @param ramp A reference to the ramp smart pointer, null for the black body.
			 * @return uint32_t The black body's row, 0, past MaxRampRows.
			 */
			[[nodiscard]]
			uint32_t rampRow (const std::shared_ptr< EmissionRampResource > & ramp) noexcept;

			/**
			 * @brief Fills the shader description of the flames and of the explosions of a scene a frame draws, from their PUBLISHED state.
			 * @note [RENDER THREAD]
			 * @param volumes A reference to the scene's media.
			 * @param view A reference to what the frame gives.
			 * @param selection A reference to what the gather keeps.
			 * @param blocks The blocks to fill.
			 * @return CombustionCensus
			 */
			[[nodiscard]]
			CombustionCensus gatherCombustion (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection, const CombustionBlocks & blocks) noexcept;

			/**
			 * @brief Chooses which explosions of a frame are marched, and which ones their film stands for: @ref m_blastLevels.
			 * @note [RENDER THREAD] It asks for the film of every one of them: it is there when it is needed.
			 * @param volumes A reference to the scene's media.
			 * @param view A reference to what the frame gives.
			 * @param selection A reference to what the frame sees.
			 */
			void chooseBlastLevels (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection) noexcept;

			/**
			 * @brief Writes the films of the explosions into the set of a pass which draws their cards.
			 * @param descriptorSet A reference to the set.
			 * @param firstBinding The first of the BlastFilms::SamplerCount bindings.
			 */
			void writeFilms (const Vulkan::DescriptorSet & descriptorSet, uint32_t firstBinding) const noexcept;

			/**
			 * @brief Traces which clouds are drawn and why the others are not, when it changes.
			 * @param clouds A reference to the scene's clouds.
			 * @param census A reference to the census of the frame.
			 */
			void reportClouds (const Scenes::MediumVolumeSet & clouds, const Census & census) noexcept;

			/**
			 * @brief Writes the sun of a frame, and its cascades into their own block.
			 * @param context A reference to the frame.
			 * @param block A reference to the block of the frame.
			 * @return bool Whether its cascaded shadow map can be read this frame.
			 */
			[[nodiscard]]
			bool writeSun (const FrameContext & context, FrameBlock & block) const noexcept;

			/**
			 * @brief Writes the volumes of a frame and records the light of their smoke, once per rendered frame: the first pass which needs them
			 * asks for it.
			 * @note [RENDER THREAD] Outside any render pass.
			 * @param commandBuffer A reference to the command buffer.
			 * @param context A reference to the frame.
			 * @param withReflections Whether the volumes out of view are kept for the reflections.
			 * @return const PreparedFrame &
			 */
			const PreparedFrame & prepareFrame (const Vulkan::CommandBuffer & commandBuffer, const FrameContext & context, bool withReflections) noexcept;

			/**
			 * @brief Binds the cascaded shadow map of the sun of a frame.
			 * @param context A reference to the frame.
			 * @param descriptorSet A reference to the set.
			 * @param binding The binding.
			 * @return bool
			 */
			[[nodiscard]]
			static bool writeCascades (const FrameContext & context, const Vulkan::DescriptorSet & descriptorSet, uint32_t binding) noexcept;

			/**
			 * @brief Prepares what blurs and weights the reflected pass: its layout and its sets at once, its shaders and its pipeline in the
			 * background.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareReflectionFinish () noexcept;

			/**
			 * @brief Prepares what draws the sparks: its shaders and its pipeline are built on the thread pool, as a variant's.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareSparks () noexcept;

			/**
			 * @brief Gathers the bursts of sparks of a frame, those of the explosions in view: @ref m_sparkDraws.
			 * @note Apart from gatherCombustion(): they fly far out of the box of the smoke, and outlive it.
			 * @param volumes A reference to the set.
			 * @param view A reference to the frame.
			 * @param selection A reference to what keeps a burst.
			 * @return uint32_t The number of bursts.
			 */
			[[nodiscard]]
			uint32_t gatherSparks (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection) noexcept;

			/**
			 * @brief Returns how far the nearest gathered burst of sparks stands.
			 * @return float Its distance in metres, 0 without any.
			 */
			[[nodiscard]]
			float nearestSparks () const noexcept;

			/**
			 * @brief Draws the gathered sparks, inside the pass of the media.
			 * @param commandBuffer A reference to the command buffer.
			 */
			void drawSparks (const Vulkan::CommandBuffer & commandBuffer) const noexcept;

			/**
			 * @brief Builds the render pass and the framebuffer writing two images at once.
			 * @note Same conventions as an IntermediateRenderTarget pass (DONT_CARE load, STORE, ends
			 * SHADER_READ_ONLY, FULL external dependencies: both outputs are sampled non-locally).
			 * @param first A reference to the first image; it gives the size.
			 * @param second A reference to the second one.
			 * @param name The name of the pass.
			 * @param newRenderPass A reference to the render pass to fill.
			 * @param newFramebuffer A reference to the framebuffer to fill.
			 * @return bool
			 */
			[[nodiscard]]
			bool createPairPass (const IntermediateRenderTarget & first, const IntermediateRenderTarget & second, const std::string & name, std::shared_ptr< Vulkan::RenderPass > & newRenderPass, std::shared_ptr< Vulkan::Framebuffer > & newFramebuffer) const noexcept;

			Parameters m_parameters;
			IntermediateRenderTarget m_outputTarget;
			/* The view transmittance, the second attachment of the pass: handed to the light shafts, the
			 * temporal anti-aliasing and the lens flare by PostProcessStack::syncSlotPairings(). */
			IntermediateRenderTarget m_transmittanceTarget;
			std::shared_ptr< Vulkan::RenderPass > m_targetsRenderPass;
			std::shared_ptr< Vulkan::Framebuffer > m_framebuffer;
			Variant m_withCascades;
			Variant m_withoutCascades;
			/* The same two with what burns: built when the settings draw it, used on a frame which holds some. */
			Variant m_combustionWithCascades;
			Variant m_combustionWithoutCascades;
			/* What burns at a reduced resolution: the light with the transmittance, and where it stands with where the march stopped. */
			IntermediateRenderTarget m_reducedLightTarget;
			IntermediateRenderTarget m_reducedRangeTarget;
			std::shared_ptr< Vulkan::RenderPass > m_reducedRenderPass;
			std::shared_ptr< Vulkan::Framebuffer > m_reducedFramebuffer;
			Variant m_reducedWithCascades;
			Variant m_reducedWithoutCascades;
			/* What burns along the reflected rays: its light with the transmittance, and the width of the glossy cone. The blur of the
			 * surfaces goes to the third one and back into the first, which the reflection effects read. */
			IntermediateRenderTarget m_reflectedLightTarget;
			IntermediateRenderTarget m_reflectedConeTarget;
			IntermediateRenderTarget m_reflectionTarget;
			std::shared_ptr< Vulkan::RenderPass > m_reflectedRenderPass;
			std::shared_ptr< Vulkan::Framebuffer > m_reflectedFramebuffer;
			Variant m_reflectedWithCascades;
			Variant m_reflectedWithoutCascades;
			Variant m_reflectionFinish;
			/* Its sets for its last pass, which reads the other target. */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_reflectionLastSets;
			/* RENDER THREAD. */
			PreparedFrame m_preparedFrame;
			/* The effect which may lay the media at their distance, given every frame. RENDER THREAD. */
			IndirectPostProcessEffect * m_layerConsumer{nullptr};
			/* The sparks of the explosions, over the media: their pipeline, and what the frame draws. RENDER THREAD. */
			Variant m_sparks;
			std::array< SparkDraw, MaxCombustionVolumes > m_sparkDraws{};
			uint32_t m_sparkDrawCount{0};

			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_frameUBOs;
			std::vector< std::unique_ptr< Vulkan::UniformBufferObject > > m_cascadeUBOs;
			NoiseTexture m_detailNoise;
			NoiseTexture m_flameNoise;
			/* The two noises': linear, repeating, every level. */
			std::shared_ptr< Vulkan::Sampler > m_noiseSampler;
			std::shared_ptr< Vulkan::Image > m_rampImage;
			std::shared_ptr< Vulkan::ImageView > m_rampView;
			std::shared_ptr< Vulkan::Sampler > m_rampSampler;
			/* The ramps of the rows 1 and up, in order: the row 0 is the black body. RENDER THREAD. */
			Base::StaticVector< std::shared_ptr< EmissionRampResource >, MaxCombustionVolumes > m_ramps;
			/* When the jobs were started, for the trace which says how long the frames went on without them. */
			std::chrono::steady_clock::time_point m_preparedSince;
			/* The last number of flames traced. */
			uint32_t m_lastFlameCount{0};
			/* What lights the smoke and the dust of the explosions. */
			SmokeLightGrid m_smokeLight;
			/* The smoke as the lit surfaces read it. Its textures are null when the settings want no shadow. */
			SmokeShadowGrid m_smokeShadow;
			/* The light version of the explosions, and which of them it stands for. Nothing is filmed when the settings want volumes alone, or when
			 * it could not be created: the explosions are then volumes. RENDER THREAD. */
			BlastFilms m_blastFilms;
			BlastLevels m_blastLevels;
			std::vector< BlastLevels::Candidate > m_blastCandidates;
			/* The lights the volumes of the scene give, in view or not. RENDER THREAD. */
			std::vector< SmokeLightGrid::Companion > m_companions;
			/* The last census traced: ready, without a shape slot, shape not on the GPU, degenerate. */
			std::array< uint32_t, 4 > m_lastCensus{UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
			/* What the clouds alone need, and what burns needs more: latched once it is no longer Preparing. RENDER THREAD. */
			Readiness m_cloudsReadiness{Readiness::Preparing};
			Readiness m_combustionReadiness{Readiness::Preparing};
			/* One warning per effect instance, not one per frame. */
			bool m_tooManyCloudsReported{false};
			bool m_tooManyCombustionsReported{false};
			bool m_tooManyRampsReported{false};
			/* A ramp joined the rows: the texture is written again before it is read. */
			bool m_rampsChanged{false};
			/* The images of the reduced pass hold something: never read before. */
			bool m_isReducedWritten{false};
	};
}

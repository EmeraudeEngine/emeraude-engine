/*
 * src/Scenes/Component/AbstractLightEmitter.cpp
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

#include "AbstractLightEmitter.hpp"

#include <algorithm>
#include <cmath>

/* Project configuration. */
#include "emeraude_config.hpp"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SharedUniformBuffer.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Scenes/BindlessTextureSet.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"
#include "Vulkan/TextureInterface.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Graphics;
	
	void
	AbstractLightEmitter::updateDeviceFromCoordinates (const CartesianFrame< float > & worldCoordinates, const Vector< 3, float > & worldVelocity) noexcept
	{
		if ( !this->hasOutputConnected() )
		{
			return;
		}

		/* NOTE: We send the new light coordinates to update the matrices of render targets. */
		this->forEachOutputs([&worldCoordinates, &worldVelocity] (const auto & output) {
			output->updateDeviceFromCoordinates(worldCoordinates, worldVelocity);
		});
	}

	void
	AbstractLightEmitter::onOutputDeviceConnected (EngineContext & /*engineContext*/, AbstractVirtualDevice & targetDevice) noexcept
	{
		/* When the shadow map is connected, we initialize it with coordinates and light properties. */
		targetDevice.updateVideoDeviceProperties(this->getFovOrNear(), this->getDistanceOrFar(), this->isOrthographicProjection());
		targetDevice.updateDeviceFromCoordinates(this->getWorldCoordinates(), this->getWorldVelocity());
	}

	bool
	AbstractLightEmitter::addToSharedUniformBuffer (const std::shared_ptr< SharedUniformBuffer > & sharedBufferUniform) noexcept
	{
		m_sharedUniformBuffer = sharedBufferUniform;

		if ( m_sharedUniformBuffer == nullptr )
		{
			TraceError{TracerTag} << "The shared uniform buffer smart pointer is null !";

			return false;
		}

		m_sharedUBOSeat = m_sharedUniformBuffer->addElement(this, m_sharedUBOIndex);

		if ( !m_sharedUBOSeat.active() )
		{
			TraceError{TracerTag} << "Unable to add the light in the shared uniform buffer !";

			/* NOTE: No seat, no buffer: a refused light keeps no reference to it. */
			m_sharedUniformBuffer.reset();

			return false;
		}

		return true;
	}

	void
	AbstractLightEmitter::removeFromSharedUniformBuffer () noexcept
	{
		if ( m_sharedUniformBuffer == nullptr )
		{
			return;
		}

		m_sharedUBOSeat.reset();
		m_sharedUniformBuffer.reset();
	}

	void
	AbstractLightEmitter::publishStateForRendering (uint32_t writeStateIndex) noexcept
	{
		if constexpr ( IsDebug )
		{
			if ( writeStateIndex >= m_publishedBlocks.size() )
			{
				Tracer::error(this->getComponentType(), "Index overflow !");

				return;
			}
		}

		/* Nothing changed since this slot was last filled. */
		if ( m_publishedGeneration[writeStateIndex] == m_logicGeneration )
		{
			return;
		}

		this->writeUniformBlock(m_publishedBlocks[writeStateIndex].data());

		*std::next(m_publishedDrawDistances.begin(), writeStateIndex) = m_drawDistance;
		*std::next(m_publishedVisibleSourceAreas.begin(), writeStateIndex) = m_visibleSourceArea;
		*std::next(m_publishedEnabled.begin(), writeStateIndex) = this->isEnabled();
		*std::next(m_publishedColorProjection.begin(), writeStateIndex) = this->hasColorProjectionTexture();
		*std::next(m_publishedShadowCasting.begin(), writeStateIndex) = this->isShadowCastingEnabled();
		m_publishedGeneration[writeStateIndex] = m_logicGeneration;

		/* The linked material's emission changes when the light's state is published, not when it is set: the bulb and
		 * its light step together (a material has no render state slot; the flush may still land one frame early, while
		 * the slot is being filled). */
		this->syncLinkedEmissiveMaterial();
	}

	bool
	AbstractLightEmitter::emissionStepped (const Vector< 3, float > & before, const Vector< 3, float > & now) noexcept
	{
		float peak = 0.0F;

		for ( size_t channel = 0; channel < 3; ++channel )
		{
			if ( !std::isfinite(before[channel]) || !std::isfinite(now[channel]) )
			{
				return false;
			}

			peak = std::max({peak, std::abs(before[channel]), std::abs(now[channel])});
		}

		/* Dark before and after: nothing to see. */
		if ( peak <= 0.0F )
		{
			return false;
		}

		for ( size_t channel = 0; channel < 3; ++channel )
		{
			const auto low = std::min(std::abs(before[channel]), std::abs(now[channel]));
			const auto high = std::max(std::abs(before[channel]), std::abs(now[channel]));

			if ( high > (TemporalDiscontinuityRatio * low) + (TemporalDiscontinuityFloor * peak) )
			{
				return true;
			}
		}

		return false;
	}

	bool
	AbstractLightEmitter::takeEmissionStep () noexcept
	{
		const auto emission = this->isEnabled() ? m_emissionChromaticity * std::max(0.0F, m_intensity) : Vector< 3, float >{0.0F, 0.0F, 0.0F};

		const bool stepped = m_emissionChecked && emissionStepped(m_checkedEmission, emission);

		m_checkedEmission = emission;
		m_emissionChecked = true;

		return stepped;
	}

	void
	AbstractLightEmitter::setDrawDistance (float distance, float fadeRange) noexcept
	{
		if ( !this->acceptsFinite("setDrawDistance", distance, fadeRange) )
		{
			return;
		}

		if ( distance < 0.0F || fadeRange < 0.0F || fadeRange > distance )
		{
			TraceError{TracerTag} << "setDrawDistance(" << distance << ", " << fadeRange << ") refused: the distance must be >= 0 (0 for no limit) and the fade range between 0 and the distance.";

			return;
		}

		m_drawDistance = {.distance = distance, .fadeRange = fadeRange};

		this->requestVideoMemoryUpdate();
	}

	void
	AbstractLightEmitter::setVisibleSourceArea (float area) noexcept
	{
		if ( !this->acceptsFinite("setVisibleSourceArea", area) )
		{
			return;
		}

		if ( area < 0.0F )
		{
			TraceError{TracerTag} << "setVisibleSourceArea(" << area << ") refused: the area must be >= 0 (0 for no visible source).";

			return;
		}

		m_visibleSourceArea = area;

		this->requestVideoMemoryUpdate();
	}

	bool
	AbstractLightEmitter::primeVideoMemory () noexcept
	{
		for ( uint32_t slot = 0; slot < m_publishedBlocks.size(); ++slot )
		{
			this->publishStateForRendering(slot);
		}

		if ( m_sharedUniformBuffer == nullptr )
		{
			return true;
		}

		/* ⚠️⚠️ Bound by the buffer's REAL region count, never by MaxFrameRegionCount — that constant
		 * only sizes the bookkeeping array. Looping to it wrote past the end of the buffer and left
		 * the cursor on region 7 of a 3-region buffer, so every subsequent bind carried a dynamic
		 * offset outside the allocation: caught by
		 * VUID-vkCmdBindDescriptorSets-pDescriptorSets-01979, on a frame that still looked correct.
		 * EVERY existing region must hold valid bytes from the first frame on, not just the one the
		 * next frame happens to use. */
		const auto regionCount = std::min< uint32_t >(m_sharedUniformBuffer->frameCount(), MaxFrameRegionCount);

		for ( uint32_t region = 0; region < regionCount; ++region )
		{
			if ( !this->updateVideoMemory(0, region) )
			{
				return false;
			}
		}

		/* Leave the cursor on a region the next frame can legally bind, whatever the loop ended on. */
		m_currentFrameRegion = 0;

		return true;
	}

	bool
	AbstractLightEmitter::updateVideoMemory (uint32_t readStateIndex, uint32_t frameIndex) noexcept
	{
		if ( readStateIndex >= m_publishedBlocks.size() || frameIndex >= MaxFrameRegionCount )
		{
			Tracer::error(this->getComponentType(), "Index overflow !");

			return false;
		}

		if ( m_sharedUniformBuffer != nullptr && frameIndex >= m_sharedUniformBuffer->frameCount() )
		{
			Tracer::error(this->getComponentType(), "Frame region beyond what the shared uniform buffer carries !");

			return false;
		}

		/* ⚠️ Set BEFORE the early returns: every bind of this frame reads it, whether or not this
		 * light needed an upload. Leaving it stale would point the dynamic offset at another
		 * frame's region — the very memory this partitioning exists to stop sharing. */
		m_currentFrameRegion = frameIndex;

		if ( m_sharedUniformBuffer == nullptr )
		{
			return true;
		}

		/* This region already holds exactly this generation. */
		if ( m_uploadedGeneration[frameIndex] == m_publishedGeneration[readStateIndex] )
		{
			return true;
		}

		if ( !m_sharedUniformBuffer->writeElementData(m_sharedUBOIndex, frameIndex, m_publishedBlocks[readStateIndex].data()) )
		{
			return false;
		}

		m_uploadedGeneration[frameIndex] = m_publishedGeneration[readStateIndex];

		return true;
	}

	void
	AbstractLightEmitter::enable (bool state) noexcept
	{
		this->setFlag(Enabled, state);

		/* Both ways: the render reads the PUBLISHED flag (publishedEnabled()), so switching off republishes too. */
		++m_logicGeneration;

		this->syncShadowMapRendering();
	}

	bool
	AbstractLightEmitter::toggle () noexcept
	{
		if ( this->isFlagEnabled(Enabled) )
		{
			this->disableFlag(Enabled);

			/* The render reads the PUBLISHED flag (publishedEnabled()): switching off republishes too. */
			++m_logicGeneration;

			this->syncShadowMapRendering();

			return false;
		}

		this->enableFlag(Enabled);

		++m_logicGeneration;

		this->syncShadowMapRendering();

		return true;
	}

	bool
	AbstractLightEmitter::enableShadowCasting (bool state) noexcept
	{
		if ( this->shadowMapResolution() == 0 )
		{
			TraceInfo{TracerTag} << "The shadow map texture wasn't requested at light creation ! Cancelling ...";

			return false;
		}

		const bool resumes = state && !this->isShadowCastingEnabled();

		this->setFlag(ShadowMapEnabled, state);

		/* The view of the shadow map and the light-space matrix follow the light only while it casts (move()): one which moved without a
		 * shadow takes its place again. */
		if ( resumes )
		{
			this->move(this->getWorldCoordinates());
		}

		this->requestVideoMemoryUpdate();

		this->syncShadowMapRendering();

		return true;
	}

	bool
	AbstractLightEmitter::setShadowMapRenderedOnce (bool state) noexcept
	{
		if ( state && this->shadowMapFollowsTheView() )
		{
			TraceWarning{TracerTag} << "The shadow map of light '" << this->name() << "' follows the view (cascaded) : it cannot be rendered once !";

			return false;
		}

		this->setFlag(ShadowMapRenderedOnce, state);

		this->syncShadowMapRendering();

		return true;
	}

	void
	AbstractLightEmitter::refreshShadowMap () const noexcept
	{
		if ( const auto shadowMap = this->shadowMap(); shadowMap != nullptr )
		{
			shadowMap->setRenderOutOfDate();
		}
	}

	void
	AbstractLightEmitter::syncShadowMapRendering () const noexcept
	{
		const auto shadowMap = this->shadowMap();

		if ( shadowMap == nullptr )
		{
			return;
		}

		/* Off: the light draws nothing, so nothing samples its map. It keeps its content; a light switched back on
		 * renders it on the next frame, before the frame that lights with it. */
		shadowMap->suspendRendering(!this->isEnabled());

		/* No shadow: the light passes stop sampling the map, the volumetric effects do not. It is drawn once, empty, and says "lit"
		 * everywhere. */
		const bool casts = this->isShadowCastingEnabled();
		const bool changed = shadowMap->setKeptEmpty(!casts);

		/* Continuous (the default) or on demand. Switching to on demand keeps the pending render of a continuous map
		 * (automatic rendering leaves it out of date), so a map is always rendered at least once. */
		shadowMap->setAutomaticRenderingState(casts && !this->isShadowMapRenderedOnce());

		if ( changed )
		{
			shadowMap->setRenderOutOfDate();
		}
	}

	void
	AbstractLightEmitter::setColor (const Base::PixelFactory::Color< float > & color) noexcept
	{
		if ( !this->acceptsFinite("setColor", color) )
		{
			return;
		}

		m_color = color;
		m_emissionChromaticity = m_color.unitLuminanceChromaticity();

		this->onColorChange(m_emissionChromaticity);

		this->requestVideoMemoryUpdate();
	}

	void
	AbstractLightEmitter::setIntensity (float intensity) noexcept
	{
		if ( !this->acceptsFinite("setIntensity", intensity) )
		{
			return;
		}

		m_intensity = intensity;

		this->onIntensityChange(m_intensity);

		/* The linked material follows at the publication (publishStateForRendering()). */
		this->requestVideoMemoryUpdate();
	}

	bool
	AbstractLightEmitter::linkEmissiveMaterial (const std::shared_ptr< Graphics::Material::StandardResource > & material, float emissiveStrength) noexcept
	{
		if ( material == nullptr )
		{
			Tracer::error(this->getComponentType(), "linkEmissiveMaterial() refused a null material !");

			return false;
		}

		if ( !std::isfinite(emissiveStrength) || emissiveStrength < 0.0F )
		{
			TraceError{this->getComponentType()} << "linkEmissiveMaterial() refused the emissive strength " << emissiveStrength << " (finite, >= 0) !";

			return false;
		}

		if ( !(m_intensity > 0.0F) )
		{
			TraceError{this->getComponentType()} << "linkEmissiveMaterial() needs a positive intensity to follow (it is " << m_intensity << ") !";

			return false;
		}

		m_linkedEmissiveMaterial = material;
		m_linkedEmissiveStrength = emissiveStrength;
		m_linkedIntensity = m_intensity;

		/* Its emission is this light's: the indirect diffuse must not count it a second time. */
		m_linkedEmissiveMaterial->setLightFace(true);

		this->syncLinkedEmissiveMaterial();

		return true;
	}

	void
	AbstractLightEmitter::unlinkEmissiveMaterial () noexcept
	{
		m_linkedEmissiveMaterial.reset();
	}

	void
	AbstractLightEmitter::syncLinkedEmissiveMaterial () const noexcept
	{
		if ( m_linkedEmissiveMaterial == nullptr )
		{
			return;
		}

		/* m_linkedIntensity > 0 by linkEmissiveMaterial(); an intensity <= 0 shows no emission. */
		const auto emissiveStrength = this->isEnabled() ? m_linkedEmissiveStrength * std::max(0.0F, m_intensity) / m_linkedIntensity : 0.0F;

		m_linkedEmissiveMaterial->setEmissiveStrengthValue(emissiveStrength);
	}

	uint32_t
	AbstractLightEmitter::UBOAlignment () const noexcept
	{
		if ( m_sharedUniformBuffer == nullptr )
		{
			return 0;
		}

		return m_sharedUniformBuffer->blockAlignedSize();
	}

	uint32_t
	AbstractLightEmitter::UBOOffset () const noexcept
	{
		if ( m_sharedUniformBuffer == nullptr )
		{
			return 0;
		}

		/* ⚠️ The offset is LOCAL to the bank the element lives in, exactly like
		 * SharedUniformBuffer::getByteOffsetForElement(). descriptorSet() already selects the bank
		 * from the GLOBAL index; feeding the global index to the offset too made the two disagree as
		 * soon as a scene held more lights of one type than a single 64 KiB bank can carry, pushing
		 * the dynamic offset past the end of the buffer (VUID-vkCmdBindDescriptorSets-pDynamicOffsets)
		 * or, worse, silently onto another light's block. */
		return static_cast< uint32_t >(m_sharedUniformBuffer->getByteOffsetForElement(m_sharedUBOIndex, m_currentFrameRegion));
	}

	const Vulkan::DescriptorSet *
	AbstractLightEmitter::descriptorSet ([[maybe_unused]] bool useShadowMap) const noexcept
	{
		if ( m_sharedUniformBuffer == nullptr )
		{
			return nullptr;
		}

		return m_sharedUniformBuffer->descriptorSet(m_sharedUBOIndex);
	}

	void
	AbstractLightEmitter::requestVideoMemoryUpdate () noexcept
	{
		if ( this->isEnabled() )
		{
			/* ⚠️ A generation, not a flag — see m_logicGeneration. Overflow is a non-issue: the
			 * comparison is for EQUALITY, so a wrap only ever costs one redundant re-publish. */
			++m_logicGeneration;
		}
	}

	void
	AbstractLightEmitter::setColorProjectionTexture (const std::shared_ptr< Vulkan::TextureInterface > & texture) noexcept
	{
		if ( texture == m_colorProjectionTexture )
		{
			return;
		}

		/* The one it replaces: its slot, and the end of its load. */
		this->unregisterColorProjectionFromBindless(this->usesCubemapColorProjection());

		m_colorProjectionTexture = texture;

		if ( m_colorProjectionTexture != nullptr && m_bindlessTextureSet != nullptr )
		{
			auto * resource = m_colorProjectionTexture->asResource();

			if ( resource != nullptr && resource->isLoaded() )
			{
				this->registerColorProjectionInBindless();
			}
			else if ( resource != nullptr )
			{
				this->observe(resource);

				/* ⚠️ Check-then-act: the texture may have finished loading between isLoaded() and observe(), and a
				 * LoadFinished sent in that window reached nobody. Recorded like the notification would have: the
				 * registration happens ONCE, in processLogics(). */
				if ( resource->isLoaded() )
				{
					this->recordResourceLoaded();
				}
			}
		}

		this->onColorProjectionChanged();

		++m_logicGeneration;
	}

	void
	AbstractLightEmitter::onResourceLoaded () noexcept
	{
		/* The colour projection texture is registered here, on the thread that owns the light.
		 * ⚠️ Only when it is not registered yet: the texture may have been replaced by a loaded one since the record. */
		if ( m_colorProjectionBindlessIndex != NoColorProjectionTexture )
		{
			return;
		}

		const auto * resource = m_colorProjectionTexture != nullptr ? m_colorProjectionTexture->asResource() : nullptr;

		if ( resource != nullptr && resource->isLoaded() )
		{
			this->registerColorProjectionInBindless();
		}
	}

	void
	AbstractLightEmitter::processLogics (const Scene & scene) noexcept
	{
		/* The colour projection texture finished loading (recorded by onNotification() on the loading thread, or by
		 * setColorProjectionTexture() for a load that ended while it subscribed): onResourceLoaded(), before the test
		 * below — a light that is off holds its projection ready too. */
		this->settleLoadedResource();

		if ( !this->isEnabled() )
		{
			return;
		}

		this->updateAnimations(scene.cycle());

		this->onProcessLightLogics(scene);
	}

	void
	AbstractLightEmitter::registerColorProjectionInBindless () noexcept
	{
		if ( m_bindlessTextureSet == nullptr || m_colorProjectionTexture == nullptr )
		{
			return;
		}

		if ( this->usesCubemapColorProjection() )
		{
			/* Check if the texture is a cube array (animated cubemap) or a regular cube. */
			if ( m_colorProjectionTexture->type() == Vulkan::TextureType::TextureCubeArray )
			{
				m_colorProjectionBindlessIndex = m_bindlessTextureSet->registerTextureCubeArray(m_colorProjectionTexture);
				m_colorProjectionIsCubeArray = true;
				m_colorProjectionFrameIndex = 0;
			}
			else
			{
				m_colorProjectionBindlessIndex = m_bindlessTextureSet->registerTextureCube(m_colorProjectionTexture);
				m_colorProjectionIsCubeArray = false;
				m_colorProjectionFrameIndex = NoColorProjectionTexture;
			}
		}
		else
		{
			/* An animated 2D texture holds one bindless slot per frame in flight, each frame writing only its own
			 * (Graphics::BindlessTextureManager::texture2DSlotCount()), while the light publishes ONE index per logic
			 * state, read by every frame: refused rather than read from a slot another frame rewrites (2026-12-15). */
			if ( Graphics::BindlessTextureManager::texture2DSlotCount(*m_colorProjectionTexture) > 1 )
			{
				TraceError{TracerTag} << "An animated 2D texture cannot be a light's color projection (no per-frame index): the projection is ignored.";

				m_colorProjectionBindlessIndex = NoColorProjectionTexture;
				m_colorProjectionIsCubeArray = false;
				m_colorProjectionFrameIndex = NoColorProjectionTexture;

				return;
			}

			m_colorProjectionBindlessIndex = m_bindlessTextureSet->registerTexture2D(m_colorProjectionTexture);
			m_colorProjectionIsCubeArray = false;
			m_colorProjectionFrameIndex = NoColorProjectionTexture;
		}

		if ( m_colorProjectionBindlessIndex != NoColorProjectionTexture )
		{
			TraceDebug{TracerTag} << "Color projection texture registered in bindless manager at index " << m_colorProjectionBindlessIndex << (m_colorProjectionIsCubeArray ? " (animated cube array)." : ".");
		}
		else
		{
			TraceError{TracerTag} << "Failed to register color projection texture in bindless manager!";
		}

		this->requestVideoMemoryUpdate();
	}

	void
	AbstractLightEmitter::unregisterColorProjectionFromBindless (bool useCubemap) noexcept
	{
		if ( m_colorProjectionBindlessIndex != NoColorProjectionTexture && m_bindlessTextureSet != nullptr && m_colorProjectionTexture != nullptr )
		{
			if ( useCubemap && m_colorProjectionIsCubeArray )
			{
				m_bindlessTextureSet->unregisterTextureCubeArray(m_colorProjectionTexture.get());
			}
			else if ( useCubemap )
			{
				m_bindlessTextureSet->unregisterTextureCube(m_colorProjectionTexture.get());
			}
			else
			{
				m_bindlessTextureSet->unregisterTexture2D(m_colorProjectionTexture.get());
			}

			m_colorProjectionBindlessIndex = NoColorProjectionTexture;
			m_colorProjectionFrameIndex = NoColorProjectionTexture;
			m_colorProjectionIsCubeArray = false;
		}

		if ( m_colorProjectionTexture != nullptr )
		{
			auto * resource = m_colorProjectionTexture->asResource();

			if ( resource != nullptr )
			{
				this->forget(resource);
			}
		}
	}
	bool
	AbstractLightEmitter::onNotification (const Base::ObservableTrait * /*observable*/, int notificationCode, const Base::Any & /*data*/) noexcept
	{
		if ( notificationCode == Resources::ResourceTrait::LoadFinished )
		{
			/* ⚠️ This runs on the thread that finished the load (a pool worker): nothing of the light is written here.
			 * The registration writes the projection's bindless index, its kind and its frame index, which the logic
			 * thread reads: it is done by processLogics(). */
			this->recordResourceLoaded();

			return false;
		}

		if ( notificationCode == Resources::ResourceTrait::LoadFailed )
		{
			TraceError{TracerTag} << "Color projection texture loading failed !";

			return false;
		}

		return true;
	}
}

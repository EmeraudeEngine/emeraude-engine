/*
 * src/Scenes/Component/Camera.cpp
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

#include "Camera.hpp"

/* STL inclusions. */
#include <cmath>
#include <iterator>
#include <utility>

/* Local inclusions. */
#include "Animations/AnimatableInterface.hpp"
#include "BlobTrait.hpp"
#include "Tracer.hpp"
#include "Variant.hpp"

namespace EmEn::Scenes::Component
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Animations;
	using namespace Graphics;

	void
	Camera::updateDeviceFromCoordinates (const CartesianFrame< float > & worldCoordinates, const Vector< 3, float > & worldVelocity) noexcept
	{
		if ( !this->hasOutputConnected() )
		{
			return;
		}

		/* NOTE: We send the new camera coordinates to update the matrices of render targets. */
		this->forEachOutputs([&worldCoordinates, &worldVelocity] (const auto & output) {
			output->updateDeviceFromCoordinates(worldCoordinates, worldVelocity);
		});
	}

	void
	Camera::onOutputDeviceConnected (EngineContext & /*engineContext*/, AbstractVirtualDevice & targetDevice) noexcept
	{
		/* When a new render target is connected, we initialize it with coordinates and camera properties. */
		if ( this->isPerspectiveProjection() )
		{
			/* ⚠️⚠️ THE NEAREST-OBJECT DISTANCE MUST BE PUSHED HERE TOO, and first. This is the
			 * FIRST push a target ever receives: every setter below is guarded by
			 * hasOutputConnected(), so a value set while nothing is connected — which is exactly
			 * what a viewer does while building its scene — is stored and never sent. Forgetting
			 * this line left the near plane at its 0.1 m default while the caller believed it was
			 * proportional, and the two small conformance models rendered ENTIRELY EMPTY. */
			targetDevice.updateNearestObjectDistance(m_nearestObjectDistance);
			targetDevice.updateVideoDeviceProperties(this->fieldOfView(), m_distance, false);
		}
		else
		{
			targetDevice.updateVideoDeviceProperties(m_near, m_far, true);
		}

		targetDevice.updateDeviceFromCoordinates(this->getWorldCoordinates(), this->getWorldVelocity());
	}

	void
	Camera::updateAllVideoDeviceProperties () const noexcept
	{
		if ( this->isPerspectiveProjection() )
		{
			this->forEachOutputs([&] (const auto & output) {
				/* ⚠️ The nearest-object distance goes FIRST: the properties update below derives the
				 * near plane from it, so pushing it afterwards would leave the projection one update
				 * behind. */
				output->updateNearestObjectDistance(m_nearestObjectDistance);
				output->updateVideoDeviceProperties(this->fieldOfView(), m_distance, false);
			});
		}
		else
		{
			this->forEachOutputs([&] (const auto & output) {
				output->updateVideoDeviceProperties(m_near, m_far, true);
			});
		}
	}

	void
	Camera::setPerspectiveProjection (float distance) noexcept
	{
		if ( !this->acceptsFinite("setPerspectiveProjection", distance) )
		{
			return;
		}

		this->enableFlag(PerspectiveProjection);

		/* NOTE: No field of view here. The framing belongs to the optics and the lens already
		 * mounted keeps it, which is exactly what one wants when coming back from an orthographic
		 * projection: the focus and framing are found unchanged. */
		/* NOTE: Owner ruling (2026-10-01): a distance <= 0 degenerates the projection (far below near): ignored. */
		if ( distance > 0.0F )
		{
			m_distance = distance;
		}
		else
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "': a view distance of " << distance << " m is ignored (it must be positive), keeping " << m_distance << " m.";
		}

		/* Update existing connected render targets. */
		if ( this->hasOutputConnected() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setFocalLength (float millimeters) noexcept
	{
		if ( !this->acceptsFinite("setFocalLength", millimeters) )
		{
			return;
		}

		/* THE single framing writer. The field of view is derived from this and the sensor
		 * (`fieldOfView()`), so there is nothing to keep in sync — the previous design stored both
		 * and had FOUR writers, one of which (setPerspectiveProjection) updated only the angle and
		 * left a stale focal length behind: the panel then reported a lens that did not match the
		 * image. A one-millimeter floor keeps the derived angle below 171 degrees, which also
		 * replaces the old clamp that allowed a geometrically meaningless 360. */
		m_focalLength = std::max(millimeters, 1.0F);

		if ( this->hasOutputConnected() && this->isPerspectiveProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setSensorWidth (float millimeters) noexcept
	{
		if ( !this->acceptsFinite("setSensorWidth", millimeters) )
		{
			return;
		}

		if ( this->isTechnicalCamera() )
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "' is a technical camera: its "
				"field of view is a geometric constraint, so the sensor format is locked. Ignoring "
				"the " << millimeters << " mm request.";

			return;
		}

		m_sensorWidth = std::max(1.0F, millimeters);

		/* CONSTANT LENS: the focal length is untouched, so the derived field of view changes —
		 * the physical crop factor. Only the render targets need to hear about it. */
		if ( this->hasOutputConnected() && this->isPerspectiveProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setTechnicalFieldOfView (float degrees) noexcept
	{
		if ( !this->acceptsFinite("setTechnicalFieldOfView", degrees) )
		{
			return;
		}

		this->enableFlag(TechnicalProjection);

		const auto clamped = std::clamp(std::abs(degrees), 1.0F, 179.0F);

		/* Expressed as the focal length that yields the angle on the current sensor, so the single
		 * source of truth still holds; the format is locked from here on so nothing can reframe it
		 * behind the caller's back. 90 degrees on a 24 mm-high sensor is exactly 12 mm. */
		m_focalLength = this->sensorHeight() / (2.0F * std::tan(Radian(clamped) * 0.5F));

		if ( this->hasOutputConnected() && this->isPerspectiveProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setNearestObjectDistance (float distance) noexcept
	{
		if ( !this->acceptsFinite("setNearestObjectDistance", distance) )
		{
			return;
		}

		if ( distance > 0.0F )
		{
			m_nearestObjectDistance = distance;
		}

		if ( this->hasOutputConnected() && this->isPerspectiveProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setDistance (float distance) noexcept
	{
		if ( !this->acceptsFinite("setDistance", distance) )
		{
			return;
		}

		/* NOTE: Owner ruling (2026-10-01): a distance <= 0 degenerates the projection (far below near): ignored. */
		if ( distance > 0.0F )
		{
			m_distance = distance;
		}
		else
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "': a view distance of " << distance << " m is ignored (it must be positive), keeping " << m_distance << " m.";
		}

		/* Update existing connected render targets (only if perspective projection is enabled). */
		if ( this->hasOutputConnected() && this->isPerspectiveProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setOrthographicProjection (float near, float far) noexcept
	{
		if ( !this->acceptsFinite("setOrthographicProjection", near, far) )
		{
			return;
		}

		this->disableFlag(PerspectiveProjection);

		m_near = std::min(0.0F, near);

		/* NOTE: Owner ruling (2026-10-01): a far distance <= 0 degenerates the projection: ignored. */
		if ( far > 0.0F )
		{
			m_far = far;
		}
		else
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "': an orthographic far distance of " << far << " m is ignored (it must be positive), keeping " << m_far << " m.";
		}

		/* Update existing connected render targets. */
		if ( this->hasOutputConnected() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setNear (float distance) noexcept
	{
		if ( !this->acceptsFinite("setNear", distance) )
		{
			return;
		}

		m_near = std::min(0.0F, distance);

		/* Update existing connected render targets (only for orthographic projection is enabled). */
		if ( this->hasOutputConnected() && this->isOrthographicProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::setFar (float distance) noexcept
	{
		if ( !this->acceptsFinite("setFar", distance) )
		{
			return;
		}

		/* NOTE: Owner ruling (2026-10-01): a far distance <= 0 degenerates the projection: ignored. */
		if ( distance <= 0.0F )
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "': a far distance of " << distance << " m is ignored (it must be positive), keeping " << m_far << " m.";

			return;
		}

		m_far = distance;

		/* Update existing connected render targets (only for orthographic projection is enabled). */
		if ( this->hasOutputConnected() && this->isOrthographicProjection() )
		{
			this->updateAllVideoDeviceProperties();
		}
	}

	void
	Camera::enableDepthOfField (bool state) noexcept
	{
		if ( this->isFlagEnabled(DepthOfFieldEnabled) == state )
		{
			return;
		}

		this->setFlag(DepthOfFieldEnabled, state);

		/* NOTE: Nobody observes this in the engine — the render thread POLLS the four flags
		 * every frame (PostProcessStack::syncCameraEffects); the notification remains for
		 * application-side observers. */
		this->notify(PhysicalEffectsToggled);
	}

	void
	Camera::enableHDR (bool state) noexcept
	{
		if ( this->isFlagEnabled(HDREnabled) == state )
		{
			return;
		}

		this->setFlag(HDREnabled, state);

		/* NOTE: Nobody observes this in the engine — the render thread POLLS the four flags
		 * every frame (PostProcessStack::syncCameraEffects); the notification remains for
		 * application-side observers. */
		this->notify(PhysicalEffectsToggled);
	}

	void
	Camera::enableBloom (bool state) noexcept
	{
		if ( this->isFlagEnabled(BloomEnabled) == state )
		{
			return;
		}

		this->setFlag(BloomEnabled, state);

		/* NOTE: Nobody observes this in the engine — the render thread POLLS the four flags
		 * every frame (PostProcessStack::syncCameraEffects); the notification remains for
		 * application-side observers. */
		this->notify(PhysicalEffectsToggled);
	}

	void
	Camera::enableMotionBlur (bool state) noexcept
	{
		if ( this->isFlagEnabled(MotionBlurEnabled) == state )
		{
			return;
		}

		this->setFlag(MotionBlurEnabled, state);

		/* NOTE: Nobody observes this in the engine — the render thread POLLS the four flags
		 * every frame (PostProcessStack::syncCameraEffects); the notification remains for
		 * application-side observers. */
		this->notify(PhysicalEffectsToggled);
	}

	void
	Camera::addLensEffect (const std::shared_ptr< DirectPostProcessEffect > & effect) noexcept
	{
		{
			const Base::MutexLock lock{m_lensEffectsAccess};

			/* We don't want to notify an effect twice. */
			if ( m_lensEffects != nullptr && std::ranges::find(*m_lensEffects, effect) != m_lensEffects->cend() )
			{
				return;
			}

			/* Copy-on-write publication: a reader holding the previous snapshot keeps
			 * iterating a list that never changes under it. */
			auto nextList = m_lensEffects != nullptr ? std::make_shared< DirectEffectList >(*m_lensEffects) : std::make_shared< DirectEffectList >();
			nextList->emplace_back(effect);

			m_lensEffects = std::move(nextList);
		}

		this->notify(LensEffectsChanged);
	}

	void
	Camera::removeLensEffect (const std::shared_ptr< DirectPostProcessEffect > & effect) noexcept
	{
		{
			const Base::MutexLock lock{m_lensEffectsAccess};

			if ( m_lensEffects == nullptr )
			{
				return;
			}

			const auto lensIt = std::ranges::find(*m_lensEffects, effect);

			if ( lensIt == m_lensEffects->cend() )
			{
				return;
			}

			/* Copy-on-write publication; the removed effect stays alive in every snapshot
			 * still retained by the renderer (per frame in flight), which is what makes the
			 * removal safe for command buffers already recorded against it. */
			auto nextList = std::make_shared< DirectEffectList >(*m_lensEffects);
			nextList->erase(nextList->cbegin() + std::distance(m_lensEffects->cbegin(), lensIt));

			m_lensEffects = std::move(nextList);
		}

		this->notify(LensEffectsChanged);
	}

	void
	Camera::clearLensEffects () noexcept
	{
		{
			const Base::MutexLock lock{m_lensEffectsAccess};

			if ( m_lensEffects == nullptr || m_lensEffects->empty() )
			{
				return;
			}

			/* nullptr IS the empty snapshot; the old list survives in retained snapshots. */
			m_lensEffects.reset();
		}

		this->notify(LensEffectsChanged);
	}

	bool
	Camera::copyPhotographicSetup (const Camera & source) noexcept
	{
		if ( &source == this )
		{
			return true;
		}

		if ( this->isTechnicalCamera() || source.isTechnicalCamera() )
		{
			TraceWarning{ClassId} << "Camera '" << this->name() << "' does not take the photographic setup of camera '" << source.name() << "': a technical camera (its field of view is a geometric constraint) has none.";

			return false;
		}

		/* The format. The FRAMING stays this camera's: the field of view depends on the focal length over the sensor
		 * width only, so the same shot on another format is the focal length scaled by the ratio of the widths.
		 * NOTE: An exact comparison on purpose: with the same format the focal length is not touched at all, so a
		 * copy at every cut never drifts it (both widths are >= 1 mm, setSensorWidth()). */
		if ( m_sensorWidth != source.m_sensorWidth )
		{
			m_focalLength = std::max(m_focalLength * (source.m_sensorWidth / m_sensorWidth), 1.0F);
			m_sensorWidth = source.m_sensorWidth;
		}

		/* The body: every value below was validated by the source's own setters. */
		m_distance = source.m_distance;
		m_aperture = source.m_aperture;
		m_focusDistance = source.m_focusDistance;
		m_shutterSpeed = source.m_shutterSpeed;
		m_minSensitivity = source.m_minSensitivity;
		m_maxSensitivity = source.m_maxSensitivity;
		m_sensitivity = source.m_sensitivity;
		m_meteringLowPercentile = source.m_meteringLowPercentile;
		m_meteringHighPercentile = source.m_meteringHighPercentile;
		m_bloomThreshold = source.m_bloomThreshold;
		m_bloomIntensity = source.m_bloomIntensity;
		m_exposureCompensation = source.m_exposureCompensation;

		this->setFlag(AutoFocusEnabled, source.isAutoFocusEnabled());
		this->setFlag(AutoExposureEnabled, source.isAutoExposureEnabled());

		/* The materialized effects, through their own switches: each tells its observers when it changes. */
		this->enableDepthOfField(source.isDepthOfFieldEnabled());
		this->enableMotionBlur(source.isMotionBlurEnabled());
		this->enableBloom(source.isBloomEnabled());
		this->enableHDR(source.isHDREnabled());

		/* The lens stack: the source's immutable snapshot, shared. The two locks are never held together (the source's
		 * is taken and released inside lensEffects()). */
		{
			auto snapshot = source.lensEffects();
			auto changed = false;

			{
				const Base::MutexLock lock{m_lensEffectsAccess};

				const auto hadEffects = m_lensEffects != nullptr && !m_lensEffects->empty();
				const auto hasEffects = snapshot != nullptr && !snapshot->empty();

				changed = (hadEffects || hasEffects) && m_lensEffects != snapshot;

				m_lensEffects = std::move(snapshot);
			}

			if ( changed )
			{
				this->notify(LensEffectsChanged);
			}
		}

		/* The view distance and the format reach the connected render targets. */
		if ( this->hasOutputConnected() )
		{
			this->updateAllVideoDeviceProperties();
		}

		return true;
	}

	bool
	Camera::playAnimation (uint8_t animationID, const Variant & value, size_t /*cycle*/) noexcept
	{
		switch ( animationID )
		{
			case Distance  :
				this->setDistance(value.asFloat());
				return true;

			case Aperture :
				this->setAperture(value.asFloat());
				return true;

			case FocalLength :
				this->setFocalLength(value.asFloat());
				return true;

			/* NOTE: Animating the focus = a focus pull; it implies manual focus. */
			case FocusDistance :
				this->setFocusDistance(value.asFloat());
				return true;

			case ExposureCompensation :
				this->setExposureCompensation(value.asFloat());
				return true;

			default:
				return false;
		}
	}
}

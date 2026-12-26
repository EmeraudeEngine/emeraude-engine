/*
 * src/Scenes/Toolkit.hpp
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
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for usages. */
#include "BlobTrait.hpp"
#include "Constants.hpp"
#include "Graphics/CloudShapeResource.hpp"
#include "Graphics/Geometry/IndexedVertexResource.hpp" // IWYU pragma: keep (a template body converts its default resource: complete type)
#include "Graphics/Geometry/ResourceGenerator.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/MultiLayerMeshResource.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/RenderTarget/Texture.hpp"
#include "Graphics/Types.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Space3D/Sphere.hpp"
#include "Math/Vector.hpp"
#include "Physics/BodyPhysicalProperties.hpp"
#include "Physics/Physics.hpp"
#include "Physics/SphereCollisionModel.hpp" // IWYU pragma: keep (a template body builds one: complete type)
#include "Physics/PhysicalMaterial.hpp"
#include "Physics/TriangleMeshCollisionModel.hpp"
#include "PixelFactory/Color.hpp"
#include "Randomizer.hpp"
#include "Resources/Manager.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "Scenes/Component/BlastVolume.hpp"
#include "Scenes/Component/CelestialClock.hpp"
#include "Scenes/Component/CloudVolume.hpp"
#include "Scenes/Component/DirectionalLight.hpp" // IWYU pragma: keep (a template body builds one: complete type)
#include "Scenes/Component/FlameVolume.hpp"
#include "Scenes/Component/PointLight.hpp" // IWYU pragma: keep (a template body builds one: complete type)
#include "Scenes/Component/SpotLight.hpp" // IWYU pragma: keep (a template body builds one: complete type)
#include "Scenes/Component/Visual.hpp"
#include "Scenes/EffectsToolkit/CameraPresets.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/StaticEntity.hpp"
#include "SettingKeys.hpp"
#include "Tracer.hpp"
#include "VertexFactory/Shape.hpp"
#include "VertexFactory/TreeMesh.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;
}

namespace EmEn::Graphics
{
	class ImposterAtlas;
	class ViewMatrices2DUBO;
	class ViewMatrices3DUBO;
}

namespace EmEn::Scenes
{
	struct DirectionalShadowOptions;
}

namespace EmEn::Scenes::Component
{
	class Abstract;
	class Camera;
	class SphericalPushModifier;
}

namespace EmEn::Scenes
{
	/**
	 * @brief Entity generation policy.
	 */
	enum class EMEN_API GenPolicy : uint8_t
	{
		/** @brief Simple creation of entity. */
		Simple,
		/** @brief The entity will be set for further component creation. */
		Reusable,
		/**
		 * @brief The entity will be set to be the parent of future node creation.
		 * @note This policy will be ignored for static entity.
		 */
		Parent
	};

	/**
	 * @brief Class representing temporarily the link between a based-class entity and a new component.
	 * @tparam entity_t The type of entity.
	 * @tparam component_t The type of component.
	 */
	template< typename entity_t, typename component_t >
	requires (std::is_base_of_v< AbstractEntity, entity_t > && std::is_base_of_v< Component::Abstract, component_t >)
	class BuiltEntity final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"BuiltEntity"};

			/**
			 * @brief Constructs a default built entity.
			 */
			BuiltEntity () = default;

			/**
			 * @brief Constructs a built entity.
			 * @param entity A smart pointer over a scene entity.
			 * @param component A smart pointer over the build component.
			 */
			BuiltEntity (std::shared_ptr< entity_t > entity, std::shared_ptr< component_t > component) noexcept
				: m_entity{std::move(entity)},
				m_component{std::move(component)}
			{

			}

			/**
			 * @brief Returns whether the built entity is valid.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isValid () const noexcept
			{
				return !static_cast< bool >(m_entity == nullptr || m_component == nullptr);
			}

			/**
			 * @brief Returns the node or static entity smart-pointer.
			 * @return std::shared_ptr< entity_t >
			 */
			[[nodiscard]]
			std::shared_ptr< entity_t >
			entity () const noexcept
			{
				return m_entity;
			}

			/**
			 * @brief Returns the component smart-pointer.
			 * @return std::shared_ptr< component_t >
			 */
			[[nodiscard]]
			std::shared_ptr< component_t >
			component () const noexcept
			{
				return m_component;
			}

		private:

			std::shared_ptr< entity_t > m_entity;
			std::shared_ptr< component_t > m_component;
	};

	/**
	 * @brief This class eases the build of a scene.
	 */
	class EMEN_API Toolkit final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ScenesToolkit"};

			/**
			 * @brief Constructs the toolkit to help at building a scene.
			 * @param settings A reference to the settings.
			 * @param resourceManager A reference to the resource manager.
			 * @param scene A reference to a scene smart pointer.
			 */
			explicit
			Toolkit (Settings & settings, Resources::Manager & resourceManager, const std::shared_ptr< Scene > & scene = {}) noexcept
				: m_settings{settings},
				m_resourceManager{resourceManager},
				m_scene{scene}
			{

			}

			/**
			 * @brief Gives access to the resource manager.
			 * @return Resources::Manager &
			 */
			[[nodiscard]]
			Resources::Manager &
			resourceManager () const noexcept
			{
				return m_resourceManager;
			}

			/**
			 * @brief Enables or disable the debug mode. This will force debugging over all created things.
			 * @param state The state.
			 * @return Toolkit &
			 */
			Toolkit &
			enableDebug (bool state) noexcept
			{
				m_debug = state;

				return *this;
			}

			/**
			 * @brief Returns if the toolkit has debug mode enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isDebugEnabled () const noexcept
			{
				return m_debug;
			}

			/**
			 * @brief Sets a scene for the toolkit.
			 * @return Toolkit &
			 */
			Toolkit &
			setScene (const std::shared_ptr< Scene > & scene) noexcept
			{
				m_scene = scene;

				return *this;
			}

			/**
			 * @brief Gives back the access to the current scene.
			 * @return shared_ptr< Scene >
			 */
			[[nodiscard]]
			std::shared_ptr< Scene >
			scene () const noexcept
			{
				return m_scene;
			}

			/**
			 * @brief Sets the cursor position of the builder at the world location.
			 * @param xPosition The position on X axis.
			 * @param yPosition The position on Y axis.
			 * @param zPosition The position on Z axis.
			 * @return Toolkit &
			 */
			Toolkit &
			setCursor (float xPosition, float yPosition, float zPosition) noexcept
			{
				m_cursorFrame.reset();
				m_cursorFrame.setPosition(xPosition, yPosition, zPosition);

				return *this;
			}

			/**
			 * @brief Sets the cursor position of the builder at the world location using a vector.
			 * @param position A vector to define the position.
			 * @return Toolkit &
			 */
			Toolkit &
			setCursor (const Base::Math::Vector< 3, float > & position) noexcept
			{
				m_cursorFrame.reset();
				m_cursorFrame.setPosition(position);

				return *this;
			}

			/**
			 * @brief Sets the cursor position of the builder at the world location using coordinates.
			 * @param coordinates A reference to a cartesian frame to extract the position from.
			 * @return Toolkit &
			 */
			Toolkit &
			setCursor (const Base::Math::CartesianFrame< float > & coordinates) noexcept
			{
				m_cursorFrame = coordinates;

				return *this;
			}

			/**
			 * @brief Returns the cursor frame.
			 * @return Coordinates &
			 */
			[[nodiscard]]
			const Base::Math::CartesianFrame< float > &
			cursor () const noexcept
			{
				return m_cursorFrame;
			}

			/**
			 * @brief Sets a node which will be responsible for being the parent of the next node created.
			 * @note The cursor will use a parent node coordinates system.
			 * @param node A reference to a scene node smart pointer.
			 * @return Toolkit &
			 */
			Toolkit &
			setParentNode (const std::shared_ptr< Node > & node) noexcept
			{
				m_nodeGenerationPolicy = GenPolicy::Parent;
				m_previousNode = node;

				return *this;
			}

			/**
			 * @brief Sets a node where the next entity component will be generated instead of creating a new one.
			 * @param node A reference to a scene node smart pointer.
			 * @return Toolkit &
			 */
			Toolkit &
			setReusableNode (const std::shared_ptr< Node > & node) noexcept
			{
				m_nodeGenerationPolicy = GenPolicy::Reusable;
				m_previousNode = node;

				return *this;
			}

			/**
			 * @brief Sets a static entity where the next entity component will be generated instead of creating a new one.
			 * @param staticEntity A reference to a static entity smart pointer.
			 * @return Toolkit &
			 */
			Toolkit &
			setReusableStaticEntity (const std::shared_ptr< StaticEntity > & staticEntity) noexcept
			{
				m_staticEntityGenerationPolicy = GenPolicy::Reusable;
				m_previousStaticEntity = staticEntity;

				return *this;
			}

			/**
			 * @brief Reset the entity generation state of the toolkit by default.
			 * @return Toolkit &
			 */
			Toolkit &
			clearGenerationParameters () noexcept
			{
				m_nodeGenerationPolicy = GenPolicy::Simple;
				m_previousNode.reset();
				m_staticEntityGenerationPolicy = GenPolicy::Simple;
				m_previousStaticEntity.reset();

				m_cursorFrame.reset();

				return *this;
			}

			/**
			 * @brief Generates a new scene node using the cursor.
			 * @param entityName A reference to a string for the entity entityName. Default auto-generated.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @param movable Set the movable property of the node. Default true.
			 * @return std::shared_ptr< Node >
			 */
			[[nodiscard]]
			std::shared_ptr< Node > generateNode (const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple, bool movable = true) noexcept;

			/**
			 * @brief Generates a new scene node pointing toward a location and using the cursor.
			 * @param entityName A reference to a string for the entity name. Default auto-generated.
			 * @param lookAt The position where the node points to.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @param movable Set the movable property of the node. Default, 'true'.
			 * @return std::shared_ptr< Node >
			 */
			[[nodiscard]]
			std::shared_ptr< Node > generateNode (const Base::Math::Vector< 3, float > & lookAt, const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple, bool movable = true) noexcept;

			/**
			 * @brief Generates a new static entity using the cursor.
			 * @param entityName A reference to a string for the entity name. Default auto-generated.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @return std::shared_ptr< StaticEntity >
			 */
			[[nodiscard]]
			std::shared_ptr< StaticEntity > generateStaticEntity (const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple) noexcept;

			/**
			 * @brief Generates a new static entity pointing toward a location and using the cursor.
			 * @param entityName A reference to a string for the entity name. Default auto-generated.
			 * @param lookAt The position where the node points to.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @return std::shared_ptr< StaticEntity >
			 */
			[[nodiscard]]
			std::shared_ptr< StaticEntity > generateStaticEntity (const Base::Math::Vector< 3, float > & lookAt, const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple) noexcept;

			/**
			 * @brief Generates a new entity using the cursor.
			 * @note Shortcut to Toolkit::generateNode() and Toolkit:: generateStaticEntity().
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string for the entity name. Default auto-generated.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @return std::shared_ptr< entity_t >
			 */
			template< typename entity_t = StaticEntity >
			[[nodiscard]]
			std::shared_ptr< entity_t >
			generateEntity (const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				if constexpr ( std::is_same_v< entity_t, Node > )
				{
					return this->generateNode(entityName, genPolicy);
				}
				else if constexpr ( std::is_same_v< entity_t, StaticEntity > )
				{
					return this->generateStaticEntity(entityName, genPolicy);
				}
				else
				{
					return nullptr;
				}
			}

			/**
			 * @brief Generates a new entity pointing toward a location and using the cursor.
			 * @note Shortcut to Toolkit::generateNode() and Toolkit:: generateStaticEntity().
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param lookAt The position where the entity points to.
			 * @param entityName A reference to a string for the entity name. Default, auto-generated.
			 * @param genPolicy Set the entity generation policy. Default, 'Simple'.
			 * @return std::shared_ptr< entity_t >
			 */
			template< typename entity_t = StaticEntity >
			[[nodiscard]]
			std::shared_ptr< entity_t >
			generateEntity (const Base::Math::Vector< 3, float > & lookAt, const std::string & entityName = {}, GenPolicy genPolicy = GenPolicy::Simple) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				if constexpr ( std::is_same_v< entity_t, Node > )
				{
					return this->generateNode(lookAt, entityName, genPolicy);
				}
				else if constexpr ( std::is_same_v< entity_t, StaticEntity > )
				{
					return this->generateStaticEntity(lookAt, entityName, genPolicy);
				}
				else
				{
					return nullptr;
				}
			}

			/**
			 * @brief Generates a camera using the perspective projection.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the camera component.
			 * @param focalLength The lens focal length in millimeters, on a full-frame sensor —
			 * the camera is framed like a real appliance, the field of view being derived from the
			 * optics. Default 13.096 mm, which is the historical 85 degree framing. Reference
			 * points: 12 mm = 90 deg, 20.8 mm = 60 deg, 25.7 mm = 50 deg, 50 mm = 27 deg.
			 * @param lookAt A position where the camera should initially look at. Default, [0,0,0].
			 * @param primaryDevice Set the camera as the primary device. Default, 'false'.
			 * @param showModel Enables a model to visualize the camera. Default, 'false'.
			 * @param preset The photographic preset token (physical camera model): optics,
			 * exposure, DoF/HDR materialization and lens effects in one word. Default, 'Normal'
			 * (bare camera). NOTE: perspective cameras only — the thin-lens DoF model is
			 * meaningless under an orthographic projection.
			 * @return BuiltEntity< entity_t, Component::Camera >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Camera >
			generatePerspectiveCamera (const std::string & entityName, float focalLength = DefaultGraphicsFocalLength, const Base::Math::Vector< 3, float > & lookAt = {}, bool primaryDevice = false, bool showModel = false, EffectsToolkit::CameraPreset preset = EffectsToolkit::CameraPreset::Normal) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(lookAt, entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				const auto distance = this->viewDistanceSetting();

				/* Create the camera component. */
				auto builder = entity->template componentBuilder< Component::Camera >(entityName);

				if ( primaryDevice )
				{
					builder.asPrimary();
				}

				auto component = builder.setup([focalLength, distance] (auto & camera) {
					camera.setFocalLength(focalLength);
					camera.setPerspectiveProjection(distance);
				}).build();

				/* Photographic preset (physical camera model). 'Normal' is a no-op on a
				 * freshly built camera. */
				if ( component != nullptr && preset != EffectsToolkit::CameraPreset::Normal )
				{
					EffectsToolkit::CameraPresets::Apply(*component, preset);
				}

				if ( showModel )
				{
					entity->enableVisualDebug(m_resourceManager, VisualDebugType::Camera);
				}

				return {entity, component};
			}

			/**
			 * @brief Generates a camera using the perspective projection, with a consumer camera style.
			 * @note The style is applied at creation (EffectsToolkit::CameraPresets::Apply(camera, style)); there is
			 * no global style registration (Ave Robustus II P5, 2026-10-16).
			 * @tparam entity_t The type of entity, a scene node or a static entity.
			 * @param entityName The used for the node and the camera component.
			 * @param focalLength The lens focal length in millimeters, on a full-frame sensor.
			 * @param lookAt A position where the camera should initially look at.
			 * @param primaryDevice Set the camera as the primary device.
			 * @param showModel Enables a model to visualize the camera.
			 * @param style A reference to the camera style (the extension contract).
			 * @return BuiltEntity< entity_t, Component::Camera >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Camera >
			generatePerspectiveCamera (const std::string & entityName, float focalLength, const Base::Math::Vector< 3, float > & lookAt, bool primaryDevice, bool showModel, const EffectsToolkit::CameraStyle & style) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				auto built = this->generatePerspectiveCamera< entity_t >(entityName, focalLength, lookAt, primaryDevice, showModel, EffectsToolkit::CameraPreset::Normal);

				if ( built.component() != nullptr )
				{
					EffectsToolkit::CameraPresets::Apply(*built.component(), style);
				}

				return built;
			}

			/**
			 * @brief Generates a camera using the orthographic projection.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the camera component.
			 * @param size The square size of the capture. Default 1.0.
			 * @param lookAt A position where the camera should initially look at. Default, [0,0,0].
			 * @param primaryDevice Declare this camera as the primary video device. Default, 'false'.
			 * @param showModel Display a model to visualize the camera. Default, 'false'.
			 * @return BuiltEntity< Node, Component::Camera >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Camera >
			generateOrthographicCamera (const std::string & entityName, float size = 1.0F, const Base::Math::Vector< 3, float > & lookAt = {}, bool primaryDevice = false, bool showModel = false) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(lookAt, entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the camera component. */
				auto builder = entity->template componentBuilder< Component::Camera >(entityName);

				if ( primaryDevice )
				{
					builder.asPrimary();
				}

				auto component = builder.setup([size] (auto & camera) {
					camera.setOrthographicProjection(-size, size);
				}).build();

				if ( showModel )
				{
					entity->enableVisualDebug(m_resourceManager, VisualDebugType::Camera);
				}

				return {entity, component};
			}

			/**
			 * @brief Generates a camera prepared for rendering an environment for use in a reflection or a skybox.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the camera component.
			 * @param primaryDevice Declare this camera as the primary video device. Default, 'false'.
			 * @param showModel Display a model to visualize the camera. Default, 'false'.
			 * @return BuiltEntity< entity_t, Component::Camera >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Camera >
			generateCubemapCamera (const std::string & entityName, bool primaryDevice = false, bool showModel = false) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				const auto distance = this->viewDistanceSetting();

				/* Create the camera component. */
				auto builder = entity->template componentBuilder< Component::Camera >(entityName);

				if ( primaryDevice )
				{
					builder.asPrimary();
				}

				auto component = builder.setup([distance] (auto & camera) {
					/* ⚠️ A cube face is strictly 90 degrees or the six faces do not join, so this is
					 * a GEOMETRIC constraint, not a lens choice: it goes through the technical
					 * entry point, which also locks the sensor format against a later reframe. */
					camera.setTechnicalFieldOfView(90.0F);
					camera.setPerspectiveProjection(distance);
				}).build();

				if ( showModel )
				{
					entity->enableVisualDebug(m_resourceManager, VisualDebugType::Camera);
				}

				return {entity, component};
			}

			/**
			 * @brief Generates a directional light. Like the sun.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the light emitter component.
			 * @param color The color of the light. Default, white.
			 * @param intensity The ILLUMINANCE on a surface facing the light, in lux (direct sunlight 100000, overcast 10000, an office interior ~500, full moon 0.25).
			 * @return BuiltEntity< entity_t, Component::DirectionalLight >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::DirectionalLight >
			generateDirectionalLight (const std::string & entityName, const Base::PixelFactory::Color< float > & color = Base::PixelFactory::White, float intensity = 1.0F) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the light component. */
				auto component = entity->template componentBuilder< Component::DirectionalLight >(entityName)
					.setup([color, intensity] (auto & light) {
						light.setColor(color);
						/* The intensity parameter is an ILLUMINANCE in lux — direct sunlight is
						 * 100000, overcast daylight 10000, an office interior ~500. */
						light.setIlluminance(intensity);
					}).build();

				return {entity, component};
			}

			/**
			 * @brief Generates a directional light. Like the sun.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the light emitter component.
			 * @param color The color of the light. Default, white.
			 * @param intensity The ILLUMINANCE on a surface facing the light, in lux (direct sunlight 100000, overcast 10000, an office interior ~500, full moon 0.25).
			 * @param shadowMapResolution The shadow map resolution. Default disabled (0).
			 * @param coverageSize The coverage size in world units.
			 * @return BuiltEntity< entity_t, Component::DirectionalLight >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::DirectionalLight >
			generateDirectionalLight (const std::string & entityName, const Base::PixelFactory::Color< float > & color, float intensity, uint32_t shadowMapResolution, float coverageSize) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the light component. */
				auto component = entity->template componentBuilder< Component::DirectionalLight >(entityName)
					.setup([color, intensity] (auto & light) {
						light.setColor(color);
						/* The intensity parameter is an ILLUMINANCE in lux — direct sunlight is
						 * 100000, overcast daylight 10000, an office interior ~500. */
						light.setIlluminance(intensity);
					}).build(shadowMapResolution, coverageSize);

				return {entity, component};
			}

			/**
			 * @brief Generates a directional light with Cascaded Shadow Mapping (CSM). Like the sun.
			 * @note CSM automatically derives shadow coverage from the main camera frustum.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the light emitter component.
			 * @param color The color of the light.
			 * @param intensity The ILLUMINANCE on a surface facing the light, in lux (direct sunlight 100000, overcast 10000, an office interior ~500, full moon 0.25).
			 * @param shadowMapResolution The shadow map resolution per cascade. 0 = no shadow map: the light lights without shadow.
			 * @param cascadeCount The number of cascades (1-4).
			 * @param lambda The split factor (0 = linear, 1 = logarithmic, 0.5 = balanced).
			 * @param csmScale The zoom scale for CSM coverage (1.0 = full frustum, 2.0 = zoom x2, 4.0 = zoom x4). Default is 1.0.
			 * @return BuiltEntity< entity_t, Component::DirectionalLight >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::DirectionalLight >
			generateDirectionalLight (const std::string & entityName, const Base::PixelFactory::Color< float > & color, float intensity, uint32_t shadowMapResolution, uint32_t cascadeCount, float lambda, float csmScale = 1.0F) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the light component with CSM. */
				auto component = entity->template componentBuilder< Component::DirectionalLight >(entityName)
					.setup([color, intensity] (auto & light) {
						light.setColor(color);
						/* The intensity parameter is an ILLUMINANCE in lux — direct sunlight is
						 * 100000, overcast daylight 10000, an office interior ~500. */
						light.setIlluminance(intensity);
					}).build(shadowMapResolution, cascadeCount, lambda, csmScale);

				return {entity, component};
			}

			/**
			 * @brief Generates a volumetric cloud at the cursor: a NON-COLLIDABLE entity carrying a
			 * Component::CloudVolume.
			 * @note The shape is grown on the thread pool and shared BY NAME: two clouds asking for the
			 * same parameters share one voxel grid (vary the seed to vary the cloud). The cloud appears
			 * the frame its shape lands; the scene draws it with no other step
			 * (PostProcessStack::syncSceneEffects()).
			 * @note ⚠️ Collision off BEFORE the component is linked: its box would otherwise become a
			 * solid collision model the moment it joins the entity. The bounding primitives stay, which
			 * is what the editor picks on — a cloud is traversable AND can be grabbed with the gizmo.
			 * @note The entity's scale stretches the cloud, and KEEPS ITS LOOK (the extinction follows
			 * the height — owner decision, 2026-09-24).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The name of the entity and of the component.
			 * @param shapeParameters The generation parameters of the shape.
			 * @param width The width of the unscaled cloud along its local X, in metres. The height and
			 * the depth follow the shape's proportions.
			 * @param look The look. Default a cumulus.
			 * @return BuiltEntity< entity_t, Component::CloudVolume >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::CloudVolume >
			generateCloud (const std::string & entityName, const Graphics::CloudShapeResource::Parameters & shapeParameters, float width, const Component::CloudVolume::Look & look = {}) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				if ( width <= 0.0F )
				{
					return {};
				}

				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				entity->setCollidable(false);

				/* ⚠️ Captured BY VALUE: the lambda runs on a worker thread, after this frame. */
				const auto shape = m_resourceManager.container< Graphics::CloudShapeResource >()->getOrCreateResource(
					Graphics::CloudShapeResource::resourceName(shapeParameters),
					[shapeParameters] (Graphics::CloudShapeResource & resource) {
						return resource.load(shapeParameters);
					}
				);

				/* Sized from the parameters, not from the shape: it may still be growing. */
				const auto halfExtents = Graphics::CloudShapeResource::proportionsOf(shapeParameters) * (width * 0.5F);

				auto component = entity->template componentBuilder< Component::CloudVolume >(entityName).build(shape, halfExtents, look);

				return {entity, component};
			}

			/**
			 * @brief Generates a flame at the cursor, with the light it gives: a NON-COLLIDABLE entity carrying a
			 * Component::FlameVolume and its companion Component::PointLight.
			 * @note The FOOT of the flame is on the cursor; the entity is the centre of its box, above. The scene draws it with no other
			 * step (PostProcessStack::syncSceneEffects()).
			 * @note The light has the power, the colour and the flicker of the flame: its own setters are overwritten at every tick.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The name of the entity and of the flame; the light is named after it, with "Light" at the end.
			 * @param size The size of the fire, in metres. Refused (nothing is built) unless both are above 0.
			 * @param emission What it emits. Default a hearth, 3 000 lumens.
			 * @param look The look. Default a wood fire.
			 * @param lightRadius The radius of the light, in metres: a culling bound (generatePointLight()).
			 * @return BuiltEntity< entity_t, Component::FlameVolume >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::FlameVolume >
			generateFlame (const std::string & entityName, const Component::FlameVolume::Size & size, const Component::FlameVolume::Emission & emission = {}, const Component::FlameVolume::Look & look = {}, float lightRadius = Component::AbstractLightEmitter::DefaultRadius) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				if ( size.width <= 0.0F || size.height <= 0.0F )
				{
					return {};
				}

				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* BEFORE the component is linked: see generateCloud(). */
				entity->setCollidable(false);

				const auto halfExtents = Component::FlameVolume::boxOf(size, look.turbulence);

				entity->moveY(halfExtents[Base::Math::Y], Base::Math::TransformSpace::Local);

				auto component = entity->template componentBuilder< Component::FlameVolume >(entityName).build(halfExtents, look, emission);

				if ( component == nullptr )
				{
					return {};
				}

				const auto light = entity->template componentBuilder< Component::PointLight >(entityName + "Light")
					.setup([lightRadius, &emission] (auto & pointLight) {
						pointLight.setRadius(lightRadius);
						pointLight.setLuminousPower(emission.luminousPower);
					}).build(0);

				component->linkLight(light);

				return {entity, component};
			}

			/**
			 * @brief Generates an explosion at the cursor, with the light it gives: a NON-COLLIDABLE entity carrying a
			 * Component::BlastVolume and its companion Component::PointLight. It bursts at the next logic tick.
			 * @note The cursor is where the charge goes off: the explosion finds the surface it is next to by itself, and bursts against it
			 * (Component::BlastVolume::build()). ⚠️ Among what the scene holds at this call: a ground or a wall still loading is not found.
			 * @note Once over, the explosion leaves the entity by itself; the entity is the caller's to destroy.
			 * @note Before a fight, Scene::expectCombustion() builds what draws it, and a preset from the `BlastPresets` store has its light
			 * measured already: the first one is drawn from its first instant, without a hitch.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The name of the entity and of the explosion; the light is named after it, with "Light" at the end.
			 * @param preset What it is made of. Refused (nothing is built) when a value is out of its range. Default a petrol barrel.
			 * @param firing What tells it from another one of the same preset.
			 * @return BuiltEntity< entity_t, Component::BlastVolume >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::BlastVolume >
			generateBlast (const std::string & entityName, const Component::BlastVolume::Preset & preset = {}, const Component::BlastVolume::Firing & firing = {}) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				if ( !preset.isValid() )
				{
					return {};
				}

				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* BEFORE the component is linked: see generateCloud(). */
				entity->setCollidable(false);

				auto component = Component::BlastVolume::build(*entity, entityName, preset, firing);

				if ( component == nullptr )
				{
					return {};
				}

				return {entity, component};
			}

			/**
			 * @brief Generates a point light. Like a bulb.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the light emitter component.
			 * @param color The color of the light. Default, white.
			 * @param radius The influence radius, in METRES. With the physical inverse-square falloff this is only a CULLING bound: set it where the contribution becomes negligible (an 800 lm bulb yields 0.16 lx at 20 m).
			 * @param intensity The LUMINOUS POWER, in lumens — what a bulb is sold as (household bulb 800, ceiling panel 4000, torch 100). Converted to candela internally.
			 * @param shadowMapResolution The shadow map resolution. Default disabled.
			 * @return BuiltEntity< entity_t, Component::PointLight >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::PointLight >
			generatePointLight (const std::string & entityName, const Base::PixelFactory::Color< float > & color = Base::PixelFactory::White, float radius = Component::AbstractLightEmitter::DefaultRadius, float intensity = Component::AbstractLightEmitter::DefaultIntensity, uint32_t shadowMapResolution = 0) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the light component. */
				auto component = entity->template componentBuilder< Component::PointLight >(entityName)
					.setup([color, radius, intensity] (auto & light) {
						light.setColor(color);
						light.setRadius(radius);
						/* The intensity parameter is a LUMINOUS POWER in lumens — what a bulb is
						 * sold as. Converted to candela here (see Graphics::Photometry). */
						light.setLuminousPower(intensity);
					}).build(shadowMapResolution);

				return {entity, component};
			}

			/**
			 * @brief Generates a spotlight. Like a ... spotlight ;).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName The used for the node and the light emitter component.
			 * @param lookAt Set where the ray should point. Default, world origin.
			 * @param innerAngle Define the inner border of the light cone where the light will be emitted at 100% inside. Default 35°.
			 * @param outerAngle Define the outer border of the light cone where no more light will be emitted outside this range. Default 40°.
			 * @param color The color of the light. White by default.
			 * @param radius The influence radius, in METRES. With the physical inverse-square falloff this is only a CULLING bound: set it where the contribution becomes negligible (an 800 lm bulb yields 0.16 lx at 20 m).
			 * @param intensity The LUMINOUS POWER, in lumens — what a bulb is sold as (household bulb 800, ceiling panel 4000, torch 100). Converted to candela internally.
			 * @param shadowMapResolution The shadow map resolution. Default disabled.
			 * @return BuiltEntity< entity_t, Component::SpotLight >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::SpotLight >
			generateSpotLight (const std::string & entityName, const Base::Math::Vector< 3, float > & lookAt = {}, float innerAngle = Component::AbstractLightEmitter::DefaultInnerAngle, float outerAngle = Component::AbstractLightEmitter::DefaultOuterAngle, const Base::PixelFactory::Color< float > & color = Base::PixelFactory::White, float radius = Component::AbstractLightEmitter::DefaultRadius, float intensity = Component::AbstractLightEmitter::DefaultIntensity, uint32_t shadowMapResolution = 0) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(lookAt, entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the light component. */
				auto component = entity->template componentBuilder< Component::SpotLight >(entityName)
					.setup([color, innerAngle, outerAngle, radius, intensity] (auto & light) {
						light.setColor(color);
						/* Angles FIRST: the lumens -> candela conversion below divides by the
						 * cone's solid angle, so it needs the outer angle already set. */
						light.setConeAngles(innerAngle, outerAngle);
						light.setRadius(radius);
						/* The intensity parameter is a LUMINOUS POWER in lumens. */
						light.setLuminousPower(intensity);
					}).build(shadowMapResolution);

				return {entity, component};
			}

			/**
			 * @brief Generates the SKY'S BODIES on a calendar: a movable pivot and a directional light for the sun (under
			 * the given shadow policy), one unshadowed pivot and light per moon, and the Component::CelestialClock that
			 * drives them from a planet, a latitude, a date and a time of day.
			 * @note The sun lights NOTHING while below the horizon; its illuminance and colour temperature follow its
			 * elevation (Kasten & Young air mass, Beer-Lambert extinction). A moon lights the scene while it is up and the
			 * sun is down, with its phase (Lambert sphere).
			 * @note The former animated sun is `CelestialClock::simpleCourse()`: a fixed great circle, day = night.
			 * @note ⚠️ THE SKY'S BODIES ONLY (owner decision, 2026-09-13): the sky, its ambient and the IBL stay the
			 * background's (Scene::applyBackgroundLighting()). A scene replacing a sky's sun by this one passes
			 * `BackgroundLightingOptions::applyStars = false`, and binds a `SkyFollowsSun` if its picture sky must follow.
			 * @param entityName The name of the sun's pivot node and light (the clock component is suffixed "Clock", the
			 * moons' nodes "Moon<index>").
			 * @param options The clock's parameters. Default: Earth, 45° north, noon of the March equinox, real time.
			 * @param sunShadows The shadow-mapping policy of the sun's light. Default: no shadow map.
			 * @return BuiltEntity< Node, Component::CelestialClock > The sun's pivot and the clock; invalid when the node or a component could not be created.
			 */
			[[nodiscard]]
			BuiltEntity< Node, Component::CelestialClock > generateCelestialClock (const std::string & entityName, const Component::CelestialClock::Options & options = {}, const DirectionalShadowOptions & sunShadows = {}) noexcept;

			/**
			 * @brief Generates a renderable instance in the scene from a mesh resource.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @tparam renderable_t The type of renderable (deduced from parameter).
			 * @param entityName A reference to a string.
			 * @param renderable A reference to a renderable smart-pointer. Default resource.
			 * @param physicalProperties A reference to a body physical properties. Default properties.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity, typename renderable_t >
			BuiltEntity< entity_t, Component::Visual >
			generateRenderableInstance (const std::string & entityName, std::shared_ptr< renderable_t > renderable, const Physics::BodyPhysicalProperties & physicalProperties = {}, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< Graphics::Renderable::Abstract, renderable_t > && std::is_base_of_v< AbstractEntity, entity_t >)
			{
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				auto component = entity->template componentBuilder< Component::Visual >(entityName)
					.setup([&physicalProperties] (auto & visual) {
						visual.bodyPhysicalProperties().setProperties(physicalProperties);
					}).build(renderable, enableLighting ? Graphics::RenderableInstance::Lighting::Lit : Graphics::RenderableInstance::Lighting::Unlit);

				/* NOTE: A mesh's uniform scale is NOT put on the entity any more (2026-09-28): the instance draws it
				 * (Graphics::RenderableInstance::Abstract::applyLocalTransformation()) and the Visual bounds it,
				 * whatever built the component. The entity's frame stays the author's. */
				return {entity, component};
			}

			/**
			 * @brief Generates a mesh instance in the scene from a geometry resource and ONE material resource.
			 * @note The material is given to every sub-geometry of the geometry (a MultiLayerMeshResource named
			 * "Mesh(<geometry>,<material>)"). The geometry may still be loading: nothing is read from it here.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param geometryResource A geometry smart pointer. Default geometry resource.
			 * @param materialResource A material smart pointer. Default material resource.
			 * @param physicalProperties A reference to a body physical properties. Default properties.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateRenderableInstance (const std::string & entityName, std::shared_ptr< Graphics::Geometry::Interface > geometryResource = nullptr, std::shared_ptr< Graphics::Material::Interface > materialResource = nullptr, const Physics::BodyPhysicalProperties & physicalProperties = {}, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				using namespace Graphics;
				using namespace Graphics::Renderable;

				if ( geometryResource == nullptr )
				{
					geometryResource = m_resourceManager.container< Geometry::IndexedVertexResource >()->getDefaultResource();
				}

				if ( materialResource == nullptr )
				{
					materialResource = m_resourceManager.container< Material::StandardResource >()->getDefaultResource();
				}

				/* NOTE: One renderable class whatever the geometry is made of: the mesh gives the material to every
				 * sub-geometry once the geometry is loaded (MultiLayerMeshResource::onDependenciesLoaded()). Nothing is
				 * asked of the geometry here: it may still be loading on a pool worker, and until 2026-11-28 its
				 * sub-geometry count, read at this point to choose between two classes, was a race and, read too
				 * early, a wrong answer. */
				std::stringstream resourceName;
				resourceName << "Mesh(" << geometryResource->name() << ',' << materialResource->name() << ')';

				const std::shared_ptr< Abstract > renderable = m_resourceManager.container< MultiLayerMeshResource >()
					->getOrCreateResource(resourceName.str(), [geometryResource, materialResource] (auto & meshResource) {
						return meshResource.load(geometryResource, materialResource);
					});

				return this->generateRenderableInstance< entity_t >(entityName, renderable, physicalProperties, enableLighting);
			}

			/**
			 * @brief Generates a mesh instance in the scene from a shape and a material resource.
			 * @note Shortcut to Toolkit::generateRenderableInstance().
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param shape A reference to a vertex factory shape.
			 * @param materialResource A reference to a material smart pointer. Default material resource.
			 * @param physicalProperties A reference to a body physical properties. Default properties.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateRenderableInstance (const std::string & entityName, const Base::VertexFactory::Shape< float > & shape, const std::shared_ptr< Graphics::Material::Interface > & materialResource = nullptr, const Physics::BodyPhysicalProperties & physicalProperties = {}, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				using namespace Graphics;
				using namespace Graphics::Renderable;

				const Geometry::ResourceGenerator generator{m_resourceManager, Geometry::EnableTangentSpace | Geometry::EnablePrimaryTextureCoordinates};

				const auto geometryResource = generator.shape(shape, entityName);

				if ( geometryResource == nullptr )
				{
					return {};
				}

				return this->generateRenderableInstance< entity_t >(entityName, geometryResource, materialResource, physicalProperties, enableLighting);
			}

			/**
			 * @brief Generates a mesh instance from a shape that COLLIDES AS ITS TRIANGLES (physics overhaul P5).
			 * @note The instance of generateRenderableInstance(shape), then a Physics::TriangleMeshCollisionModel built
			 * from the same shape replaces the box the entity fits to its visual, and the entity is made solid
			 * (setCollidable(true)) whatever its mass. One-sided unless two-sided. A shape with no valid triangle keeps
			 * the box (an error is traced).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param shape A reference to a vertex factory shape.
			 * @param materialResource A reference to a material smart pointer. Default material resource.
			 * @param physicalProperties A reference to a body physical properties. Default properties (massless: a static solid). Its contact is the material's, or AbstractEntity::setContactProperties().
			 * @param twoSided Whether the back faces collide too (a thin panel, an open surface). Default false.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateTriangleMeshInstance (const std::string & entityName, const Base::VertexFactory::Shape< float > & shape, const std::shared_ptr< Graphics::Material::Interface > & materialResource = nullptr, const Physics::BodyPhysicalProperties & physicalProperties = {}, bool twoSided = false, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				auto built = this->generateRenderableInstance< entity_t >(entityName, shape, materialResource, physicalProperties, enableLighting);

				if ( built.entity() == nullptr )
				{
					return built;
				}

				auto model = Physics::TriangleMeshCollisionModel::fromShape(shape, twoSided);

				if ( model == nullptr )
				{
					TraceError{ClassId} << "The shape of '" << entityName << "' has no valid triangle: it keeps its box collider !";

					return built;
				}

				built.entity()->setCollisionModel(std::move(model));
				built.entity()->setCollidable(true);

				return built;
			}

			/**
			 * @brief Which vegetation surface a material is built for (Toolkit::vegetationMaterial()).
			 */
			enum class VegetationSurface : uint8_t
			{
				/** @brief Branches: opaque, back-face culled. */
				Bark,
				/** @brief Leaf cards: alpha cut-out, drawn from both sides. */
				Foliage
			};

			/**
			 * @brief Resolves a vegetation material NAME (owner decision 2026-09-23: a name is enough, no JSON to write).
			 * @note 1. A store material of that name (a JSON in `Materials/`) wins. 2. Otherwise the material is built from
			 * the images that follow the convention, `<name>-color_a` being required:
			 *  - Foliage: `<name>-alpha` is the cut-out mask (red channel), else the colour image's own alpha; an alpha
			 *    test at 0.5 keeps the leaf opaque; `<name>-normal` if it exists; roughness 0.5.
			 *  - Bark: `<name>-normal` and `<name>-roughness` if they exist, else roughness 0.85.
			 * Built once per name (`Vegetation/<Surface>/<name>` in the material container).
			 * @param name The material or image base name, e.g. "Vegetals/leaf003".
			 * @param surface The surface.
			 * @return std::shared_ptr< Graphics::Material::Interface > Null when neither exists (the reason is traced).
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Material::Interface > vegetationMaterial (const std::string & name, VegetationSurface surface) const noexcept;

			/**
			 * @brief Builds a renderable from a generated tree: bark on layer 0, leaf cards on layer 1,
			 * and one geometry per level of detail the generator produced.
			 * @note It lives here rather than in Geometry::ResourceGenerator because a tree needs two
			 * MATERIALS, and that generator only ever hands back geometry.
			 * @note The levels are filed as the generator produced them. They are deliberately NOT
			 * decimated here: a quadric decimator can shrink a leaf card, never merge two of them, and
			 * the canopy is where the triangles are.
			 * @note A material the caller passes wins; otherwise the one the SPECIES names (TreeMesh::barkMaterial() /
			 * leafMaterial(), set by TreeGenerator::setBarkMaterial() / setLeafMaterial()) is resolved by
			 * vegetationMaterial(); otherwise the default material for the bark and the bark for the leaves.
			 * @warning ⚠️ This helper guarantees the layer ORDER and the culling. The alpha mask that
			 * cuts the leaf silhouette belongs to the leaf material.
			 * @param resourceName A reference to a string naming the renderable and its geometries.
			 * @param treeMesh A reference to a generated tree.
			 * @param barkMaterial A material smart pointer for the branches. Default the species' one.
			 * @param leafMaterial A material smart pointer for the cards. Default the species' one.
			 * @return std::shared_ptr< Graphics::Renderable::MultiLayerMeshResource >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Renderable::MultiLayerMeshResource >
			generateTreeRenderable (const std::string & resourceName, const Base::VertexFactory::TreeMesh< float > & treeMesh, const std::shared_ptr< Graphics::Material::Interface > & barkMaterial = nullptr, const std::shared_ptr< Graphics::Material::Interface > & leafMaterial = nullptr) noexcept
			{
				using namespace Graphics;
				using namespace Graphics::Renderable;

				if ( treeMesh.empty() )
				{
					return nullptr;
				}

				auto bark = barkMaterial;

				if ( bark == nullptr && !treeMesh.barkMaterial().empty() )
				{
					bark = this->vegetationMaterial(treeMesh.barkMaterial(), VegetationSurface::Bark);
				}

				if ( bark == nullptr )
				{
					bark = m_resourceManager.container< Material::StandardResource >()->getDefaultResource();
				}

				auto leaf = leafMaterial;

				if ( leaf == nullptr && !treeMesh.leafMaterial().empty() )
				{
					leaf = this->vegetationMaterial(treeMesh.leafMaterial(), VegetationSurface::Foliage);
				}

				if ( leaf == nullptr )
				{
					leaf = bark;
				}

				/* ⚠️ EnableVertexColor is not decoration here: the four channels the skinner fills — trunk
				 * bending, branch bending, flutter phase, baked occlusion — reach the vertex buffer only if
				 * the geometry is asked for them. Without the flag they are dropped in silence and the wind
				 * shader reads zeros off a tree that simply never moves. */
				const Geometry::ResourceGenerator generator{m_resourceManager, Geometry::EnableTangentSpace | Geometry::EnablePrimaryTextureCoordinates | Geometry::EnableVertexColor};

				std::vector< std::shared_ptr< Geometry::Interface > > geometryLODs;
				geometryLODs.reserve(treeMesh.levelCount());

				for ( uint32_t level = 0; level < treeMesh.levelCount(); ++level )
				{
					auto geometryResource = generator.shape(treeMesh.shape(level), resourceName + "LOD" + std::to_string(level));

					if ( geometryResource == nullptr )
					{
						return nullptr;
					}

					geometryLODs.emplace_back(std::move(geometryResource));
				}

				/* A leaf card is flat: drawn one-sided, half the canopy disappears depending on where the
				 * camera stands. The bark is a closed tube and keeps its back-face culling. */
				const std::vector< RasterizationOptions > rasterizationOptions{
					RasterizationOptions{},
					RasterizationOptions{PolygonMode::Fill, CullingMode::None}
				};

				/* A generated tree is vegetation by construction: its four colour channels mean what the
				 * wind expects. The property is on the OBJECT, so the same bark material stays still on a
				 * palm asset. It does nothing until a scene actually sets a wind strength.
				 * ⚠️ Declared INSIDE the creation function, before the load: the renderable is not published yet. Written
				 * after getOrCreateResource() returned, it was set on a renderable a scene may already draw. */
				return m_resourceManager.container< MultiLayerMeshResource >()
					->getOrCreateResource(resourceName, [geometryLODs, bark, leaf, rasterizationOptions] (auto & meshResource) {
						meshResource.enableVegetationWind(true);
						/* The leaf cards flutter on top of the sway, weighted by their V (0 at the petiole). */
						meshResource.setVegetationFoliageLayer(Base::VertexFactory::TreeMesh< float >::LeafGroup);

						return meshResource.load(geometryLODs, {bark, leaf}, rasterizationOptions);
					});
			}

			/**
			 * @brief What bakeTreeImposter() hands back.
			 */
			struct TreeImposter final
			{
				/** @brief The atlas, baked over the next frames (ImposterAtlas::isBaked()). */
				std::shared_ptr< Graphics::ImposterAtlas > atlas;
				/** @brief The billboard that draws it: instance it with the tree's own frames. */
				std::shared_ptr< Graphics::Renderable::Abstract > renderable;
			};

			/**
			 * @brief Bakes the octahedral IMPOSTER of a tree and returns the renderable that draws it (owner decisions
			 * 2026-09-23: albedo + normal lit at runtime, hemi-octahedral, 8 × 8 views of 128 px, the variants over
			 * consecutive frames; engine graphics § 15e).
			 * @note The bake: a BAKE-ONLY entity (RenderableInstance::setBakeOnly()) holding 64 copies of the tree, one
			 * per view, each rotated so its view direction faces the scene's imposter bake camera and scaled to a unit
			 * sphere, laid on the 8 × 8 grid the camera sees (Scene::imposterBakeTarget()); the target renders it with
			 * the tree's own programs, at the last level of the setting's ladder (its branches coarser: ImposterBarkLevelBias), and copies the albedo and normals into the atlas. The entity stays: it
			 * costs nothing once baked, it is drawn nowhere else.
			 * @note ⚠️⚠️ The copies are built Lighting::Lit (2026-09-25): only the LIT branch of the scene generator writes the
			 * tree's real view-space normal into the G-buffer; an unlit rig baked a constant (0, 0, 1) normal atlas, and the
			 * imposters then lit as flat camera-facing cards. The bake target has no instance-transforms set, so the wind
			 * is OFF there (the copies do not sway) — which is why its programs must request the vertex colour for the
			 * vegetation's baked occlusion on their own (SceneRendering.cpp; it failed to compile the first time).
			 * @param label The variant's name (resource names derive from it).
			 * @param tree A reference to the tree renderable (Toolkit::generateTreeRenderable()): its layers are the groups of a TreeMesh.
			 * @param bounds The tree's bounding sphere, object space (the LOD 0 shape's).
			 * @return TreeImposter Both null on failure (traced).
			 */
			[[nodiscard]]
			TreeImposter bakeTreeImposter (const std::string & label, const std::shared_ptr< Graphics::Renderable::Abstract > & tree, const Base::Math::Space3D::Sphere< float > & bounds) noexcept;

			/** @brief The role of a layer of a multi-layer static mesh in its HLOD proxy (generateHLODProxy()). */
			enum class HLODRole : uint8_t
			{
				Omit, /**< Left out of the proxy (a detail lost at its distance). */
				Body, /**< Merged into the proxy's body, tinted by its colour. */
				Glow /**< Merged into the proxy's glow layer (drawn with HLODOptions::glowMaterial). */
			};

			/** @brief How one layer of a multi-layer static mesh enters its HLOD proxy. */
			struct HLODLayer
			{
				HLODRole role{HLODRole::Body};
				/** @brief The layer's average albedo, LINEAR (e.g. its texture's ImageResource::averageColor() through
				 * sRGBToLinear()): the proxy's vertex colour. */
				Base::PixelFactory::Color< float > colour{Base::PixelFactory::White};
			};

			/** @brief The options of an HLOD proxy. */
			struct HLODOptions
			{
				/** @brief The proxy is drawn from this distance from the camera, metres; the caller draws the detailed
				 * mesh up to it (RenderableInstance::Abstract::setDrawDistanceRange()). */
				float switchDistance{300.0F};
				/** @brief The material of the glow layer (an emissive one the caller switches); null: the Glow layers are
				 * left out. */
				std::shared_ptr< Graphics::Material::Interface > glowMaterial;
				/** @brief The glow layer's rasterization: a depth bias when it lies on the body like a decal (lit windows a
				 * few centimetres off a wall fight with it at a distance otherwise). */
				Graphics::RasterizationOptions glowRasterization;
				bool castShadows{true};
			};

			/**
			 * @brief Generates the HLOD proxy of a multi-layer static mesh (hierarchical level of detail: one proxy per
			 * cluster, drawn beyond a distance in place of its parts — Epic, "Hierarchical Level of Detail",
			 * https://dev.epicgames.com/documentation/unreal-engine/hierarchical-level-of-detail-overview-in-unreal-engine ;
			 * Unity HLODSystem, https://github.com/Unity-Technologies/HLODSystem): an entity at the cursor whose ONE
			 * renderable has at most two layers — the Body layers merged and tinted per vertex by their colour (one
			 * vertex-colour material, no texture), the Glow layers merged on the caller's glow material — drawn from
			 * HLODOptions::switchDistance. A city region of seventeen material layers draws in one or two calls.
			 * @note Static, never collides (the detailed mesh keeps the collision); the geometry is the layers' own (no
			 * decimation: the cost it removes is the draw calls, not the triangles).
			 * @param entityName The entity's name (the resources derive from it).
			 * @param layered The detailed mesh's shape, one GROUP per layer, in the space of the entity at the cursor.
			 * @param layers One per group of `layered`, in order.
			 * @param options A reference to the options.
			 * @return BuiltEntity< StaticEntity, Component::Visual > Invalid when nothing is left or a resource failed (traced).
			 */
			[[nodiscard]]
			BuiltEntity< StaticEntity, Component::Visual > generateHLODProxy (const std::string & entityName, const Base::VertexFactory::Shape< float > & layered, std::span< const HLODLayer > layers, const HLODOptions & options) noexcept;

			/**
			 * @brief Generates a tree instance in the scene from a generated tree.
			 * @note Shortcut to Toolkit::generateTreeRenderable() then Toolkit::generateRenderableInstance().
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param treeMesh A reference to a generated tree.
			 * @param barkMaterial A material smart pointer for the branches. Default material resource.
			 * @param leafMaterial A material smart pointer for the cards. Default the bark material.
			 * @param physicalProperties A reference to a body physical properties. Default properties.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateTreeInstance (const std::string & entityName, const Base::VertexFactory::TreeMesh< float > & treeMesh, const std::shared_ptr< Graphics::Material::Interface > & barkMaterial = nullptr, const std::shared_ptr< Graphics::Material::Interface > & leafMaterial = nullptr, const Physics::BodyPhysicalProperties & physicalProperties = {}, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				const auto renderable = this->generateTreeRenderable("Tree(" + entityName + ')', treeMesh, barkMaterial, leafMaterial);

				if ( renderable == nullptr )
				{
					return {};
				}

				return this->generateRenderableInstance< entity_t >(entityName, renderable, physicalProperties, enableLighting);
			}

			/**
			 * @brief Generates a cuboid mesh instance with computed physics properties.
			 * @note Shortcut to Toolkit::generateRenderableInstance(). The TBN space and one texture coordinates will be enabled.
			 * @note The mass is volume × the density of the material, provisional (PhysicalMaterial::DefaultDensity) while
			 * the material is loading. A mass set on the component afterwards wins (BodyPhysicalProperties::setMassFromVolume()).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param size The dimension of the cuboid.
			 * @param materialResource A material resource. Default material resource.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateCuboidInstance (const std::string & entityName, const Base::Math::Vector< 3, float > & size, const std::shared_ptr< Graphics::Material::Interface > & materialResource = nullptr, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				using namespace Base::Math;
				using namespace Graphics;
				using namespace Physics;

				const Geometry::ResourceGenerator generator{m_resourceManager, Geometry::EnableTangentSpace | Geometry::EnablePrimaryTextureCoordinates};

				const auto geometryResource = generator.cuboid(size, entityName);

				if ( geometryResource == nullptr )
				{
					return {};
				}

				BodyPhysicalProperties bodyPhysicalProperties{
					0.0F,
					size[X] * size[Y],
					DragCoefficient::Cube< float >,
					Half< float >,
					{}
				};
				bodyPhysicalProperties.setMassFromVolume(size[X] * size[Y] * size[Z], publishedDensity(materialResource));

				return this->generateRenderableInstance< entity_t >(entityName, geometryResource, materialResource, bodyPhysicalProperties, enableLighting);
			}

			/**
			 * @brief Generates a cube mesh instance with computed physics properties.
			 * @note Shortcut to Toolkit::generateRenderableInstance(). The TBN space and one texture coordinates will be enabled.
			 * @note The mass is volume × the density of the material, provisional (PhysicalMaterial::DefaultDensity) while
			 * the material is loading. A mass set on the component afterwards wins (BodyPhysicalProperties::setMassFromVolume()).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param size The uniform size of the cube.
			 * @param materialResource A material resource. Default material resource.
			 * @param enableLighting Enable the lighting. Default true.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateCuboidInstance (const std::string & entityName, float size, const std::shared_ptr< Graphics::Material::Interface > & materialResource = nullptr, bool enableLighting = true) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				return generateCuboidInstance< entity_t >(entityName, {size, size, size}, materialResource, enableLighting);
			}

			/**
			 * @brief Generates a sphere mesh instance with computed physics properties.
			 * @note Shortcut to Toolkit::generateRenderableInstance(). The TBN space and one texture coordinates will be enabled.
			 * @note The mass is volume × the density of the material, provisional (PhysicalMaterial::DefaultDensity) while
			 * the material is loading. A mass set on the component afterwards wins (BodyPhysicalProperties::setMassFromVolume()).
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param radius The sphere radius, in METRES (its geometry, not a light).
			 * @param materialResource A reference to a material smart pointer. Default material resource.
			 * @param useGeodesic Use a geodesic sphere instead of a classic one. Default, 'false'.
			 * @param enableLighting Enable the lighting. Default true.
			 * @param quality The tessellation quality of the sphere. For classic spheres, maps to both slices and stacks. For geodesic spheres, maps to the subdivision depth. Default 16.
			 * @return BuiltEntity< entity_t, Component::Visual >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::Visual >
			generateSphereInstance (const std::string & entityName, float radius, const std::shared_ptr< Graphics::Material::Interface > & materialResource = nullptr, bool useGeodesic = false, bool enableLighting = true, uint32_t quality = 16) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				using namespace Base;
				using namespace Base::Math;
				using namespace Graphics;
				using namespace Physics;

				const Geometry::ResourceGenerator generator{m_resourceManager, Geometry::EnableTangentSpace | Geometry::EnablePrimaryTextureCoordinates};

				const auto geometryResource = useGeodesic ?
					generator.geodesicSphere(radius, quality, entityName) :
					generator.sphere(radius, quality, quality, entityName);

				if ( geometryResource == nullptr )
				{
					return {};
				}

				BodyPhysicalProperties bodyPhysicalProperties{
					0.0F,
					circleArea(radius) * SI::Meter< float >,
					DragCoefficient::Sphere< float >,
					Half< float >,
					{}
				};
				bodyPhysicalProperties.setMassFromVolume(sphereVolume(radius), publishedDensity(materialResource));

				auto entity = this->generateRenderableInstance< entity_t >(entityName, geometryResource, materialResource, bodyPhysicalProperties, enableLighting);

				if ( entity.isValid() )
				{
					entity.entity()->setCollisionModel(std::make_unique< SphereCollisionModel >(radius));
				}

				return entity;
			}

			/**
			 * @brief Generates a spherical push modifier in the scene.
			 * @todo Add influence area to be really useful.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param entityName A reference to a string.
			 * @param magnitude The push magnitude.
			 * @return BuiltEntity< entity_t, Component::SphericalPushModifier >
			 */
			template< typename entity_t = StaticEntity >
			BuiltEntity< entity_t, Component::SphericalPushModifier >
			generateSphericalPushModifier (const std::string & entityName, float magnitude) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				using namespace Base;
				using namespace Base::Math;

				/* Create the entity. */
				auto entity = this->generateEntity< entity_t >(entityName);

				if ( entity == nullptr )
				{
					return {};
				}

				/* Create the modifier component. */
				auto component = entity->template componentBuilder< Component::SphericalPushModifier >(entityName)
					.setup([magnitude] (auto & modifier) {
						modifier.setMagnitude(magnitude);
					}).build();

				return {entity, component};
			}

			/**
			 * @brief Generates a camera and a 2D texture offscreen-rendering connected to it.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param name A reference to a string.
			 * @param focalLength The camera lens focal length in MILLIMETERS, like every camera of
			 * the physical model (`DefaultGraphicsFocalLength` = 13.096 mm = the historical 85
			 * degrees vertical on full frame). This used to be an angle in degrees: forwarding one
			 * here now mounts a telephoto (85 "degrees" = an 85 mm lens, ~16 degrees).
			 * @param lookAt A position where the camera should initially look at.
			 * @param precision The render target size in pixels. Default, 512.
			 * @param distance The view distance of the render target. Default, 5000.
			 * @param showModel Display a model to visualize the camera. Default, 'false'.
			 * @note The render target is named `<name>Texture2D` (it was `<name>Cubemap` until 2026-11-14, the suffix of the
			 * cubemap renderer below: a 2D target read as a cubemap in every log and console command).
			 * @return std::pair< BuiltEntity< entity_t, Component::Camera >, std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices2DUBO > > >
			 */
			template< typename entity_t = StaticEntity >
			[[nodiscard]]
			std::pair< BuiltEntity< entity_t, Component::Camera >, std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices2DUBO > > >
			generateTexture2DRenderer (const std::string & name, float focalLength, const Base::Math::Vector< 3, float > & lookAt, uint32_t precision = 512, float distance = 5000.0F, bool showModel = false) noexcept
				requires(std::is_base_of_v< AbstractEntity, entity_t >)
			{
				const auto builtEntity = this->generatePerspectiveCamera< entity_t >(name + "Camera", focalLength, lookAt, false, showModel);

				if ( !builtEntity.isValid() )
				{
					Tracer::error(ClassId, "Unable to create a perspective camera entity !");

					return {};
				}

				const auto texture = m_scene->createRenderToTexture2D(name + "Texture2D", precision, precision, 4, distance, false);

				if ( texture == nullptr || !texture->isCreated() )
				{
					Tracer::error(ClassId, "Unable to create a 2D texture render target !");

					return {builtEntity, nullptr};
				}

				if ( !m_scene->AVConsoleManager().connectVideoDevices(builtEntity.component()->id(), texture->id()) )
				{
					Tracer::error(ClassId, "Unable to connect the camera to the 2D texture render target!");

					return {builtEntity, nullptr};
				}

				return {builtEntity, texture};
			}

			/**
			 * @brief Generates a camera and a cubemap offscreen-rendering connected to it.
			 * @tparam entity_t The type of entity, a scene node or a static entity. Default, 'StaticEntity'.
			 * @param name A reference to a string.
			 * @param precision The render target size in pixels. Default, 512.
			 * @param distance The view distance of the render target. Default, 5000.
			 * @param showModel Display a model to visualize the camera. Default, 'false'.
			 * @return std::pair< BuiltEntity< entity_t, Component::Camera >, std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices3DUBO > > >
			 */
			template< typename entity_t = StaticEntity >
			[[nodiscard]]
			std::pair< BuiltEntity< entity_t, Component::Camera >, std::shared_ptr< Graphics::RenderTarget::Texture< Graphics::ViewMatrices3DUBO > > >
			generateEnvironmentCubemapRenderer (const std::string & name, uint32_t precision = 512, float distance = 5000.0F, bool showModel = false) noexcept
				requires (std::is_base_of_v< AbstractEntity, entity_t >)
			{
				const auto builtEntity = this->generateCubemapCamera< entity_t >(name + "Camera", false, showModel);

				if ( !builtEntity.isValid() )
				{
					Tracer::error(ClassId, "Unable to create a perspective camera entity !");

					return {};
				}

				const auto environmentCubemap = m_scene->createRenderToCubemap(name + "Cubemap", precision, 4, distance, false);

				if ( environmentCubemap == nullptr || !environmentCubemap->isCreated() )
				{
					Tracer::error(ClassId, "Unable to create a cubemap render target !");

					return {builtEntity, nullptr};
				}

				if ( !m_scene->AVConsoleManager().connectVideoDevices(builtEntity.component()->id(), environmentCubemap->id()) )
				{
					Tracer::error(ClassId, "Unable to connect the camera to the cubemap render target!");

					return {builtEntity, nullptr};
				}

				return {builtEntity, environmentCubemap};
			}

			/**
			 * @brief Generates a list of random coordinates.
			 * @param count The number of coordinates desired.
			 * @param min The minimum number to use for random in X, Y and Z axis.
			 * @param max The maximum number to use for random in X, Y and Z axis.
			 * @return std::vector< Base::Math::Coordinates< float > >
			 */
			[[nodiscard]]
			std::vector< Base::Math::CartesianFrame< float > > generateRandomCoordinates (size_t count, float min, float max) noexcept;

			/**
			 * @brief Returns a simple colored basic material.
			 * @param color A reference to a color.
			 * @return std::shared_ptr< Graphics::Material::Interface >
			 */
			[[nodiscard]]
			std::shared_ptr< Graphics::Material::Interface > getColoredMaterialResource (const Base::PixelFactory::Color< float > & color) const noexcept;

		private:

			/**
			 * @brief Returns the view distance of the cameras the toolkit builds, from the settings.
			 * @note Owner ruling (2026-10-01): a value outside (0, MaxGraphicsViewDistance] warns and takes the default.
			 * @return float
			 */
			[[nodiscard]]
			float viewDistanceSetting () const noexcept;

			/**
			 * @brief Returns the density of a material already loaded, else the provisional one
			 * (PhysicalMaterial::DefaultDensity).
			 * @note The worker that loads a store material writes its density: it is read after the publication only. The
			 * entity computes the mass again once the material is there (BodyPhysicalProperties::setMassFromVolume()).
			 * @param materialResource A reference to a material smart pointer. May be null: the default material.
			 * @return float kg/m³.
			 */
			[[nodiscard]]
			static
			float
			publishedDensity (const std::shared_ptr< Graphics::Material::Interface > & materialResource) noexcept
			{
				return materialResource != nullptr && materialResource->isLoaded() ? materialResource->physicalMaterial().density() : Physics::PhysicalMaterial::DefaultDensity;
			}

			/* Flag names. */
			static constexpr auto Debug{0UL};

			/* NOTE: Process-wide (every toolkit numbers from it) and atomic: toolkits may build on several threads. */
			static std::atomic< size_t > s_autoEntityCount;

			Settings & m_settings;
			/** @brief The bounding sphere is enlarged by this factor inside its view: the margin keeps a view — and
			 * the mips — from bleeding into its neighbours, and absorbs a moderate wind sway during the bake. */
			static constexpr float ImposterMargin{1.15F};
			/**
			 * @brief The radius every copy of a bake is scaled to, in metres: the rig is the same for every variant.
			 * @note ⚠️ Large on purpose, with the camera far away (ImposterCameraDistance): the level of detail is
			 * chosen from the DISTANCE (Scene::selectLODLevel()), not from the image size — which an orthographic
			 * camera does not change — so the bake draws the last level of the setting's ladder
			 * (Graphics::Renderable::MaxLODLevels), never a coarser one the tree may hold. Baked at LOD 0, the small leaf cards of an aspen or a pine fell under a pixel in a
			 * 128 px view, read their mask's last mip and vanished: 3.9 % and 2.1 % of the atlas covered, against
			 * 18.3 % for the broadleaf (measured 2026-09-23).
			 */
			static constexpr float ImposterRigRadius{20.0F};
			/** @brief The bake camera stands this far in front of the plane of the copies, in metres (inside the
			 * orthographic box, whose depth is its side). */
			static constexpr float ImposterCameraDistance{280.0F};
			/**
			 * @brief How many levels of detail coarser than its leaves the branches of a tree are baked with.
			 * @note Two levels past the last one of the setting's ladder: the branches thinner than 16 % of the trunk are gone
			 * (Base::VertexFactory::TreeSkinningOptions::coarsened()). A tree which holds fewer levels keeps the branches of its last one.
			 */
			static constexpr uint32_t ImposterBarkLevelBias{2};

			Resources::Manager & m_resourceManager;
			std::shared_ptr< Scene > m_scene;
			GenPolicy m_nodeGenerationPolicy{GenPolicy::Simple};
			std::shared_ptr< Node > m_previousNode;
			GenPolicy m_staticEntityGenerationPolicy{GenPolicy::Simple};
			std::shared_ptr< StaticEntity > m_previousStaticEntity;
			Base::Math::CartesianFrame< float > m_cursorFrame;
			Base::Randomizer< float > m_randomizer;
			bool m_debug{false};
	};
}

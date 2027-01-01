/*
 * src/Scenes/Viewers/ModelViewer.hpp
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
 */

#pragma once

/* Project configuration. */
#include "emeraude_export.hpp"

/* STL inclusions. */
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

/* Forward declarations. */
namespace EmEn
{
	namespace Resources
	{
		class Manager;
	}

	namespace Scenes
	{
		class Manager;
		class Scene;

		namespace Loaders
		{
			class Interface;
			struct SceneData;
		}
	}

	class Settings;
}

namespace EmEn::Scenes::Viewers
{
	/**
	 * @brief Builds a ready-to-enable scene displaying a composite asset file (glTF, FBX, USD, WAD, ...).
	 * @details The asset is imported through the scene loader matching the file extension,
	 * lit by a neutral setup (ambient plus one key light), rendered through an HDR camera
	 * with automatic exposure, and framed by the scene orbit controller (drag to rotate,
	 * wheel to dolly).
	 * @note This is a Core default behavior for a model file dropped onto the window.
	 * @warning The import runs synchronously on the calling thread. It is intended for
	 * reasonably sized assets, a multi-second import stalls the main loop.
	 */
	class EMEN_API ModelViewer final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ModelViewer"};

			/** @brief Reserved name of the scene built by this viewer. */
			static constexpr auto SceneName{"+ModelViewer"};

			/** @brief The node an asset that animates plain nodes is built under (node mode; every other asset is built as static entities). */
			static constexpr auto ModelRootNodeName{"ModelRoot"};

			/**
			 * @brief Constructs a model viewer.
			 * @param resourceManager A reference to the resource manager.
			 * @param sceneManager A reference to the scene manager.
			 * @param settings A reference to the settings.
			 */
			ModelViewer (Resources::Manager & resourceManager, Manager & sceneManager, Settings & settings) noexcept
				: m_resourceManager{resourceManager},
				m_sceneManager{sceneManager},
				m_settings{settings}
			{

			}

			/**
			 * @brief Returns whether this viewer can display a file.
			 * @details True for composite assets handled by a scene loader (glTF, FBX, USD,
			 * WAD, ...) and for raw geometry files readable by the vertex factory (OBJ, STL, ...).
			 * @param sceneManager A reference to the scene manager, for the loader registry.
			 * @param filepath A reference to a filesystem path.
			 * @return bool
			 */
			[[nodiscard]]
			static bool handlesFile (const Manager & sceneManager, const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Creates the viewer scene from a composite asset or raw geometry file.
			 * @note An existing viewer scene with the same name is deleted first.
			 * The returned scene is not enabled, the caller decides when.
			 * @param filepath A reference to a filesystem path to a loadable asset.
			 * @return std::shared_ptr< Scene > The scene, or nullptr on failure.
			 */
			[[nodiscard]]
			std::shared_ptr< Scene > createScene (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Returns the animation clip names carried by the asset of the last createScene().
			 * @details Deduplicated by name across both clip lists, in load order. An empty list means
			 * the asset carries no animation at all.
			 * @note The names are the CLIPS' own names, ready to be fed to applyAnimation().
			 * @return const std::vector< std::string > &
			 */
			[[nodiscard]]
			const std::vector< std::string > &
			clipNames () const noexcept
			{
				return m_clipNames;
			}

			/**
			 * @brief Applies an animation index to an already built viewer scene.
			 * @details Index 0 is NO animation — the rest pose — so a cycle walks 0..N and wraps back
			 * to 0. Any other index selects clipNames[index - 1].
			 * @note An asset may need EITHER evaluator, or BOTH at once when one glTF animation drives
			 * skin joints and plain nodes together, so every component that answers is driven.
			 * @param scene A reference to the viewer scene.
			 * @param clipNames A reference to the clip names collected at import time.
			 * @param animationIndex The index to apply, 0 being the rest pose.
			 */
			static void applyAnimation (Scene & scene, const std::vector< std::string > & clipNames, size_t animationIndex) noexcept;

		private:

			/**
			 * @brief Builds the content of the viewer scene: the imported asset, its environment, its lights and the camera.
			 * @param loader The scene loader of the file, released here with what it holds. nullptr for a raw geometry file [std::move].
			 * @param filepath A reference to a filesystem path.
			 * @param scene A reference to the viewer scene smart pointer.
			 * @return bool False when the file cannot be imported or the scene is unusable: the caller deletes the scene.
			 */
			[[nodiscard]]
			bool populateScene (std::unique_ptr< Loaders::Interface > loader, const std::filesystem::path & filepath, const std::shared_ptr< Scene > & scene) noexcept;

			/**
			 * @brief Imports a composite asset and builds it in the scene, shown at rest. Collects its clip names.
			 * @param loader A reference to the scene loader of the file.
			 * @param filepath A reference to a filesystem path.
			 * @param sceneData A writable reference to the imported data.
			 * @param scene A reference to the viewer scene.
			 * @return bool
			 */
			[[nodiscard]]
			bool importAsset (Loaders::Interface & loader, const std::filesystem::path & filepath, Loaders::SceneData & sceneData, Scene & scene) noexcept;

			/**
			 * @brief Installs the neutral lights of the viewer: the ambient, a key light and a fill light.
			 * @param scene A reference to the viewer scene smart pointer.
			 */
			void installLights (const std::shared_ptr< Scene > & scene) noexcept;

			/**
			 * @brief Installs the viewer environment (background + IBL source) on the scene.
			 * @details The skybox resource name comes from the `Core/Viewers/Background` setting,
			 * because the resource belongs to the CONSUMER's data store, not to the engine. An
			 * unknown name degrades to no background with a warning — the model still opens.
			 * @note The scene lighting is deliberately NOT derived from it: the viewer exposure is
			 * fixed and manual, and a sky-driven key light would make every sky change the
			 * subject's exposure. The background feeds the reflections, not the key light.
			 * @param scene A reference to the viewer scene.
			 */
			void installBackground (Scene & scene) noexcept;

			/**
			 * @brief Overrides the environment cubemap the subject reflects, from the settings.
			 * @note ⚠️ Two INDEPENDENT axes: `installBackground()` decides what is behind the
			 * subject, this decides what the subject REFLECTS. The engine separates them
			 * (`Scene::setBackground()` vs `Scene::setEnvironmentCubemap()`), and this must run
			 * AFTER the background because a background installs its own cubemap as the scene's
			 * environment. Keeping them apart is what makes the Khronos references' configuration —
			 * a black backdrop with a bright studio reflection — expressible at all.
			 * @param scene A reference to the scene.
			 */
			void installEnvironmentCubemap (Scene & scene) noexcept;

			/**
			 * @brief Imports a raw geometry file as a single mesh wearing a neutral clay material.
			 * @param filepath A reference to a filesystem path.
			 * @param scene A reference to the viewer scene.
			 * @return bool
			 */
			[[nodiscard]]
			bool importGeometry (const std::filesystem::path & filepath, Scene & scene) noexcept;

			/** @brief Half-size of the cubic viewer scene, in meters. */
			static constexpr auto SceneBoundary{1000.0F};

			/** @brief Margin applied to the framing distance. */
			static constexpr auto FramingMargin{1.2F};

			/** @brief Focal length of the viewer camera, in millimeters. A classic
			 * portrait length, keeping the perspective distortion low. */
			static constexpr auto ViewerFocalLength{50.0F};

			/** @brief Time budget waiting for the imported meshes to publish their extents, in milliseconds. */
			static constexpr auto ExtentsWaitBudgetMS{5000U};

			Resources::Manager & m_resourceManager;
			Manager & m_sceneManager;
			Settings & m_settings;
			std::vector< std::string > m_clipNames;
	};
}

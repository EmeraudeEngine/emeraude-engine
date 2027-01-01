/*
 * src/Scenes/Manager.cpp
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

#include "Manager.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Any.hpp"
#include "BlobTrait.hpp"
#include "CoreTypes.hpp"
#include "DefinitionResource.hpp"
#include "FastJSON.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/PostProcessStack.hpp"
#include "Graphics/Renderer.hpp"
#include "IO/IO.hpp"
#include "Logging/Severity.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Manager.hpp"
#include "Scenes/AVConsole/Manager.hpp"
#include "Scenes/Editor/Manager.hpp"
#include "Scenes/Loaders/FBXLoader.hpp"
#include "Scenes/Loaders/GLTFLoader.hpp"
#include "Scenes/Loaders/Interface.hpp"
#include "Scenes/Loaders/USDLoader.hpp"
#include "Scenes/Loaders/WADLoader.hpp"
#include "Scenes/Scene.hpp"
#include "Tracer.hpp"
#include "Vulkan/Device.hpp"
#include "Vulkan/Instance.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class ViewMatricesInterface;
}

namespace EmEn::Graphics::Renderable
{
	class AbstractBackground;
}

namespace EmEn::Scenes
{
	class GroundLevelInterface;
	class SeaLevelInterface;
}

namespace EmEn::Scenes
{
	using namespace Base;
	using namespace Graphics;

	bool
	Manager::onInitialize () noexcept
	{
		/* NOTE: Console registration is handled by Core via registerToObject(). */

		return true;
	}

	bool
	Manager::onTerminate () noexcept
	{
		size_t destroyedCount = 0;

		{
			const Base::MutexLock lock{m_sceneListAccess};

			/* First, disable the possible current active scene. */
			this->disableActiveScene();

			/* Then, remove all scene one by one. */
			for ( auto sceneIt = m_scenes.cbegin(); sceneIt != m_scenes.cend(); )
			{
				if ( sceneIt->second.use_count() > 1 )
				{
					TraceError{ClassId} << "The scene '" << sceneIt->first << "' smart pointer still have " << sceneIt->second.use_count() << " uses ! Force a call to Scene::destroy().";
				}
				else
				{
					TraceSuccess{ClassId} << "Removing scene '" << sceneIt->first << "' ...";
				}

				m_scenes.erase(sceneIt++);

				++destroyedCount;
			}
		}

		/* NOTE: Emitted once the list lock is released (never emit under a lock a handler may take: getScene(),
		 * getSceneNames()), one notification per destroyed scene as before. */
		for ( size_t index = 0; index < destroyedCount; ++index )
		{
			this->notify(SceneDestroyed);
		}

		return true;
	}

	std::shared_ptr< Scene >
	Manager::newScene (const std::string & sceneName, float boundary, const std::shared_ptr< Renderable::AbstractBackground > & background, const std::shared_ptr< GroundLevelInterface > & groundLevel, const std::shared_ptr< SeaLevelInterface > & seaLevel) noexcept
	{
		/* NOTE: A scene needs the scene renderer (bindless descriptor indexing, Vulkan 1.2): below that target the
		 * application draws the overlay only and no scene is ever built — its construction already creates the scene
		 * renderer's effects (measured 2026-10-15: a crash in the post-process construction at a 1.1 target). Owner
		 * decision 2026-10-15, docs/subsystems/vulkan/23-the-application-targets-a-vulkan-version.md. */
		if ( const auto & instance = m_resourceManager.graphicsRenderer().vulkanInstance(); !instance.sceneRenderingEnabled() )
		{
			TraceError{ClassId} <<
				"The scene '" << sceneName << "' cannot be created: the application targets Vulkan " << VK_API_VERSION_MAJOR(instance.targetAPIVersion()) << '.' << VK_API_VERSION_MINOR(instance.targetAPIVersion()) << ", "
				"which draws the overlay only (a scene needs Vulkan " << VK_API_VERSION_MAJOR(Vulkan::Instance::SceneRenderingAPIVersion) << '.' << VK_API_VERSION_MINOR(Vulkan::Instance::SceneRenderingAPIVersion) << ").";

			return nullptr;
		}

		std::shared_ptr< Scene > newScene;

		{
			const Base::MutexLock lock{m_sceneListAccess};

			/* NOTE: m_scenes directly: hasSceneNamed() takes the list lock, already held here. */
			if ( m_scenes.contains(sceneName) )
			{
				TraceError{ClassId} << "A scene named '" << sceneName << "' already exists ! Delete it first or enable it.";

				return nullptr;
			}

			newScene = std::make_shared< Scene >(
				m_resourceManager.graphicsRenderer(),
				m_resourceManager.audioManager(),
				sceneName,
				boundary,
				background,
				groundLevel,
				seaLevel
			);

			m_scenes.emplace(sceneName, newScene);
		}

		/* NOTE: Emitted once the scene is listed and the list lock released (a handler may call getScene()). */
		this->notify(SceneCreated, newScene);

		return newScene;
	}

	Manager::SceneLoading
	Manager::loadScene (const std::string & resourceName) noexcept
	{
		/* NOTE: Loaded on the calling thread: the scene is built from its content just below. On the thread pool, the
		 * definition was still empty and an empty scene named 'NoName' came out (2027-01-01). */
		const auto sceneDefinition = m_resourceManager.container< DefinitionResource >()->getResource(resourceName, false);

		if ( sceneDefinition == nullptr )
		{
			TraceError{ClassId} << "There is no scene named '" << resourceName << "' in store ! Loading cancelled ...";

			return {nullptr, nullptr};
		}

		/* If everything ok, let the scene definition load the method continuing the job. */
		return this->loadScene(sceneDefinition);
	}

	Manager::SceneLoading
	Manager::loadScene (const std::filesystem::path & filepath) noexcept
	{
		/* NOTE: Owned here, never by the container: it would stay there under the name of the file until the next purge,
		 * another file of that name would be refused, and so was a file named as a scene of the store (2027-01-01). */
		const auto sceneDefinition = std::make_shared< DefinitionResource >(m_resourceManager, "+" + IO::toU8String(filepath.stem()));

		/* Loads the scene definition from the file. */
		if ( !sceneDefinition->load(filepath) )
		{
			TraceError{ClassId} << "Unable to load Definition from '" << filepath << "' file ! Loading cancelled ...";

			return {nullptr, sceneDefinition};
		}

		/* If everything ok, let the scene definition load the method continuing the job. */
		return this->loadScene(sceneDefinition);
	}

	Manager::SceneLoading
	Manager::loadScene (const std::shared_ptr< DefinitionResource > & sceneDefinition) noexcept
	{
		if ( sceneDefinition == nullptr )
		{
			Tracer::error(ClassId, "There is no scene definition to load !");

			return {nullptr, nullptr};
		}

		const auto sceneName = sceneDefinition->getSceneName();

		/* Creating a new scene in the manager and build with the definition. */
		auto scene = this->newScene(sceneName, sceneDefinition->getBoundary(DefaultSceneBoundary));

		if ( scene == nullptr )
		{
			TraceError{ClassId} << "Unable to create scene '" << sceneName << "' !";

			return {nullptr, sceneDefinition};
		}

		/* Load the standard scene definition. */
		if ( !sceneDefinition->buildScene(*scene) )
		{
			TraceError{ClassId} << "Unable to build scene '" << sceneName << "' from definition ! Loading cancelled ...";

			/* NOTE: Never left behind, empty, in the list. The manager must hold the last reference (deleteScene()). */
			scene.reset();

			static_cast< void >(this->deleteScene(sceneName));

			return {nullptr, sceneDefinition};
		}

		this->notify(SceneLoaded, scene);

		return {scene, sceneDefinition};
	}

	bool
	Manager::loadSceneFromJson (const std::string & jsonString, Console::Outputs & outputs) noexcept
	{
		const auto rootCheck = FastJSON::getRootFromString(jsonString);

		if ( !rootCheck )
		{
			outputs.emplace_back(Severity::Error, "Invalid JSON !");

			return false;
		}

		/* NOTE: The load below refuses it too, for the journal alone: a remote client reads the answer. */
		if ( !DefinitionResource::describesScene(*rootCheck) )
		{
			outputs.emplace_back(Severity::Error, "This JSON describes no scene, it has none of the keys: " + DefinitionResource::listSceneKeys() + ".");

			return false;
		}

		/* NOTE: Owned here, never by the container: it would stay there until the next purge (the deletion of a scene),
		 * and the next JSON scene would be refused (2027-01-01). */
		const auto definition = std::make_shared< DefinitionResource >(m_resourceManager, "+ConsoleSceneDefinition");

		if ( !definition->load(*rootCheck) )
		{
			outputs.emplace_back(Severity::Error, "Failed to load scene definition !");

			return false;
		}

		const auto sceneName = definition->getSceneName();

		if ( this->hasSceneNamed(sceneName) )
		{
			outputs.emplace_back(Severity::Error, std::stringstream{} << "Scene '" << sceneName << "' already exists !");

			return false;
		}

		const auto scene = this->loadScene(definition).first;

		if ( scene == nullptr )
		{
			outputs.emplace_back(Severity::Error, std::stringstream{} << "Failed to build scene '" << sceneName << "' from JSON !");

			return false;
		}

		if ( this->enableScene(scene) )
		{
			outputs.emplace_back(Severity::Success, std::stringstream{} << "Scene '" << sceneName << "' loaded from JSON and enabled.");
		}
		else
		{
			outputs.emplace_back(Severity::Warning, std::stringstream{} << "Scene '" << sceneName << "' loaded but failed to enable.");
		}

		return true;
	}

	std::unique_ptr< Loaders::Interface >
	Manager::createSceneLoader (const std::filesystem::path & filepath) const noexcept
	{
		/* NOTE: Every loader matches a dotted lowercase extension,
		 * so the extension is normalized here once. */
		const auto extension = '.' + IO::getFileExtension(filepath, true);

		using LoaderFactory = std::unique_ptr< Loaders::Interface > (*) (Resources::Manager &);

		/* NOTE: Loaders::Interface::supportsExtension() stays the single source
		 * of truth for the handled formats, no extension list is duplicated here. */
		constexpr std::array< LoaderFactory, 4 > factories{
			[] (Resources::Manager & resourceManager) -> std::unique_ptr< Loaders::Interface > {
				return std::make_unique< Loaders::GLTFLoader >(resourceManager);
			},
			[] (Resources::Manager & resourceManager) -> std::unique_ptr< Loaders::Interface > {
				return std::make_unique< Loaders::FBXLoader >(resourceManager);
			},
			[] (Resources::Manager & resourceManager) -> std::unique_ptr< Loaders::Interface > {
				return std::make_unique< Loaders::USDLoader >(resourceManager);
			},
			[] (Resources::Manager & resourceManager) -> std::unique_ptr< Loaders::Interface > {
				return std::make_unique< Loaders::WADLoader >(resourceManager);
			}
		};

		for ( const auto factory : factories )
		{
			auto loader = factory(m_resourceManager);

			if ( loader->supportsExtension(extension) )
			{
				return loader;
			}
		}

		return nullptr;
	}

	void
	Manager::refuseExclusiveAccessInsideLogicCycle () noexcept
	{
		Tracer::fatal(ClassId, "withExclusiveActiveScene(), contract violation: an exclusive access asked on the thread that holds the logic cycle lock (from inside the logic cycle, where Core::onCoreProcessLogics() must use shared accesses only, or from inside a betweenLogicCycles() change) would wait for itself ! Aborting.");

		std::abort();
	}

	void
	Manager::refuseChangeInsideLogicCycle () noexcept
	{
		Tracer::fatal(ClassId, "betweenLogicCycles(), contract violation: a change asked on the thread that holds the logic cycle lock (from inside the logic cycle or from inside another change) would wait for itself ! Aborting.");

		std::abort();
	}

	void
	Manager::announceExclusiveAccess () const noexcept
	{
		m_announcedExclusiveAccesses.fetch_add(1, std::memory_order_acq_rel);
	}

	void
	Manager::withdrawExclusiveAccess () const noexcept
	{
		if ( m_announcedExclusiveAccesses.fetch_sub(1, std::memory_order_acq_rel) != 1 )
		{
			return;
		}

		/* NOTE: Taking the gate mutex before notifying closes the lost-wakeup window: a reader that
		 * saw the count at one under that mutex is already waiting when the notification goes out. */
		{
			const Base::MutexLock lock{m_exclusiveAnnouncementAccess};
		}

		m_exclusiveAccessesWithdrawn.notifyAll();
	}

	void
	Manager::waitForAnnouncedExclusiveAccesses () const noexcept
	{
		/* The common case, every frame: no writer announced, no mutex taken. */
		if ( m_announcedExclusiveAccesses.load(std::memory_order_acquire) == 0 )
		{
			return;
		}

		Base::MutexLock lock{m_exclusiveAnnouncementAccess};

		m_exclusiveAccessesWithdrawn.wait(lock, [this] {
			return m_announcedExclusiveAccesses.load(std::memory_order_acquire) == 0;
		});
	}

	void
	Manager::announceCycleAccess () const noexcept
	{
		m_announcedCycleAccesses.fetch_add(1, std::memory_order_acq_rel);
	}

	void
	Manager::finishCycleAccess () const noexcept
	{
		/* NOTE: Counted under the gate mutex: a logic thread that found the count too low under it is already waiting when
		 * the notification goes out. */
		{
			const Base::MutexLock lock{m_cycleAnnouncementAccess};

			m_finishedCycleAccesses.fetch_add(1, std::memory_order_acq_rel);
		}

		m_cycleAccessFinished.notifyAll();
	}

	void
	Manager::waitForAnnouncedCycleAccesses () const noexcept
	{
		const auto announced = m_announcedCycleAccesses.load(std::memory_order_acquire);

		/* The common case, every cycle: nobody waits for the cycle lock, no mutex taken. */
		if ( m_finishedCycleAccesses.load(std::memory_order_acquire) >= announced )
		{
			return;
		}

		Base::MutexLock lock{m_cycleAnnouncementAccess};

		m_cycleAccessFinished.wait(lock, [this, announced] {
			return m_finishedCycleAccesses.load(std::memory_order_acquire) >= announced;
		});
	}

	bool
	Manager::deleteScene (const std::string & sceneName) noexcept
	{
		{
			const Base::MutexLock lock{m_sceneListAccess};

			const auto sceneIt = m_scenes.find(sceneName);

			if ( sceneIt == m_scenes.end() )
			{
				TraceError{ClassId} << "Scene '" << sceneName << "' doesn't exist and so can't be deleted !";

				return false;
			}

			/* NOTE: Disable the scene if this is the one being deleted.
			 * Lock order: m_sceneListAccess, then m_activeSceneSharedAccess (here and in disableActiveScene()).
			 * No code may take them in the reverse order. */
			if ( sceneIt->second == this->activeSceneSnapshot() )
			{
				this->disableActiveScene();
			}

			/* NOTE: Destroy the scene with the render thread BLOCKED and the GPU drained.
			 * A bare waitIdle is NOT enough — it does not prevent the render thread from submitting a
			 * new frame between the drain and the destruction. Under the EXCLUSIVE active-scene lock the
			 * render thread cannot enter withSharedActiveScene, so nothing references this scene's
			 * resources (e.g. the post-process stack's intermediate render targets, sampled by the
			 * renderer-global PostProcessor descriptor set) while ~Scene destroys them — otherwise the
			 * GPU faults on freed memory (device lost). The stall is paid only here, on the deliberate
			 * delete; the switch/disable path stays hitch-free. */
			{
				const ExclusiveAccessAnnouncement announcement{*this};
				const Base::SharedMutexWriteLock activeSceneLock{m_activeSceneSharedAccess};

				sceneIt->second->AVConsoleManager().graphicsRenderer().device()->waitIdle("Manager::deleteScene");

				/* NOTE: The manager must hold the LAST reference: the scene is destroyed by this erase, here, under the
				 * exclusive access and after the drain. A caller still holding it breaks both guarantees: the scene dies
				 * later, wherever its last holder lets it go, and the resources purge that follows SceneDestroyed runs
				 * while the scene still uses its resources, so it releases none of them (a downstream act holding its
				 * scene left gigabytes of VRAM cached, 2026-12-22). Reported, never silent. */
				const std::weak_ptr< Scene > deletedScene{sceneIt->second};

				m_scenes.erase(sceneIt);

				if ( const auto useCount = deletedScene.use_count(); useCount > 0 )
				{
					TraceError{ClassId} <<
						"The scene '" << sceneName << "' is still held " << useCount << " time(s) after its deletion ! "
						"It is destroyed later, outside the GPU drain, and the resources purge that follows releases none of its resources. "
						"Release every reference to a scene before deleteScene().";
				}
			}
		}

		/* NOTE: Emitted once the list lock is released (a handler may call getScene()). */
		this->notify(SceneDestroyed);

		return true;
	}

	bool
	Manager::enableScene (const std::shared_ptr< Scene > & scene) noexcept
	{
		return this->activateScene(scene, false);
	}

	bool
	Manager::enableTransientScene (const std::shared_ptr< Scene > & scene) noexcept
	{
		/* NOTE: A transient scene is deleted by its name when another scene replaces it: it must be the scene this
		 * manager holds under that name. */
		if ( scene != nullptr && this->getScene(scene->name()) != scene )
		{
			TraceError{ClassId} << "The scene '" << scene->name() << "' is not the one registered under that name: it cannot be enabled as a transient scene !";

			return false;
		}

		return this->activateScene(scene, true);
	}

	bool
	Manager::deleteTransientScene () noexcept
	{
		std::string sceneName;

		{
			const Base::SharedMutexReadLock lock{m_activeSceneSharedAccess};

			if ( m_activeScene == nullptr || !m_activeSceneTransient )
			{
				return false;
			}

			sceneName = m_activeScene->name();
		}

		/* NOTE: Outside the shared access: deleteScene() takes the scene list, then the exclusive access. */
		return this->deleteScene(sceneName);
	}

	bool
	Manager::activateScene (const std::shared_ptr< Scene > & scene, bool transient) noexcept
	{
		if ( scene == nullptr )
		{
			Tracer::error(ClassId, "The scene pointer is null !");

			return false;
		}

		/* NOTE: An active transient scene (a file viewer of Core) is replaced by any other scene (owner decision,
		 * 2026-10-18): it is deleted here, before the exclusive access (deleteScene() takes the scene list first). A
		 * regular active scene is refused below; so is the active scene enabled a second time, never deleted.
		 * The comparison is a statement of its own: the snapshot holds the scene until the end of its expression, and
		 * deleteScene() needs the last reference. In one condition with the deletion, the resources of every file viewed
		 * stayed on the device (206 MiB for one model, 2027-01-01). */
		const bool isAlreadyActive = this->activeSceneSnapshot() == scene;

		if ( !isAlreadyActive && this->deleteTransientScene() )
		{
			TraceInfo{ClassId} << "The transient scene was removed: the scene '" << scene->name() << "' replaces it.";
		}

		{
			/* NOTE: Be sure the active is not currently used within the rendering or the logics update tasks.
			 * Announced first: the render loop would otherwise take the shared access back before this
			 * writer wakes (writer preference, see withSharedActiveScene()). */
			const ExclusiveAccessAnnouncement announcement{*this};
			const Base::SharedMutexWriteLock activeSceneLock{m_activeSceneSharedAccess};

			/* NOTE: Checked under the exclusive access: nothing can enable a scene between the check and the change. */
			if ( m_activeScene != nullptr )
			{
				TraceWarning{ClassId} << "The scene '" << m_activeScene->name() << "' is still active. Disable it before !";

				return false;
			}

			/* Checks whether the scene is usable and tries to complete it otherwise. */
			if ( !scene->enable(m_inputManager, m_primaryServices.settings()) )
			{
				TraceError{ClassId} << "Unable to initialize the scene '" << scene->name() << "' !";

				return false;
			}

			m_activeScene = scene;
			m_activeSceneTransient = transient;

			/* The active scene's post-process chain becomes addressable as
			 * `Core.SceneManagerService.PostProcess.*`, and stops being so when the scene is
			 * disabled: the stack belongs to the scene, so the console node has to follow that
			 * lifetime rather than outlive it.
			 * ⚠️ A stack the RENDERER materializes later on its own — Scene::requirePostProcessStack(),
			 * the path a scene that declared no stack takes when its camera asks for tone mapping —
			 * is NOT registered here, and deliberately: that call runs on the render thread, and
			 * mutating the console tree from there would race the main thread reading it. Such a
			 * stack holds nothing but the camera's photographic effects, which the camera itself
			 * owns and the console cannot select anyway. */
			if ( m_activeScene->hasPostProcessStack() )
			{
				static_cast< void >(m_activeScene->postProcessStack()->registerToObject(*this));
			}
		}

		/* Send out a message that the scene has been activated, once the exclusive access is released: a handler
		 * calling hasActiveScene() or withSharedActiveScene() would otherwise deadlock on this thread. */
		this->notify(SceneEnabled, scene);

		TraceSuccess{ClassId} << "Scene '" << scene->name() << "' loaded !";

		return true;
	}

	bool
	Manager::disableActiveScene () noexcept
	{
		if ( this->activeSceneSnapshot() == nullptr )
		{
			return false;
		}

		std::shared_ptr< Scene > disabledScene;

		{
			/* NOTE: Be sure the active is not currently used within the rendering or the logics update tasks.
			 * Announced first: the render loop would otherwise take the shared access back before this
			 * writer wakes (writer preference, see withSharedActiveScene()). */
			const ExclusiveAccessAnnouncement announcement{*this};
			const Base::SharedMutexWriteLock activeSceneLock{m_activeSceneSharedAccess};

			/* NOTE: Re-checked under the exclusive access: another caller may have disabled it since the check above. */
			if ( m_activeScene == nullptr )
			{
				return false;
			}

			/* NOTE: Deactivate the editor before releasing the scene, under the exclusive access like toggleEditorMode(): a
			 * frame draws its gizmos, whose program and geometry are released here, and a logic cycle reads its state. */
			if ( m_editorManager.isActive() )
			{
				m_editorManager.deactivate();
			}

			/* NOTE: Drop this scene's textures from the global bindless descriptor table before it stops
			 * being rendered. The manager only ever mirrors the ACTIVE scene; a scene that is no longer
			 * active must leave no descriptor behind, otherwise destroying it later (deleteScene) would
			 * destroy samplers/images still referenced by the descriptor set. */
			m_activeScene->AVConsoleManager().graphicsRenderer().bindlessTextureManager().clearTextureSet(m_activeScene->bindlessTextureSet());

			m_activeScene->disable();

			/* ⚠️ The console holds a RAW back-pointer to the child object. A scene going away with
			 * its stack still registered leaves that pointer dangling, and the next `help` walks it. */
			if ( m_activeScene->hasPostProcessStack() )
			{
				m_activeScene->postProcessStack()->unregisterFromParent();
			}

			disabledScene = std::exchange(m_activeScene, nullptr);
			m_activeSceneTransient = false;
		}

		/* Send out a message that the scene has been deactivated, once the exclusive access is released (see
		 * enableScene()). The handlers see no active scene any more; the payload is the disabled one. */
		this->notify(SceneDisabled, disabledScene);

		return true;
	}

	std::vector< std::string >
	Manager::getSceneNames () const noexcept
	{
		const Base::MutexLock lock{m_sceneListAccess};

		if ( m_scenes.empty() )
		{
			return {};
		}

		std::vector< std::string > names;

		std::ranges::transform(m_scenes, std::back_inserter(names), [] (const auto & sceneIt) -> std::string {
			return sceneIt.first;
		});

		return names;
	}

	std::shared_ptr< Scene >
	Manager::getScene (const std::string & sceneName) noexcept
	{
		const Base::MutexLock lock{m_sceneListAccess};

		const auto sceneIt = m_scenes.find(sceneName);

		if ( sceneIt == m_scenes.end() )
		{
			return nullptr;
		}

		return sceneIt->second;
	}

	std::shared_ptr< const Scene >
	Manager::getScene (const std::string & sceneName) const noexcept
	{
		const Base::MutexLock lock{m_sceneListAccess};

		const auto sceneIt = m_scenes.find(sceneName);

		if ( sceneIt == m_scenes.cend() )
		{
			return nullptr;
		}

		return sceneIt->second;
	}

	void
	Manager::toggleEditorMode () noexcept
	{
		/* NOTE: Under the EXCLUSIVE access of the scene, as a console command: the frame reads the editor and its
		 * gizmos (Core::renderingTask(), inside the shared access), and an activation creates the gizmos — their
		 * geometry, their program, their pipeline. Toggled by a key on the main thread with no access held, it wrote
		 * them under a frame being recorded (2026-11-28). */
		this->withExclusiveActiveScene([this] (const std::shared_ptr< Scene > & activeScene) {
			if ( m_editorManager.isActive() )
			{
				m_editorManager.deactivate();

				return;
			}

			if ( activeScene == nullptr )
			{
				Tracer::warning(ClassId, "No active scene to edit !");

				return;
			}

			/* NOTE: Get the view matrices from the first render-to-view target (main camera). */
			const Graphics::ViewMatricesInterface * viewMatrices = nullptr;

			activeScene->forEachRenderToView([&viewMatrices] (const auto & renderTarget) {
				if ( viewMatrices == nullptr )
				{
					viewMatrices = &renderTarget->viewMatrices();
				}
			});

			if ( viewMatrices == nullptr )
			{
				Tracer::warning(ClassId, "No render-to-view target found in the active scene !");

				return;
			}

			m_editorManager.activate(*activeScene, *viewMatrices);
		}, false);
	}
}

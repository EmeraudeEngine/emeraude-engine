/*
 * src/Scenes/Manager.hpp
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
#include <filesystem>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "ServiceInterface.hpp"
#include "Console/ControllableTrait.hpp"

/* Local inclusions for usages. */
#include "ConditionVariable.hpp"
#include "Console/Output.hpp"
#include "DefinitionResource.hpp"
#include "Editor/Manager.hpp"
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "ObservableTrait.hpp"
#include "Scene.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/StaticEntity.hpp"
#include "SharedMutex.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Resources
	{
		class Manager;
	}

	namespace Graphics::Renderable
	{
		class AbstractBackground;
	}

	namespace Input
	{
		class Manager;
	}

	class PrimaryServices;
	class Notifier;
}

namespace EmEn::Scenes
{
	class GroundLevelInterface;
	class SeaLevelInterface;
}

namespace EmEn::Scenes::Loaders
{
	class Interface;
}

namespace EmEn::Scenes
{
	/**
	 * @brief Keeps scene targets for the console.
	 */
	class EMEN_API ConsoleMemory final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ConsoleMemory"};

			ConsoleMemory () = default;

			void
			target (const std::shared_ptr< Scene > & scene) noexcept
			{
				m_scene = scene;
			}

			void
			target (const std::shared_ptr< Node > & sceneNode) noexcept
			{
				m_sceneNode = sceneNode;
			}

			void
			target (const std::shared_ptr< StaticEntity > & staticEntity) noexcept
			{
				m_staticEntity = staticEntity;
			}

			[[nodiscard]]
			std::shared_ptr< Scene >
			scene () const noexcept
			{
				return m_scene.lock();
			}

			[[nodiscard]]
			std::shared_ptr< Node >
			sceneNode () const noexcept
			{
				return m_sceneNode.lock();
			}

			[[nodiscard]]
			std::shared_ptr< StaticEntity >
			staticEntity () const noexcept
			{
				return m_staticEntity.lock();
			}

		private:

			std::weak_ptr< Scene > m_scene;
			std::weak_ptr< Node > m_sceneNode;
			std::weak_ptr< StaticEntity > m_staticEntity;
	};

	/**
	 * @brief The scene manager service class.
	 * @note [OBS][STATIC-OBSERVABLE]
	 * @extends EmEn::ServiceInterface This is a service.
	 * @extends EmEn::Base::ObservableTrait This service is observable.
	 * @extends EmEn::Console::ControllableTrait The scene manager service is usable from the console.
	 */
	class EMEN_LEAN_API Manager final : public ServiceInterface, public Base::ObservableTrait, public Console::ControllableTrait
	{
		public:

			using SceneLoading = std::pair< std::shared_ptr< Scene >, std::shared_ptr< DefinitionResource > >;

			/** @brief Class identifier. */
			static constexpr auto ClassId{"SceneManagerService"};

			static constexpr auto DefaultSceneBoundary{1000.0F};

			/** @brief Observable notification codes. */
			enum NotificationCode : std::uint8_t
			{
				/** @brief This event is fired when a new empty scene has been created. The scene smart pointer will be passed. */
				SceneCreated,
				/**
				 * @brief This event is fired when a scene is loaded from a file. The scene smart pointer will be passed.
				 * @note This event will come after a SceneCreated event. */
				SceneLoaded,
				/** @brief This event is fired when a scene has been destroyed or all scenes deleted. No data will be passed with it. */
				SceneDestroyed,
				/** @brief This event is fired when a scene becomes the active one. The scene smart pointer will be passed. */
				SceneEnabled,
				/** @brief This event is fired when a scene is disabled (not destroyed). The scene smart pointer will be passed. */
				SceneDisabled,
				/* Enumeration boundary. */
				MaxEnum
			};

			/**
			 * @brief Constructs the scene manager.
			 * @param primaryServices A reference to primary services.
			 * @param resourceManager A reference to the resource manager.
			 * @param inputManager A reference to the input manager.
			 * @param notifier A reference to the engine notifier.
			 */
			Manager (PrimaryServices & primaryServices, Resources::Manager & resourceManager, Input::Manager & inputManager, Notifier & notifier) noexcept
				: ServiceInterface{ClassId},
				ControllableTrait{ClassId},
				m_primaryServices{primaryServices},
				m_resourceManager{resourceManager},
				m_inputManager{inputManager},
				m_notifier{notifier}
			{

			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/**
			 * @brief Returns whether a scene exists under the name.
			 * @param sceneName A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasSceneNamed (const std::string & sceneName) const noexcept
			{
				const Base::MutexLock lock{m_sceneListAccess};

				return m_scenes.contains(sceneName);
			}

			/**
			 * @brief Creates a new scene.
			 * @note Will return nullptr on an existing scene with the same name!
			 * @param sceneName A reference to a string to name it.
			 * @param boundary The distance in all directions to limit the area.
			 * @param background A reference to a background smart pointer. Default autogenerated.
			 * @param groundLevel A reference to a ground interface smart pointer. Default autogenerated.
			 * @param seaLevel A reference to a sea level interface smart pointer. Default none.
			 * @return std::shared_ptr< Scene >
			 */
			[[nodiscard]]
			std::shared_ptr< Scene > newScene (const std::string & sceneName, float boundary, const std::shared_ptr< Graphics::Renderable::AbstractBackground > & background = nullptr, const std::shared_ptr< GroundLevelInterface > & groundLevel = nullptr, const std::shared_ptr< SeaLevelInterface > & seaLevel = nullptr) noexcept;

			/**
			 * @brief Loads a scene from a scene definition in the resource store.
			 * @note If no problem found, the method Manager::loadScene(const std::shared_ptr< DefinitionResource > &) will handle the loading.
			 * @param resourceName The name of the resource.
			 * @return std::pair< std::shared_ptr< Scene >, std::shared_ptr< DefinitionResource > >
			 */
			[[nodiscard]]
			SceneLoading loadScene (const std::string & resourceName) noexcept;

			/**
			 * @brief Loads a scene from an external scene definition file.
			 * @note The definition belongs to the caller, it is not added to the resource store: the name of the file is
			 * free, and its content is read at each call.
			 * @note If no problem found, the method Manager::loadScene(const std::shared_ptr< DefinitionResource > &) will handle the loading.
			 * @param filepath A reference to a filesystem path.
			 * @return std::pair< std::shared_ptr< Scene >, std::shared_ptr< DefinitionResource > >
			 */
			[[nodiscard]]
			SceneLoading loadScene (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Loads a scene from a JSON definition.
			 * @param sceneDefinition A scene definition object.
			 * @return std::pair< std::shared_ptr< Scene >, std::shared_ptr< DefinitionResource > >
			 */
			[[nodiscard]]
			SceneLoading loadScene (const std::shared_ptr< DefinitionResource > & sceneDefinition) noexcept;

			/**
			 * @brief Loads a scene from a JSON string, builds it, and enables it.
			 * @param jsonString The JSON scene description.
			 * @param outputs Console outputs for feedback.
			 * @return bool
			 */
			bool loadSceneFromJson (const std::string & jsonString, Console::Outputs & outputs) noexcept;

			/**
			 * @brief Creates the scene loader able to read a composite asset file.
			 * @details Single dispatch point for external composite assets (glTF, FBX, USD, WAD, ...) :
			 * selects the loader by the file extension, case-insensitively, through
			 * Loaders::Interface::supportsExtension(). Loaders are cheap per-load objects,
			 * a new instance is returned on every call.
			 * @param filepath A reference to a filesystem path.
			 * @return std::unique_ptr< Loaders::Interface > The loader, or nullptr when no loader handles this file type.
			 */
			[[nodiscard]]
			std::unique_ptr< Loaders::Interface > createSceneLoader (const std::filesystem::path & filepath) const noexcept;

			/**
			 * @brief Disables and delete a scene.
			 * @details The scene is destroyed here, under the exclusive access and after a GPU drain, then SceneDestroyed
			 * is emitted (Core answers it with Resources::Manager::unloadUnusedResources()).
			 * @pre The manager holds the scene's LAST reference: the caller released every other `shared_ptr` to it
			 * (an application object owning its scene drops it first). Otherwise the scene dies later, outside the drain,
			 * and the purge releases none of its resources — reported by an error, the scene is still removed.
			 * @param sceneName The scene name.
			 * @return bool
			 */
			bool deleteScene (const std::string & sceneName) noexcept;

			/**
			 * @brief Sets a scene as active [MAIN THREAD].
			 * @note This function will check the completeness of the scene with Scene::check().
			 * It will register every notifier with all concerned services.
			 * @note An active TRANSIENT scene (enableTransientScene()) is replaced: disabled and deleted before this one
			 * is enabled, even when this one then fails to initialize. A regular active scene is never replaced: the
			 * call is refused, disable that scene first.
			 * @param scene A reference to a smart pointer of the scene.
			 * @return bool
			 */
			bool enableScene (const std::shared_ptr< Scene > & scene) noexcept;

			/**
			 * @brief Sets a TRANSIENT scene as active: a scene that any other scene replaces [MAIN THREAD].
			 * @details For a scene the engine shows on its own, that nobody is expected to disable (the file viewers of
			 * Core; owner decision, 2026-10-18). Same rules as enableScene(): it replaces an active transient scene and is
			 * refused while a regular scene is active. The mark lasts until the scene is disabled.
			 * @pre The scene is the one this manager holds under its name (newScene()): replacing it deletes it by name.
			 * Checked, refused otherwise.
			 * @param scene A reference to a smart pointer of the scene.
			 * @return bool
			 */
			bool enableTransientScene (const std::shared_ptr< Scene > & scene) noexcept;

			/**
			 * @brief Disables and deletes the active scene when it is a transient one [MAIN THREAD].
			 * @return bool True when a transient scene was active and is now deleted. False when no scene or a regular
			 * scene is active (nothing changed), or when the deletion failed.
			 */
			bool deleteTransientScene () noexcept;

			/**
			 * @brief Disables the active scene if one exists.
			 * @return bool Returns false if any scene was active.
			 */
			bool disableActiveScene () noexcept;

			/**
			 * @brief Creates a list of available scene names.
			 * @return std::vector< std::string >
			 */
			[[nodiscard]]
			std::vector< std::string > getSceneNames () const noexcept;

			/**
			 * @brief Returns a scene from its name.
			 * @param sceneName A std::string for the name of the scene.
			 * @return std::shared_ptr< Scene >
			 */
			[[nodiscard]]
			std::shared_ptr< Scene > getScene (const std::string & sceneName) noexcept;

			/**
			 * @brief Returns a scene from its name.
			 * @param sceneName A std::string for the name of the scene.
			 * @return std::shared_ptr< const Scene >
			 */
			[[nodiscard]]
			std::shared_ptr< const Scene > getScene (const std::string & sceneName) const noexcept;

			/**
			 * @brief Returns whether a scene is currently active [Thread-safe].
			 * @note Cheap alternative to withSharedActiveScene() when only the presence of an
			 * active scene is needed (e.g. the on-demand rendering gate in Core::renderingTask()).
			 * @return bool
			 */
			[[nodiscard]]
			bool
			hasActiveScene () const noexcept
			{
				this->waitForAnnouncedExclusiveAccesses();

				const Base::SharedMutexReadLock lock{m_activeSceneSharedAccess};

				return m_activeScene != nullptr;
			}

			/**
			 * @brief Returns whether the active scene is a transient one (enableTransientScene()) [Thread-safe].
			 * @return bool False when no scene is active.
			 */
			[[nodiscard]]
			bool
			isActiveSceneTransient () const noexcept
			{
				this->waitForAnnouncedExclusiveAccesses();

				const Base::SharedMutexReadLock lock{m_activeSceneSharedAccess};

				return m_activeScene != nullptr && m_activeSceneTransient;
			}

			/**
			 * @brief Executes a function on the active scene with thread-safe shared access.
			 * @note ⚠️ WRITER PREFERENCE (2026-09-24): a reader first waits for every ANNOUNCED exclusive
			 * access to finish (waitForAnnouncedExclusiveAccesses()). The render loop takes this access
			 * for a whole frame and again microseconds later; on MSVC `std::shared_mutex` is an SRWLOCK,
			 * neither fair nor FIFO, so it stole the lock back from the woken writer frame after frame —
			 * a scene deletion (the shutdown) waited 24 s to over 3 minutes on Windows with validation ON.
			 * @warning Never call it (or hasActiveScene()) from inside a shared or exclusive section on
			 * the same thread: a re-entrant acquisition was already undefined behaviour, and it is now a
			 * deadlock on every OS as soon as a writer is announced. The render loop exposes its scene to
			 * the overlay instead (Core::m_frameScene).
			 * @tparam function_t The type of function. Signature: void (const std::shared_ptr< Scene > &)
			 * @param processActiveScene A function to process the active scene.
			 * @param abortOnNullScene Do not trigger the function if there is no active scene.
			 */
			template< typename function_t >
			void
			withSharedActiveScene (function_t && processActiveScene, bool abortOnNullScene) const noexcept requires (std::is_invocable_v< function_t, const std::shared_ptr< Scene > & >)
			{
				this->waitForAnnouncedExclusiveAccesses();

				const Base::SharedMutexReadLock lock{m_activeSceneSharedAccess};

				if ( abortOnNullScene && m_activeScene == nullptr )
				{
					return;
				}

				std::forward< function_t >(processActiveScene)(m_activeScene);
			}

			/**
			 * @brief Executes a function on the active scene with thread-safe exclusive access.
			 * @warning Never on the thread that holds the cycle lock — inside the logic cycle (withLogicCycle()) or inside
			 * a change between two cycles (betweenLogicCycles()): a contract fault, traced and aborted.
			 * @tparam function_t The type of function. Signature: void (const std::shared_ptr< Scene > &)
			 * @param processActiveScene A function to process the active scene.
			 * @param abortOnNullScene Do not trigger the function if there is no active scene.
			 */
			template< typename function_t >
			void
			withExclusiveActiveScene (function_t && processActiveScene, bool abortOnNullScene) const noexcept requires (std::is_invocable_v< function_t, const std::shared_ptr< Scene > & >)
			{
				/* On the thread that holds the cycle lock (inside the logic cycle, or inside a betweenLogicCycles() change), the
				 * cycle lock below would never come: a contract fault. */
				if ( m_logicCycleOwner.load(std::memory_order_acquire) == std::this_thread::get_id() )
				{
					refuseExclusiveAccessInsideLogicCycle();
				}

				/* The logic thread lets this access pass before its next cycle. */
				const CycleAccessAnnouncement cycleAnnouncement{*this};

				/* Between two logic cycles, never inside one (withLogicCycle()): an exclusive change (a console command) can
				 * no longer land between the application's logic and the publication, where it reached the slot with only
				 * half of its consequences (graphics doc 13-12 § 43). ⚠️ Taken BEFORE the EXCLUSIVE announcement: the logic thread's
				 * shared accesses inside its cycle wait for announced writers (writer preference) — announced while queuing
				 * on this lock, the writer would wait for a cycle that waits for it. */
				const Base::MutexLock cycleLock{m_logicCycleAccess};

				/* Announced BEFORE queuing on the lock, withdrawn AFTER releasing it (reverse destruction order). */
				const ExclusiveAccessAnnouncement announcement{*this};
				const Base::SharedMutexWriteLock lock{m_activeSceneSharedAccess};

				if ( abortOnNullScene && m_activeScene == nullptr )
				{
					return;
				}

				std::forward< function_t >(processActiveScene)(m_activeScene);
			}

			/**
			 * @brief Runs one logic cycle — the active scene's logic, the application's (Core::onCoreProcessLogics()) and the
			 * publication for rendering — as ONE unit against the exclusive accesses: withExclusiveActiveScene() lands
			 * between two cycles, never inside one. During a pause a cycle is the publication alone.
			 * @note ⚠️ THE CYCLE GIVES WAY (2026-12-26): it first waits for every access already ANNOUNCED on the cycle lock
			 * (withExclusiveActiveScene(), betweenLogicCycles()) to finish. A cycle longer than its 1/60 s is followed by the next
			 * one without any sleep, and a std::mutex promises no order: the logic thread took the lock again before the woken
			 * waiter, for seconds or minutes. An access announced later waits for this cycle: neither side shuts the other out.
			 * @note LOGIC THREAD (Core::logicsTask()). The cycle takes its own shared accesses inside.
			 * @warning The cycle must never take an exclusive access (withExclusiveActiveScene()) on its thread: it would
			 * wait for itself — a contract fault, traced and aborted.
			 * @tparam function_t The type of function. Signature: void ()
			 * @param cycle The cycle.
			 */
			template< typename function_t >
			void
			withLogicCycle (function_t && cycle) const noexcept requires (std::is_invocable_v< function_t >)
			{
				this->waitForAnnouncedCycleAccesses();

				const Base::MutexLock lock{m_logicCycleAccess};

				m_logicCycleOwner.store(std::this_thread::get_id(), std::memory_order_release);

				std::forward< function_t >(cycle)();

				m_logicCycleOwner.store(std::thread::id{}, std::memory_order_release);
			}

			/**
			 * @brief Runs a change between two logic cycles: for the whole call the logic thread is outside its cycle (the
			 * active scene's logic, the application's Core::onCoreProcessLogics() and the publication), and its next cycle
			 * starts after the change.
			 * @details For the state the application's logic hook reads every cycle and another thread changes (an active
			 * game object swapped or removed, an input switch): changed here, the hook sees it before or after, never
			 * during, and once the call returned the hook no longer runs on what the change removed — it can be destroyed.
			 * @note Any thread but the logic thread. The caller waits for the cycle in flight to end (one cycle at most, one
			 * publication during a pause: the next cycle gives way, withLogicCycle()) and for the accesses the other threads
			 * hold; with the logic thread stopped, it does not wait. Shared accesses (withSharedActiveScene()) are allowed inside.
			 * @warning Never from inside a shared or an exclusive access of the active scene (a rendering frame holds the
			 * shared one): the cycle in flight may be waiting for an announced writer, which waits for that access.
			 * @warning Not re-entrant, and never from inside the logic cycle: the cycle lock is not recursive. Asked on the
			 * thread that holds it — as an exclusive access (withExclusiveActiveScene()) asked from inside the change is —
			 * it is a contract fault, traced and aborted.
			 * @tparam function_t The type of function. Signature: void ()
			 * @param change The change.
			 */
			template< typename function_t >
			void
			betweenLogicCycles (function_t && change) const noexcept requires (std::is_invocable_v< function_t >)
			{
				/* On the thread that holds the cycle lock (the logic cycle, or another change), the lock would never come. */
				if ( m_logicCycleOwner.load(std::memory_order_acquire) == std::this_thread::get_id() )
				{
					refuseChangeInsideLogicCycle();
				}

				/* The logic thread lets this change pass before its next cycle. */
				const CycleAccessAnnouncement announcement{*this};
				const Base::MutexLock lock{m_logicCycleAccess};

				/* The owner, as in withLogicCycle(): an exclusive access asked from inside the change is refused instead of
				 * waiting for itself. */
				m_logicCycleOwner.store(std::this_thread::get_id(), std::memory_order_release);

				std::forward< function_t >(change)();

				m_logicCycleOwner.store(std::thread::id{}, std::memory_order_release);
			}

			/**
			 * @brief Toggles the scene editor mode on the active scene.
			 * @note The editor works in physical framebuffer pixels and reads the main
			 * render target extent itself; no viewport dimensions are needed.
			 * @note Takes the exclusive access of the active scene (withExclusiveActiveScene()): the frame reads the
			 * editor and its gizmos. Main thread (the editor changes the pointer mode).
			 * @warning Never from inside the logic cycle nor from inside an access of the active scene.
			 */
			void toggleEditorMode () noexcept;

			/**
			 * @brief Returns the resource manager the scenes take their resources from.
			 * @note What a console adapter resolves a resource name with (a sound emitter's sound).
			 * @return Resources::Manager &
			 */
			[[nodiscard]]
			Resources::Manager &
			resourceManager () const noexcept
			{
				return m_resourceManager;
			}

			/**
			 * @brief Returns the scene editor manager.
			 * @return Editor::Manager &
			 */
			[[nodiscard]]
			Editor::Manager &
			editorManager () noexcept
			{
				return m_editorManager;
			}

			/**
			 * @brief Returns the scene editor manager.
			 * @return const Editor::Manager &
			 */
			[[nodiscard]]
			const Editor::Manager &
			editorManager () const noexcept
			{
				return m_editorManager;
			}

		private:

			/**
			 * @brief Announces an exclusive access to the active scene for its whole lifetime (writer preference).
			 * @note Construct it BEFORE the std::unique_lock on m_activeSceneSharedAccess, so that it is
			 * destroyed AFTER the lock is released: new readers wait from the moment the writer queues
			 * until it is done.
			 */
			class ExclusiveAccessAnnouncement final
			{
				public:

					/**
					 * @brief Announces the exclusive access.
					 * @param manager A reference to the scene manager.
					 */
					explicit
					ExclusiveAccessAnnouncement (const Manager & manager) noexcept
						: m_manager{manager}
					{
						m_manager.announceExclusiveAccess();
					}

					/**
					 * @brief Withdraws the announcement, and wakes the readers when it was the last one.
					 */
					~ExclusiveAccessAnnouncement ()
					{
						m_manager.withdrawExclusiveAccess();
					}

					ExclusiveAccessAnnouncement (const ExclusiveAccessAnnouncement & copy) noexcept = delete;
					ExclusiveAccessAnnouncement (ExclusiveAccessAnnouncement && copy) noexcept = delete;
					ExclusiveAccessAnnouncement & operator= (const ExclusiveAccessAnnouncement & copy) noexcept = delete;
					ExclusiveAccessAnnouncement & operator= (ExclusiveAccessAnnouncement && copy) noexcept = delete;

				private:

					const Manager & m_manager;
			};

			/**
			 * @brief Announces, for its whole lifetime, an access that waits for the cycle lock (withExclusiveActiveScene(),
			 * betweenLogicCycles()): the logic thread lets it pass before its next cycle (withLogicCycle()).
			 * @note Construct it BEFORE the guard on m_logicCycleAccess, so that it is destroyed AFTER the lock is released.
			 */
			class CycleAccessAnnouncement final
			{
				public:

					/**
					 * @brief Announces the access.
					 * @param manager A reference to the scene manager.
					 */
					explicit
					CycleAccessAnnouncement (const Manager & manager) noexcept
						: m_manager{manager}
					{
						m_manager.announceCycleAccess();
					}

					/**
					 * @brief Declares the access finished, and wakes the logic thread if it waits for it.
					 */
					~CycleAccessAnnouncement ()
					{
						m_manager.finishCycleAccess();
					}

					CycleAccessAnnouncement (const CycleAccessAnnouncement & copy) noexcept = delete;
					CycleAccessAnnouncement (CycleAccessAnnouncement && copy) noexcept = delete;
					CycleAccessAnnouncement & operator= (const CycleAccessAnnouncement & copy) noexcept = delete;
					CycleAccessAnnouncement & operator= (CycleAccessAnnouncement && copy) noexcept = delete;

				private:

					const Manager & m_manager;
			};

			/**
			 * @brief Counts one more announced exclusive access.
			 */
			void announceExclusiveAccess () const noexcept;

			/**
			 * @brief Counts one announced exclusive access less, and wakes the waiting readers at zero.
			 */
			void withdrawExclusiveAccess () const noexcept;

			/**
			 * @brief Traces and aborts: an exclusive access asked on the thread that holds the cycle lock — from inside the
			 * logic cycle (withLogicCycle()) or from inside a change between two cycles (betweenLogicCycles()).
			 */
			[[noreturn]]
			static void refuseExclusiveAccessInsideLogicCycle () noexcept;

			/**
			 * @brief Traces and aborts: a change between two cycles (betweenLogicCycles()) asked on the thread that holds
			 * the cycle lock — from inside the logic cycle, or from inside another change.
			 */
			[[noreturn]]
			static void refuseChangeInsideLogicCycle () noexcept;

			/**
			 * @brief Blocks a READER while an exclusive access is announced. Lock-free when none is.
			 */
			void waitForAnnouncedExclusiveAccesses () const noexcept;

			/**
			 * @brief Counts one more access announced on the cycle lock.
			 */
			void announceCycleAccess () const noexcept;

			/**
			 * @brief Counts one more finished access of the cycle lock, and wakes the logic thread.
			 */
			void finishCycleAccess () const noexcept;

			/**
			 * @brief Blocks the LOGIC THREAD until as many accesses of the cycle lock have finished as were announced when it
			 * is called. Lock-free when none is pending.
			 * @note Not "until none is announced": a thread that asks again and again would stop the simulation.
			 * @pre The caller does not hold the cycle lock.
			 */
			void waitForAnnouncedCycleAccesses () const noexcept;

			/**
			 * @brief Returns a copy of the active scene pointer, taken under the shared access.
			 * @note For the main thread's own checks (the thread that enables and disables a scene): the copy keeps
			 * the scene alive, and a decision that must hold until a change is re-checked under the exclusive access.
			 * @return std::shared_ptr< Scene >
			 */
			[[nodiscard]]
			std::shared_ptr< Scene >
			activeSceneSnapshot () const noexcept
			{
				const Base::SharedMutexReadLock lock{m_activeSceneSharedAccess};

				return m_activeScene;
			}

			/**
			 * @brief The body of enableScene() and of enableTransientScene() [MAIN THREAD].
			 * @param scene A reference to a smart pointer of the scene.
			 * @param transient Whether the scene is marked transient once active.
			 * @return bool
			 */
			bool activateScene (const std::shared_ptr< Scene > & scene, bool transient) noexcept;

			/** @copydoc EmEn::ServiceInterface::onInitialize() */
			bool onInitialize () noexcept override;

			/** @copydoc EmEn::ServiceInterface::onTerminate() */
			bool onTerminate () noexcept override;

			/** @copydoc EmEn::Console::ControllableTrait::onRegisterToConsole. */
			void onRegisterToConsole () noexcept override;

			PrimaryServices & m_primaryServices;
			Resources::Manager & m_resourceManager;
			Input::Manager & m_inputManager;
			Notifier & m_notifier;
			std::map< std::string, std::shared_ptr< Scene > > m_scenes EMEN_GUARDED_BY(m_sceneListAccess);
			std::shared_ptr< Scene > m_activeScene EMEN_GUARDED_BY(m_activeSceneSharedAccess);
			ConsoleMemory m_consoleMemory;
			/** @brief The console adapters of the component types (`SceneManagerService.PointLight`, …), sub-objects
			 * of this service: every command addresses its component explicitly (Component/ConsoleAdapter.hpp). */
			std::vector< std::unique_ptr< Console::ControllableTrait > > m_componentConsoleAdapters;
			Editor::Manager m_editorManager{m_inputManager, m_resourceManager, m_notifier}; ///< Scene editor mode (picking, gizmo).
			/** @brief Handle the thread-safe access to the member 'm_scenes', when creating, adding, moving a scene. */
			mutable Base::Mutex m_sceneListAccess;
			/** @brief Handle a shared thread-safe access to the member 'm_activeScene', when manipulating the content of a scene. 'Readers' can share the access, while 'Writers' can have an exclusive lock.  */
			mutable Base::SharedMutex m_activeSceneSharedAccess;
			/** @brief Held by the logic thread for one whole cycle (withLogicCycle()), by a change between two cycles
			 * (betweenLogicCycles()), by an exclusive access before its announcement and its write lock
			 * (withExclusiveActiveScene()). Lock order: this, then m_activeSceneSharedAccess. ⚠️ Every thread but the logic one
			 * announces itself first (CycleAccessAnnouncement), else a saturated logic thread keeps it out. */
			mutable Base::Mutex m_logicCycleAccess;
			/** @brief The thread inside withLogicCycle() or betweenLogicCycles(), none outside (C++20 value-initialises it to
			 * std::thread::id{}): the self-deadlock check. */
			mutable std::atomic< std::thread::id > m_logicCycleOwner;
			/** @brief The gate of 'm_logicCycleAccess': the accesses announced and the ones finished since the manager exists
			 * (they only grow), and what the logic thread waits on before a cycle (see withLogicCycle()). */
			mutable std::atomic< uint64_t > m_announcedCycleAccesses{0};
			mutable std::atomic< uint64_t > m_finishedCycleAccesses{0};
			mutable Base::Mutex m_cycleAnnouncementAccess;
			mutable Base::ConditionVariable m_cycleAccessFinished;
			/** @brief The writer-preference gate of 'm_activeSceneSharedAccess': the exclusive accesses announced and not
			 * finished, and what the readers wait on (see withSharedActiveScene()). */
			mutable std::atomic< uint32_t > m_announcedExclusiveAccesses{0};
			mutable Base::Mutex m_exclusiveAnnouncementAccess;
			mutable Base::ConditionVariable m_exclusiveAccessesWithdrawn;
			/** @brief Whether the active scene is a transient one (enableTransientScene()): any other scene replaces it. */
			bool m_activeSceneTransient EMEN_GUARDED_BY(m_activeSceneSharedAccess){false};
	};
}

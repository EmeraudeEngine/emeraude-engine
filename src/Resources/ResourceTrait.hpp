/*
 * src/Resources/ResourceTrait.hpp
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
#include <chrono>
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"
#ifndef JSON_USE_EXCEPTION
#define JSON_USE_EXCEPTION 0
#endif

/* Local inclusions for inheritances. */
#include "NameableTrait.hpp"
#include "FlagTrait.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "BaseInformation.hpp"
#include "ConditionVariable.hpp"
#include "Hash/FNV1a.hpp"
#include "Mutex.hpp"
#include "ThreadPool.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Resources
	{
		class ContainerInterface;

		template< typename resource_t >
		class Container;
	}

	namespace Graphics
	{
		class Renderer;
	}

	namespace Audio
	{
		class Manager;
	}

	class PrimaryServices;
}

namespace EmEn::Resources
{
	/* Forward declaration for requires clause. */
	class ResourceTrait;

	/**
	 * @class AbstractServiceProvider
	 * @brief Abstract base class providing essential services for resource loading and management.
	 *
	 * This interface serves as a bridge between the resource management system and the engine's
	 * core services. It provides access to the FileSystem for loading resource data and the
	 * Graphics::Renderer for GPU resource creation. The class also offers type-safe access to
	 * resource containers through template methods.
	 *
	 * The class is non-copyable and non-movable due to reference members that must remain
	 * stable throughout the lifetime of the service provider.
	 *
	 * @note This is an abstract base class. Concrete implementations must provide the
	 *	   getContainerInternal() and update() methods.
	 *
	 * @see Manager
	 * @see Container
	 * @see ContainerInterface
	 * @see FileSystem
	 * @see Graphics::Renderer
	 *
	 * @version 0.8.45
	 */
	class EMEN_API AbstractServiceProvider
	{
		public:

			/**
			 * @brief Deleted copy constructor (reference members).
			 */
			AbstractServiceProvider (const AbstractServiceProvider &) = delete;

			/**
			 * @brief Deleted copy assignment operator (reference members).
			 */
			AbstractServiceProvider & operator= (const AbstractServiceProvider &) = delete;

			/**
			 * @brief Returns the key of a resource type's container: FNV1a of its ClassId, computed at compile time.
			 * @note Replaces std::type_index (the cascade builds without RTTI, owner decision 2026-12-15). Two resource
			 * types with the same ClassId would share a key: the manager refuses the second one at registration.
			 * @tparam resource_t A resource type.
			 * @return size_t
			 */
			template< typename resource_t >
				requires std::is_base_of_v< ResourceTrait, resource_t >
			[[nodiscard]]
			static
			constexpr
			size_t
			containerKey () noexcept
			{
				return Base::Hash::FNV1a(resource_t::ClassId);
			}

			/**
			 * @brief Deleted move constructor (reference members).
			 */
			AbstractServiceProvider (AbstractServiceProvider &&) = delete;

			/**
			 * @brief Deleted move assignment operator (reference members).
			 */
			AbstractServiceProvider & operator= (AbstractServiceProvider &&) = delete;

			/**
			 * @brief Destructs the service provider.
			 */
			virtual ~AbstractServiceProvider() = default;

			/**
			 * @brief Returns access to the engine primary services.
			 *
			 * Provides access to the PrimaryServices instance which owns the
			 * ThreadPool, FileSystem, Settings, and other core services.
			 *
			 * @return Reference to the PrimaryServices instance.
			 *
			 * @see PrimaryServices
			 */
			[[nodiscard]]
			virtual
			PrimaryServices &
			primaryServices () const noexcept
			{
				return m_primaryServices;
			}

			/**
			 * @brief Returns access to the graphics renderer for GPU resource creation.
			 *
			 * Provides access to the Graphics::Renderer service used to create and manage
			 * GPU-side resources such as textures, buffers, and shaders. Despite the const
			 * method qualifier, the returned reference is non-const to allow resource
			 * modifications.
			 *
			 * @return Non-const reference to the Graphics::Renderer instance.
			 *
			 * @note The non-const reference allows GPU resource creation even from const
			 *	   methods of derived classes.
			 *
			 * @see Graphics::Renderer
			 */
			[[nodiscard]]
			Graphics::Renderer &
			graphicsRenderer () const noexcept
			{
				return m_graphicsRenderer;
			}

			/**
			 * @brief Returns access to the audio manager for audio resource creation.
			 * @return Audio::Manager &
			 */
			[[nodiscard]]
			Audio::Manager &
			audioManager () const noexcept
			{
				return m_audioManager;
			}

			/**
			 * @brief Returns a reference to the container for a specific resource type.
			 *
			 * Provides type-safe access to the resource container that manages instances
			 * of the specified resource type. The method uses RTTI to identify the correct
			 * container and performs a static cast to the typed container interface.
			 *
			 * @tparam resource_t The resource type to retrieve the container for. Must derive
			 *					from ResourceTrait (e.g., SoundResource, ImageResource, MeshResource).
			 *
			 * @return Pointer to the typed Container<resource_t>, or nullptr if the
			 *		 container for this type is not registered.
			 *
			 * @note The returned pointer may be nullptr if the resource type is not
			 *	   registered with the service provider.
			 *
			 * @see Container
			 * @see getContainerInternal()
			 */
			template< typename resource_t >
				requires std::is_base_of_v< ResourceTrait, resource_t >
			[[nodiscard]]
			Container< resource_t > *
			container () noexcept
			{
				ContainerInterface * nonTypedContainer = this->getContainerInternal(containerKey< resource_t >(), resource_t::ClassId);

				return static_cast< Container< resource_t > * >(nonTypedContainer);
			}

			/**
			 * @brief Returns a const reference to the container for a specific resource type.
			 *
			 * Provides const type-safe access to the resource container that manages instances
			 * of the specified resource type. This const overload ensures read-only access to
			 * the container and its resources.
			 *
			 * @tparam resource_t The resource type to retrieve the container for. Must derive
			 *					from ResourceTrait (e.g., SoundResource, ImageResource, MeshResource).
			 *
			 * @return Const pointer to the typed Container<resource_t>, or nullptr if the
			 *		 container for this type is not registered.
			 *
			 * @note The returned pointer may be nullptr if the resource type is not
			 *	   registered with the service provider.
			 *
			 * @see Container
			 * @see getContainerInternal()
			 */
			template< typename resource_t >
				requires std::is_base_of_v< ResourceTrait, resource_t >
			[[nodiscard]]
			const Container< resource_t > *
			container () const noexcept
			{
				const ContainerInterface * nonTypedContainer = this->getContainerInternal(containerKey< resource_t >(), resource_t::ClassId);

				return static_cast< const Container< resource_t > * >(nonTypedContainer);
			}

			/**
			 * @brief Updates resource store from another resource JSON definition.
			 *
			 * Pure virtual method that must be implemented by derived classes to handle
			 * loading and updating resources from a JSON definition. This method typically
			 * parses the JSON structure and creates or updates resource containers accordingly.
			 *
			 * @param root The root JSON value object containing resource definitions.
			 *
			 * @return true if the update was successful, false otherwise.
			 *
			 * @note This is a pure virtual method that must be implemented by concrete
			 *	   service provider classes.
			 */
			virtual bool update (const Json::Value & root) noexcept = 0;

			/**
			 * @brief Submits a background job of a resource (a released CPU copy reloaded on a pool worker), OWNED by the
			 * provider (Ave Robustus II): the provider stops and waits for it (stopResourceJobs()) before the services it
			 * may touch (the renderer, for a GPU readback) go away.
			 * @note A job stopped before it starts never runs (base TaskGroup): it must release in its destructor whatever
			 * its waiters expect from it.
			 * @param job The job, invoked with the provider's stop token.
			 * @return bool False when the provider stopped its background work or there is no thread pool: the job never
			 * runs (it is destroyed before this returns).
			 */
			[[nodiscard]]
			bool submitResourceJob (std::function< void (const std::stop_token &) > job) noexcept;

		protected:

			/**
			 * @brief Constructs a service provider with required service references.
			 *
			 * Protected constructor ensures this class can only be instantiated through
			 * derived classes. The constructor binds references to the engine's primary
			 * services and subsystem managers.
			 *
			 * @param primaryServices Reference to the engine primary services
			 *						 (ThreadPool, FileSystem, Settings, etc.).
			 * @param graphicsRenderer Non-const reference to the Graphics::Renderer
			 *						 service for creating GPU resources.
			 * @param audioManager Non-const reference to the Audio::Manager
			 *						 service for creating audio resources.
			 *
			 * @note The reference members make this class non-copyable and non-movable.
			 */
			AbstractServiceProvider (PrimaryServices & primaryServices, Graphics::Renderer & graphicsRenderer, Audio::Manager & audioManager) noexcept
				: m_primaryServices{primaryServices},
				m_graphicsRenderer{graphicsRenderer},
				m_audioManager{audioManager}
			{

			}

			/**
			 * @brief Stops the resources' background jobs (submitResourceJob()): waits for the running ones, and for the
			 * queued ones to be discarded. Final: no job is admitted after it. Idempotent.
			 * @pre Not on a thread-pool worker (base TaskGroup::waitForAll(): aborted).
			 */
			void stopResourceJobs () noexcept;

			/**
			 * @brief Returns the container for a specific resource type (internal implementation).
			 *
			 * Pure virtual method that must be implemented by derived classes to provide
			 * the internal mapping between resource type keys and container instances. This method
			 * is called by the public template container<T>() methods.
			 *
			 * @param key The resource type's key: containerKey< resource_t >() (FNV1a of its ClassId, no RTTI).
			 * @param classId The resource type's ClassId, for the error message.
			 *
			 * @return Pointer to the ContainerInterface for the specified type, or nullptr
			 *		 if no container is registered for this type.
			 *
			 * @note This is a pure virtual method that must be implemented by concrete
			 *	   service provider classes.
			 *
			 * @see container()
			 * @see ContainerInterface
			 */
			[[nodiscard]]
			virtual ContainerInterface * getContainerInternal (size_t key, std::string_view classId) noexcept = 0;

			/**
			 * @brief Returns the container for a specific resource type (internal implementation, const).
			 *
			 * Const pure virtual method that must be implemented by derived classes to provide
			 * read-only access to the internal mapping between resource type keys and container instances.
			 * This method is called by the public const template container<T>() methods.
			 *
			 * @param key The resource type's key: containerKey< resource_t >() (FNV1a of its ClassId, no RTTI).
			 * @param classId The resource type's ClassId, for the error message.
			 *
			 * @return Const pointer to the ContainerInterface for the specified type, or nullptr
			 *		 if no container is registered for this type.
			 *
			 * @note This is a pure virtual method that must be implemented by concrete
			 *	   service provider classes.
			 *
			 * @see container()
			 * @see ContainerInterface
			 */
			[[nodiscard]]
			virtual const ContainerInterface * getContainerInternal (size_t key, std::string_view classId) const noexcept = 0;

		private:

			PrimaryServices & m_primaryServices; ///< Reference to the engine primary services (ThreadPool, FileSystem, Settings, etc.).
			Graphics::Renderer & m_graphicsRenderer; ///< Reference to the Graphics::Renderer service for GPU resource creation.
			Audio::Manager & m_audioManager; ///< Reference to the Audio::Manager service for audio resource creation.
			/* NOTE: LAST, destroyed first (stops and waits for the jobs); the concrete provider stops it explicitly before
			 * its own members go (Manager::stopBackgroundWork()). */
			Base::TaskGroup m_resourceJobs; ///< The resources' background jobs (local-data reloads).
	};

	/**
	 * @class ResourceTrait
	 * @brief Base trait for all loadable resources in the Emeraude Engine with dependency management.
	 *
	 * This abstract class provides the foundation for all engine resources (textures, meshes, audio, etc.)
	 * with automatic dependency tracking, asynchronous loading support, and state management.
	 *
	 * ## Resource Loading State Machine
	 * Resources transition through the following states:
	 * - `Unloaded` → Initial state when resource is created
	 * - `Enqueuing` → Resource is gathering dependencies (automatic loading mode)
	 * - `ManualEnqueuing` → Resource is gathering dependencies (manual loading mode)
	 * - `Loading` → All dependencies identified, waiting for them to complete
	 * - `Loaded` → Resource and all dependencies successfully loaded
	 * - `Failed` → Loading failed at any stage (terminal state)
	 *
	 * ## Loading Modes
	 * 1. **Automatic Loading**: Call beginLoading() internally, then setLoadSuccess()
	 * 2. **Manual Loading**: Call enableManualLoading(), add dependencies, then setManualLoadSuccess()
	 * 3. **Direct Loading**: Set hint via setDirectLoadingHint() for synchronous loading
	 *
	 * ## Dependency System
	 * Resources can depend on other resources, forming a directed acyclic graph (DAG):
	 * - Parent resources wait for all child dependencies to load
	 * - Dependencies automatically notify parents when loaded
	 * - Thread-safe dependency tracking via m_dependenciesAccess mutex
	 * - Circular dependencies are not detected and will cause deadlock
	 *
	 * ## Thread Safety
	 * - Dependency vectors (m_parentsToNotify, m_dependenciesToWaitFor) are protected by m_dependenciesAccess
	 * - Multiple threads can safely add dependencies and check loading status
	 * - Status transitions are atomic within mutex-protected sections
	 * - Observers are notified on LoadFinished/LoadFailed events
	 *
	 * ## Observable Notifications
	 * The resource emits notifications via ObservableTrait:
	 * - `LoadFinished` - Resource and all dependencies successfully loaded
	 * - `LoadFailed` - Loading failed (check logs for details)
	 *
	 * @note [OBS][SHARED-OBSERVABLE] - This class uses the observer pattern and requires shared_ptr.
	 * @extends std::enable_shared_from_this A resource must be managed by shared_ptr for dependency tracking.
	 * @extends EmEn::Base::NameableTrait A resource is always named for identification and logging.
	 * @extends EmEn::Base::FlagTrait<uint32_t> Construction flags control loading behavior.
	 * @extends EmEn::Base::ObservableTrait Observable pattern for loading state tracking.
	 * @see AbstractServiceProvider, Container, Manager.
	 * @version 0.8.45
	 */
	class EMEN_LEAN_API ResourceTrait : public std::enable_shared_from_this< ResourceTrait >, public Base::NameableTrait, public Base::FlagTrait< uint32_t >, public Base::ObservableTrait
	{
		public:

			/**
			 * @enum NotificationCode
			 * @brief Observable notification codes emitted during resource loading lifecycle.
			 *
			 * These codes are sent via the ObservableTrait::notify() mechanism to observers
			 * that have subscribed to this resource's loading events.
			 *
			 * @see ObservableTrait::notify(), ObservableTrait::subscribe()
			 */
			enum NotificationCode : std::uint8_t
			{
				LoadFinished, ///< Resource and all dependencies successfully loaded and ready for use
				LoadFailed,   ///< Loading failed at any stage (check logs for detailed error messages)
				/* Enumeration boundary. */
				MaxEnum	   ///< Internal boundary marker, not a valid notification code
			};

			/**
			 * @brief Global flag to enable verbose resource loading information in the terminal.
			 *
			 * When enabled, detailed loading progress messages are printed for all resources,
			 * including dependency tracking, status transitions, and completion notifications.
			 *
			 * @note This affects all ResourceTrait instances globally
			 * @warning Enabling this can significantly increase console output volume
			 */
			inline static bool s_showInformation{false};

			/**
			 * @brief Global flag to suppress resource conversion warning messages.
			 *
			 * When true (default), conversion warnings (e.g., format conversions, data loss warnings)
			 * are suppressed. Set to "false" to see all conversion-related warnings.
			 *
			 * @note This affects all ResourceTrait instances globally
			 */
			inline static bool s_quietConversion{true};

			/**
			 * @brief Copy constructor (deleted).
			 *
			 * Resources cannot be copied due to complex dependency relationships and shared_ptr requirements.
			 *
			 * @param copy A reference to the copied instance
			 */
			ResourceTrait (const ResourceTrait & copy) noexcept = delete;

			/**
			 * @brief Move constructor (deleted).
			 *
			 * Resources cannot be moved due to complex dependency relationships and shared_ptr requirements.
			 *
			 * @param copy A reference to the moved instance
			 */
			ResourceTrait (ResourceTrait && copy) noexcept = delete;

			/**
			 * @brief Copy assignment operator (deleted).
			 *
			 * Resources cannot be copy-assigned due to complex dependency relationships and shared_ptr requirements.
			 *
			 * @param copy A reference to the copied instance
			 * @return ResourceTrait& (never returns, deleted)
			 */
			ResourceTrait & operator= (const ResourceTrait & copy) noexcept = delete;

			/**
			 * @brief Move assignment operator (deleted).
			 *
			 * Resources cannot be move-assigned due to complex dependency relationships and shared_ptr requirements.
			 *
			 * @param copy A reference to the moved instance
			 * @return ResourceTrait& (never returns, deleted)
			 */
			ResourceTrait & operator= (ResourceTrait && copy) noexcept = delete;

			/**
			 * @brief Destructs the resource and validates its final state.
			 *
			 * The destructor checks the resource status and logs warnings/errors for abnormal states:
			 * - Warns if destroyed while in Enqueuing or ManualEnqueuing state
			 * - Errors if destroyed while Loading
			 * - Errors if Loaded but still has parent or dependency pointers (memory leak indicator)
			 *
			 * @post Parent and dependency lists should be empty for properly loaded resources
			 * @see isLoaded(), status()
			 */
			~ResourceTrait () override;

			/**
			 * @brief Returns the service provider captured during load().
			 * @note Returns nullptr if load() has not been called yet.
			 * @return AbstractServiceProvider &
			 */
			[[nodiscard]]
			AbstractServiceProvider &
			serviceProvider () const noexcept
			{
				return m_serviceProvider;
			}

			/**
			 * @brief Returns whether the resource is the top of a loadable object chain.
			 *
			 * A top resource has no parent resources waiting for it. Top resources are typically
			 * the root of a dependency graph and trigger the final LoadFinished notification.
			 *
			 * @return true if this resource has no parents waiting for its loading, false otherwise
			 * @note Thread-safe to call at any time
			 * @see m_parentsToNotify
			 */
			[[nodiscard]]
			bool
			isTopResource () const noexcept
			{
				/* NOTE: Documented thread-safe, it read the list unlocked while addDependency() could grow it (D12, 2026-10-16). */
				const Base::MutexLock lock{m_dependenciesAccess};

				return m_parentsToNotify.empty();
			}

			/**
			 * @brief Returns the number of dependencies still waiting to be loaded.
			 *
			 * This count represents pending dependencies that haven't completed loading yet.
			 * Once all dependencies are loaded, this returns 0 and the resource can complete loading.
			 *
			 * @return The number of unloaded dependencies this resource is waiting for
			 * @note Thread-safe to call at any time
			 * @see m_dependenciesToWaitFor, addDependency()
			 */
			[[nodiscard]]
			size_t
			dependencyCount () const noexcept
			{
				const Base::MutexLock lock{m_dependenciesAccess};

				return m_dependenciesToWaitFor.size();
			}

			/**
			 * @brief Returns whether this resource is in the initial Unloaded state.
			 *
			 * A resource is Unloaded when freshly created and no loading process has been initiated.
			 * This differs from "not yet loaded" which includes Enqueuing and Loading states.
			 *
			 * @return true if status is Status::Unloaded, false otherwise
			 * @note Useful when using Container::getOrCreate() to detect newly created resources
			 * @warning To check if resource is not ready, use !isLoaded() instead
			 * @see isLoaded(), isLoading(), status()
			 */
			[[nodiscard]]
			bool
			isUnloaded () const noexcept
			{
				return m_status == Status::Unloaded;
			}

			/**
			 * @brief Returns whether this resource is currently in the Loading state.
			 *
			 * Loading state means all dependencies have been identified and the resource is
			 * waiting for them to complete before finalizing.
			 *
			 * @return true if status is Status::Loading, false otherwise
			 * @note Thread-safe to call at any time
			 * @see isLoaded(), isUnloaded(), status()
			 */
			[[nodiscard]]
			bool
			isLoading () const noexcept
			{
				return m_status == Status::Loading;
			}

			/**
			 * @brief Returns whether this resource is fully loaded and ready for use.
			 *
			 * A loaded resource has completed all loading stages, all dependencies are satisfied,
			 * and the resource is ready to be used by the application.
			 *
			 * @return true if status is Status::Loaded, false otherwise
			 * @note Thread-safe to call at any time
			 * @see isLoading(), isUnloaded(), status(), onDependenciesLoaded()
			 */
			[[nodiscard]]
			bool
			isLoaded () const noexcept
			{
				return m_status == Status::Loaded;
			}

			/**
			 * @brief Enables manual loading mode for this resource.
			 *
			 * Manual loading allows external code to control when dependencies are added and when
			 * loading completes. Call this before adding dependencies, then call setManualLoadSuccess()
			 * when ready to finalize.
			 *
			 * @return true if successfully transitioned to ManualEnqueuing state, false if already loading/loaded
			 * @pre Resource status must be Unloaded
			 * @post Resource status becomes ManualEnqueuing if successful
			 * @note Fails if resource is already in Loading, Loaded, or Failed state
			 * @see setManualLoadSuccess(), beginLoading(), Status
			 */
			[[nodiscard]]
			bool
			enableManualLoading () noexcept
			{
				return this->initializeEnqueuing(true);
			}

			/**
			 * @class LoadStopScope
			 * @brief Hands a load task's stop token to the resource it loads, for the duration of that load (RAII: the
			 * constructor sets it, the destructor clears it).
			 * @note Owner decision 2026-11-01 (the explicit stop token, its narrow form): the container's load task holds
			 * one around load() and around a manual creation function; from there the token is an explicit parameter of
			 * the completion chain — checkDependencies(), a parent's dependencyLoaded(), onDependenciesLoaded() — so the
			 * work a completion starts on that thread (a texture's compression, frame by frame) can stop. A load outside a
			 * container task (synchronous, manual on the caller's thread) has none: its completion gets a token that never
			 * stops.
			 * @note Not copyable, not movable: one scope, one load, on the load's own thread.
			 * @note EMEN_LEAN_API on the NESTED class itself: MSVC does not export a nested class with its enclosing one,
			 * and the Container template constructs it in the consumer (docs/windows-export-api.md § 3).
			 */
			class EMEN_LEAN_API LoadStopScope final
			{
				public:

					/**
					 * @brief Hands the token to the resource.
					 * @param resource A reference to the resource the task loads.
					 * @param stopToken The task's stop token.
					 */
					LoadStopScope (ResourceTrait & resource, const std::stop_token & stopToken) noexcept;

					/** @brief Takes the token back: a completion after the load (another thread) gets none. */
					~LoadStopScope ();

					LoadStopScope (const LoadStopScope & copy) = delete;
					LoadStopScope (LoadStopScope && other) = delete;
					LoadStopScope & operator= (const LoadStopScope & copy) = delete;
					LoadStopScope & operator= (LoadStopScope && other) = delete;

				private:

					ResourceTrait * m_resource;
			};

			/**
			 * @class LoadingThreadScope
			 * @brief Says that the calling thread loads or creates a resource, for the duration of that load (RAII).
			 * @note The container opens one around every load() and every creation function. What the thread asks for meanwhile,
			 * the resource asks for it, not a scene: markAsRequested() ignores it. Scopes nest (a default resource made inside a
			 * load).
			 * @note Not copyable, not movable: one scope, one load, on the load's own thread.
			 * @note EMEN_LEAN_API: same reason as LoadStopScope.
			 */
			class EMEN_LEAN_API LoadingThreadScope final
			{
				public:

					/** @brief Opens the scope on the calling thread. */
					LoadingThreadScope () noexcept;

					/** @brief Closes the scope. */
					~LoadingThreadScope ();

					LoadingThreadScope (const LoadingThreadScope & copy) = delete;
					LoadingThreadScope (LoadingThreadScope && other) = delete;
					LoadingThreadScope & operator= (const LoadingThreadScope & copy) = delete;
					LoadingThreadScope & operator= (LoadingThreadScope && other) = delete;

					/**
					 * @brief Returns whether the calling thread is inside a scope.
					 * @return bool
					 */
					[[nodiscard]]
					static bool isOpen () noexcept;
			};

			/**
			 * @brief Puts a resource that will never get its data into the terminal Failed state.
			 * The automatic protocol in one step: the resource enters the loading stage and fails it
			 * at once, so observers receive LoadFailed and dependants see a Failed dependency, exactly
			 * as when a local file fails to parse. Meant for the stages that precede load() — a
			 * download that could not complete, a source that cannot be resolved.
			 * @return true if the resource is now Failed, false if it was already Loading, Loaded or Failed.
			 * @pre Resource status must be Unloaded
			 * @post Resource status becomes Failed
			 * @see beginLoading(), setLoadSuccess()
			 */
			bool
			failLoading () noexcept
			{
				if ( !this->beginLoading() )
				{
					return false;
				}

				/* NOTE: setLoadSuccess() echoes its argument, so its 'false' here is the
				 * expected outcome, not a failure to apply it. */
				static_cast< void >(this->setLoadSuccess(false));

				return true;
			}

			/**
			 * @brief Fails a load the application's stop cancelled before it ran: the resource ends Failed, its parents and
			 * observers are told (LoadFailed) and its links released, as failLoading() — WITHOUT an error line: the caller
			 * reports the cancelled loads in one summary (owner decision 2026-10-15: a quit during a load is not hundreds of
			 * load errors).
			 * @return bool False when the resource was not waiting for its load.
			 */
			bool abandonLoading () noexcept;

			/**
			 * @brief Returns whether the load was abandoned because the application stopped (abandonLoading(), a load or
			 * a completion the stop cut short, or a dependency abandoned that way): the dependency messages of its
			 * parents and the container's failure line stay silent.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			loadAbandoned () const noexcept
			{
				return m_loadAbandoned.load(std::memory_order_acquire);
			}

			/**
			 * @brief Completes manual loading by setting the final status.
			 *
			 * This method transitions the resource from ManualEnqueuing to either Loaded or Failed.
			 * It triggers dependency checking and notification propagation to parent resources.
			 *
			 * @param status true to mark loading as successful, false to mark as failed
			 * @return true if status was successfully set, false if not in ManualEnqueuing state
			 * @pre Resource must be in ManualEnqueuing state (call enableManualLoading() first)
			 * @post Resource transitions to Loading, then eventually Loaded or Failed
			 * @note Only works in manual loading mode; fails in automatic loading mode
			 * @see enableManualLoading(), setLoadSuccess()
			 */
			bool setManualLoadSuccess (bool status) noexcept;

			/**
			 * @brief Returns the current loading status of the resource.
			 *
			 * @return The current Status enum value (Unloaded, Enqueuing, ManualEnqueuing, Loading, Loaded, or Failed)
			 * @note Thread-safe to call at any time
			 * @see Status, isLoaded(), isLoading(), isUnloaded()
			 */
			[[nodiscard]]
			Status
			status () const noexcept
			{
				return m_status;
			}

			/**
			 * @brief Blocks the calling thread until the resource is SETTLED — Loaded or Failed — or the timeout expires.
			 * @note For a thread that needs a resource's content at once while another request may still be loading it
			 * (a synchronous Container::getResource() hands out a resource that already exists as it is, loading or
			 * not): once this answers true, everything the load wrote is ordered before the caller's reads.
			 * @pre The calling thread is NOT a worker of a thread pool: the load it waits for needs a worker, and on a
			 * saturated pool the wait would never end. Refused there (false, an error traced), checked always.
			 * @param timeout The longest wait.
			 * @return bool True when the resource is Loaded. False when it failed, when the timeout expired first (a
			 * resource nobody asked to load never settles) or when the call was refused.
			 */
			[[nodiscard]]
			bool waitUntilLoaded (std::chrono::milliseconds timeout) const noexcept;

			/**
			 * @brief Sets a hint that this resource should be loaded synchronously.
			 *
			 * Direct loading mode indicates the resource should be loaded synchronously rather than
			 * asynchronously. This is a hint to the resource manager and doesn't change loading behavior directly.
			 *
			 * @note This sets the DirectLoading flag in FlagTrait
			 * @see isDirectLoading()
			 */
			void
			setDirectLoadingHint () noexcept
			{
				this->enableFlag(DirectLoading);
			}

			/**
			 * @brief Returns the human-readable class label for this resource type.
			 *
			 * This pure virtual method must be implemented by derived classes to return
			 * a string identifying the resource type (e.g., "Texture2D", "MeshResource", "SoundResource").
			 * Used extensively in logging and debugging output.
			 *
			 * @return A C-string constant identifying the resource class type
			 * @note Must be implemented by all concrete resource classes
			 */
			[[nodiscard]]
			virtual const char * classLabel () const noexcept = 0;

			/**
			 * @brief Returns this resource as its exact type, or nullptr when it is another.
			 * @note No RTTI: the resource's classUID() (FNV1a of its ClassId) is compared. The type must be a final class
			 * (owner decision 2026-12-15): asking for an abstract class does not compile.
			 * @tparam resource_t A final resource class.
			 * @return resource_t *
			 */
			template< typename resource_t >
			[[nodiscard]]
			resource_t *
			as () noexcept requires (std::is_final_v< resource_t > && std::is_base_of_v< ResourceTrait, resource_t >)
			{
				return this->classUID() == resource_t::getClassUID() ? static_cast< resource_t * >(this) : nullptr;
			}

			/**
			 * @brief Returns this resource as its exact type, or nullptr when it is another (const version).
			 * @tparam resource_t A final resource class.
			 * @return const resource_t *
			 */
			template< typename resource_t >
			[[nodiscard]]
			const resource_t *
			as () const noexcept requires (std::is_final_v< resource_t > && std::is_base_of_v< ResourceTrait, resource_t >)
			{
				return this->classUID() == resource_t::getClassUID() ? static_cast< const resource_t * >(this) : nullptr;
			}

			/**
			 * @brief Loads a fully functional default resource with no external data.
			 *
			 * This method creates a default/fallback version of the resource (e.g., a white texture,
			 * default mesh, or silence audio clip). Used when no file or data is provided.
			 *
			 * @return true if default resource was successfully created, false on failure
			 * @pre Resource should be in Unloaded state
			 * @post Resource will be in Loaded or Failed state
			 * @note Pure virtual - must be implemented by derived classes
			 * @see load(const std::filesystem::path&)
			 */
			virtual bool load () noexcept = 0;

			/**
			 * @brief Loads a resource from a disk file.
			 *
			 * The default implementation attempts to parse the file as JSON and delegates to
			 * load(AbstractServiceProvider&, const Json::Value&). Derived classes can override
			 * this for binary formats or custom file handling.
			 *
			 * @param filepath Path to the resource file on disk
			 * @return true if resource was successfully loaded from file, false on failure
			 * @pre Resource should be in Unloaded state
			 * @pre File must exist and be readable
			 * @post Resource will be in Loaded or Failed state
			 * @note Default implementation parses JSON; override for binary formats
			 * @see load(const Json::Value&)
			 */
			virtual bool load (const std::filesystem::path & filepath) noexcept;

			/**
			 * @brief Loads a resource from a JsonCPP object.
			 *
			 * This is the primary loading method for JSON-based resource definitions. The JSON object
			 * typically contains resource parameters and references to dependencies.
			 *
			 * @param data A reference to a parsed JsonCPP object containing resource data
			 * @return true if resource was successfully loaded from JSON data, false on failure
			 * @pre Resource should be in Unloaded state
			 * @pre JSON data must be valid and contain required fields
			 * @post Resource will be in Loaded or Failed state
			 * @note Pure virtual - must be implemented by derived classes
			 * @see load(const std::filesystem::path&)
			 */
			virtual bool load (const Json::Value & data) noexcept = 0;

			/**
			 * @brief Returns the amount of memory occupied by this resource in bytes.
			 *
			 * Calculates the total RAM footprint of the resource, including the object itself and
			 * any dynamically allocated data (vertex buffers, pixel data, audio samples, etc.).
			 * The default implementation returns sizeof(*this), which only includes the object size.
			 *
			 * @return The total memory footprint in bytes
			 * @note Override in derived classes to account for dynamically allocated data
			 * @note Default implementation only returns the size of the resource object itself
			 */
			[[nodiscard]]
			virtual
			size_t
			memoryOccupied () const noexcept
			{
				return sizeof(*this);
			}

			/**
			 * @brief A reader's hold on a resource's CPU copy (its "local data": a shape, pixels): while one lease is
			 * held, the copy is never released.
			 * @note Take it BEFORE reading the copy, keep it for as long as the reading lasts (an asynchronous job
			 * captures it), test it: an invalid lease means the copy is not resident.
			 * @see ResourceTrait::acquireLocalData() (reloads a released copy), requestLocalData() (never waits),
			 * leaseLocalData() (never reloads), docs/subsystems/resources/03-resources-specific-rules.md § CPU Copies.
			 */
			class LocalDataLease final
			{
				public:

					/**
					 * @brief Constructs an invalid lease (the copy was not resident).
					 */
					LocalDataLease () noexcept = default;

					/**
					 * @brief Constructs a lease on a resource whose lease counter was already raised.
					 * @param resource The leased resource, kept alive by the lease.
					 */
					explicit
					LocalDataLease (std::shared_ptr< const ResourceTrait > resource) noexcept
						: m_resource{std::move(resource)}
					{

					}

					/**
					 * @brief Copy constructor: a second hold on the same copy.
					 * @param copy A reference to the copied instance.
					 */
					LocalDataLease (const LocalDataLease & copy) noexcept
						: m_resource{copy.m_resource}
					{
						if ( m_resource != nullptr )
						{
							m_resource->raiseLocalDataLeases();
						}
					}

					/**
					 * @brief Move constructor.
					 * @param copy A reference to the moved instance.
					 */
					LocalDataLease (LocalDataLease && copy) noexcept = default;

					/**
					 * @brief Copy assignment.
					 * @param copy A reference to the copied instance.
					 * @return LocalDataLease &
					 */
					LocalDataLease &
					operator= (const LocalDataLease & copy) noexcept
					{
						if ( this != &copy )
						{
							LocalDataLease other{copy};

							std::swap(m_resource, other.m_resource);
						}

						return *this;
					}

					/**
					 * @brief Move assignment.
					 * @param copy A reference to the moved instance.
					 * @return LocalDataLease &
					 */
					LocalDataLease &
					operator= (LocalDataLease && copy) noexcept
					{
						if ( this != &copy )
						{
							LocalDataLease other{std::move(copy)};

							std::swap(m_resource, other.m_resource);
						}

						return *this;
					}

					/**
					 * @brief Destructs the lease, lowering the resource's lease counter.
					 */
					~LocalDataLease ()
					{
						if ( m_resource != nullptr )
						{
							m_resource->lowerLocalDataLeases();
						}
					}

					/**
					 * @brief Returns whether the lease holds the copy (it was resident).
					 * @return bool
					 */
					[[nodiscard]]
					bool
					isValid () const noexcept
					{
						return m_resource != nullptr;
					}

				private:

					std::shared_ptr< const ResourceTrait > m_resource;
			};

			/**
			 * @brief Takes a lease on the CPU copy: the copy stays resident until the lease is destroyed.
			 * @note Thread-safe. A resource whose type never releases its copy always answers a valid lease.
			 * @return LocalDataLease Invalid when the copy was already released.
			 */
			[[nodiscard]]
			LocalDataLease leaseLocalData () const noexcept;

			/**
			 * @brief Takes a lease on the CPU copy, RELOADING it first when it was released: from the resource's store
			 * source, else from the GPU copy. The reload runs in the caller's context and blocks it — for a load-time
			 * reader (a loader or pool thread, or a synchronous load), never per frame.
			 * @note Thread-safe: a second caller waits for the first one's reload. Refused on a thread that called
			 * forbidBlockingLocalDataReload() (the render thread).
			 * @return LocalDataLease Invalid when the copy could not come back.
			 */
			[[nodiscard]]
			LocalDataLease acquireLocalData () noexcept;

			/**
			 * @brief Takes a lease on the CPU copy when it is resident; otherwise answers "not resident" (an invalid
			 * lease) and schedules its reload on the thread pool — for a reader that must never wait (a per-frame one):
			 * it asks again later.
			 * @note Thread-safe.
			 * @return LocalDataLease Invalid while the copy is not resident.
			 */
			[[nodiscard]]
			LocalDataLease requestLocalData () noexcept;

			/**
			 * @brief Notes that this resource was asked for by its name. Ignored on a thread which loads a resource
			 * (LoadingThreadScope): a dependency is held by its parent, and goes with it.
			 * @note A new resource is noted the same way.
			 * @note Thread-safe.
			 * @see isSurvivor()
			 */
			void
			markAsRequested () noexcept
			{
				if ( !LoadingThreadScope::isOpen() )
				{
					m_isRequested.store(true);
				}
			}

			/**
			 * @brief Forgets that this resource was asked for: a purge had to leave it, still loading or in use.
			 * @note Thread-safe.
			 * @see Manager::unloadUnusedResources()
			 */
			void
			markAsSurvivor () noexcept
			{
				m_isRequested.store(false);
			}

			/**
			 * @brief Returns whether nobody asked for this resource since the last purge, but the loading of another one.
			 * @note Says nothing of who holds it: a survivor still in use stays.
			 * @note Thread-safe.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSurvivor () const noexcept
			{
				return !m_isRequested.load();
			}

			/**
			 * @brief Records where the resource was loaded from (the store entry): a released CPU copy is reloaded
			 * from it. Set by the resource container before a store load.
			 * @param source A reference to the store entry.
			 */
			void setLocalDataSource (const BaseInformation & source) noexcept;

			/**
			 * @brief Forbids the CALLING thread to reload a released copy by blocking (acquireLocalData() refuses):
			 * the render thread calls it once at its start.
			 */
			static void forbidBlockingLocalDataReload () noexcept;

			/**
			 * @brief Declares that the CPU copy must stay resident for the resource's whole life ("CPU too"): code that
			 * reads it at any time (a cursor image, a queried shape) says so. One way.
			 * @note Thread-safe.
			 */
			void retainLocalData () noexcept;

			/**
			 * @brief Returns whether the CPU copy is declared retained (retainLocalData()).
			 * @return bool
			 */
			[[nodiscard]]
			bool localDataRetained () const noexcept;

			/**
			 * @brief Returns whether the CPU copy is still resident (not released).
			 * @return bool
			 */
			[[nodiscard]]
			bool isLocalDataResident () const noexcept;

			/**
			 * @brief Declares the CPU copy releasable: its upload consumed it (a geometry's own upload, a texture's
			 * upload from an image). The release happens later, after the grace delay and with no lease held.
			 * @note Thread-safe; the first call starts the grace delay, the next ones do nothing. Ignored by a type
			 * that never releases its copy.
			 */
			void markLocalDataReleasable () const noexcept;

			/**
			 * @brief Releases the CPU copy when it may: the type releases it, it is loaded, releasable for at least the
			 * grace delay, not retained, not already released, and no lease is held. Its metadata is extracted first
			 * (onReleaseLocalData()).
			 * @note Thread-safe. Called by the resource manager's release pass.
			 * @param now The current time.
			 * @param graceDelay The minimal time since the copy became releasable.
			 * @return bool True when the copy was released by this call.
			 */
			bool releaseLocalDataIfIdle (std::chrono::steady_clock::time_point now, std::chrono::steady_clock::duration graceDelay) noexcept;

		protected:

			/**
			 * @brief Returns whether this type releases its CPU copy once uploaded ("GPU only" by type). Default false.
			 * @pre The resource is Loaded when another thread than its loader asks (releaseLocalDataIfIdle() tests the
			 * atomic status first): an override may then read, without a lock, what the loader wrote before it published
			 * that status.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			releasesLocalData () const noexcept
			{
				return false;
			}

			/**
			 * @brief Returns whether the resource was loaded from a store entry (setLocalDataSource()): its released copy
			 * can be re-read from it.
			 * @note Thread-safe.
			 * @return bool
			 */
			[[nodiscard]]
			bool hasLocalDataSource () const noexcept;

			/**
			 * @brief Extracts what the readers keep needing (the metadata), then frees the CPU copy.
			 * @note Called under the local-data lock, with no lease held: no reader can be inside the copy.
			 */
			virtual
			void
			onReleaseLocalData () noexcept
			{

			}

			/**
			 * @brief Reads the CPU copy back from the store source, with the type's own reading code (no status
			 * change). Default false (the type cannot).
			 * @note Called with no lease held and no other reload running.
			 * @param source A reference to the store entry the resource was loaded from.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			reloadLocalDataFromSource ([[maybe_unused]] const BaseInformation & source) noexcept
			{
				return false;
			}

			/**
			 * @brief Reads the CPU copy back from a source the resource keeps itself (an image's encoded source, set by a
			 * scene loader), tried after the store entry. Default false (the type has none).
			 * @note Called with no lease held and no other reload running.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			reloadLocalDataFromOwnSource () noexcept
			{
				return false;
			}

			/**
			 * @brief Rebuilds the CPU copy from the GPU copy (a readback), for a resource without a store source.
			 * Default false (the type cannot).
			 * @note Called with no lease held and no other reload running.
			 * @return bool
			 */
			[[nodiscard]]
			virtual
			bool
			reloadLocalDataFromGPU () noexcept
			{
				return false;
			}

			/**
			 * @brief Constructs an abstract resource with a name and initial flags.
			 *
			 * Protected constructor ensures resources can only be instantiated through derived classes.
			 * Initializes the resource in Unloaded state with no dependencies.
			 *
			 * @param serviceProvider A reference to the service provider.
			 * @param resourceName Unique identifier for the resource (moved into NameableTrait)
			 * @param initialResourceFlags Initial FlagTrait flags controlling loading behavior
			 * @post Resource is in Unloaded state with empty dependency lists
			 * @note Resource names should be unique within their container
			 * @see NameableTrait, FlagTrait
			 */
			ResourceTrait (AbstractServiceProvider & serviceProvider, std::string resourceName, uint32_t initialResourceFlags) noexcept
				: NameableTrait{std::move(resourceName)},
				FlagTrait{initialResourceFlags},
				m_serviceProvider{serviceProvider}
			{

			}

			/**
			 * @brief Returns whether the resource is marked for direct (synchronous) loading.
			 *
			 * Direct loading is a hint to the resource manager that this resource should be loaded
			 * synchronously rather than asynchronously. This flag is checked by the manager during loading.
			 *
			 * @return true if DirectLoading flag is enabled, false otherwise
			 * @note This is a hint flag and doesn't directly affect ResourceTrait behavior
			 * @see setDirectLoadingHint()
			 */
			[[nodiscard]]
			bool
			isDirectLoading () const noexcept
			{
				return this->isFlagEnabled(DirectLoading);
			}

			/**
			 * @brief Initiates the automatic loading process for this resource.
			 *
			 * This method transitions the resource from Unloaded to Enqueuing state, allowing
			 * dependencies to be added. Call this at the start of load() implementations before
			 * adding dependencies with addDependency().
			 *
			 * @return true if loading was successfully initiated, false if already loading/loaded
			 * @pre Resource must be in Unloaded state
			 * @post Resource transitions to Enqueuing state if successful
			 * @warning If this returns false, abort the loading process immediately
			 * @note For manual loading, use enableManualLoading() instead
			 * @see setLoadSuccess(), addDependency(), enableManualLoading()
			 */
			[[nodiscard]]
			bool
			beginLoading () noexcept
			{
				/* NOTE: The manual enqueuing is disabled. */
				return this->initializeEnqueuing(false);
			}

			/**
			 * @brief Adds a dependency that must be loaded before this resource completes.
			 *
			 * Creates a parent-child relationship where this resource (parent) waits for the
			 * dependency (child) to complete loading. Dependencies are tracked in both directions
			 * for bidirectional notification. Thread-safe and can be called from multiple threads.
			 *
			 * @param dependency Shared pointer to the dependent resource (must not be null)
			 * @return true if dependency was added or already satisfied, false on error
			 * @pre Resource must be in Enqueuing or ManualEnqueuing state: in any other state the dependency is refused with
			 * an error and false (a loading or loaded resource would never wait for it)
			 * @pre dependency pointer must not be null
			 * @post Dependency added to m_dependenciesToWaitFor if not already loaded
			 * @post This resource added to dependency's m_parentsToNotify list
			 * @note Already-loaded dependencies are skipped (returns true immediately)
			 * @note Duplicate dependencies are detected and skipped
			 * @note Thread-safe: uses m_dependenciesAccess mutex
			 * @note A dependency that would close a cycle is refused and FAILS this resource (checked under the graph lock)
			 * @see beginLoading(), setLoadSuccess(), m_dependenciesToWaitFor
			 */
			[[nodiscard]]
			bool addDependency (const std::shared_ptr< ResourceTrait > & dependency) noexcept;

			/**
			 * @brief Completes the loading process by setting the final status.
			 *
			 * Call this at the end of load() implementations after all dependencies have been added.
			 * Transitions the resource from Enqueuing to Loading state, then checks dependencies.
			 * When all dependencies complete, triggers onDependenciesLoaded() and notifies observers.
			 *
			 * @param status true to indicate loading succeeded, false to indicate failure
			 * @return The same value as the status parameter
			 * @pre Resource must be in Enqueuing or ManualEnqueuing state
			 * @post On success: Resource transitions to Loading, then eventually Loaded
			 * @post On failure: Resource transitions to Failed and emits LoadFailed notification
			 * @note Thread-safe: uses m_dependenciesAccess mutex
			 * @see beginLoading(), addDependency(), checkDependencies(), onDependenciesLoaded()
			 */
			[[nodiscard]]
			bool setLoadSuccess (bool status) noexcept;

			/**
			 * @brief Called by setLoadSuccess(true) just before the dependencies are checked: the LAST moment a resource
			 * may still add a dependency. A material resolves there the sources its setters declared (graphics § 40, L5:
			 * the GPU-ready textures and the repack need every map of the material at once).
			 * @return bool False to fail the load (the resource then goes Failed, as on setLoadSuccess(false)).
			 * @note Default implementation returns true (nothing to finish). Same thread as setLoadSuccess().
			 */
			[[nodiscard]]
			virtual
			bool
			onLoadFinishing () noexcept
			{
				return true;
			}

			/**
			 * @brief Callback invoked when all dependencies have completed loading.
			 *
			 * This virtual method is called automatically by checkDependencies() when all
			 * dependencies transition to the Loaded state. Override this to perform finalization
			 * tasks that require all dependencies to be available (e.g., combining textures,
			 * building GPU resources, validating complete resource graphs).
			 *
			 * @param stopToken The stop token of the load task this completion runs on (LoadStopScope): a long
			 * finalization checks it with a bounded latency and returns false once it is requested (the load then ends
			 * ABANDONED, silently, as abandonLoading()). A token that never stops outside a container task.
			 * @return true if finalization succeeded, false to mark resource as Failed
			 * @post Resource will transition to Loaded if this returns true, Failed otherwise
			 * @note Default implementation returns true (no finalization needed)
			 * @note Called OUTSIDE the resource's lock, on the thread of the dependency that completed last (or of the
			 * resource's own setLoadSuccess()).
			 * @note All dependencies are guaranteed to be in Loaded state when this is called
			 * @see checkDependencies(), setLoadSuccess()
			 */
			[[nodiscard]]
			virtual
			bool
			onDependenciesLoaded ([[maybe_unused]] const std::stop_token & stopToken) noexcept
			{
				return true;
			}

			/**
			 * @brief Called when one of this resource's dependencies FAILED to load: answers whether this resource goes on
			 * without it.
			 * @note Owner ruling 2026-10-01: a failure is always propagated and every dependency link released. The child
			 * and its parents held each other through strong pointers, so the whole chain (image, texture, material,
			 * mesh…) leaked with its GPU objects, and the parents waited in Loading forever (a glTF with one unreadable
			 * image rendered nothing). By default this resource fails in turn, up the chain. An override answering true
			 * must have replaced what the dependency provided (a texture takes its type's default data); the dependency is
			 * already removed from the waited list when this is called.
			 * @param dependency A reference to the dependency that failed.
			 * @return bool True to keep loading without it.
			 */
			[[nodiscard]]
			virtual
			bool
			onDependencyFailed ([[maybe_unused]] const ResourceTrait & dependency) noexcept
			{
				return false;
			}

			/**
			 * @brief Extracts a relative resource name from a full filesystem path.
			 *
			 * Removes the store directory prefix and file extension from a path to generate
			 * a canonical resource name. On Windows, converts backslashes to forward slashes
			 * to maintain cross-platform compatibility.
			 *
			 * Example: "APP-DATA/data-stores/Movies/sub_directory/res_name.ext" → "sub_directory/res_name"
			 *
			 * @param filepath Full filesystem path to the resource file
			 * @param storeName Name of the store directory to strip from the path
			 * @return Relative resource name with extension removed and UNIX-style separators
			 * @note On Windows, path separators are converted to forward slashes
			 * @see NameableTrait
			 */
			[[nodiscard]]
			static std::string getResourceNameFromFilepath (const std::filesystem::path & filepath, const std::string & storeName) noexcept;

			/**
			 * @brief Returns the stop token of the container task loading this resource right now (LoadStopScope), or a
			 * token that never stops.
			 * @note For a derived load(): a long stage (a decode, a resampling, a bake) takes this token and gives up
			 * once a stop is requested, failing the load WITHOUT an error line (the cancelled loads get one summary
			 * line). onDependenciesLoaded() receives the same token as its parameter.
			 * @return std::stop_token A copy, taken under the resource's lock.
			 */
			[[nodiscard]]
			std::stop_token loadStopToken () const noexcept;

		private:

			/**
			 * @brief Notification callback invoked by child dependencies when they complete loading.
			 *
			 * This method is called by child resources through their m_parentsToNotify list when they
			 * transition to the Loaded state. It removes the dependency from m_dependenciesToWaitFor
			 * and triggers a dependency check to see if all dependencies are now satisfied.
			 *
			 * @param dependency Shared pointer to the dependency that just finished loading
			 * @param stopToken The stop token of the load task the completion runs on (LoadStopScope).
			 * @post dependency is removed from m_dependenciesToWaitFor
			 * @post checkDependencies() is called to evaluate overall loading status
			 * @note Thread-safe: uses m_dependenciesAccess mutex
			 * @see addDependency(), checkDependencies(), m_dependenciesToWaitFor
			 */
			void dependencyLoaded (const std::shared_ptr< ResourceTrait > & dependency, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Notification callback invoked by a child dependency that FAILED to load.
			 * @note Removes it from the waited list, asks onDependencyFailed(), then goes on (checkDependencies()) or fails
			 * in turn (releaseLinksAfterFailure(), which propagates up).
			 * @param dependency Shared pointer to the dependency that failed.
			 * @param stopToken The stop token of the load task the failure runs on (LoadStopScope).
			 */
			void dependencyFailed (const std::shared_ptr< ResourceTrait > & dependency, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Releases every dependency link of a resource that just failed, and tells its parents.
			 * @note Called on every failure path (setLoadSuccess(false), a failed onDependenciesLoaded(), a failed file
			 * parse, a failed dependency): the waited children are dropped and each parent gets dependencyFailed().
			 * @param stopToken The stop token of the load task the failure runs on (LoadStopScope): a parent that goes on
			 * without the failed resource completes with it.
			 */
			void releaseLinksAfterFailure (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Asks onDependencyFailed() and, when this resource cannot go on, fails it (links released, parents told).
			 * @param dependency A reference to the dependency that failed.
			 * @param stopToken The stop token of the load task the failure runs on (LoadStopScope).
			 * @return bool True when this resource goes on without it.
			 */
			[[nodiscard]]
			bool goOnAfterDependencyFailure (const ResourceTrait & dependency, const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Checks if all dependencies are loaded and propagates notifications.
			 *
			 * This method evaluates the loading state of all dependencies. If all are loaded,
			 * it calls onDependenciesLoaded(), transitions to Loaded state, emits LoadFinished,
			 * and recursively notifies parent resources. This implements the core dependency
			 * resolution algorithm.
			 *
			 * @param stopToken The stop token of the load task this check runs on (LoadStopScope), handed to
			 * onDependenciesLoaded() and to the parents.
			 * @post If all dependencies loaded: Status becomes Loaded, parents notified, observers notified
			 * @post If any dependency pending: No state change, waits for more dependencyLoaded() calls
			 * @post If onDependenciesLoaded() fails: Status becomes Failed, LoadFailed notification emitted (ABANDONED,
			 * without an error line, when the stop was requested meanwhile)
			 * @note Thread-safe: uses m_dependenciesAccess mutex
			 * @note Only acts when status is Loading; ignores calls in other states
			 * @see dependencyLoaded(), onDependenciesLoaded(), setLoadSuccess()
			 */
			void checkDependencies (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief The decision half of checkDependencies(), under the resource's lock: claims the finalization when the
			 * resource is Loading, no other thread finalizes it, and every dependency is loaded.
			 * @return bool True when THIS thread must call finalizeDependencies() (m_dependenciesFinalizing is set).
			 */
			[[nodiscard]]
			bool claimDependenciesFinalization () noexcept;

			/**
			 * @brief The finalization half of checkDependencies(), outside the lock: onDependenciesLoaded(), then Loaded or
			 * Failed (abandoned when the stop cut it short), the observers and the parents told.
			 * @pre claimDependenciesFinalization() answered true on this thread.
			 * @param stopToken The stop token of the load task this check runs on (LoadStopScope).
			 */
			void finalizeDependencies (const std::stop_token & stopToken) noexcept;

			/**
			 * @brief Internal method that initiates the enqueuing phase of resource loading.
			 *
			 * This method transitions the resource from Unloaded to either Enqueuing (automatic)
			 * or ManualEnqueuing (manual) state. Called by beginLoading() and enableManualLoading().
			 *
			 * @param manual true for ManualEnqueuing mode, false for Enqueuing mode
			 * @return true if state transition succeeded, false if already loading/loaded/failed
			 * @pre Resource must be in Unloaded state
			 * @post Resource transitions to Enqueuing or ManualEnqueuing state if successful
			 * @see beginLoading(), enableManualLoading()
			 */
			[[nodiscard]]
			bool initializeEnqueuing (bool manual) noexcept;

			/**
			 * @brief Checks if adding a dependency would create a circular dependency.
			 *
			 * This method walks the dependency's existing dependencies to detect if 'this' resource appears anywhere in
			 * the chain. If found, adding the dependency would create a cycle that would cause a deadlock during loading.
			 *
			 * @param dependency The dependency to check for cycles.
			 * @return true if adding this dependency would create a cycle, false otherwise.
			 * @note Called by addDependency() under the dependency-GRAPH lock only (owner decision 2026-09-30): every edge
			 * insertion is serialised, so the graph can only lose edges meanwhile — which never creates a cycle. Each
			 * node's list is copied under THAT node's lock alone, never two node locks at once. Iterative, with a visited
			 * set: O(V + E) and no recursion (the chain depth comes from data).
			 * @see addDependency()
			 */
			[[nodiscard]]
			bool wouldCreateCycle (const std::shared_ptr< ResourceTrait > & dependency) const noexcept;

			/**
			 * @brief Raises the lease counter of a resident copy (LocalDataLease's copy).
			 */
			void raiseLocalDataLeases () const noexcept;

			/**
			 * @brief Lowers the lease counter (LocalDataLease's destruction).
			 */
			void lowerLocalDataLeases () const noexcept;

			/**
			 * @brief Reloads a released copy (store source, else GPU readback), then makes it resident and leased, or
			 * leaves it released. Ends the reload started by the caller (m_localDataReloading).
			 * @return LocalDataLease Invalid when the copy could not come back.
			 */
			[[nodiscard]]
			LocalDataLease completeLocalDataReload () noexcept;

			/**
			 * @class LocalDataReloadJob
			 * @brief The state of one background reload (requestLocalData()): it holds the resource while the job runs, and
			 * ends the reload in its destructor when the job never ran (stopped before it started, or refused) — a waiter
			 * in acquireLocalData() would otherwise wait forever on m_localDataReloading.
			 * @note Shared by the copies of the job's callable (std::function copies it): the LAST copy's destruction
			 * decides, once.
			 */
			class LocalDataReloadJob final
			{
				public:

					/**
					 * @brief Constructs the reload state.
					 * @param resource The resource to reload, its reload already started (m_localDataReloading).
					 */
					explicit
					LocalDataReloadJob (std::shared_ptr< ResourceTrait > resource) noexcept
						: m_resource{std::move(resource)}
					{

					}

					/** @brief Ends the reload when the job never ran. */
					~LocalDataReloadJob ();

					LocalDataReloadJob (const LocalDataReloadJob & copy) = delete;
					LocalDataReloadJob (LocalDataReloadJob && other) = delete;
					LocalDataReloadJob & operator= (const LocalDataReloadJob & copy) = delete;
					LocalDataReloadJob & operator= (LocalDataReloadJob && other) = delete;

					/** @brief Runs the reload (once). On the pool worker. */
					void run () noexcept;

				private:

					std::shared_ptr< ResourceTrait > m_resource;
					bool m_ran{false};
			};

			/**
			 * @brief Stores a TERMINAL status (Loaded or Failed) and wakes the threads waiting for it (waitUntilLoaded()).
			 * @note The only way a terminal status is written.
			 * @param status Status::Loaded or Status::Failed.
			 */
			void settle (Status status) noexcept;

			static constexpr uint32_t DirectLoading = 1U << 31;

			AbstractServiceProvider & m_serviceProvider;
			std::vector< std::shared_ptr< ResourceTrait > > m_parentsToNotify EMEN_GUARDED_BY(m_dependenciesAccess);
			std::vector< std::shared_ptr< ResourceTrait > > m_dependenciesToWaitFor EMEN_GUARDED_BY(m_dependenciesAccess);
			std::atomic< Status > m_status{Status::Unloaded};
			mutable Base::Mutex m_dependenciesAccess;
			/* NOTE: The terminal status (Loaded, Failed) is stored under this mutex and announced on this condition
			 * (settle()), for waitUntilLoaded(). A leaf lock: taken last, nothing is called while it is held. */
			mutable Base::Mutex m_settleAccess;
			mutable Base::ConditionVariable m_settled;
			mutable Base::Mutex m_localDataAccess;
			Base::ConditionVariable m_localDataReloaded;
			std::optional< BaseInformation > m_localDataSource EMEN_GUARDED_BY(m_localDataAccess);
			mutable std::chrono::steady_clock::time_point m_localDataReleasableSince EMEN_GUARDED_BY(m_localDataAccess);
			mutable uint32_t m_localDataLeases EMEN_GUARDED_BY(m_localDataAccess){0};
			mutable bool m_localDataReleasable EMEN_GUARDED_BY(m_localDataAccess){false};
			bool m_localDataRetained EMEN_GUARDED_BY(m_localDataAccess){false};
			bool m_localDataReleased EMEN_GUARDED_BY(m_localDataAccess){false};
			bool m_localDataReloading EMEN_GUARDED_BY(m_localDataAccess){false};
			/* NOTE: The stop token of the container task loading this resource right now (LoadStopScope); empty (never
			 * stops) outside it. */
			std::stop_token m_loadStopToken EMEN_GUARDED_BY(m_dependenciesAccess);
			/* NOTE: True while ONE thread runs onDependenciesLoaded() (checkDependencies()). */
			bool m_dependenciesFinalizing EMEN_GUARDED_BY(m_dependenciesAccess){false};
			/* NOTE: Atomic: set by the thread that stops the loads, read by a parent on any thread. */
			std::atomic_bool m_loadAbandoned{false};
			/* NOTE: Asked for by its name since the last purge, by anything but the loading of a resource. */
			std::atomic_bool m_isRequested{!LoadingThreadScope::isOpen()};
	};
}

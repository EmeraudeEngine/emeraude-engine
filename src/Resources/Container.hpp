/*
 * src/Resources/Container.hpp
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
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <stop_token>
#include <string>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "AnyValue.hpp"
#include "NameableTrait.hpp"
#include "ObservableTrait.hpp"

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "BaseInformation.hpp"
#include "BaseUtility.hpp"
#include "BlobTrait.hpp"
#include "Hash/FNV1a.hpp"
#include "IO/IO.hpp"
#include "LoadingRequest.hpp"
#include "ObserverTrait.hpp"
#include "Tracer.hpp"
#include "Net/Types.hpp"
#include "ResourceTrait.hpp"
#include "ThreadPool.hpp"
#include "ThreadSafety.hpp"
#include "Types.hpp"

/* Forward declarations. */
namespace EmEn
{
	class PrimaryServices;
}

namespace EmEn::Resources
{
	/**
	 * @namespace EmEn::Resources::ServiceAccess
	 * @brief Non-template access layer to the engine services used by Container.
	 *
	 * Container is a header-only template, so every expression in its method bodies that does
	 * **not** depend on `resource_t` is analysed at template *definition* time — which would
	 * force `Net/Manager.hpp`, `FileSystem.hpp` and `ThreadPool.hpp` to be complete right here,
	 * in a header parsed by a large part of the engine (`Net::Manager` alone pulls `FileSystem`,
	 * `ThreadPool`, `Network/URL` and the JSON layer behind its cache database — it is NOT a
	 * `ControllableTrait`, an earlier version of this comment said so wrongly).
	 *
	 * These free functions are declared here and implemented in `Container.cpp`, so the heavy
	 * service headers stay in that single translation unit. Add a function here rather than
	 * reaching for a service header from `Container.hpp`.
	 *
	 * @version 0.8.40
	 */
	namespace ServiceAccess
	{
		/** @brief startDownload() result: the request was refused, the caller must fail the resource. */
		constexpr int DownloadNotStarted{-1};

		/**
		 * @brief Returns the network manager as an observable, to be passed to ObserverTrait::observe().
		 * @param primaryServices A reference to the primary services.
		 * @return Base::ObservableTrait *
		 */
		[[nodiscard]]
		EMEN_API Base::ObservableTrait * netManagerObservable (PrimaryServices & primaryServices) noexcept;

		/**
		 * @brief Checks whether an observable is the network manager.
		 * @param observable A pointer to the observable that sent a notification.
		 * @return bool
		 */
		[[nodiscard]]
		EMEN_API bool isNetManagerObservable (const Base::ObservableTrait * observable) noexcept;

		/**
		 * @brief Returns the network manager notification code for a completed file download.
		 * @return int
		 */
		[[nodiscard]]
		EMEN_API int fileDownloadedNotificationCode () noexcept;

		/**
		 * @brief Returns the current status of a download ticket.
		 * @param primaryServices A reference to the primary services.
		 * @param ticket The download ticket issued by the network manager.
		 * @return Net::DownloadStatus
		 */
		[[nodiscard]]
		EMEN_API Net::DownloadStatus downloadStatus (const PrimaryServices & primaryServices, int ticket) noexcept;

		/**
		 * @class DiscardedTaskGuard
		 * @brief Shared by the copies of a container task's callable: when the task NEVER RAN (the container's stop
		 * discarded it, or the pool refused it), the last copy's destruction puts its resource in the Failed state, so
		 * its parents stop waiting (owner ruling 2026-10-01). It touches the resource only — never the container.
		 */
		class EMEN_LEAN_API DiscardedTaskGuard final
		{
			public:

				/**
				 * @brief Constructs the guard.
				 * @param resource The resource the task loads or creates.
				 * @param discardCount The container's count of discarded tasks (its stop reports it once).
				 */
				DiscardedTaskGuard (const std::shared_ptr< ResourceTrait > & resource, std::shared_ptr< std::atomic< size_t > > discardCount) noexcept
					: m_resource{resource},
					m_discardCount{std::move(discardCount)}
				{

				}

				/** @brief Fails the resource when the task never ran. */
				~DiscardedTaskGuard ();

				DiscardedTaskGuard (const DiscardedTaskGuard & copy) = delete;
				DiscardedTaskGuard (DiscardedTaskGuard && other) = delete;
				DiscardedTaskGuard & operator= (const DiscardedTaskGuard & copy) = delete;
				DiscardedTaskGuard & operator= (DiscardedTaskGuard && other) = delete;

				/** @brief Records that the task runs (first thing in its body). */
				void
				markRan () noexcept
				{
					m_ran = true;
				}

			private:

				std::shared_ptr< ResourceTrait > m_resource;
				std::shared_ptr< std::atomic< size_t > > m_discardCount;
				bool m_ran{false};
		};

		/**
		 * @brief Submits a task of a container to the engine thread pool, OWNED by the container's group (Ave Robustus
		 * II): the container's stop (stopBackgroundWork()) and its destruction stop and wait for it.
		 * @param primaryServices A reference to the primary services.
		 * @param group The container's task group.
		 * @param task The task to execute [std::move], invoked with the group's stop token.
		 * @return bool False when the group is stopping or the pool refuses the task: it never runs.
		 */
		[[nodiscard]]
		EMEN_LEAN_API bool submitTask (const PrimaryServices & primaryServices, Base::TaskGroup & group, std::function< void (const std::stop_token &) > task) noexcept;

		/**
		 * @brief Submits the download of an external resource to the network manager.
		 *
		 * The manager owns the download cache: a URL already cached completes like a fresh one,
		 * through the FileDownloaded notification, so the caller always parks the request under
		 * the returned ticket and waits.
		 *
		 * @param primaryServices A reference to the primary services.
		 * @param request A reference to the loading request, updated in place with its ticket.
		 * @return The download ticket (>= 1), or DownloadNotStarted when the request is not
		 * downloadable or the manager refused it (downloads disabled, not https).
		 */
		EMEN_LEAN_API int startDownload (PrimaryServices & primaryServices, LoadingRequest & request) noexcept;

		/**
		 * @brief Returns the local file produced for a ticket in Done status.
		 * @param primaryServices A reference to the primary services.
		 * @param ticket The download ticket.
		 * @return std::filesystem::path Empty unless the download is Done.
		 */
		[[nodiscard]]
		EMEN_API std::filesystem::path downloadedFilepath (const PrimaryServices & primaryServices, int ticket) noexcept;
	}

	/**
	 * @brief What one pass over the resources a purge left behind did, and found (ContainerInterface::unloadSurvivors()).
	 */
	struct SurvivorPass final
	{
		size_t unloadedCount{0}; ///< The resources nobody held any more, unloaded by this pass.
		size_t loadingCount{0}; ///< The resources which have not finished loading.
	};

	/**
	 * @class ContainerInterface
	 * @brief Abstract base interface for all resource containers in the Emeraude Engine.
	 *
	 * This interface defines the common contract for resource management containers across
	 * different resource types. It provides methods for initialization, termination, memory
	 * tracking, and resource cleanup. All resource containers must inherit from this interface
	 * and implement its pure virtual methods.
	 *
	 * The interface combines NameableTrait for human-readable identification and ObservableTrait
	 * for event-based notification patterns, allowing observers to monitor resource lifecycle events.
	 *
	 * @see Container Template implementation of this interface
	 * @see EmEn::Base::NameableTrait Base class providing naming functionality
	 * @see EmEn::Base::ObservableTrait Base class providing observer pattern functionality
	 * @version 0.8.35
	 */
	class EMEN_API ContainerInterface : public Base::NameableTrait, public Base::ObservableTrait
	{
		public:

			/**
			 * @brief Copy constructor.
			 * @param copy A reference to the copied instance.
			 */
			ContainerInterface (const ContainerInterface & copy) noexcept = delete;

			/**
			 * @brief Move constructor.
			 * @param copy A reference to the copied instance.
			 */
			ContainerInterface (ContainerInterface && copy) noexcept = delete;

			/**
			 * @brief Copy assignment.
			 * @param copy A reference to the copied instance.
			 * @return ContainerInterface &
			 */
			ContainerInterface & operator= (const ContainerInterface & copy) noexcept = delete;

			/**
			 * @brief Move assignment.
			 * @param copy A reference to the copied instance.
			 * @return ContainerInterface &
			 */
			ContainerInterface & operator= (ContainerInterface && copy) noexcept = delete;

			/**
			 * @brief Destructs the container interface.
			 *
			 * Virtual destructor ensures proper cleanup of derived container implementations.
			 *
			 * @version 0.8.35
			 */
			~ContainerInterface () override = default;

			/**
			 * @brief Returns the number of loaded resources.
			 * @return size_t
			 */
			[[nodiscard]]
			virtual size_t resourceCount () const noexcept = 0;

			/**
			 * @brief Returns the available resource names from the store (not yet loaded).
			 * @return std::vector< std::string >
			 */
			[[nodiscard]]
			virtual std::vector< std::string > availableResourceNames () const noexcept = 0;

			/**
			 * @brief Returns the ClassId of the resource type managed by this container.
			 * @return const char *
			 */
			[[nodiscard]]
			virtual const char * resourceClassId () const noexcept = 0;

			/**
			 * @brief Sets the verbosity state for the container.
			 *
			 * When enabled, the container will output detailed trace information about resource
			 * loading, unloading, and lifecycle events. Useful for debugging resource management issues.
			 *
			 * @param state True to enable verbose logging, false to disable.
			 * @version 0.8.35
			 */
			virtual void setVerbosity (bool state) noexcept = 0;

			/**
			 * @brief Requests the asynchronous loading of a resource by name, without typing the container.
			 * @note Console and tooling entry point: the typed getResource() is the API for code.
			 * @param name The resource name as declared in the store.
			 * @return bool False when the store holds no resource of that name.
			 * @version 0.9.61
			 */
			virtual bool requestResource (const std::string & name) noexcept = 0;

			/**
			 * @brief Returns the loading status of a resource by name, without typing the container.
			 * @param name The resource name.
			 * @return std::optional< Status > std::nullopt when the name is neither loaded nor in the store;
			 * Status::Unloaded when it is in the store but was never requested.
			 * @version 0.9.61
			 */
			[[nodiscard]]
			virtual std::optional< Status > resourceStatus (const std::string & name) const noexcept = 0;

			/**
			 * @brief Returns a resource the container already holds, without loading or creating anything.
			 * @param name A reference to the resource name.
			 * @return std::shared_ptr< ResourceTrait > Null when the container holds no such resource.
			 */
			[[nodiscard]]
			virtual std::shared_ptr< ResourceTrait > findResource (const std::string & name) const noexcept = 0;

			/**
			 * @brief Initializes the container and prepares it for resource management.
			 *
			 * This method is called during the engine startup sequence to set up the container's
			 * internal state, load the resource store, and prepare for resource loading operations.
			 * Must be called before any resource operations.
			 *
			 * @return True if initialization succeeded, false otherwise.
			 * @version 0.8.35
			 */
			virtual bool initialize () noexcept = 0;

			/**
			 * @brief Terminates the container and releases all managed resources.
			 *
			 * This method is called during engine shutdown to cleanly release all loaded resources,
			 * free memory, and reset the container state. After termination, the container should not
			 * be used until re-initialized.
			 *
			 * @return True if termination succeeded, false otherwise.
			 * @version 0.8.35
			 */
			virtual bool terminate () noexcept = 0;

			/**
			 * @brief Stops the container's loading tasks: refuses new ones, discards the queued ones (their resource is
			 * put in the Failed state) and waits for the running ones. Final. Idempotent.
			 * @note On the main thread, once no other thread asks for resources (Resources::Manager::stopBackgroundWork()).
			 */
			virtual void stopBackgroundWork () noexcept = 0;

			/**
			 * @brief Requests the stop of the container's tasks WITHOUT waiting for them: new loads are refused, the queued
			 * ones are discarded (their resource Failed), the running ones see their stop token. stopBackgroundWork() then
			 * waits. Final. Idempotent.
			 * @note Resources::Manager::stopBackgroundWork() requests EVERY container's stop before waiting for any (owner,
			 * 2026-11-01): one container's running task may be the work another container's tasks wait behind on the shared
			 * pool (the ocean's frames encoded under the Movie manager's token while the Image manager waited 13.6 s on
			 * Windows).
			 */
			virtual void requestBackgroundWorkStop () noexcept = 0;

			/**
			 * @brief Returns the total memory consumed by all loaded resources.
			 *
			 * Calculates the sum of memory occupied by all resources currently loaded in the container,
			 * regardless of whether they are actively being used: the CPU memory of each resource (its
			 * local data: pixmaps, shapes, audio buffers…), NOT its GPU memory. A resource still loading
			 * is skipped (a loader thread is writing its data).
			 *
			 * @return Total memory occupied in bytes.
			 * @see unusedMemoryOccupied() For memory used by unused resources only
			 * @version 0.8.35
			 */
			[[nodiscard]]
			virtual size_t memoryOccupied () const noexcept = 0;

			/**
			 * @brief Returns the total memory consumed by loaded but unused resources.
			 *
			 * Calculates memory occupied by resources that are loaded but not currently referenced
			 * by any external code (use_count == 1, only held by the container). These resources
			 * are candidates for unloading to free memory. CPU memory only, as memoryOccupied().
			 *
			 * @return Total unused memory in bytes.
			 * @see unloadUnusedResources() To free this memory
			 * @see memoryOccupied() For total memory used by all resources
			 * @version 0.8.35
			 */
			[[nodiscard]]
			virtual size_t unusedMemoryOccupied () const noexcept = 0;

			/**
			 * @brief Unloads all unused resources to free memory.
			 *
			 * Iterates through all loaded resources and removes those that are no longer referenced
			 * by external code (use_count == 1). This is typically called during memory pressure
			 * situations or at strategic points in the application lifecycle.
			 *
			 * @return Number of resources that were unloaded.
			 * @see unusedMemoryOccupied() To check memory that would be freed
			 * @version 0.8.35
			 */
			virtual size_t unloadUnusedResources () noexcept = 0;

			/**
			 * @brief Remembers the resources this container holds now, in place of the ones remembered before.
			 * @note Called after a purge: what is left is in use, or still held by its own loading.
			 * @see unloadSurvivors(), Manager::unloadUnusedResources()
			 */
			virtual void trackSurvivors () noexcept = 0;

			/**
			 * @brief Unloads the remembered resources that nobody holds any more. A resource created or asked for since is never touched.
			 * @return SurvivorPass
			 */
			virtual SurvivorPass unloadSurvivors () noexcept = 0;

			/**
			 * @brief Forgets the remembered resources. None is unloaded.
			 */
			virtual void forgetSurvivors () noexcept = 0;

			/**
			 * @brief Releases the CPU copies that may be released (ResourceTrait::releaseLocalDataIfIdle()).
			 * @param now The current time.
			 * @param graceDelay The minimal time since a copy became releasable.
			 * @return size_t The number of copies released.
			 */
			virtual size_t releaseIdleLocalData (std::chrono::steady_clock::time_point now, std::chrono::steady_clock::duration graceDelay) noexcept = 0;

			/**
			 * @brief Returns the dependency complexity level of the resource type.
			 *
			 * The complexity level indicates how complex the resource's dependency graph is,
			 * which affects loading order and priority in the resource management system.
			 * Resources with higher complexity are typically loaded after their dependencies.
			 *
			 * @return The DepComplexity level for this resource type.
			 * @see DepComplexity Enum defining complexity levels
			 * @version 0.8.35
			 */
			[[nodiscard]]
			virtual DepComplexity complexity () const noexcept = 0;

		protected:

			/**
			 * @brief Constructs a container interface with the given name.
			 *
			 * Protected constructor ensures only derived classes can instantiate the interface.
			 * The name is typically the resource type identifier (e.g., "Texture2D", "MeshResource").
			 *
			 * @param name Human-readable identifier for this container type.
			 * @version 0.8.35
			 */
			explicit
			ContainerInterface (const std::string & name) noexcept
				: NameableTrait{name}
			{

			}
	};

	/**
	 * @class Container
	 * @brief Thread-safe template container for managing resource lifecycle with async/sync loading.
	 *
	 * Container is the core resource management system in Emeraude Engine, providing:
	 *
	 * **Thread Safety:**
	 * - All public methods are thread-safe via internal mutex (m_resourcesAccess)
	 * - Supports concurrent access from multiple threads
	 * - Uses RAII lock guards for exception safety
	 *
	 * **Loading Modes:**
	 * - Asynchronous loading via thread pool (default)
	 * - Synchronous loading on calling thread (asyncLoad=false)
	 * - Manual loading with custom creation functions
	 * - Automatic download of external resources with local caching
	 *
	 * **Resource Lifecycle:**
	 * 1. **Creation**: Empty resource allocated in memory
	 * 2. **Enqueuing**: Request submitted to loading queue
	 * 3. **Loading**: Data loaded from source (file/network/memory)
	 * 4. **Ready**: Resource fully loaded and usable
	 * 5. **Unloading**: Resource freed when no longer referenced
	 *
	 * **Observable Pattern:**
	 * Emits NotificationCode events for monitoring:
	 * - LoadingProcessStarted: Before a resource begins loading
	 * - ResourceLoaded: When a resource successfully loads
	 * - LoadingProcessFinished: After loading completes (success or failure)
	 * - Progress: Loading progress updates (if supported by resource type)
	 *
	 * **Default Resource:**
	 * Each container maintains a "Default" resource as a fallback when requested resources
	 * cannot be found or loaded. This ensures robust error handling without null pointers.
	 *
	 * **Manual Resources ('+' prefix):**
	 * Resources with names starting with '+' are "manual" and won't be overridden by store
	 * entries. Use this for runtime-generated or procedural resources.
	 *
	 * **Two-Phase Erasure:**
	 * The unloadUnusedResources() method uses a two-phase pattern to avoid iterator invalidation
	 * issues during erase operations, ensuring stable behavior even with complex resource dependencies.
	 *
	 * @tparam resource_t Resource type must derive from ResourceTrait.
	 * @see ContainerInterface Base interface this template implements
	 * @see LoadingRequest Request object for tracking loading operations
	 * @see ResourceTrait Required base class for all manageable resources
	 * @note [OBS] This class is observable via ObservableTrait
	 * @note [OBSERVER] This class observes the network manager for download notifications
	 * @version 0.8.35
	 */
	template< typename resource_t >
	class Container final : public ContainerInterface, public Base::ObserverTrait
	{
		public:

			/**
			 * @brief Runs a synchronous load AFTER the container mutex was released.
			 * @details Declared **before** the scoped_lock in every public entry point, so
			 * destruction order (reverse of declaration) unlocks first and loads second.
			 * @note ⚠️ loadingTask() emits LoadingProcessStarted / ResourceLoaded /
			 * LoadingProcessFinished. Emitting them under m_resourcesAccess — a non-recursive
			 * mutex — meant that any observer reacting to ResourceLoaded by asking the same
			 * container for another resource (a Material fetching its Texture) re-entered
			 * getResource() and hit undefined behaviour. Never notify under that lock.
			 */
			class DeferredSyncLoad final
			{
				public:

					explicit
					DeferredSyncLoad (Container & container) noexcept
						: m_container{container}
					{

					}

					DeferredSyncLoad (const DeferredSyncLoad &) = delete;
					DeferredSyncLoad (DeferredSyncLoad &&) = delete;
					DeferredSyncLoad & operator= (const DeferredSyncLoad &) = delete;
					DeferredSyncLoad & operator= (DeferredSyncLoad &&) = delete;

					~DeferredSyncLoad ()
					{
						if ( m_request.has_value() )
						{
							m_container.loadingTask(*m_request);
						}
					}

					void
					set (LoadingRequest request) noexcept
					{
						m_request = std::move(request);
					}

				private:

					Container & m_container;
					std::optional< LoadingRequest > m_request;
			};

			/**
			 * @enum NotificationCode
			 * @brief Observable event codes for resource lifecycle notifications.
			 *
			 * These codes are emitted through the ObservableTrait notify() mechanism, allowing
			 * observers to monitor resource loading progress and state changes.
			 *
			 * @version 0.8.35
			 */
			enum NotificationCode : std::uint8_t
			{
				Unknown,				   ///< Unknown or unspecified notification.
				LoadingProcessStarted,	 ///< Emitted when a resource begins loading.
				ResourceLoaded,			///< Emitted when a resource successfully loads (data: resource_t*).
				LoadingProcessFinished,	///< Emitted when loading completes (success or failure).
				Progress,				  ///< Emitted for loading progress updates (if supported).
				/* Enumeration boundary. */
				MaxEnum					///< Enumeration boundary marker.
			};

			/**
			 * @brief Constructs a resource container for the specified resource type.
			 *
			 * Initializes the container with necessary engine services and the resource store.
			 * Automatically registers as an observer of the network manager to handle download
			 * notifications for external resources.
			 *
			 * @param serviceName Human-readable identifier for this container (e.g., "Texture2D").
			 * @param primaryServices Reference to core engine services (threading, networking, filesystem).
			 * @param serviceProvider Reference to the resource service provider for loading operations.
			 * @param store Shared pointer to the resource metadata store (name -> BaseInformation map).
			 *			  Can be nullptr for containers that don't use a predefined store.
			 * @note [OBS] Container becomes observable and can emit NotificationCode events.
			 * @note [OBSERVER] Container observes the network manager for download completion.
			 * @version 0.8.35
			 */
			Container (const char * serviceName, PrimaryServices & primaryServices, AbstractServiceProvider & serviceProvider, const std::shared_ptr< std::unordered_map< std::string, BaseInformation > > & store) noexcept
				: ContainerInterface{serviceName},
				m_primaryServices{primaryServices},
				m_serviceProvider{serviceProvider},
				m_localStore{store}
			{
				this->observe(ServiceAccess::netManagerObservable(m_primaryServices));
			}

			/**
			 * @brief Returns the unique class identifier for this container type.
			 *
			 * Computes a compile-time hash of the resource type's ClassId string using the FNV-1a
			 * algorithm. This provides a fast, type-safe way to identify container types at runtime.
			 *
			 * @return Unique identifier hash for this container specialization.
			 * @note Thread-safe: uses static local variable initialization.
			 * @version 0.8.35
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(resource_t::ClassId);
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

			/** @copydoc EmEn::Resources::ContainerInterface::initialize() noexcept */
			bool
			initialize () noexcept override
			{
				if ( m_localStore == nullptr )
				{
					return true;
				}

				if ( m_verboseEnabled )
				{
					TraceInfo{resource_t::ClassId} << "The resource type '" << resource_t::ClassId << "' has " << m_localStore->size() <<" entries in the local store available.";
				}

				return true;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::terminate() noexcept */
			bool
			terminate () noexcept override
			{
				if ( m_verboseEnabled && m_localStore != nullptr )
				{
					TraceInfo{resource_t::ClassId} << "The resource type '" << resource_t::ClassId << "' has " << m_localStore->size() << " entries in the local store to check for unload.";
				}

				/* NOTE: the cleanup runs even without a local store — a container fed by
				 * createResource() alone still holds resources and download requests. */
				{
					const Base::MutexLock scopeLock{m_resourcesAccess};

					/* ⚠️ A request still waiting for its download must reach a terminal state here:
					 * dropping it silently leaves observers waiting on a resource that will never
					 * be Loaded nor Failed. */
					for ( const auto & request : std::ranges::views::values(m_externalResources) )
					{
						TraceWarning{resource_t::ClassId} << "'" << request.baseInformation().name() << "' was still downloading at shutdown, failing it.";

						this->failResource(request);
					}

					m_externalResources.clear();
					m_resources.clear();
				}

				return true;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::requestBackgroundWorkStop() noexcept */
			void
			requestBackgroundWorkStop () noexcept override
			{
				m_tasks.requestStop();
			}

			/** @copydoc EmEn::Resources::ContainerInterface::stopBackgroundWork() noexcept */
			void
			stopBackgroundWork () noexcept override
			{
				/* NOTE: Final and idempotent: a stop already requested (requestBackgroundWorkStop()) is not requested twice. */
				m_tasks.requestStop();
				m_tasks.waitForAll();

				/* NOTE: One line for the loads the stop cancelled (each resource ended Failed, silently). */
				if ( const auto discarded = m_discardCount->exchange(0); discarded > 0 )
				{
					TraceInfo{resource_t::ClassId} << discarded << " resource load(s) cancelled by the stop.";
				}
			}

			/** @copydoc EmEn::Resources::ContainerInterface::setVerbosity(bool) noexcept */
			void
			setVerbosity (bool state) noexcept override
			{
				m_verboseEnabled = state;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::resourceCount() const noexcept */
			[[nodiscard]]
			size_t
			resourceCount () const noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				return m_resources.size();
			}

			/** @copydoc EmEn::Resources::ContainerInterface::availableResourceNames() const noexcept */
			[[nodiscard]]
			std::vector< std::string >
			availableResourceNames () const noexcept override
			{
				if ( m_localStore == nullptr )
				{
					return {};
				}

				std::vector< std::string > names;
				names.reserve(m_localStore->size());

				std::ranges::copy(*m_localStore | std::views::keys, std::back_inserter(names));

				return names;
			}

			/**
			 * @brief Returns the names of all currently live resources in memory.
			 *
			 * Includes both resources loaded from the local store AND resources created at runtime
			 * via createResource() (which do not appear in the store). Useful to enumerate the full
			 * set of resource names the application can reach, in addition to the store-backed
			 * catalog returned by getResourceNames().
			 *
			 * @return Vector of resource names currently held in memory.
			 * @see getResourceNames() For store-backed names only.
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 */
			[[nodiscard]]
			std::vector< std::string >
			loadedResourceNames () const noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				std::vector< std::string > names;
				names.reserve(m_resources.size());

				std::ranges::copy(m_resources | std::views::keys, std::back_inserter(names));

				return names;
			}

			/**
			 * @brief Returns a copy of the list of every resource held (loaded or not).
			 * @note Thread-safe: locks m_resourcesAccess for the copy only; the caller works on the resources outside
			 * the container lock.
			 * @return std::vector< std::shared_ptr< resource_t > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< resource_t > >
			resourcesSnapshot () const noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				std::vector< std::shared_ptr< resource_t > > resources;
				resources.reserve(m_resources.size());

				std::ranges::copy(m_resources | std::views::values, std::back_inserter(resources));

				return resources;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::resourceClassId() const noexcept */
			[[nodiscard]]
			const char *
			resourceClassId () const noexcept override
			{
				return resource_t::ClassId;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::requestResource() */
			bool
			requestResource (const std::string & name) noexcept override
			{
				{
					const Base::MutexLock scopeLock{m_resourcesAccess};

					if ( !m_resources.contains(name) && ( m_localStore == nullptr || !m_localStore->contains(name) ) )
					{
						return false;
					}
				}

				static_cast< void >(this->getResource(name, true));

				return true;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::resourceStatus() */
			[[nodiscard]]
			std::optional< Status >
			resourceStatus (const std::string & name) const noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				if ( const auto resourceIt = m_resources.find(name); resourceIt != m_resources.cend() )
				{
					return resourceIt->second->status();
				}

				if ( m_localStore != nullptr && m_localStore->contains(name) )
				{
					return Status::Unloaded;
				}

				return std::nullopt;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::findResource() */
			[[nodiscard]]
			std::shared_ptr< ResourceTrait >
			findResource (const std::string & name) const noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				if ( const auto resourceIt = m_resources.find(name); resourceIt != m_resources.cend() )
				{
					return resourceIt->second;
				}

				return nullptr;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				size_t bytes = 0;

				for ( const auto & resource : m_resources | std::views::values )
				{
					/* NOTE: A loading resource's data is being written by a loader thread. */
					if ( !resource->isLoaded() )
					{
						continue;
					}

					bytes += resource->memoryOccupied();
				}

				return bytes;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::unusedMemoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			unusedMemoryOccupied () const noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				size_t bytes = 0;

				for ( const auto & resource : m_resources | std::views::values )
				{
					/* NOTE: A loading resource's data is being written by a loader thread. */
					if ( !resource->isLoaded() )
					{
						continue;
					}

					if ( resource.use_count() == 1 )
					{
						bytes += resource->memoryOccupied();
					}
				}

				return bytes;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::releaseIdleLocalData() */
			size_t
			releaseIdleLocalData (std::chrono::steady_clock::time_point now, std::chrono::steady_clock::duration graceDelay) noexcept override
			{
				/* NOTE: A release extracts metadata and frees memory (up to ~100 ms for a large image): it runs OUTSIDE the
				 * container lock, so a load asking this container never waits for it; each resource locks itself. */
				std::vector< std::shared_ptr< resource_t > > candidates;

				{
					const Base::MutexLock scopeLock{m_resourcesAccess};

					candidates.reserve(m_resources.size());

					for ( const auto & resource : m_resources | std::views::values )
					{
						candidates.emplace_back(resource);
					}
				}

				size_t released = 0;

				for ( const auto & resource : candidates )
				{
					if ( resource->releaseLocalDataIfIdle(now, graceDelay) )
					{
						++released;
					}
				}

				return released;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::unloadUnusedResources() noexcept */
			size_t
			unloadUnusedResources () noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				if ( m_resources.empty() )
				{
					return 0;
				}

				/* NOTE: Two-phase erasure pattern to avoid iterator invalidation issues.
				 * This fixes problems with animated 2D textures where use_count() could change
				 * between the check and the erase operation. */

				/* Phase 1: Log debug info for resources still in use. */
				for ( const auto & [name, resource] : m_resources )
				{
					if ( const auto links = resource.use_count(); links > 1 )
					{
						TraceDebug{resource_t::ClassId} << resource->name() << " is still used " << links << " times !";
					}
				}

				/* Phase 2: Erase unused resources using std::erase_if. */
				const auto unloadedResources = std::erase_if(m_resources, [](const auto & pair) {
					return pair.second.use_count() == 1;
				});

				if ( unloadedResources > 0 )
				{
					TraceInfo{resource_t::ClassId} << unloadedResources << " resource(s) unloaded !";
				}

				return unloadedResources;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::trackSurvivors() */
			void
			trackSurvivors () noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				m_survivors.clear();
				m_survivors.reserve(m_resources.size());

				for ( const auto & [name, resource] : m_resources )
				{
					m_survivors.emplace(name, resource);
				}
			}

			/** @copydoc EmEn::Resources::ContainerInterface::unloadSurvivors() */
			SurvivorPass
			unloadSurvivors () noexcept override
			{
				/* The references of this function and of the container. */
				constexpr long OwnReferences{2};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				SurvivorPass pass;

				for ( auto survivorIt = m_survivors.begin(); survivorIt != m_survivors.end(); )
				{
					const auto resource = survivorIt->second.lock();
					const auto resourceIt = m_resources.find(survivorIt->first);

					/* NOTE: No longer in this container: unloaded since, even if another resource took its name. */
					if ( resource == nullptr || resourceIt == m_resources.end() || resourceIt->second != resource )
					{
						survivorIt = m_survivors.erase(survivorIt);

						continue;
					}

					if ( resource.use_count() == OwnReferences )
					{
						m_resources.erase(resourceIt);
						survivorIt = m_survivors.erase(survivorIt);

						++pass.unloadedCount;

						continue;
					}

					if ( const auto status = resource->status(); status != Status::Loaded && status != Status::Failed )
					{
						++pass.loadingCount;
					}

					++survivorIt;
				}

				return pass;
			}

			/** @copydoc EmEn::Resources::ContainerInterface::forgetSurvivors() */
			void
			forgetSurvivors () noexcept override
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				m_survivors.clear();
			}

			/** @copydoc EmEn::Resources::ContainerInterface::unloadUnusedResources() noexcept */
			DepComplexity
			complexity () const noexcept override
			{
				return resource_t::Complexity;
			}

			/**
			 * @brief Checks if a resource is currently loaded in memory.
			 *
			 * Queries only the loaded resource map, not the store. A resource may exist in the
			 * store but not be loaded yet.
			 *
			 * @param resourceName Name of the resource to check.
			 * @return True if the resource is loaded and ready, false otherwise.
			 * @see isResourceExists() To check both loaded and unloaded resources
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			bool
			isResourceLoaded (const std::string & resourceName) const noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				return m_resources.contains(resourceName);
			}

			/**
			 * @brief Checks if a resource exists either loaded or in the store.
			 *
			 * Performs a two-stage check:
			 * 1. Checks loaded resources (fast lookup)
			 * 2. Checks unloaded resources in the store
			 *
			 * @param resourceName Name of the resource to check.
			 * @return True if resource exists (loaded or available for loading), false otherwise.
			 * @see isResourceLoaded() To check only loaded resources
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			bool
			isResourceExists (const std::string & resourceName) const noexcept
			{
				if ( m_localStore == nullptr )
				{
					return false;
				}

				const Base::MutexLock scopeLock{m_resourcesAccess};

				/* First, check in live resources.
				 * NOTE: Do not use Container::isResourceLoaded() to prevent from mutex deadlock. */
				if ( m_resources.contains(resourceName) )
				{
					return true;
				}

				return m_localStore->contains(resourceName);
			}

			/**
			 * @brief Returns the local file a store entry points to, when it is one.
			 * @note For a caller that must derive a VARIANT of a store resource — read its file, change a
			 * value, load the result under another name — rather than guess the store layout. An entry
			 * given as direct data, as a URL, or absent from the store answers nothing.
			 * @param resourceName Name of the resource in the store.
			 * @return std::optional< std::filesystem::path >
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 */
			[[nodiscard]]
			std::optional< std::filesystem::path >
			localFilepath (const std::string & resourceName) const noexcept
			{
				if ( m_localStore == nullptr )
				{
					return std::nullopt;
				}

				const Base::MutexLock scopeLock{m_resourcesAccess};

				const auto resourceIt = m_localStore->find(resourceName);

				if ( resourceIt == m_localStore->cend() || resourceIt->second.sourceType() != SourceType::LocalData )
				{
					return std::nullopt;
				}

				const auto filepath = resourceIt->second.dataString();

				if ( !filepath.has_value() )
				{
					return std::nullopt;
				}

				return Base::IO::u8path(*filepath);
			}

			/**
			 * @brief Returns all available resource names from the store.
			 *
			 * Extracts all resource names from the metadata store. This includes both loaded
			 * and unloaded resources. Returns an empty vector if no store is configured.
			 *
			 * @return Vector of resource names available in the store.
			 * @note Does not include runtime-created resources not in the store.
			 * @version 0.8.35
			 */
			std::vector< std::string >
			getResourceNames () const noexcept
			{
				if ( m_localStore == nullptr )
				{
					return {};
				}

				std::vector< std::string > names;
				names.reserve(m_localStore->size());

				std::ranges::copy(*m_localStore | std::views::keys, std::back_inserter(names));

				return names;
			}

			/**
			 * @brief Returns resource names from the store that start with a given prefix.
			 *
			 * Filters all resource names from the metadata store, returning only those that
			 * begin with the specified prefix string. Useful for retrieving categorized resources
			 * (e.g., "UI/", "Sound/Music/", "Texture/Terrain/").
			 *
			 * @param prefix The prefix string to filter by (e.g., "UI/" or "Enemy_").
			 * @return Vector of resource names that start with the given prefix.
			 * @note Returns empty vector if store is null or no matches found.
			 * @note The comparison is case-sensitive.
			 * @see getResourceNames() To get all resource names without filtering
			 * @version 0.8.40
			 */
			[[nodiscard]]
			std::vector< std::string >
			getResourceNames (const std::string & prefix) const noexcept
			{
				if ( m_localStore == nullptr || prefix.empty() )
				{
					return {};
				}

				std::vector< std::string > names;

				for ( const auto & key : *m_localStore | std::views::keys )
				{
					if ( key.starts_with(prefix) )
					{
						names.push_back(key);
					}
				}

				return names;
			}

			/**
			 * @brief Creates a new empty resource for manual population.
			 *
			 * Allocates a new resource object in the Unloaded state. The caller is responsible
			 * for populating it via the resource's API and calling appropriate loading methods.
			 *
			 * **Manual Resource Convention:**
			 * Prefix the resource name with '+' to mark it as manual and prevent conflicts with
			 * store resources. Example: "+ProceduralTexture"
			 *
			 * @param resourceName Unique name for the new resource. Use '+' prefix for manual resources.
			 * @param resourceFlags Resource-specific construction flags (default: 0 = no flags).
			 * @return Shared pointer to the newly created resource, or nullptr on failure.
			 * @warning Returns nullptr if a resource with this name already exists.
			 * @see addResource() To add an already-constructed resource
			 * @see getOrCreateUnloadedResource() To get existing or create new unloaded
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			createResource (const std::string & resourceName, uint32_t resourceFlags = 0) noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				return this->createResourceUnlocked(resourceName, resourceFlags);
			}

			/**
			 * @brief Adds an externally-constructed resource to the container.
			 *
			 * Registers a pre-constructed resource object with the container. Useful for resources
			 * created outside the normal loading pipeline (procedural generation, runtime compilation, etc.).
			 *
			 * **Manual Resource Convention:**
			 * Use '+' prefix in resource names to avoid conflicts with store resources.
			 *
			 * @param resource Shared pointer to the fully-constructed resource to add.
			 * @return True if resource was successfully added, false if name already exists.
			 * @warning Returns false and logs error if resource name conflicts with existing resource.
			 * @see createResource() To create an empty resource
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			bool
			addResource (const std::shared_ptr< resource_t > & resource) noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				if ( m_resources.contains(resource->name()) ) [[unlikely]]
				{
					TraceError{resource_t::ClassId} << "A resource name '" << resource->name() << "' is already present in the store !";

					return false;
				}

				m_resources.emplace(resource->name(), resource);

				return true;
			}

			/**
			 * @brief Preloads a resource without returning it immediately.
			 *
			 * Triggers resource loading without blocking or returning a shared pointer. Useful for
			 * preloading resources during loading screens or initialization phases. The resource
			 * will be available in cache when actually requested later.
			 *
			 * @param resourceName Name of the resource to preload from the store.
			 * @param asyncLoad True to load asynchronously in thread pool (default), false for synchronous.
			 * @return True if preload was successfully initiated, false if resource not found in store.
			 * @see preloadResources() To preload multiple resources
			 * @see getResource() To retrieve the preloaded resource later
			 * @note Returns true immediately for already-loaded resources (no-op).
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			bool
			preloadResource (const std::string & resourceName, bool asyncLoad = true)
			{
				/* Declared BEFORE the lock: destroyed after it, so a synchronous load runs unlocked. */
				DeferredSyncLoad deferredSyncLoad{*this};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				/* NOTE: Do not use Container::isResourceLoaded() to prevent from mutex deadlock. */
				if ( this->findRequestedResource(resourceName) != nullptr )
				{
					return true;
				}

				/* If not already loaded, check in store for loading. */
				if ( m_localStore == nullptr )
				{
					return false;
				}

				const auto & resourceIt = m_localStore->find(resourceName);

				if ( resourceIt == m_localStore->cend() )
				{
					return false;
				}

				return this->pushInLoadingQueue(resourceIt->second, asyncLoad, deferredSyncLoad) != nullptr;
			}

			/**
			 * @brief Preloads multiple resources in batch.
			 *
			 * Convenience method for preloading a list of resources, typically used during
			 * level loading or scene initialization.
			 *
			 * @param resourceNames Vector of resource names to preload.
			 * @return Number of resources that failed to preload (0 = all succeeded).
			 * @see preloadResource() For single resource preloading
			 * @version 0.8.35
			 */
			uint32_t
			preloadResources (const std::vector< std::string > & resourceNames) noexcept
			{
				uint32_t errors = 0;

				for ( const auto & resourceName : resourceNames )
				{
					if ( !this->preloadResource(resourceName) )
					{
						++errors;
					}
				}

				return errors;
			}

			/**
			 * @brief Returns the default fallback resource for this type.
			 *
			 * The default resource is automatically created if it doesn't exist and serves as a
			 * safe fallback when requested resources cannot be found or loaded. This ensures the
			 * engine can continue running without null pointer crashes.
			 *
			 * For example, Texture2D's default is typically a 1x1 magenta texture.
			 *
			 * @return Shared pointer to the default resource (never null).
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getDefaultResource () noexcept
			{
				const Base::MutexLock scopeLock{m_resourcesAccess};

				return this->getDefaultResourceUnlocked();
			}

			/**
			 * @brief Returns a resource by name, loading it if necessary.
			 *
			 * This is the primary method for accessing resources. It handles the complete resource
			 * lifecycle transparently:
			 *
			 * **Loading Behavior:**
			 * - If already loaded: Returns immediately
			 * - If in store: Loads asynchronously (asyncLoad=true) or synchronously (asyncLoad=false)
			 * - If not found: Returns default resource and logs warning
			 *
			 * **Special Names:**
			 * - "Default": Returns the default resource directly
			 *
			 * **External Resources:**
			 * For external URL resources, automatically:
			 * 1. Checks local cache first
			 * 2. Downloads if not cached
			 * 3. Loads from cache after download
			 *
			 * @param resourceName Name of the resource to retrieve.
			 * @param asyncLoad True for asynchronous loading (default), false for synchronous.
			 * @return Shared pointer to the requested resource, or default resource if not found.
			 * @warning Returns default resource (not nullptr) if resource doesn't exist.
			 * @see getDefaultResource() For accessing the default resource
			 * @see createResource() To create new resources not in store
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @note Asynchronous loading returns immediately; check resource status() to monitor progress.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getResource (const std::string & resourceName, bool asyncLoad = true) noexcept
			{
				/* Declared BEFORE the lock: destroyed after it, so a synchronous load runs unlocked. */
				DeferredSyncLoad deferredSyncLoad{*this};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				if ( resourceName == Default )
				{
					return this->getDefaultResourceUnlocked();
				}

				/* Checks in loaded resources. */
				if ( auto loadedResource = this->findRequestedResource(resourceName); loadedResource != nullptr )
				{
					return loadedResource;
				}

				/* If not already loaded, check in store for loading. */
				if ( m_localStore == nullptr )
				{
					TraceWarning{resource_t::ClassId} <<
						"The store is empty, unable to get '" << resourceName << "' ! "
						"Use Resource::create() function instead.";

					return this->getDefaultResourceUnlocked();
				}

				const auto & resourceIt = m_localStore->find(resourceName);

				if ( resourceIt == m_localStore->cend() )
				{
					/* The resource is definitively not present. */
					TraceWarning{resource_t::ClassId} <<
						"The resource named '" << resourceName << "' doesn't exist ! "
						"Use Resource::create() function instead.";

					return this->getDefaultResourceUnlocked();
				}

				/* Returns the smart pointer to the future loaded resource. */
				return this->pushInLoadingQueue(resourceIt->second, asyncLoad, deferredSyncLoad);
			}

			/**
			 * @brief Returns an existing resource or creates a new unloaded one.
			 *
			 * Combines get and create operations: tries to load from store first, creates new if not found.
			 * Useful when you want a resource whether it exists or not.
			 *
			 * @param resourceName Name of the resource.
			 * @param resourceFlags Construction flags if creating new resource (default: 0).
			 * @param asyncLoad True for async loading if resource is in store (default: true).
			 * @return Shared pointer to existing or newly created unloaded resource.
			 * @see getResource() To only retrieve existing resources
			 * @see createResource() To only create new resources
			 * @see getOrCreateResource() To get existing or create AND initialize via custom function
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getOrCreateUnloadedResource (const std::string & resourceName, uint32_t resourceFlags = 0, bool asyncLoad = true) noexcept
			{
				/* Declared BEFORE the lock: destroyed after it, so a synchronous load runs unlocked. */
				DeferredSyncLoad deferredSyncLoad{*this};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				const auto alreadyLoadedResource = this->checkLoadedResource(resourceName, asyncLoad, deferredSyncLoad);

				if ( alreadyLoadedResource != nullptr )
				{
					return alreadyLoadedResource;
				}

				return this->createResourceUnlocked(resourceName, resourceFlags);
			}

			/**
			 * @brief Returns an existing resource or creates one via custom function (synchronous).
			 *
			 * If the resource doesn't exist, creates it and invokes the provided function to populate
			 * it. The function executes synchronously on the calling thread and must fully initialize
			 * the resource before returning.
			 *
			 * **Creation Function Requirements:**
			 * - Must call resource.enableManualLoading() before custom loading logic
			 * - Must end with resource.setManualLoadSuccess() or resource.load()
			 * - Must return true on success, false on failure
			 *
			 * @param resourceName Name of the resource.
			 * @param createFunction Lambda/function to populate the new resource: `bool(resource_t&)`
			 * @param resourceFlags Construction flags for new resource (default: 0).
			 * @return Shared pointer to resource on success, default resource on failure.
			 * @warning Returns default resource if creation function fails or is improperly implemented.
			 * @see getOrCreateResourceAsync() For asynchronous creation
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @note Function executes synchronously and blocks until complete.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getOrCreateResourceSync (const std::string & resourceName, const std::function< bool (resource_t & resource) > & createFunction, uint32_t resourceFlags = 0) noexcept
			{
				/* Declared BEFORE the lock: destroyed after it, so a synchronous load runs unlocked. */
				DeferredSyncLoad deferredSyncLoad{*this};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				const auto alreadyLoadedResource = this->checkLoadedResource(resourceName, false, deferredSyncLoad);

				if ( alreadyLoadedResource != nullptr )
				{
					return alreadyLoadedResource;
				}

				/* Creates a new resource. */
				const auto newResource = this->createResourceUnlocked(resourceName, resourceFlags);

				if ( newResource == nullptr )
				{
					return this->getDefaultResourceUnlocked();
				}

				/* NOTE: A resource the function refused or left unfinished is put in the Failed state (links released,
				 * owner ruling 2026-10-01), not left half-created in the container. */
				const auto failUnfinished = [&newResource] () noexcept {
					if ( const auto status = newResource->status(); status == Status::Unloaded || status == Status::Enqueuing || status == Status::ManualEnqueuing )
					{
						static_cast< void >(newResource->failLoading());
					}
				};

				if ( !createFunction(*newResource) )
				{
					TraceError{resource_t::ClassId} << "The manual loading function for resource '" << resourceName << "' has returned an error !";

					failUnfinished();

					return this->getDefaultResourceUnlocked();
				}

				switch ( newResource->status() )
				{
					case Status::Unloaded :
					case Status::Enqueuing :
					case Status::ManualEnqueuing :
						TraceError{resource_t::ClassId} <<
							"The manual resource '" << resourceName << "' is still in creation mode!"
							"A manual loading should ends with a call to ResourceTrait::setManualLoadSuccess() or ResourceTrait::load().";

						failUnfinished();

						return this->getDefaultResourceUnlocked();

					case Status::Failed :
						TraceError{resource_t::ClassId} << "The manual resource '" << resourceName << "' has failed to load!";

						return this->getDefaultResourceUnlocked();

					default :
						return newResource;
				}
			}

			/**
			 * @brief Returns an existing resource or creates one via custom function (asynchronous).
			 *
			 * Like getOrCreateResource(), but executes the creation function asynchronously in the
			 * thread pool. Returns immediately with a resource in Enqueuing/ManualEnqueuing state.
			 * Check resource.status() to monitor completion.
			 *
			 * **Creation Function Requirements:**
			 * - Same as getOrCreateResource()
			 * - Must be thread-safe (executes on worker thread)
			 *
			 * @param resourceName Name of the resource.
			 * @param createFunction Lambda/function to populate the new resource: `bool(resource_t&)`
			 * @param resourceFlags Construction flags for new resource (default: 0).
			 * @return Shared pointer to resource (may still be loading), or nullptr on failure.
			 * @warning Returns nullptr if manual loading mode cannot be enabled (name conflict).
			 * @warning ⚠️ LIFETIME: the creation function is COPIED and enqueued; it runs on a worker
			 * thread an arbitrary time later — after the caller's frame, and possibly after the caller
			 * OBJECT itself is gone. Capture everything BY VALUE (shared_ptr copies included): a `[&]`
			 * capture of a local, or of `this`, is a use-after-free that surfaces as a SIGSEGV inside
			 * ThreadPool::worker() long after the scene reported a successful load. Resolve dependent
			 * resources on the calling thread first — getResource() also returns immediately.
			 * @see getOrCreateResourceSync() For synchronous creation
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @note Returns immediately; loading occurs asynchronously in thread pool.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getOrCreateResource (const std::string & resourceName, const std::function< bool (resource_t & resource) > & createFunction, uint32_t resourceFlags = 0) noexcept
			{
				/* Declared BEFORE the lock: destroyed after it, so a synchronous load runs unlocked. */
				DeferredSyncLoad deferredSyncLoad{*this};

				const Base::MutexLock scopeLock{m_resourcesAccess};

				const auto alreadyLoadedResource = this->checkLoadedResource(resourceName, true, deferredSyncLoad);

				if ( alreadyLoadedResource != nullptr )
				{
					return alreadyLoadedResource;
				}

				/* Creates a new resource. */
				const auto newResource = this->createResourceUnlocked(resourceName, resourceFlags);

				if ( newResource == nullptr )
				{
					return this->getDefaultResourceUnlocked();
				}

				if ( !ServiceAccess::submitTask(m_primaryServices, m_tasks, [createFunction, newResource, guard = std::make_shared< ServiceAccess::DiscardedTaskGuard >(newResource, m_discardCount)] (const std::stop_token & stopToken) {
					guard->markRan();

					/* NOTE: The task's stop token rides the creation's completion chain (ResourceTrait::LoadStopScope). */
					const ResourceTrait::LoadStopScope stopScope{*newResource, stopToken};

					if ( createFunction(*newResource) ) {
						switch ( newResource->status() )
						{
							case Status::Unloaded :
							case Status::Enqueuing :
							case Status::ManualEnqueuing :
								TraceError{resource_t::ClassId} <<
									"The manual resource '" << newResource->name() << " is still in creation mode !"
									"A manual loading should ends with a call to ResourceTrait::setManualLoadSuccess() or ResourceTrait::load().";
								break;

							default :
								break;
						}
					}
					else
					{
						TraceError{resource_t::ClassId} << "The manual loading function has return an error !";
					}

					/* NOTE: A resource the function left unfinished, or refused before loading, is put in the Failed state:
					 * its parents (it was handed out before this task ran) are told and its links released (owner ruling
					 * 2026-10-01). It used to stay Unloaded forever, its parents waiting, the whole chain leaking. */
					if ( const auto status = newResource->status(); status == Status::Unloaded || status == Status::Enqueuing || status == Status::ManualEnqueuing )
					{
						static_cast< void >(newResource->failLoading());
					}
				}) )
				{
					/* NOTE: The refused task's guard already put the resource in the Failed state. */
					TraceError{resource_t::ClassId} << "The thread pool refused the manual creation of '" << newResource->name() << "' (stopping): it failed.";
				}

				return newResource;
			}

			/**
			 * @brief Returns the names of every resource known to the local store.
			 * @note Sorted, for a stable iteration order.
			 * @return std::vector< std::string >
			 */
			[[nodiscard]]
			std::vector< std::string >
			resourceNames () const noexcept
			{
				std::vector< std::string > names;

				if ( m_localStore != nullptr )
				{
					names.reserve(m_localStore->size());

					for ( const auto & name : std::views::keys(*m_localStore) )
					{
						names.emplace_back(name);
					}

					std::ranges::sort(names);
				}

				return names;
			}

			/**
			 * @brief Returns a randomly selected resource from the store.
			 *
			 * Selects a random resource from the available store entries using fast random number
			 * generation. Useful for randomized content systems, testing, or procedural generation.
			 *
			 * **Performance Note:**
			 * Uses O(n) iteration through the unordered_map to access random element. For frequent
			 * random access, consider caching the name list with resourceNames().
			 *
			 * @param asyncLoad True for asynchronous loading (default), false for synchronous.
			 * @return Shared pointer to randomly selected resource, or nullptr if store is empty.
			 * @see resourceNames() For getting all available resource names
			 * @note Thread-safe: locks m_resourcesAccess internally.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getRandomResource (bool asyncLoad = true) noexcept
			{
				if ( m_localStore == nullptr || m_localStore->empty() )
				{
					return nullptr;
				}

				/* NOTE: O(n) iteration through unordered_map is unavoidable without maintaining a separate key vector.
				 * The random index is in range [0, size-1] to avoid off-by-one errors. */
				const auto randomIndex = Base::Utility::quickRandom< size_t >(0, m_localStore->size() - 1);

				auto it = m_localStore->begin();
				std::advance(it, static_cast< std::ptrdiff_t >(randomIndex));

				return this->getResource(it->first, asyncLoad);
			}

		private:

			/** @copydoc EmEn::Base::ObserverTrait::onNotification() */
			bool
			onNotification (const ObservableTrait * observable, int notificationCode, const Base::Any & data) noexcept override
			{
				if ( ServiceAccess::isNetManagerObservable(observable) )
				{
					if ( notificationCode == ServiceAccess::fileDownloadedNotificationCode() )
					{
						const Base::MutexLock scopeLock{m_resourcesAccess};

						const auto * const downloadTicketPayload = Base::anyValue< int >(data, this->resourceClassId());

						if ( downloadTicketPayload == nullptr )
						{
							return true;
						}

						const auto & downloadTicket = *downloadTicketPayload;

						const auto [rangeBegin, rangeEnd] = m_externalResources.equal_range(downloadTicket);

						if ( rangeBegin != rangeEnd )
						{
							switch ( ServiceAccess::downloadStatus(m_primaryServices, downloadTicket) )
							{
								case Net::DownloadStatus::Pending :
								case Net::DownloadStatus::Transferring :
									/* Not terminal yet: keep the requests parked. */
									return true;

								case Net::DownloadStatus::Done :
								{
									const auto localFilepath = ServiceAccess::downloadedFilepath(m_primaryServices, downloadTicket);

									for ( auto requestIt = rangeBegin; requestIt != rangeEnd; ++requestIt )
									{
										auto request = requestIt->second;

										request.setDownloadProcessed(localFilepath);

										if ( m_verboseEnabled )
										{
											TraceSuccess{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << request.baseInformation().name() << "' is downloaded, loading it ...";
										}

										/* Enqueue the resource loading in the thread pool. */
										if ( !this->submitLoadingTask(request) )
										{
											TraceError{resource_t::ClassId} << "The thread pool refused to load '" << request.baseInformation().name() << "' (stopping): it failed.";
										}
									}
								}
									break;

								case Net::DownloadStatus::Error :
									for ( auto requestIt = rangeBegin; requestIt != rangeEnd; ++requestIt )
									{
										TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << requestIt->second.baseInformation().name() << "' failed to download.";

										requestIt->second.setDownloadFailed();

										this->failResource(requestIt->second);
									}
									break;
							}

							m_externalResources.erase(rangeBegin, rangeEnd);
						}
					}

					return true;
				}

				/* We don't know who is sending this message,
				 * so we stop listening. */
				Tracer::warning(resource_t::ClassId, "Unknown notification, stop listening to this sender.");

				return false;
			}

			/**
			 * @brief Returns a resource this container holds, for a caller which asks for it by its name.
			 * @note What a purge left is wanted again once asked for, even when nobody holds it yet (a preload for the next
			 * scene): unloadSurvivors() no longer touches it.
			 * @param resourceName A reference to a string.
			 * @return std::shared_ptr< resource_t > nullptr when the container does not hold it.
			 * @pre Caller must hold m_resourcesAccess lock.
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			findRequestedResource (const std::string & resourceName) noexcept EMEN_REQUIRES(m_resourcesAccess)
			{
				const auto resourceIt = m_resources.find(resourceName);

				if ( resourceIt == m_resources.end() )
				{
					return nullptr;
				}

				if ( !m_survivors.empty() )
				{
					m_survivors.erase(resourceName);
				}

				return resourceIt->second;
			}

			/**
			 * @brief Internal: Creates a new resource without locking the mutex.
			 *
			 * Private version of createResource() for use in contexts where the mutex is already
			 * locked. Prevents deadlock in methods that need to create resources while holding
			 * m_resourcesAccess.
			 *
			 * @param resourceName Unique name for the new resource.
			 * @param resourceFlags Resource-specific construction flags.
			 * @return Shared pointer to the newly created resource, or nullptr on failure.
			 * @pre Caller must hold m_resourcesAccess lock.
			 * @warning Not thread-safe: caller must ensure proper locking.
			 * @see createResource() Thread-safe public version
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			createResourceUnlocked (const std::string & resourceName, uint32_t resourceFlags) noexcept EMEN_REQUIRES(m_resourcesAccess)
			{
				if ( resourceName == Default )
				{
					TraceError{resource_t::ClassId} << Default << "' as resource name is a reserved key !";

					return nullptr;
				}

				/* First, check in store if the resource exists. */
				if ( m_localStore != nullptr && m_localStore->contains(resourceName) )
				{
					TraceWarning{resource_t::ClassId} <<
						resource_t::ClassId << " resource named '" << resourceName << "' already exists in local store ! "
						"Use get() function instead.";

					return nullptr;
				}

				/* Checks in loaded resources. */
				if ( auto loadedResource = this->findRequestedResource(resourceName); loadedResource != nullptr )
				{
					TraceWarning{resource_t::ClassId} <<
						resource_t::ClassId << " resource named '" << resourceName << "' already exists in loaded resources ! "
						"Use getResource() function instead.";

					return loadedResource;
				}

				auto result = m_resources.emplace(resourceName, std::make_shared< resource_t >(m_serviceProvider, resourceName, resourceFlags));

				if ( !result.second )
				{
					TraceFatal{resource_t::ClassId} <<
						"Unable to get " << resource_t::ClassId << " resource named '" << resourceName << "' into the map. "
						"This should never happens !";

					return nullptr;
				}

				if ( !result.first->second->enableManualLoading() )
				{
					return nullptr;
				}

				return result.first->second;
			}

			/**
			 * @brief Internal: Returns the default resource without locking the mutex.
			 *
			 * Private version of getDefaultResource() for use in contexts where the mutex is already
			 * locked. Creates the default resource on first access if it doesn't exist.
			 *
			 * @return Shared pointer to the default resource (never null).
			 * @pre Caller must hold m_resourcesAccess lock.
			 * @warning Not thread-safe: caller must ensure proper locking.
			 * @see getDefaultResource() Thread-safe public version
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			getDefaultResourceUnlocked () noexcept EMEN_REQUIRES(m_resourcesAccess)
			{
				/* Checks in loaded resources. */
				if ( auto loadedResource = this->findRequestedResource(Default); loadedResource != nullptr )
				{
					return loadedResource;
				}

				/* Creates and load the resource. */
				auto defaultResource = std::make_shared< resource_t >(m_serviceProvider, Default);

				if ( !defaultResource->load() )
				{
					TraceFatal{resource_t::ClassId} << "The default resource '" << resource_t::ClassId << "' can't be loaded !";

					return nullptr;
				}

				/* Save the resource in a smart pointer and return it. */
				auto result = m_resources.emplace(
					std::piecewise_construct,
					std::forward_as_tuple(Default),
					std::forward_as_tuple(defaultResource)
				);

				if ( !result.second )
				{
					return nullptr;
				}

				return defaultResource;
			}

			/**
			 * @brief Internal: Checks for existing resource or queues it for loading.
			 *
			 * Helper method that checks loaded resources first, then queries the store and
			 * initiates loading if found. Used by methods like getOrCreateUnloadedResource() that need
			 * to check existence before creating.
			 *
			 * @param resourceName Name of the resource to check/load.
			 * @param asyncLoad True for asynchronous loading, false for synchronous.
			 * @return Shared pointer to resource if found/loading, nullptr if not in store.
			 * @pre Caller must hold m_resourcesAccess lock.
			 * @warning Not thread-safe: caller must ensure proper locking.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			checkLoadedResource (const std::string & resourceName, bool asyncLoad, DeferredSyncLoad & deferredSyncLoad) noexcept EMEN_REQUIRES(m_resourcesAccess)
			{
				if ( resourceName == Default )
				{
					return this->getDefaultResourceUnlocked();
				}

				/* Checks in loaded resources. */
				if ( auto loadedResource = this->findRequestedResource(resourceName); loadedResource != nullptr )
				{
					return loadedResource;
				}

				/* If not already loaded, check in store for loading. */
				if ( m_localStore != nullptr )
				{
					if ( const auto resourceIt = m_localStore->find(resourceName); resourceIt != m_localStore->cend() )
					{
						/* ⚠️ This used to pass !asyncLoad — the two other call sites pass it
						 * unchanged — so getOrCreateResource() loaded synchronously and
						 * getOrCreateResourceSync() asynchronously. */
						return this->pushInLoadingQueue(resourceIt->second, asyncLoad, deferredSyncLoad);
					}
				}

				return nullptr;
			}


			/**
			 * @brief Internal: Enqueues a resource for loading.
			 *
			 * Creates a LoadingRequest and either:
			 * - For external resources: submits download request or uses cache
			 * - For local/direct resources: enqueues loading task in thread pool (async) or loads directly (sync)
			 *
			 * Handles the complete resource loading pipeline including cache checks for external resources.
			 *
			 * @param baseInformation Resource metadata from the store.
			 * @param asyncLoad True for asynchronous loading, false for synchronous.
			 * @return Shared pointer to the resource being loaded, or nullptr on failure.
			 * @pre Caller must hold m_resourcesAccess lock.
			 * @warning Not thread-safe: caller must ensure proper locking.
			 * @version 0.8.35
			 */
			[[nodiscard]]
			std::shared_ptr< resource_t >
			pushInLoadingQueue (const BaseInformation & baseInformation, bool asyncLoad, DeferredSyncLoad & deferredSyncLoad) noexcept EMEN_REQUIRES(m_resourcesAccess)
			{
				const auto & name = baseInformation.name();

				/* 1. Check if a resource is not already in the loading queue ... */
				if ( auto loadedResource = this->findRequestedResource(name); loadedResource != nullptr )
				{
					if ( m_verboseEnabled )
					{
						TraceInfo{resource_t::ClassId} << "Resource (" << resource_t::ClassId << ") '" << name << "' is already in the loading queue.";
					}

					return loadedResource;
				}

				/* Creates a new resource in the loading queue. */
				auto result = m_resources.emplace(
					std::piecewise_construct,
					std::forward_as_tuple(name),
					std::forward_as_tuple(new resource_t(m_serviceProvider, name, 0))
				);

				if ( !result.second )
				{
					TraceError{resource_t::ClassId} << "Unable to create the resource (" << resource_t::ClassId << ") '" << name << "' !";

					return nullptr;
				}

				/* Gets a reference to the smart pointer of the new resource. */
				auto & newResource = result.first->second;

				LoadingRequest request{baseInformation, newResource};

				if ( asyncLoad )
				{
					/* NOTE: Check if we need to download the resource first. */
					if ( baseInformation.sourceType() == SourceType::ExternalData )
					{
						const auto ticket = ServiceAccess::startDownload(m_primaryServices, request);

						if ( ticket == ServiceAccess::DownloadNotStarted )
						{
							TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << name << "' cannot be downloaded, it fails.";

							this->failResource(request);

							return newResource;
						}

						/* NOTE: A cached URL completes the same way as a fresh one — through the
						 * FileDownloaded notification of that ticket, on the next main-loop cycle.
						 * Several resources may share a ticket (same URL), hence the multimap. */
						m_externalResources.emplace(ticket, request);
					}
					else
					{
						/* Enqueue the resource loading into the thread pool. */
						if ( !this->submitLoadingTask(request) )
						{
							TraceError{resource_t::ClassId} << "The thread pool refused to load '" << name << "' (stopping): it failed.";
						}
					}
				}
				else if ( baseInformation.sourceType() == SourceType::ExternalData )
				{
					/* There is no synchronous download path: loading this request would reach
					 * loadingTask()'s "should be downloaded first" branch and leave the resource
					 * in a non-terminal state forever. Fail it here, explicitly. */
					TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << name << "' comes from an URL and cannot be loaded synchronously; ask for it asynchronously.";

					this->failResource(request);
				}
				else
				{
					newResource->setDirectLoadingHint();

					/* Runs on this thread, but only once the caller released m_resourcesAccess. */
					deferredSyncLoad.set(request);
				}

				return newResource;
			}

			/**
			 * @brief Puts a resource that cannot be loaded into its terminal Failed state.
			 * @note The fail-safe contract: observers receive LoadFailed and consumers get the
			 * default resource, exactly as for a local file that fails to parse.
			 * @param request The loading request whose resource fails.
			 */
			void
			failResource (const LoadingRequest & request) noexcept
			{
				if ( !request.resource()->failLoading() )
				{
					TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << request.baseInformation().name() << "' could not be put in the Failed state (already loading or loaded).";
				}

				this->notify(LoadingProcessFinished);
			}

			/**
			 * @brief Submits loadingTask() to the thread pool, owned by the container's group.
			 * @note A task that never runs (refused, or discarded by the container's stop) fails its resource through its
			 * DiscardedTaskGuard and notifies nothing (the container may be gone by then).
			 * @param request The loading request (copied into the task).
			 * @return bool False when the task was refused (its resource is failed already).
			 */
			[[nodiscard]]
			bool
			submitLoadingTask (const LoadingRequest & request) noexcept
			{
				/* NOTE: `this` is safe: the container owns the task (m_tasks, destroyed first), and its stop waits for it. */
				return ServiceAccess::submitTask(m_primaryServices, m_tasks, [this, request, guard = std::make_shared< ServiceAccess::DiscardedTaskGuard >(request.resource(), m_discardCount)] (const std::stop_token & stopToken) {
					guard->markRan();

					/* NOTE: The task's stop token rides the load's completion chain (ResourceTrait::LoadStopScope). */
					const ResourceTrait::LoadStopScope stopScope{*request.resource(), stopToken};

					this->loadingTask(request);
				});
			}

			/**
			 * @brief Internal: Worker task that performs the actual resource loading.
			 *
			 * This method runs either on a thread pool worker (async) or the calling thread (sync).
			 * It dispatches to the appropriate resource loading method based on source type and
			 * emits observable notifications for monitoring.
			 *
			 * **Observable Notifications:**
			 * - Emits LoadingProcessStarted before loading
			 * - Emits ResourceLoaded on success (with resource pointer as data)
			 * - Emits LoadingProcessFinished after completion (regardless of result)
			 *
			 * @param request LoadingRequest object (passed by value for thread safety).
			 * @note Handles LocalData (file paths), DirectData (JSON), but NOT ExternalData (must be downloaded first).
			 * @warning ExternalData sources trigger an error if called before download completes.
			 * @version 0.8.35
			 */
			void
			loadingTask (const LoadingRequest & request) noexcept
			{
				/* Notify the beginning of a loading process. */
				this->notify(LoadingProcessStarted);

				const auto & infos = request.baseInformation();

				/* NOTE: A released CPU copy is reloaded from this entry (docs/subsystems/resources/03 § CPU Copies). */
				request.resource()->setLocalDataSource(infos);

				auto success = false;

				/* Load the local resource and send a notification when finished. */
				switch ( infos.sourceType() )
				{
					/* This is a local file, so we load it by using a filepath. */
					case SourceType::LocalData :
						if ( m_verboseEnabled )
						{
							TraceInfo{resource_t::ClassId} << "Loading the resource (" << resource_t::ClassId << ") '" << infos.name() << "'... [CONTAINER]";
						}

						if ( const auto filepath = infos.dataString(); filepath.has_value() )
						{
							success = request.resource()->load(Base::IO::u8path(*filepath));
						}
						else
						{
							TraceError{resource_t::ClassId} << "The local resource '" << infos.name() << "' has no file path ! [CONTAINER]";
						}
						break;

					/* This is direct data with a JsonCPP way of representing the data. */
					case SourceType::DirectData :
						if ( m_verboseEnabled )
						{
							TraceInfo{resource_t::ClassId} << "Loading the resource (" << resource_t::ClassId << ") '" << infos.name() << "'... [CONTAINER]";
						}

						success = request.resource()->load(infos.data());
						break;

					/* This should never happen! ExternalData must be processed before. */
					case SourceType::ExternalData :
						TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << infos.name() << "' should be downloaded first. Unable to load it ! [CONTAINER]";
						break;

					/* This should never happen! Undefined is a bug. */
					case SourceType::Undefined :
						TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << infos.name() << "' information are invalid. Unable to load it ! [CONTAINER]";
						break;
				}

				if ( success )
				{
					if ( m_verboseEnabled )
					{
						TraceSuccess{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << infos.name() << "' is loaded. [CONTAINER]";
					}

					/* NOTE: LoadingRequest stores the polymorphic base, but observers expect the
					 * concrete resource pointer in the notification payload. The downcast is safe:
					 * the request was built from a std::shared_ptr< resource_t > by this container. */
					this->notify(ResourceLoaded, static_cast< resource_t * >(request.resource().get()));
				}
				else if ( !request.resource()->loadAbandoned() )
				{
					/* NOTE: Not for a load the stop cut short (ResourceTrait::loadAbandoned()): it is no failure to report. */
					TraceError{resource_t::ClassId} << "The resource (" << resource_t::ClassId << ") '" << infos.name() << "' failed to load ! [CONTAINER]";
				}

				/* Notify the end of the loading process. */
				this->notify(LoadingProcessFinished);
			}

			PrimaryServices & m_primaryServices;													 ///< Core engine services (threading, networking, filesystem).
			AbstractServiceProvider & m_serviceProvider;										  ///< Service provider for resource loading operations.
			std::shared_ptr< std::unordered_map< std::string, BaseInformation > > m_localStore;  ///< Shared store of available resource metadata (name -> BaseInformation).
			std::unordered_map< std::string, std::shared_ptr< resource_t > > m_resources EMEN_GUARDED_BY(m_resourcesAccess);		///< Map of loaded resources (name -> resource).
			std::unordered_multimap< int, LoadingRequest > m_externalResources EMEN_GUARDED_BY(m_resourcesAccess);				 ///< Parked download requests (ticket -> request; several resources may share a URL).
			std::unordered_map< std::string, std::weak_ptr< resource_t > > m_survivors EMEN_GUARDED_BY(m_resourcesAccess);	///< What the last purge left and nobody asked for since (name -> resource).
			mutable Base::Mutex m_resourcesAccess;												 ///< Mutex protecting m_resources, m_externalResources and m_survivors.
			/* NOTE: Shared with the DiscardedTaskGuards: they count the loads the stop cancelled (stopBackgroundWork() reports
			 * them in one line). */
			std::shared_ptr< std::atomic< size_t > > m_discardCount{std::make_shared< std::atomic< size_t > >(0)};
			bool m_verboseEnabled{false};														 ///< Verbose logging flag for detailed trace output.
			/* NOTE: LAST (Ave Robustus II): the loading tasks and the manual creations read the members above through
			 * `this`; destroyed first, the group stops them and waits for the running ones. */
			Base::TaskGroup m_tasks;															 ///< The container's own loading tasks.
	};
}

/*
 * src/Saphir/ShaderSourceWatcher.hpp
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
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <vector>

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Saphir
{
	class ShaderSource;

	/**
	 * @brief Reads the shader files in use again when they change: on demand, and from a thread of its own once started.
	 * @note Only the files of the living sources are looked at, by their date and size: nothing is watched in the store
	 * itself, and the same code runs on every OS and every file system.
	 */
	class EMEN_API ShaderSourceWatcher final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderSourceWatcher"};

			/** @brief The time between two looks at the files. */
			static constexpr std::chrono::milliseconds Period{500};

			/** @brief The outcome of a pass over the sources. */
			struct Report
			{
				size_t sourceCount{0}; ///< The living sources.
				size_t updatedCount{0};
				std::vector< std::string > errors; ///< One per refused source.
			};

			/** @brief Constructs a watcher without a thread. */
			ShaderSourceWatcher () noexcept = default;

			/** @brief Copy constructor. */
			ShaderSourceWatcher (const ShaderSourceWatcher & copy) noexcept = delete;

			/** @brief Move constructor. */
			ShaderSourceWatcher (ShaderSourceWatcher && copy) noexcept = delete;

			/** @brief Copy assignment. @return ShaderSourceWatcher & */
			ShaderSourceWatcher & operator= (const ShaderSourceWatcher & copy) noexcept = delete;

			/** @brief Move assignment. @return ShaderSourceWatcher & */
			ShaderSourceWatcher & operator= (ShaderSourceWatcher && copy) noexcept = delete;

			/** @brief Stops the thread and joins it. */
			~ShaderSourceWatcher () = default;

			/**
			 * @brief Starts the thread. Nothing happens when it already runs.
			 * @param onUpdate Called by the thread, without a lock, when sources have a new version. It outlives the thread.
			 * @return bool False when the system refused the thread.
			 */
			[[nodiscard]]
			bool start (std::function< void () > onUpdate) noexcept;

			/** @brief Stops the thread and joins it. The sources stay known. */
			void stop () noexcept;

			/**
			 * @brief Adds a source, for as long as someone else holds it.
			 * @note Thread-safe.
			 * @param source The source.
			 */
			void add (const std::shared_ptr< ShaderSource > & source) noexcept;

			/**
			 * @brief Reads every living source again, whatever the dates of its files.
			 * @note Thread-safe.
			 * @return Report
			 */
			Report reloadAll () noexcept;

		private:

			/** @brief Returns the living sources and forgets the others. */
			[[nodiscard]]
			std::vector< std::shared_ptr< ShaderSource > > livingSources () noexcept;

			/** @brief Reads one source again and traces the outcome. */
			static void reload (ShaderSource & source, Report & report) noexcept;

			/** @brief The body of the thread. */
			void run (const std::stop_token & stopToken, const std::function< void () > & onUpdate) noexcept;

			Base::Mutex m_sourcesAccess; ///< Never held while a file is read.
			std::vector< std::weak_ptr< ShaderSource > > m_sources EMEN_GUARDED_BY(m_sourcesAccess);
			std::condition_variable_any m_wakeUp; ///< Only the stop request wakes the thread before the period.
			Base::Mutex m_wakeUpAccess;
			/* NOTE: Last: stopped and joined before what it uses is destroyed. */
			Base::Thread m_thread;
	};
}

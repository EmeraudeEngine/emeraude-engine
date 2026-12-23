/*
 * src/Saphir/ShaderSource.hpp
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
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/* Local inclusions for usages. */
#include "Mutex.hpp"
#include "ThreadSafety.hpp"

namespace EmEn::Saphir
{
	/**
	 * @brief A GLSL file of the shader store, assembled with the files it includes, that can be read again while in use.
	 *
	 * A path is relative to the shader store of the data directories; the first directory that holds the file wins. The
	 * paths under `Emeraude/` are reserved for the files embedded in the engine: a store cannot provide nor replace one.
	 *
	 * @note Thread-safe. content() gives an immutable text that stays valid whatever happens to this object.
	 * @see EmEn::Base::SourceIncludeResolver
	 */
	class EMEN_API ShaderSource final
	{
		public:

			/** @brief The shader store, in a data directory. */
			static constexpr auto StoreDirectory{"data-stores/Shaders"};
			/** @brief The beginning of the paths of the embedded files. */
			static constexpr std::string_view EmbeddedPrefix{"Emeraude/"};

			/** @brief One assembled version of the source. */
			struct Content
			{
				std::string code; ///< Never empty for a valid version.
				size_t hash{0}; ///< Of the code, includes expanded: what a program key takes.
			};

			/** @brief The outcome of a reading. */
			enum class ReadResult : uint8_t
			{
				Unchanged, ///< The files give the same text.
				Updated, ///< A new version is in use.
				Refused ///< The files are not usable: the version in use, if any, is kept. See lastError().
			};

			/**
			 * @brief Constructs a source without content. Call read().
			 * @param path The path of the file in the store.
			 * @param dataDirectories The data directories, the first one having the priority.
			 */
			ShaderSource (std::string path, const std::vector< std::filesystem::path > & dataDirectories) noexcept;

			/**
			 * @brief Reads the files again, whatever their dates.
			 * @return ReadResult
			 */
			ReadResult read () noexcept;

			/**
			 * @brief Returns whether a file changed since the last read(), and is no longer being written.
			 * @note A change is reported once the files are found identical by two successive calls: many editors empty a file
			 * before they write it. A file that could not be read counts as changed as soon as it can be: its date and its size
			 * stay the ones already seen.
			 * @return bool
			 */
			[[nodiscard]]
			bool isOutdated () noexcept;

			/**
			 * @brief Returns the version in use.
			 * @return std::shared_ptr< const Content > nullptr as long as no reading succeeded.
			 */
			[[nodiscard]]
			std::shared_ptr< const Content > content () const noexcept;

			/**
			 * @brief Returns why the last read() was refused, empty when it was not.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string lastError () const noexcept;

			/**
			 * @brief Returns the number of versions so far: a user compares it with the one it built from.
			 * @return uint32_t 0 as long as no reading succeeded.
			 */
			[[nodiscard]]
			uint32_t
			revision () const noexcept
			{
				return m_revision.load(std::memory_order_acquire);
			}

			/**
			 * @brief Returns the path of the file in the store.
			 * @return const std::string &
			 */
			[[nodiscard]]
			const std::string &
			path () const noexcept
			{
				return m_path;
			}

		private:

			/** @brief What tells a version of a file from another. A missing file has the default values. */
			struct FileStamp
			{
				std::filesystem::file_time_type time;
				uintmax_t size{0};
				bool exists{false};

				[[nodiscard]]
				bool operator== (const FileStamp & operand) const noexcept = default;
			};

			/** @brief A file the last reading asked for, found or not: creating a missing one is a change too. */
			struct WatchedFile
			{
				std::string path;
				FileStamp stamp;
				bool isUnread{false}; ///< It exists but could not be read (Windows: another process holds it).
			};

			/** @brief Returns the location of a store file, in the first data directory that has it. */
			[[nodiscard]]
			std::optional< std::filesystem::path > locate (const std::string & path) const noexcept;

			/** @brief Returns the current stamp of a store file. */
			[[nodiscard]]
			FileStamp stampOf (const std::string & path) const noexcept;

			/** @brief Returns the content of an embedded or of a store file; nothing when it cannot be used. */
			[[nodiscard]]
			std::optional< std::string > readFile (const std::string & path) const noexcept;

			const std::string m_path;
			std::vector< std::filesystem::path > m_storeDirectories; ///< Constant after the construction.
			mutable Base::Mutex m_readAccess; ///< Held for a whole reading: one at a time. Taken before m_contentAccess.
			std::vector< WatchedFile > m_watchedFiles EMEN_GUARDED_BY(m_readAccess);
			std::vector< FileStamp > m_pendingStamps EMEN_GUARDED_BY(m_readAccess); ///< A change seen once, empty when there is none.
			mutable Base::Mutex m_contentAccess;
			std::shared_ptr< const Content > m_content EMEN_GUARDED_BY(m_contentAccess);
			std::string m_lastError EMEN_GUARDED_BY(m_contentAccess);
			std::atomic_uint32_t m_revision{0};
	};
}

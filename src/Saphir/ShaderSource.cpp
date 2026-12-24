/*
 * src/Saphir/ShaderSource.cpp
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

#include "ShaderSource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <ranges>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "Hash/FNV1a.hpp"
#include "IO/IO.hpp"
#include "Mutex.hpp"
#include "SourceIncludeResolver.hpp"

namespace EmEn::Saphir
{
	using namespace Base;

	namespace
	{
		/** @brief A GLSL file embedded in the engine. */
		struct EmbeddedFile
		{
			std::string_view path; ///< Starts with ShaderSource::EmbeddedPrefix.
			std::string_view code;
		};

		/**
		 * @brief Returns the GLSL files the engine embeds.
		 * @note None yet: the library comes with the materials and the effects written as files (docs/saphir-v2-proposal.md § 7,
		 * lots 3 and 4). To add one, make this span view a static constexpr array.
		 */
		[[nodiscard]]
		std::span< const EmbeddedFile >
		embeddedFiles () noexcept
		{
			return {};
		}

		/* NOTE: The compiler accepts a resource the pipeline layout does not have, and the driver then reads anything. */
		constexpr std::array RefusedWords{
			SourceIncludeResolver::RefusedWord{.word = "layout", .reason = "the engine declares the inputs, the outputs and the resources, from the JSON definition"}
		};
	}

	ShaderSource::ShaderSource (std::string path, const std::vector< std::filesystem::path > & dataDirectories) noexcept
		: m_path{std::move(path)}
	{
		m_storeDirectories.reserve(dataDirectories.size());

		for ( const auto & directory : dataDirectories )
		{
			m_storeDirectories.emplace_back(directory / StoreDirectory);
		}
	}

	std::optional< std::filesystem::path >
	ShaderSource::locate (const std::string & path) const noexcept
	{
		if ( path.starts_with(EmbeddedPrefix) )
		{
			return std::nullopt;
		}

		for ( const auto & directory : m_storeDirectories )
		{
			/* NOTE: The resolver confined the path already; this keeps the function safe by itself. */
			auto filepath = IO::confinedPath(directory, IO::u8path(path));

			if ( filepath && IO::fileExists(*filepath) )
			{
				return filepath;
			}
		}

		return std::nullopt;
	}

	ShaderSource::FileStamp
	ShaderSource::stampOf (const std::string & path) const noexcept
	{
		const auto filepath = this->locate(path);

		if ( !filepath )
		{
			return {};
		}

		std::error_code timeError;
		std::error_code sizeError;

		const auto time = std::filesystem::last_write_time(*filepath, timeError);
		const auto size = std::filesystem::file_size(*filepath, sizeError);

		if ( timeError || sizeError )
		{
			return {};
		}

		return {.time = time, .size = size, .exists = true};
	}

	std::optional< std::string >
	ShaderSource::readFile (const std::string & path) const noexcept
	{
		if ( path.starts_with(EmbeddedPrefix) )
		{
			const auto files = embeddedFiles();
			const auto fileIt = std::ranges::find(files, path, &EmbeddedFile::path);

			return fileIt == files.end() ? std::nullopt : std::optional{std::string{fileIt->code}};
		}

		const auto filepath = this->locate(path);

		if ( !filepath )
		{
			return std::nullopt;
		}

		std::ifstream file;

		if ( !IO::openInputFile(*filepath, file) )
		{
			return std::nullopt;
		}

		/* NOTE: -1 when the size is unknown (a pseudo-file). One byte above the limit is enough for the resolver to refuse the
		 * file by name, without reading all of it. */
		const auto fileSize = IO::fileSizeFromStream(file);

		if ( fileSize < 0 )
		{
			return std::nullopt;
		}

		std::string text(static_cast< size_t >(std::min(static_cast< uintmax_t >(fileSize), static_cast< uintmax_t >(SourceIncludeResolver::MaxFileSize) + 1U)), '\0');

		if ( !text.empty() && !file.read(text.data(), static_cast< std::streamsize >(text.size())) )
		{
			return std::nullopt;
		}

		return text;
	}

	ShaderSource::ReadResult
	ShaderSource::read () noexcept
	{
		const MutexLock readLock{m_readAccess};

		std::vector< WatchedFile > askedFiles;
		std::string error;

		auto result = SourceIncludeResolver::resolve(m_path, [&] (const std::string & path) {
			/* NOTE: The stamp is taken before the content: a file written in between is seen as changed. */
			const auto stamp = this->stampOf(path);
			auto text = this->readFile(path);

			askedFiles.emplace_back(WatchedFile{.path = path, .stamp = stamp, .isUnread = stamp.exists && !text});

			return text;
		}, error, RefusedWords);

		/* NOTE: On a refusal too: the correction may come from any file that was asked for, the missing one included. */
		m_watchedFiles = std::move(askedFiles);
		m_pendingStamps.clear();

		const MutexLock contentLock{m_contentAccess};

		m_lastError = std::move(error);

		if ( !result )
		{
			return ReadResult::Refused;
		}

		const auto hash = static_cast< size_t >(Hash::FNV1a(result->code));

		if ( m_content != nullptr && m_content->hash == hash && m_content->code == result->code )
		{
			return ReadResult::Unchanged;
		}

		m_content = std::make_shared< const Content >(Content{.code = std::move(result->code), .hash = hash});
		m_revision.fetch_add(1, std::memory_order_release);

		return ReadResult::Updated;
	}

	bool
	ShaderSource::isOutdated () noexcept
	{
		const MutexLock lock{m_readAccess};

		std::vector< FileStamp > stamps;
		stamps.reserve(m_watchedFiles.size());

		auto changed = false;

		for ( const auto & file : m_watchedFiles )
		{
			const auto & stamp = stamps.emplace_back(this->stampOf(file.path));

			changed = changed || stamp != file.stamp || (file.isUnread && this->readFile(file.path));
		}

		if ( !changed )
		{
			m_pendingStamps.clear();

			return false;
		}

		if ( stamps == m_pendingStamps )
		{
			return true;
		}

		m_pendingStamps = std::move(stamps);

		return false;
	}

	std::shared_ptr< const ShaderSource::Content >
	ShaderSource::content () const noexcept
	{
		const MutexLock lock{m_contentAccess};

		return m_content;
	}

	std::string
	ShaderSource::lastError () const noexcept
	{
		const MutexLock lock{m_contentAccess};

		return m_lastError;
	}
}

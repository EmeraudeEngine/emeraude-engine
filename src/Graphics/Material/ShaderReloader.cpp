/*
 * src/Graphics/Material/ShaderReloader.cpp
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

#include "ShaderReloader.hpp"

/* STL inclusions. */
#include <atomic>
#include <functional>
#include <stop_token>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Mutex.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/ShaderSource.hpp"
#include "Saphir/Types.hpp"
#include "ShaderResource.hpp"
#include "ThreadPool.hpp"
#include "ThreadSafety.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Material
{
	using namespace Base;
	using namespace Saphir;

	/** @brief The compilation of one version for one material: the only thing its task writes. */
	struct ShaderReloader::Build final
	{
		enum class State : uint8_t
		{
			Running,
			Compiled,
			Refused,
			Abandoned ///< Not tried: the engine stops.
		};

		explicit
		Build (std::shared_ptr< const ShaderSource::Content > version) noexcept
			: content{std::move(version)}
		{

		}

		const std::shared_ptr< const ShaderSource::Content > content;
		std::atomic< State > state{State::Running};
	};

	/** @brief A material held for the time of an update, with its compilation. */
	struct ShaderReloader::Work final
	{
		std::shared_ptr< ShaderResource > material;
		std::shared_ptr< Build > build;
		ShaderFile file{ShaderFile::Surface};
	};

	struct ShaderReloader::Registry final
	{
		struct Entry final
		{
			uint64_t id{0};
			std::weak_ptr< ShaderResource > material;
			std::shared_ptr< ShaderSource > source;
			std::shared_ptr< Build > build; ///< The compilation in progress, if any.
			uint32_t revision{0}; ///< The last version tried.
			ShaderFile file{ShaderFile::Surface}; ///< Which file of the material the source is.
		};

		Mutex access;
		std::vector< Entry > entries EMEN_GUARDED_BY(access);
		uint64_t nextId EMEN_GUARDED_BY(access){0};
	};

	ShaderReloader::ShaderReloader (ShaderManager & shaderManager) noexcept
		: m_shaderManager{shaderManager},
		m_registry{std::make_shared< Registry >()},
		m_builds{std::make_unique< TaskGroup >()}
	{

	}

	ShaderReloader::~ShaderReloader () = default;

	ScopedRegistration
	ShaderReloader::add (const std::shared_ptr< ShaderResource > & material, const std::shared_ptr< ShaderSource > & source, uint32_t revision, ShaderFile file) noexcept
	{
		if ( material == nullptr || source == nullptr )
		{
			return {};
		}

		const MutexLock lock{m_registry->access};

		const auto id = m_registry->nextId++;

		m_registry->entries.emplace_back(Registry::Entry{.id = id, .material = material, .source = source, .build = nullptr, .revision = revision, .file = file});

		return ScopedRegistration{[weakRegistry = std::weak_ptr{m_registry}, id] {
			if ( const auto registry = weakRegistry.lock(); registry != nullptr )
			{
				const MutexLock registryLock{registry->access};

				std::erase_if(registry->entries, [id] (const auto & entry) {
					return entry.id == id;
				});
			}
		}};
	}

	void
	ShaderReloader::update (ThreadPool * threadPool) noexcept
	{
		if ( threadPool == nullptr || m_builds == nullptr )
		{
			return;
		}

		/* NOTE: The materials are held here, and released once the registry is free: the last owner of one runs its
		 * destructor, which takes it. */
		std::vector< Work > finished;
		std::vector< Work > started;

		this->collect(finished, started);
		this->give(finished);
		this->compile(started, *threadPool);
	}

	void
	ShaderReloader::collect (std::vector< Work > & finished, std::vector< Work > & started) noexcept
	{
		const MutexLock lock{m_registry->access};

		for ( auto & entry : m_registry->entries )
		{
			if ( entry.build != nullptr )
			{
				if ( entry.build->state.load(std::memory_order_acquire) == Build::State::Running )
				{
					continue;
				}

				if ( auto material = entry.material.lock(); material != nullptr )
				{
					finished.emplace_back(Work{.material = std::move(material), .build = entry.build, .file = entry.file});
				}

				entry.build.reset();
			}

			/* NOTE: The number first: a version read in between is given again, never missed. */
			const auto revision = entry.source->revision();

			if ( revision == entry.revision )
			{
				continue;
			}

			entry.revision = revision;

			auto content = entry.source->content();

			if ( auto material = entry.material.lock(); material != nullptr && content != nullptr )
			{
				entry.build = std::make_shared< Build >(std::move(content));

				started.emplace_back(Work{.material = std::move(material), .build = entry.build, .file = entry.file});
			}
		}
	}

	void
	ShaderReloader::give (const std::vector< Work > & finished) noexcept
	{
		bool isChanged = false;

		for ( const auto & [material, build, file] : finished )
		{
			switch ( build->state.load(std::memory_order_acquire) )
			{
				case Build::State::Compiled :
					material->takeVersion(file, build->content);

					isChanged = true;

					TraceInfo{ClassId} << "The shader material '" << material->name() << "' is drawn with the new version of its file.";
					break;

				case Build::State::Refused :
					TraceError{ClassId} << "The new version of the file of the shader material '" << material->name() << "' does not compile: " << (material->isDrawnAsError() ? "it stays magenta" : "its last valid version stays") << " !";
					break;

				case Build::State::Running :
				case Build::State::Abandoned :
					break;
			}
		}

		if ( isChanged )
		{
			++m_generation;
		}
	}

	void
	ShaderReloader::compile (const std::vector< Work > & started, ThreadPool & threadPool) noexcept
	{
		struct Group final
		{
			std::string name;
			std::vector< std::shared_ptr< Build > > builds;
			ShaderType type{ShaderType::FragmentShader};
		};

		/* NOTE: The variants of a material give the same text: it is compiled, and its errors are written, once. */
		std::unordered_map< std::string, Group > groups;

		/* NOTE: The text of a surface() is a fragment shader, the one of a displace() a vertex shader: never the same. */
		for ( const auto & [material, build, file] : started )
		{
			auto & group = groups[material->probeGLSL(file, build->content.get())];
			group.name = material->probeName(file);
			group.type = file == ShaderFile::Surface ? ShaderType::FragmentShader : ShaderType::VertexShader;
			group.builds.emplace_back(build);
		}

		for ( const auto & [sourceCode, group] : groups )
		{
			/* NOTE: The task owns all it uses, but the shader manager: stop() comes before its end. */
			auto task = [&shaderManager = m_shaderManager, name = group.name, type = group.type, code = sourceCode, builds = group.builds] (const std::stop_token & stopToken) {
				auto state = Build::State::Abandoned;

				if ( !stopToken.stop_requested() )
				{
					state = shaderManager.compiles(name, type, code) ? Build::State::Compiled : Build::State::Refused;
				}

				for ( const auto & build : builds )
				{
					build->state.store(state, std::memory_order_release);
				}

				/* A paused engine has stopped drawing if the compilation was long. */
				if ( state == Build::State::Compiled )
				{
					shaderManager.notifyVersionChanged();
				}
			};

			if ( !threadPool.submit(*m_builds, std::move(task)) )
			{
				for ( const auto & build : group.builds )
				{
					build->state.store(Build::State::Abandoned, std::memory_order_release);
				}
			}
		}
	}

	void
	ShaderReloader::stop () noexcept
	{
		m_builds.reset();
	}
}

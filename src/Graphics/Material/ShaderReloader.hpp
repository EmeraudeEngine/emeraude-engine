/*
 * src/Graphics/Material/ShaderReloader.hpp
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
#include <cstdint>
#include <memory>
#include <vector>

/* Local inclusions for usages. */
#include "ScopedRegistration.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Base
	{
		class TaskGroup;
		class ThreadPool;
	}

	namespace Saphir
	{
		class ShaderManager;
		class ShaderSource;
	}
}

namespace EmEn::Graphics::Material
{
	class ShaderResource;
	enum class ShaderFile : uint8_t;

	/**
	 * @brief Gives the materials written in a file the new versions of their file, while they are drawn.
	 *
	 * A new version is first compiled on the thread pool, alone in a small shader (ShaderResource::probeGLSL()). The material
	 * takes it at the beginning of a frame, only when it compiles: until then, and after an error, the version in use stays.
	 *
	 * @note Who reads the file again: Saphir::ShaderSourceWatcher.
	 * @see docs/subsystems/graphics (materials written in a file)
	 */
	class EMEN_API ShaderReloader final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ShaderReloader"};

			/**
			 * @brief Constructs a reloader without any material.
			 * @param shaderManager A reference to the shader manager, which compiles the new versions.
			 */
			explicit ShaderReloader (Saphir::ShaderManager & shaderManager) noexcept;

			/** @brief Deleted copy and move. */
			ShaderReloader (const ShaderReloader & copy) noexcept = delete;
			ShaderReloader (ShaderReloader && copy) noexcept = delete;
			ShaderReloader & operator= (const ShaderReloader & copy) noexcept = delete;
			ShaderReloader & operator= (ShaderReloader && copy) noexcept = delete;

			/** @brief Stops the compilations and waits for them. */
			~ShaderReloader ();

			/**
			 * @brief Follows the file of a material, as long as the token lives.
			 * @note Thread-safe. The token may outlive the reloader.
			 * @param material The material.
			 * @param source Its file.
			 * @param revision The version of the file the material already tried (Saphir::ShaderSource::revision()), read BEFORE
			 * its content.
			 * @param file Which file of the material it is: surface(), or displace().
			 * @return Base::ScopedRegistration
			 */
			[[nodiscard]]
			Base::ScopedRegistration add (const std::shared_ptr< ShaderResource > & material, const std::shared_ptr< Saphir::ShaderSource > & source, uint32_t revision, ShaderFile file) noexcept;

			/**
			 * @brief Gives the materials the versions that compiled, and starts the compilation of the new ones.
			 * @note Render thread, before anything of the frame is drawn: a frame uses one version.
			 * @param threadPool Where to compile. Nothing starts when it is null.
			 */
			void update (Base::ThreadPool * threadPool) noexcept;

			/** @brief Stops the compilations and waits for them. None starts afterwards. */
			void stop () noexcept;

			/**
			 * @brief Returns how many frames gave a new version to a material: what was prepared for another count may draw a
			 * previous version.
			 * @note Render thread.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			generation () const noexcept
			{
				return m_generation;
			}

		private:

			struct Build;
			struct Registry;
			struct Work;

			/**
			 * @brief Takes the finished compilations out of the registry, and declares the ones to start.
			 * @param finished The compilations that ended, written.
			 * @param started The compilations of the new versions, written: compile() must follow.
			 */
			void collect (std::vector< Work > & finished, std::vector< Work > & started) noexcept;

			/**
			 * @brief Gives the materials the versions that compiled, and tells the refused ones.
			 * @param finished The compilations that ended.
			 */
			void give (const std::vector< Work > & finished) noexcept;

			/**
			 * @brief Submits compilations.
			 * @param started The compilations.
			 * @param threadPool A reference to the thread pool.
			 */
			void compile (const std::vector< Work > & started, Base::ThreadPool & threadPool) noexcept;

			Saphir::ShaderManager & m_shaderManager;
			std::shared_ptr< Registry > m_registry; ///< Shared with the tokens.
			uint32_t m_generation{0};
			/* NOTE: Last: its tasks are stopped and waited for before the rest is destroyed. */
			std::unique_ptr< Base::TaskGroup > m_builds;
	};
}

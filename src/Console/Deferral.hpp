/*
 * src/Console/Deferral.hpp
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
#include <functional>
#include <memory>
#include <optional>

/* Local inclusions for usages. */
#include "CommandResult.hpp"

namespace EmEn::Console
{
	/**
	 * @brief The shared state of a Deferral: the caller that waits and the command that completes meet here.
	 * @note MAIN THREAD ONLY: the command completes on the main thread, the MCP server listens and expires there.
	 * Engine side; an application only handles a Deferral.
	 */
	struct DeferralState final
	{
		/** @brief Past this instant, a waiting caller gets the fallback. */
		std::chrono::steady_clock::time_point deadline;
		/** @brief The answer a caller that does not wait gets (or one that waited too long). */
		std::optional< CommandResult > fallback;
		/** @brief The result, kept when complete() came before anyone listened. */
		std::optional< CommandResult > completed;
		/** @brief The waiting caller (the MCP server), called once by complete(). */
		std::function< void (CommandResult) > listener;
		/** @brief Completed, or given up by its caller: a later complete() is ignored. */
		bool settled{false};
	};

	/**
	 * @brief A command result that comes later: the command answers now, and completes when its work ends.
	 * @note An MCP client waits for the completion, up to the wait the command chose, without blocking the main
	 * thread: one call answers an action that runs elsewhere (another process, a job). Past the wait, and for every
	 * other caller (the in-application console, the remote console), the fallback is the answer: a command whose
	 * action is long says there how to read its outcome later.
	 * @code
	 * auto deferral = Console::Deferral::create(std::chrono::seconds{20}, CommandResult::json(R"({"jobId":12,"status":"running"})"));
	 * m_waiting.emplace(12, deferral);
	 * return CommandResult::deferred(deferral);
	 * // Later, on the main thread:
	 * m_waiting.at(12).complete(CommandResult::json(outcome));
	 * @endcode
	 * @note MAIN THREAD ONLY. Copies share one state.
	 */
	class EMEN_LEAN_API Deferral final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"ConsoleDeferral"};

			/**
			 * @brief Constructs an empty deferral (nothing to complete).
			 */
			Deferral () noexcept = default;

			/**
			 * @brief Creates a deferral.
			 * @param wait How long an MCP client waits for the completion before it gets the fallback.
			 * @param fallback The answer of a caller that does not wait, or that waited too long [std::move].
			 * @return Deferral
			 */
			[[nodiscard]]
			static Deferral create (std::chrono::milliseconds wait, CommandResult fallback) noexcept;

			/**
			 * @brief Gives the result to the caller that waits.
			 * @note MAIN THREAD ONLY. Once only: a second call, or a call after the caller gave up, is ignored.
			 * @param result The command's result [std::move].
			 * @return bool Whether a waiting caller received it (false: nobody waits any more, or nobody listened yet —
			 * the result is then kept for a caller that listens later).
			 */
			bool complete (CommandResult result) noexcept;

			/**
			 * @brief Returns whether the deferral can still be completed.
			 * @return bool
			 */
			[[nodiscard]]
			bool isPending () const noexcept;

			/**
			 * @brief Returns the shared state (the engine's waiting caller uses it).
			 * @return const std::shared_ptr< DeferralState > &
			 */
			[[nodiscard]]
			const std::shared_ptr< DeferralState > &
			state () const noexcept
			{
				return m_state;
			}

		private:

			/**
			 * @brief Constructs a deferral over a state.
			 * @param state The shared state [std::move].
			 */
			explicit Deferral (std::shared_ptr< DeferralState > state) noexcept;

			std::shared_ptr< DeferralState > m_state;
	};
}

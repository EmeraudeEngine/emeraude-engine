/*
 * tools/mcp-relay/StandardStreams.hpp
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

/* STL inclusions. */
#include <cstddef>
#include <functional>
#include <string>
#include <string_view>

/* Local inclusions for usages. */
#include "Thread.hpp"

/*
 * The MCP stdio transport (specification, "Transports" § stdio): the client writes JSON-RPC messages to the relay's
 * standard input and reads them from its standard output, one message per line, UTF-8, no embedded newline; the
 * standard error is free for logs. These are the only places the relay touches its standard streams.
 */
namespace EmEn::MCPRelay
{
	/** @brief The longest line read from the client; a longer one is dropped whole and reported. */
	static constexpr std::size_t MaxClientLineBytes{8 * 1024 * 1024};

	/**
	 * @brief Reads the client's messages from the standard input on a thread of its own.
	 * @note The std::jthread model through Base::Thread: the destructor requests the stop and joins. The reading checks
	 * the stop at least every 100 ms when the input is a pipe or a terminal (POSIX poll(); Windows PeekNamedPipe()); a
	 * Windows input that is a FILE is read to its end, as a file always ends.
	 */
	class StandardInputReader final
	{
		public:

			/** @brief Class identifier, the log tag. */
			static constexpr auto ClassId{"MCPRelayInput"};

			/**
			 * @brief Receives each line, without its line end. Called on the reader's thread.
			 * @param line The line (empty when it was too long).
			 * @param tooLong Whether the line passed MaxClientLineBytes and was dropped.
			 */
			using LineHandler = std::function< void (std::string line, bool tooLong) >;

			/** @brief Called once, on the reader's thread, when the input ends (the client closed it) or fails. */
			using EndHandler = std::function< void () >;

			StandardInputReader () noexcept = default;

			StandardInputReader (const StandardInputReader & copy) noexcept = delete;
			StandardInputReader (StandardInputReader && copy) noexcept = delete;
			StandardInputReader & operator= (const StandardInputReader & copy) noexcept = delete;
			StandardInputReader & operator= (StandardInputReader && copy) noexcept = delete;

			/**
			 * @brief Stops the reading and joins the thread.
			 */
			~StandardInputReader () = default;

			/**
			 * @brief Starts the reading.
			 * @param onLine The line handler.
			 * @param onEnd The end handler.
			 * @return bool False when the thread could not start (logged).
			 */
			[[nodiscard]]
			bool start (LineHandler onLine, EndHandler onEnd) noexcept;

			/**
			 * @brief Requests the stop and waits for the thread.
			 */
			void
			stop () noexcept
			{
				static_cast< void >(m_thread.requestStop());
				m_thread.join();
			}

		private:

			Base::Thread m_thread;
	};

	/**
	 * @brief Writes one message and a line feed to the standard output, whole (partial writes and interruptions resumed).
	 * @note Blocking; call it from one thread only. The message must hold no line feed (toSingleLine()).
	 * @param message The JSON-RPC message.
	 * @return bool False when the output is closed or fails: the client is gone.
	 */
	[[nodiscard]]
	bool writeLineToStandardOutput (std::string_view message) noexcept;

	/**
	 * @brief Sends every log of the process to the standard error, whatever its severity.
	 * @note ⚠️ The foundation library's default sink writes Debug / Info / Success to the STANDARD OUTPUT: in the relay,
	 * that is the protocol's channel, and one log line there breaks the client's parsing. Installed first thing in
	 * main(), before any log. Thread-safe (Base::Logging serializes its sink).
	 */
	void sendLogsToStandardError () noexcept;

	/**
	 * @brief Makes a write to a closed pipe fail with an error instead of ending the process (POSIX: SIGPIPE ignored).
	 */
	void ignoreBrokenPipeSignal () noexcept;
}

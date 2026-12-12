/*
 * tools/mcp-relay/StandardStreams.cpp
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

#include "StandardStreams.hpp"

/* STL inclusions. */
#include <algorithm> // IWYU pragma: keep (std::min in the Windows branches)
#include <array>
#include <stop_token>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "emeraude_platform.hpp"
#include "Logging/Logging.hpp"
#include "Logging/Severity.hpp"

#if IS_WINDOWS
	#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
	#endif

	#include <Windows.h>
#else
	#include <cerrno>
	#include <csignal>

	#include <poll.h>
	#include <unistd.h>
#endif

namespace EmEn::MCPRelay
{
	namespace
	{
		/** @brief The bytes read at once. */
		constexpr std::size_t ReadChunkSize{65536};

		/** @brief The longest wait between two checks of the stop. */
		constexpr int StopCheckMilliseconds{100};

		/**
		 * @brief Splits the bytes read into lines, across reads.
		 */
		class LineSplitter final
		{
			public:

				/**
				 * @brief Constructs a splitter.
				 * @param onLine The receiver of each line (owned: the splitter is its only caller).
				 */
				explicit
				LineSplitter (StandardInputReader::LineHandler onLine) noexcept
					: m_onLine{std::move(onLine)}
				{

				}

				/**
				 * @brief Feeds bytes.
				 * @param bytes The bytes.
				 */
				void
				feed (std::string_view bytes) noexcept
				{
					for ( const auto character : bytes )
					{
						if ( character == '\n' )
						{
							this->endLine();

							continue;
						}

						if ( m_line.size() < MaxClientLineBytes )
						{
							m_line.push_back(character);
						}
						else
						{
							m_tooLong = true;
						}
					}
				}

				/**
				 * @brief Hands over a last line that had no line end.
				 */
				void
				flush () noexcept
				{
					if ( !m_line.empty() || m_tooLong )
					{
						this->endLine();
					}
				}

			private:

				/**
				 * @brief Hands the current line over (its CR of a CRLF removed).
				 */
				void
				endLine () noexcept
				{
					if ( m_tooLong )
					{
						m_line.clear();
						m_tooLong = false;

						m_onLine(std::string{}, true);

						return;
					}

					if ( !m_line.empty() && m_line.back() == '\r' )
					{
						m_line.pop_back();
					}

					m_onLine(std::exchange(m_line, std::string{}), false);
				}

				StandardInputReader::LineHandler m_onLine;
				std::string m_line;
				bool m_tooLong{false};
		};

		/**
		 * @brief Reads the standard input to its end or to the stop.
		 * @param stopToken The reader's stop token.
		 * @param splitter The line splitter.
		 */
		void
		readUntilEnd (const std::stop_token & stopToken, LineSplitter & splitter) noexcept
		{
			std::array< char, ReadChunkSize > buffer{};

#if IS_WINDOWS
			const auto input = ::GetStdHandle(STD_INPUT_HANDLE);

			if ( input == nullptr || input == INVALID_HANDLE_VALUE )
			{
				Base::Logging::error(StandardInputReader::ClassId, "There is no standard input.");

				return;
			}

			const auto isPipe = ::GetFileType(input) == FILE_TYPE_PIPE;

			while ( !stopToken.stop_requested() )
			{
				DWORD available = 0;

				if ( isPipe )
				{
					/* NOTE: a blocking ReadFile() on an anonymous pipe cannot be interrupted: wait for bytes instead. A
					 * pipe whose writer closed fails here (ERROR_BROKEN_PIPE): the end of the input. */
					if ( ::PeekNamedPipe(input, nullptr, 0, nullptr, &available, nullptr) == FALSE )
					{
						return;
					}

					if ( available == 0 )
					{
						::Sleep(static_cast< DWORD >(StopCheckMilliseconds) / 5);

						continue;
					}
				}

				const auto toRead = isPipe ? std::min< DWORD >(available, static_cast< DWORD >(buffer.size())) : static_cast< DWORD >(buffer.size());
				DWORD bytesRead = 0;

				if ( ::ReadFile(input, buffer.data(), toRead, &bytesRead, nullptr) == FALSE || bytesRead == 0 )
				{
					return;
				}

				splitter.feed(std::string_view{buffer.data(), bytesRead});
			}
#else
			while ( !stopToken.stop_requested() )
			{
				pollfd descriptor{.fd = STDIN_FILENO, .events = POLLIN, .revents = 0};
				const auto ready = ::poll(&descriptor, 1, StopCheckMilliseconds);

				if ( ready < 0 )
				{
					if ( errno == EINTR )
					{
						continue;
					}

					return;
				}

				if ( ready == 0 )
				{
					continue;
				}

				const auto bytesRead = ::read(STDIN_FILENO, buffer.data(), buffer.size());

				if ( bytesRead < 0 )
				{
					if ( errno == EINTR )
					{
						continue;
					}

					return;
				}

				if ( bytesRead == 0 )
				{
					return;
				}

				splitter.feed(std::string_view{buffer.data(), static_cast< std::size_t >(bytesRead)});
			}
#endif
		}
	}

	bool
	StandardInputReader::start (LineHandler onLine, EndHandler onEnd) noexcept
	{
		const auto started = m_thread.start([movedOnLine = std::move(onLine), movedOnEnd = std::move(onEnd)] (const std::stop_token & stopToken) mutable {
			LineSplitter splitter{std::move(movedOnLine)};

			readUntilEnd(stopToken, splitter);

			splitter.flush();

			movedOnEnd();
		});

		if ( !started )
		{
			Base::Logging::error(ClassId, "The standard input reader thread could not start.");
		}

		return started;
	}

	bool
	writeLineToStandardOutput (std::string_view message) noexcept
	{
		std::string line;
		line.reserve(message.size() + 1);
		line.append(message);
		line.push_back('\n');

		std::string_view rest{line};

#if IS_WINDOWS
		const auto output = ::GetStdHandle(STD_OUTPUT_HANDLE);

		if ( output == nullptr || output == INVALID_HANDLE_VALUE )
		{
			return false;
		}

		while ( !rest.empty() )
		{
			DWORD written = 0;
			const auto toWrite = static_cast< DWORD >(std::min< std::size_t >(rest.size(), 1U << 20U));

			if ( ::WriteFile(output, rest.data(), toWrite, &written, nullptr) == FALSE || written == 0 )
			{
				return false;
			}

			rest.remove_prefix(written);
		}
#else
		while ( !rest.empty() )
		{
			const auto written = ::write(STDOUT_FILENO, rest.data(), rest.size());

			if ( written < 0 )
			{
				if ( errno == EINTR )
				{
					continue;
				}

				return false;
			}

			rest.remove_prefix(static_cast< std::size_t >(written));
		}
#endif

		return true;
	}

	void
	sendLogsToStandardError () noexcept
	{
		static_cast< void >(Base::Logging::setSink([] (Base::Severity severity, const char * tag, std::string_view message) {
			std::string line{"["};
			line.append(tag != nullptr ? tag : "");
			line.append("] (");
			line.append(Base::to_cstring(severity));
			line.append(") ");
			line.append(message);
			line.push_back('\n');

			std::string_view rest{line};

#if IS_WINDOWS
			const auto output = ::GetStdHandle(STD_ERROR_HANDLE);

			if ( output == nullptr || output == INVALID_HANDLE_VALUE )
			{
				return;
			}

			while ( !rest.empty() )
			{
				DWORD written = 0;

				if ( ::WriteFile(output, rest.data(), static_cast< DWORD >(rest.size()), &written, nullptr) == FALSE || written == 0 )
				{
					return;
				}

				rest.remove_prefix(written);
			}
#else
			while ( !rest.empty() )
			{
				const auto written = ::write(STDERR_FILENO, rest.data(), rest.size());

				if ( written < 0 && errno == EINTR )
				{
					continue;
				}

				if ( written <= 0 )
				{
					return;
				}

				rest.remove_prefix(static_cast< std::size_t >(written));
			}
#endif
		}));
	}

	void
	ignoreBrokenPipeSignal () noexcept
	{
#if !IS_WINDOWS
		/* NOTE: a client that quits closes the pipe: the write must fail (EPIPE), never end the relay by a signal. */
		static_cast< void >(std::signal(SIGPIPE, SIG_IGN));
#endif
	}
}

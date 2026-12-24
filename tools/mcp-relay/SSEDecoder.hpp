/*
 * tools/mcp-relay/SSEDecoder.hpp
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
#include <utility>

namespace EmEn::MCPRelay
{
	/**
	 * @brief Decodes a text/event-stream body fed in pieces, as the WHATWG HTML Living Standard § 9.2.6 "Interpreting
	 * an event stream" reads it: lines end with CRLF, LF or CR; "data:" lines are joined with LF; a blank line
	 * dispatches the event; a line starting with ':' is a comment (the server's keep-alive); every other field
	 * (event, id, retry) is ignored — the MCP streams carry one JSON-RPC message per event's data.
	 * @note An event whose data grows past the cap is dropped whole (reported through overflowed()), never cut.
	 */
	class SSEDecoder final
	{
		public:

			/** @brief Receives the data of each dispatched event. */
			using EventHandler = std::function< void (std::string data) >;

			/**
			 * @brief Constructs a decoder.
			 * @param maxEventBytes The largest event data kept.
			 * @param handler The receiver of each event's data.
			 */
			SSEDecoder (std::size_t maxEventBytes, EventHandler handler) noexcept
				: m_handler{std::move(handler)},
				m_maxEventBytes{maxEventBytes}
			{

			}

			/**
			 * @brief Feeds the next bytes of the stream.
			 * @param bytes The bytes.
			 */
			void
			feed (std::string_view bytes) noexcept
			{
				for ( const auto character : bytes )
				{
					if ( m_afterCarriageReturn )
					{
						m_afterCarriageReturn = false;

						if ( character == '\n' )
						{
							continue;
						}
					}

					if ( character == '\r' || character == '\n' )
					{
						m_afterCarriageReturn = character == '\r';

						this->endLine();

						continue;
					}

					if ( m_line.size() < m_maxEventBytes )
					{
						m_line.push_back(character);
					}
					else
					{
						m_lineTooLong = true;
					}
				}
			}

			/**
			 * @brief Returns whether an event was dropped for its size since the last call.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			takeOverflow () noexcept
			{
				const auto overflowed = m_overflowed;
				m_overflowed = false;

				return overflowed;
			}

		private:

			/**
			 * @brief Interprets a completed line.
			 */
			void
			endLine () noexcept
			{
				if ( m_lineTooLong )
				{
					/* A line past the cap was cut while it was read: its event cannot be relayed whole. */
					m_lineTooLong = false;
					m_dropEvent = true;
					m_overflowed = true;
					m_hasData = true;
					m_line.clear();

					return;
				}

				if ( m_line.empty() )
				{
					if ( m_hasData && !m_dropEvent )
					{
						m_handler(std::exchange(m_data, std::string{}));
					}

					m_data.clear();
					m_hasData = false;
					m_dropEvent = false;

					return;
				}

				const std::string_view line{m_line};

				if ( line.starts_with("data") && ( line.size() == 4 || line[4] == ':' ) )
				{
					auto value = line.size() == 4 ? std::string_view{} : line.substr(5);

					if ( value.starts_with(' ') )
					{
						value.remove_prefix(1);
					}

					if ( m_hasData )
					{
						m_data.push_back('\n');
					}

					if ( m_data.size() + value.size() > m_maxEventBytes )
					{
						m_dropEvent = true;
						m_overflowed = true;
					}
					else
					{
						m_data.append(value);
					}

					m_hasData = true;
				}

				m_line.clear();
			}

			EventHandler m_handler;
			std::string m_line;
			std::string m_data;
			std::size_t m_maxEventBytes;
			bool m_hasData{false};
			bool m_dropEvent{false};
			bool m_overflowed{false};
			bool m_lineTooLong{false};
			bool m_afterCarriageReturn{false};
	};
}

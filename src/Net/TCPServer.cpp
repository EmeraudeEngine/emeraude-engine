/*
 * src/Net/TCPServer.cpp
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

#include "TCPServer.hpp"

/* STL inclusions. */
#include <chrono>
#include <compare>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <new>
#include <utility>

/* Third-party inclusions. */
#include "Network/asio_throw_exception.hpp"
#include "asio.hpp"

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Net/TCPClient.hpp"
#include "Network/SocketInheritance.hpp"
#include "Tracer.hpp"

namespace EmEn::Net
{
	struct TCPServer::Impl
	{
		/** @brief Returns whether the server can take a client. The access mutex must be held. */
		[[nodiscard]]
		bool
		isOpen () const noexcept
		{
			return !closing && acceptor != nullptr && acceptor->is_open();
		}

		asio::io_context ioContext;
		std::unique_ptr< asio::ip::tcp::acceptor > acceptor;
		/* NOTE: Guards everything here but the io_context, and the last error of the server. accept() releases it
		 * while it waits for a client, with 'accepting' set: the acceptor is then neither replaced nor destroyed. */
		std::mutex access;
		std::condition_variable acceptEnded;
		/* NOTE: Tells a close() that waited whether another one has done the work meanwhile. */
		uint64_t closeCount{0};
		bool accepting{false};
		bool closing{false};
	};

	const int TCPServer::DefaultBacklog{asio::socket_base::max_listen_connections};

	/* ---- Lifecycle ---- */

	TCPServer::TCPServer () noexcept
		: m_impl{std::make_unique< Impl >()}
	{

	}

	TCPServer::~TCPServer () noexcept
	{
		this->close();
	}

	TCPServer::TCPServer (TCPServer && other) noexcept
		: m_impl{std::move(other.m_impl)},
		m_lastError{std::exchange(other.m_lastError, std::error_code{})},
		m_lastAcceptTimedOut{std::exchange(other.m_lastAcceptTimedOut, false)}
	{

	}

	TCPServer &
	TCPServer::operator= (TCPServer && other) noexcept
	{
		if ( this != &other )
		{
			this->close();

			m_impl = std::move(other.m_impl);
			m_lastError = std::exchange(other.m_lastError, std::error_code{});
			m_lastAcceptTimedOut = std::exchange(other.m_lastAcceptTimedOut, false);
		}

		return *this;
	}

	/* ---- Listening ---- */

	bool
	TCPServer::listen (uint16_t port, int backlog, const std::string & address) noexcept
	{
		/* A moved-from server has no implementation left. */
		if ( m_impl == nullptr )
		{
			m_lastError = std::make_error_code(std::errc::bad_file_descriptor);

			return false;
		}

		std::unique_lock< std::mutex > lock{m_impl->access};

		while ( m_impl->acceptor != nullptr )
		{
			this->closeAcceptor(lock);
		}

		/* Resolve the bind endpoint. Empty address or "0.0.0.0" listens on
		 * any IPv4 interface; pass an explicit address (including IPv6) to
		 * narrow the binding. */
		asio::ip::tcp::endpoint endpoint;

		if ( address.empty() || address == "0.0.0.0" )
		{
			endpoint = asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port);
		}
		else
		{
			asio::error_code addrEc;
			const auto addr = asio::ip::make_address(address, addrEc);

			if ( addrEc )
			{
				m_lastError = addrEc;

				return false;
			}

			endpoint = asio::ip::tcp::endpoint(addr, port);
		}

		auto & acceptor = m_impl->acceptor;

		acceptor = std::make_unique< asio::ip::tcp::acceptor >(m_impl->ioContext);

		asio::error_code ec;

		acceptor->open(endpoint.protocol(), ec);

		if ( ec )
		{
			m_lastError = ec;
			acceptor.reset();

			return false;
		}

		/* NOTE: A process the engine starts must not inherit the listening socket (it would keep the port). */
		if ( !Base::Network::preventSocketInheritance(*acceptor) )
		{
			TraceWarning{"TCPServer"} << "Unable to make the listening socket private to this process: a started process may inherit it.";
		}

		/* Binding the IPv6 any-address asks EXPLICITLY for a dual-stack socket,
		 * so whether IPv4 peers get through is stated here rather than inherited.
		 *
		 * ⚠️ It corrects no observable bug on this path, and the older claim that
		 * it did is wrong - keep the honest version. Measured 2026-08-28: the
		 * PRE-fix acceptor already accepted an IPv4 peer on "::" on Windows (4/4),
		 * because Asio clears IPV6_V6ONLY on every AF_INET6 socket it creates
		 * there; the option reads 0 before any bind(). A raw ::socket(AF_INET6)
		 * on Windows does default to 1, and that is where the "IPv4 peers are
		 * silently refused" trap really lives - raw Winsock, not this code.
		 * Linux and macOS default the sysctl (bindv6only / net.inet6.ip6.v6only)
		 * to 0 and never showed it either.
		 *
		 * What the call buys is independence from that Asio internal, which is an
		 * implementation detail we do not control. The failure is deliberately
		 * hard rather than best-effort: a socket that is up while invisible to
		 * half the network is the outcome worth refusing outright. Bind "0.0.0.0"
		 * to listen on IPv4 only. */
		if ( endpoint.address().is_v6() && endpoint.address().is_unspecified() )
		{
			acceptor->set_option(asio::ip::v6_only(false), ec);

			if ( ec )
			{
				m_lastError = ec;

				asio::error_code closeEc;
				acceptor->close(closeEc);
				acceptor.reset();

				return false;
			}
		}

		/* Best-effort: SO_REUSEADDR (POSIX) / SO_EXCLUSIVEADDRUSE (Windows: a port another process holds is refused
		 * instead of shared, 2026-12-11). Failure is non-fatal — the kernel may still bind. */
		asio::error_code reuseEc;
		static_cast< void >(Base::Network::setListeningAddressSharing(*acceptor, reuseEc));

		acceptor->bind(endpoint, ec);

		if ( ec )
		{
			m_lastError = ec;

			asio::error_code closeEc;
			acceptor->close(closeEc);
			acceptor.reset();

			return false;
		}

		acceptor->listen(backlog, ec);

		if ( ec )
		{
			m_lastError = ec;

			asio::error_code closeEc;
			acceptor->close(closeEc);
			acceptor.reset();

			return false;
		}

		return true;
	}

	void
	TCPServer::close () noexcept
	{
		if ( m_impl == nullptr )
		{
			return;
		}

		std::unique_lock< std::mutex > lock{m_impl->access};

		this->closeAcceptor(lock);
	}

	void
	TCPServer::closeAcceptor (std::unique_lock< std::mutex > & lock) noexcept
	{
		/* ⚠️ An accept() waiting on another thread uses the acceptor until it returns: destroying it under that call
		 * was a segmentation fault (2026-12-29). The cancellation is posted, so that it runs on the accepting thread
		 * (an Asio acceptor is not thread-safe) and wakes it at once. */
		if ( m_impl->accepting )
		{
			const auto closeCount = m_impl->closeCount;

			m_impl->closing = true;

			asio::post(m_impl->ioContext, [impl = m_impl.get()] () noexcept {
				if ( impl->acceptor != nullptr )
				{
					asio::error_code cancelEc;
					impl->acceptor->cancel(cancelEc);
				}
			});

			m_impl->acceptEnded.wait(lock, [this, closeCount] () noexcept {
				return !m_impl->accepting || m_impl->closeCount != closeCount;
			});

			/* Another close() was faster: the server may already listen again, that is not ours to close. */
			if ( m_impl->closeCount != closeCount )
			{
				return;
			}
		}

		auto & acceptor = m_impl->acceptor;

		if ( acceptor == nullptr )
		{
			return;
		}

		if ( acceptor->is_open() )
		{
			asio::error_code cancelEc;
			acceptor->cancel(cancelEc);

			asio::error_code closeEc;
			acceptor->close(closeEc);

			/* ⚠️ Drain the cancellation completions HERE. cancel() only *schedules* the pending
			 * async_accept handler with operation_aborted; it does not run it. Without this drain
			 * the handler survives in the shared io_context, and the next accept() executes it
			 * before its own — reading a stale operation_aborted as a real error. Measured on
			 * Linux: a server re-listening after a close reported "Listening" while every single
			 * accept() failed with it, forever, so the server could never take a client. */
			m_impl->ioContext.restart();
			static_cast< void >(m_impl->ioContext.poll());
		}

		acceptor.reset();

		/* NOTE: Cleared by the close() that does the work, whichever one has set it. */
		m_impl->closing = false;
		++m_impl->closeCount;
		m_impl->acceptEnded.notify_all();
	}

	bool
	TCPServer::isListening () const noexcept
	{
		if ( m_impl == nullptr )
		{
			return false;
		}

		const std::lock_guard< std::mutex > lock{m_impl->access};

		return m_impl->isOpen();
	}

	/* ---- Accept ---- */

	std::optional< TCPClient >
	TCPServer::accept (uint32_t timeoutMs) noexcept
	{
		/* A moved-from server has no implementation left. */
		if ( m_impl == nullptr )
		{
			m_lastError.clear();
			m_lastAcceptTimedOut = false;

			return std::nullopt;
		}

		std::unique_lock< std::mutex > lock{m_impl->access};

		/* ⚠️ Cleared on entry: a stale error from a previous call used to be reported by the
		 * caller on every subsequent timeout, i.e. several spurious errors per second in a
		 * 200 ms accept loop. */
		m_lastError.clear();
		m_lastAcceptTimedOut = false;

		if ( !m_impl->isOpen() )
		{
			return std::nullopt;
		}

		if ( m_impl->accepting )
		{
			m_lastError = std::make_error_code(std::errc::operation_in_progress);

			return std::nullopt;
		}

		m_impl->accepting = true;

		auto client = this->waitForClient(lock, timeoutMs);

		/* NOTE: From here close() may destroy the acceptor. */
		m_impl->accepting = false;
		m_impl->acceptEnded.notify_all();

		return client;
	}

	std::optional< TCPClient >
	TCPServer::waitForClient (std::unique_lock< std::mutex > & lock, uint32_t timeoutMs) noexcept
	{
		asio::error_code acceptEc = asio::error::would_block;
		asio::ip::tcp::socket peerSocket{m_impl->ioContext};

		m_impl->acceptor->async_accept(peerSocket,
			[&acceptEc] (const asio::error_code & ec) noexcept {
				acceptEc = ec;
			}
		);

		m_impl->ioContext.restart();

		/* NOTE: Never wait for a client with the lock held: close() and isListening() would wait as long. */
		lock.unlock();

		if ( timeoutMs > 0 )
		{
			static_cast< void >(m_impl->ioContext.run_for(std::chrono::milliseconds(timeoutMs)));
		}
		else
		{
			static_cast< void >(m_impl->ioContext.run());
		}

		lock.lock();

		/* A second accept(), refused meanwhile, has written its own outcome here. */
		m_lastError.clear();
		m_lastAcceptTimedOut = false;

		if ( acceptEc == asio::error::would_block )
		{
			/* Deadline elapsed before any client arrived: cancel and drain. The drain gives the final outcome:
			 * operation_aborted (a timeout, below), or a client that arrived just before the cancellation. */
			asio::error_code cancelEc;
			m_impl->acceptor->cancel(cancelEc);
			static_cast< void >(m_impl->ioContext.run());
		}

		/* ⚠️ operation_aborted is never the caller's business: it is the completion of a cancel
		 * WE issued, from the timeout path above or from close(). Surfacing it as an error gave a
		 * polling loop an error stream it could not act on — and, worse, one it could not tell
		 * from a real failure. Report it as "no peer this round", like a timeout. The drain in
		 * close() removes the usual source; this keeps the contract honest if another appears. */
		if ( acceptEc == asio::error::operation_aborted )
		{
			m_lastAcceptTimedOut = true;

			return std::nullopt;
		}

		if ( acceptEc )
		{
			m_lastError = acceptEc;

			return std::nullopt;
		}

		/* NOTE: accept() does not set close-on-exec: the peer connection is made private as well. */
		if ( !Base::Network::preventSocketInheritance(peerSocket) )
		{
			TraceWarning{"TCPServer"} << "Unable to make a peer connection private to this process.";
		}

		/* Detach the accepted socket from the server's io_context. From this
		 * point on the peer is managed by raw kernel calls, completely
		 * independent of Asio — see TCPClient's design notes for why we
		 * bypass Asio for the runtime I/O path. The TCPClient's private
		 * constructor takes care of switching the handle to blocking mode
		 * and suppressing SIGPIPE where needed. */
		asio::error_code releaseEc;
		const auto nativeHandle = peerSocket.release(releaseEc);

		if ( releaseEc )
		{
			m_lastError = releaseEc;

			return std::nullopt;
		}

		return TCPClient{static_cast< TCPClient::native_handle_type >(nativeHandle)};
	}

	/* ---- State ---- */

	bool
	TCPServer::lastAcceptTimedOut () const noexcept
	{
		if ( m_impl == nullptr )
		{
			return m_lastAcceptTimedOut;
		}

		const std::lock_guard< std::mutex > lock{m_impl->access};

		return m_lastAcceptTimedOut;
	}

	std::error_code
	TCPServer::lastError () const noexcept
	{
		if ( m_impl == nullptr )
		{
			return m_lastError;
		}

		const std::lock_guard< std::mutex > lock{m_impl->access};

		return m_lastError;
	}

	/* ---- Address query ---- */

	bool
	TCPServer::getLocalAddress (std::string & address, uint16_t & port) const noexcept
	{
		if ( m_impl == nullptr )
		{
			return false;
		}

		const std::lock_guard< std::mutex > lock{m_impl->access};

		if ( !m_impl->isOpen() )
		{
			return false;
		}

		asio::error_code ec;
		const auto endpoint = m_impl->acceptor->local_endpoint(ec);

		if ( ec )
		{
			return false;
		}

		address = endpoint.address().to_string();
		port = endpoint.port();

		return true;
	}
}

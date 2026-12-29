/*
 * Cross-platform runtime check for EmEn::Net::TCPServer: closing a server while accept() waits on another thread.
 *
 * Needs the engine's built library (TCPServer traces). See README.md in this directory.
 * Exit code: 0 = pass, 1 = a check failed; a crash (SIGSEGV) is the defect fixed on 2026-12-29.
 *
 * Usage: tcp_server_check [seconds of the close race, 20 by default]
 */

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

/* Local inclusions. */
#include "Net/TCPClient.hpp"
#include "Net/TCPServer.hpp"

using namespace EmEn::Net;
using Clock = std::chrono::steady_clock;
using std::chrono::duration_cast;
using std::chrono::microseconds;
using std::chrono::milliseconds;

static int g_fail = 0;

static void
check (bool condition, const std::string & label, const std::string & detail = {})
{
	if ( !condition )
	{
		++g_fail;
	}

	std::cout << ( condition ? "  [ OK ] " : "  [FAIL] " ) << label << ( detail.empty() ? "" : "  — " + detail ) << std::endl;
}

static int64_t
elapsedMs (Clock::time_point start)
{
	return duration_cast< milliseconds >(Clock::now() - start).count();
}

/* close() returns at once and wakes the accept() that waits, whatever its timeout. */
static void
testCloseWakesAccept (uint32_t timeoutMs)
{
	TCPServer server;

	if ( !server.listen(0, 16, "127.0.0.1") )
	{
		check(false, "listen()", server.lastError().message());

		return;
	}

	std::atomic_bool accepted{true};
	std::thread worker{[&] {
		accepted = server.accept(timeoutMs).has_value();
	}};

	std::this_thread::sleep_for(milliseconds{100});

	const auto queryStart = Clock::now();
	std::string address;
	uint16_t port = 0;
	const bool answered = server.isListening() && server.getLocalAddress(address, port) && port != 0;
	const auto queryTime = elapsedMs(queryStart);

	const auto secondStart = Clock::now();
	const bool secondRefused = !server.accept(timeoutMs) && server.lastError() == std::errc::operation_in_progress;
	const auto secondTime = elapsedMs(secondStart);

	const auto closeStart = Clock::now();
	server.close();
	const auto closeTime = elapsedMs(closeStart);
	worker.join();
	const auto joinTime = elapsedMs(closeStart);

	const std::string suffix = " (accept timeout " + std::to_string(timeoutMs) + " ms)";
	check(answered && queryTime < 50, "isListening() / getLocalAddress() answer during accept()" + suffix, std::to_string(queryTime) + " ms");
	check(secondRefused && secondTime < 50, "a second accept() is refused at once" + suffix, std::to_string(secondTime) + " ms");
	check(closeTime < 100 && joinTime < 100, "close() wakes accept()" + suffix, "close " + std::to_string(closeTime) + " ms, accept back after " + std::to_string(joinTime) + " ms");
	check(!accepted && !server.isListening(), "no client, server closed" + suffix);

	/* The server is usable again, with no stale cancellation. */
	const bool listening = server.listen(0, 16, "127.0.0.1") && server.getLocalAddress(address, port);
	TCPClient client;
	const bool connected = listening && client.connect("127.0.0.1", port, 2000);
	check(connected && server.accept(2000).has_value(), "listen() again, then a client is accepted" + suffix);
}

/* close() falls around the end of the accept() timeout: the window of the crash. */
static void
testCloseRace (int seconds)
{
	std::vector< int64_t > durations;

	for ( int sample = 0; sample < 300; ++sample )
	{
		TCPServer server;

		if ( !server.listen(0, 16, "127.0.0.1") )
		{
			check(false, "listen()", server.lastError().message());

			return;
		}

		const auto start = Clock::now();
		static_cast< void >(server.accept(1));
		durations.push_back(duration_cast< microseconds >(Clock::now() - start).count());
	}

	std::ranges::sort(durations);

	const auto first = std::max< int64_t >(0, durations[durations.size() / 20] - 20);
	const auto last = durations[durations.size() * 19 / 20] + 20;
	const auto end = Clock::now() + std::chrono::seconds{seconds};
	size_t rounds = 0;

	for ( ; Clock::now() < end; ++rounds )
	{
		TCPServer server;

		if ( !server.listen(0, 16, "127.0.0.1") )
		{
			check(false, "listen()", server.lastError().message());

			return;
		}

		std::atomic_bool started{false};
		std::thread worker{[&] {
			started = true;
			static_cast< void >(server.accept(1));
		}};

		while ( !started ) {}

		/* NOTE: A spin: a sleep wakes up too late to fall in the window (measured on macOS). */
		const auto closeAt = Clock::now() + microseconds{first + static_cast< int64_t >(rounds * 7) % (last - first + 1)};

		while ( Clock::now() < closeAt ) {}

		server.close();
		worker.join();
	}

	check(true, "close() during the end of accept()", std::to_string(rounds) + " rounds, close between " + std::to_string(first) + " and " + std::to_string(last) + " us");
}

/* Two close() at once, then listen() + accept() as soon as the first returns: the second must neither wait for the
 * new accept() nor close the new listener. */
static void
testConcurrentClose ()
{
	int64_t worst = 0;
	int lost = 0;
	int unusable = 0;

	for ( int round = 0; round < 60; ++round )
	{
		TCPServer server;

		if ( !server.listen(0, 16, "127.0.0.1") )
		{
			check(false, "listen()", server.lastError().message());

			return;
		}

		std::thread worker{[&] {
			static_cast< void >(server.accept(3000));
		}};

		std::this_thread::sleep_for(milliseconds{5});

		std::atomic_int closed{0};
		std::atomic< int64_t > slowest{0};
		const auto closer = [&] {
			const auto start = Clock::now();
			server.close();
			const auto elapsed = elapsedMs(start);
			auto known = slowest.load();

			while ( elapsed > known && !slowest.compare_exchange_weak(known, elapsed) ) {}

			++closed;
		};

		std::thread first{closer};
		std::thread second{closer};

		while ( closed == 0 ) {}

		/* NOTE: The late close() may come after this listen() and close it: then only the delay is checked. */
		if ( server.listen(0, 16, "127.0.0.1") )
		{
			static_cast< void >(server.accept(200));
		}
		else
		{
			++unusable;
		}

		first.join();
		second.join();
		worker.join();

		if ( !server.isListening() )
		{
			++lost;
		}

		worst = std::max(worst, slowest.load());
	}

	check(worst < 100 && unusable == 0, "two close() at once do not wait for the next accept()",
		"worst close " + std::to_string(worst) + " ms, " + std::to_string(lost) + " of 60 new listeners closed by the late one");
}

/* Two close() a few microseconds apart: once every thread is done, the server listens and accepts again. */
static void
testReopenAfterConcurrentClose (int seconds)
{
	const auto end = Clock::now() + std::chrono::seconds{seconds};
	size_t rounds = 0;
	size_t deaf = 0;

	for ( ; Clock::now() < end; ++rounds )
	{
		TCPServer server;

		if ( !server.listen(0, 16, "127.0.0.1") )
		{
			check(false, "listen()", server.lastError().message());

			return;
		}

		std::thread worker{[&] {
			static_cast< void >(server.accept(3000));
		}};

		std::this_thread::sleep_for(microseconds{200});

		std::thread closer{[&] {
			server.close();
		}};

		const auto closeAt = Clock::now() + microseconds{rounds % 80};

		while ( Clock::now() < closeAt ) {}

		server.close();
		closer.join();
		worker.join();

		if ( !server.listen(0, 16, "127.0.0.1") || !server.isListening() )
		{
			++deaf;

			continue;
		}

		/* NOTE: Not at every round: each connection keeps an ephemeral port for a while. */
		if ( rounds % 20 == 0 )
		{
			std::string address;
			uint16_t port = 0;
			TCPClient client;

			if ( !server.getLocalAddress(address, port) || !client.connect("127.0.0.1", port, 2000) || !server.accept(2000) )
			{
				++deaf;
			}
		}
	}

	check(deaf == 0, "the server listens and accepts again after two close() at once", std::to_string(deaf) + " failures in " + std::to_string(rounds) + " rounds");
}

int
main (int argc, char * * argv)
{
	std::cout << "EmEn::Net runtime check — TCPServer closed during accept()" << std::endl;

	testCloseRace(argc > 1 ? std::atoi(argv[1]) : 20);
	testConcurrentClose();
	testReopenAfterConcurrentClose(8);
	testCloseWakesAccept(3000);
	testCloseWakesAccept(0);

	std::cout << "fail: " << g_fail << std::endl;

	return g_fail == 0 ? 0 : 1;
}

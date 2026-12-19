/*
 * src/Tracer.cpp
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

#include "Tracer.hpp"

/* Project configuration. */
#include "emeraude_config.hpp"

/* STL inclusions. */
#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <queue>
#include <sstream>
#include <stop_token>
#include <string>
#include <system_error>
#include <thread>
#include <utility>

/* Third-party inclusions. */
#if IS_LINUX || IS_MACOS
#include <unistd.h>
#endif
#if IS_MACOS
#include <pthread.h>
#endif

/* Local inclusions. */
#include "Arguments.hpp"
#include "FileSystem.hpp"
#include "IO/FileLock.hpp"
#include "IO/IO.hpp"
#include "Logging/Logging.hpp"
#include "String.hpp"
#include "Thread.hpp"
#include "ThreadSafety.hpp"
#if IS_WINDOWS
#include "PlatformSpecific/Helpers.hpp"
#endif
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "TracerLogger.hpp"

namespace EmEn
{
	using namespace Base;

	Tracer &
	Tracer::getInstance () noexcept
	{
		static auto instance = std::make_unique< Tracer >(PrivateToken{});

		return *instance;
	}

	TracerLogger::TracerLogger (std::filesystem::path filepath, LogFormat logFormat, Base::IO::FileLock journalLock) noexcept
		: m_filepath{std::move(filepath)},
		m_journalLock{std::move(journalLock)},
		m_logFormat{logFormat}
	{
		std::fstream file{m_filepath, std::ios::out | std::ios::trunc};

		m_isUsable = file.is_open();

		file.close();

		if constexpr ( IsDebug )
		{
			if ( m_isUsable )
			{
				std::cout << "TracerLogger::TracerLogger() : Log file " << Base::IO::toU8String(m_filepath) << " opened !" "\n";
			}
			else
			{
				std::cerr << "TracerLogger::TracerLogger() : Unable to open the log file " << Base::IO::toU8String(m_filepath) << " !" "\n";
			}
		}
	}

	TracerLogger::~TracerLogger ()
	{
		this->stop();

		m_thread.join();

		if ( m_isSynchronous )
		{
			const Base::MutexLock lock{m_entriesAccess};

			this->writeFooter(m_synchronousFile);

			m_synchronousFile.close();
		}
	}

	void
	TracerLogger::push (Severity severity, const char * tag, std::string message, const std::source_location & location) noexcept
	{
		/* No writing thread (start() fell back): written here, under the same lock. */
		if ( m_isSynchronous )
		{
			const Base::MutexLock lock{m_entriesAccess};

			this->writeEntry(m_synchronousFile, TracerEntry{severity, tag, std::move(message), location, std::this_thread::get_id()});

			m_synchronousFile.flush();

			return;
		}

		{
			/* NOTE: Lock between the writing logs task in a file and the push/pop method. */
			const Base::MutexLock lock{m_entriesAccess};

			m_entries.emplace(severity, tag, std::move(message), location, std::this_thread::get_id());
		}

		/* NOTE: wake up the thread. */
		m_condition.notify_one();
	}

	bool
	TracerLogger::start () noexcept
	{
		if ( !m_isUsable || m_thread.joinable() )
		{
			if constexpr ( IsDebug )
			{
				std::cerr << "TraceLogger::start() : Unable to enable the tracer logger !" "\n";
			}

			return false;
		}

		if ( m_thread.start([this] (const std::stop_token & stopToken) { this->task(stopToken); }) )
		{
			return true;
		}

		/* The system refused the writing thread (Base::Thread traced it): the logger writes SYNCHRONOUSLY, on the
		 * thread of each trace, so nothing is lost (owner policy, 2026-10-07). */

		m_synchronousFile.open(m_filepath, std::ios::out | std::ios::app);

		if ( !m_synchronousFile.is_open() )
		{
			return false;
		}

		this->writeHeader(m_synchronousFile);

		m_isSynchronous = true;

		return true;
	}

	void
	TracerLogger::stop () noexcept
	{
		/* NOTE: The thread's stop token wakes its wait; it writes what is queued, then ends (Ave Robustus II). */
		m_thread.requestStop();
	}

	void
	TracerLogger::clear () noexcept
	{
		const Base::MutexLock lock{m_entriesAccess};

		std::queue< TracerEntry > emptyQueue;

		m_entries.swap(emptyQueue);
	}

	void
	TracerLogger::task (const std::stop_token & stopToken) noexcept
	{
		std::fstream file{m_filepath, std::ios::out | std::ios::app};

		/* NOTE: Write the file start. */
		this->writeHeader(file);

		while ( true )
		{
			std::queue< TracerEntry > localQueue;

			{
				Base::MutexLock lock{m_entriesAccess};

				/* NOTE: False only when the stop is requested AND nothing is queued: every entry pushed before the stop
				 * is written (the loop used to end right after a pass, losing what came in meanwhile). */
				if ( !m_condition.wait(lock, stopToken, [this] () EMEN_REQUIRES(m_entriesAccess) {
					return !m_entries.empty();
				}) )
				{
					break;
				}

				m_entries.swap(localQueue);
			}

			while ( !localQueue.empty() )
			{
				this->writeEntry(file, localQueue.front());

				localQueue.pop();
			}

			/* NOTE: Force to write into the file. */
			file.flush();
		}

		/* NOTE: Write the file end. */
		this->writeFooter(file);
	}

	void
	TracerLogger::writeHeader (std::ostream & file) const noexcept
	{
		switch ( m_logFormat )
		{
			case LogFormat::Text :
				file << "====== " << EngineName << " " << VersionString << " execution. Beginning at " << std::chrono::steady_clock::now().time_since_epoch().count() << " ======" "\n";
				break;

			case LogFormat::JSON :
				file << "{" "\n";
				break;

			case LogFormat::HTML :
				file <<
					"<!DOCTYPE html>" "\n"
					"<html>" "\n"
					"\t" "<head>" "\n"
					"\t\t" "<title>" << EngineName << " " << VersionString << " execution</title>" "\n"
					"\t" "</head>" "\n"
					"\t" "<body>" "\n"

					"\t\t" "<h1>" << EngineName << " " << VersionString << " execution</h1>" "\n"
					"\t\t" "<p>Beginning at " << std::chrono::steady_clock::now().time_since_epoch().count() << "</p>" "\n";
				break;
		}
	}

	void
	TracerLogger::writeEntry (std::ostream & file, const TracerEntry & entry) const noexcept
	{
		switch ( m_logFormat )
		{
			case LogFormat::Text :
				file <<
					"[" << entry.time().time_since_epoch().count() << "]"
					"[" << entry.tag() << "]"
					"[" << to_string(entry.severity()) << "]"
					"[" << entry.location().file_name() << ':' << entry.location().line() << ':' << entry.location().column() << " `" << entry.location().function_name() << "`]" "\n"
					<< entry.message() << '\n';
				break;

			case LogFormat::JSON :
				file <<
					"\t" "{" "\n"
					"\t\t" "\"tag\" : " << entry.tag() << " @ <small><i>" << entry.location().file_name() << ':' << entry.location().line() << ':' << entry.location().column() << " `" << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t" "\"filename\" : " << entry.location().file_name() << ':' << entry.location().line() << ':' << entry.location().column() << " `" << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t" "\"line\" : " <<  entry.location().line() << ':' << entry.location().column() << " `" << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t" "\"column\" :" << entry.location().column() << " `" << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t" "\"function\" : " << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t" "<p class=\"entry-time\">Time: " << entry.time().time_since_epoch().count() << "</p>" "\n"
					"\t\t" "<p class=\"entry-thread\">Thread: " << entry.threadId() << "</p>" "\n"
					"\t\t" "<p class=\"entry-severity\">Severity: " << to_string(entry.severity()) << "<p/>" "\n"
					"\t\t" "<pre class=\"entry-message\">" "\n"
					<< entry.message() << "\n"
					"\t\t" "</pre>" "\n"
					"\t" "}" "\n";
				break;

			case LogFormat::HTML :
				file <<
					"\t\t" "<div>" "\n"
					"\t\t\t" "<h2 class=\"entry-tag\">" << entry.tag() << " @ <small><i>" << entry.location().file_name() << ':' << entry.location().line() << ':' << entry.location().column() << " `" << entry.location().function_name() << '`' << "</i></small></h2>" "\n"
					"\t\t\t" "<p class=\"entry-time\">Time: " << entry.time().time_since_epoch().count() << "</p>" "\n"
					"\t\t\t" "<p class=\"entry-thread\">Thread: " << entry.threadId() << "</p>" "\n"
					"\t\t\t" "<p class=\"entry-severity\">Severity: " << to_string(entry.severity()) << "<p/>" "\n"
					"\t\t\t" "<pre class=\"entry-message\">" "\n"
					<< entry.message() << "\n"
					"\t\t\t" "</pre>" "\n"
					"\t\t" "</div>" "\n";
				break;
		}
	}

	void
	TracerLogger::writeFooter (std::ostream & file) const noexcept
	{
		switch ( m_logFormat )
		{
			case LogFormat::Text :
				file << "====== Log file closed properly ======" "\n";
				break;

			case LogFormat::JSON :
				file << "}" "\n";
				break;

			case LogFormat::HTML :
				file <<
				   "\t\t" "<p>Ending at " << std::chrono::steady_clock::now().time_since_epoch().count() << "</p>" "\n"
				   "\t" "</body>" "\n"
				   "</html>" "\n";
				break;
		}
	}

	Tracer::Tracer (PrivateToken /*token*/) noexcept
	{
#if IS_WINDOWS
		/* NOTE: Before the very first trace goes out. */
		this->enableConsoleUTF8Output();
#endif

		if constexpr ( IsDebug )
		{
			std::cout << "Tracer constructed!" "\n";
		}
	}

	Tracer::~Tracer ()
	{
		/* Ave robustus A.0: stop routing base diagnostics here before teardown
		 * (base falls back to its default cerr sink). */
		Base::Logging::setSink(nullptr);

		this->disableLogger();

		if constexpr ( IsDebug )
		{
			std::cout << "Tracer instance destroyed!" "\n";
		}

#if IS_WINDOWS
		/* NOTE: After the last trace, the console belongs to the parent shell again. */
		this->restoreConsoleOutputCodePage();
#endif
	}

#if IS_WINDOWS
	void
	Tracer::enableConsoleUTF8Output () noexcept
	{
		/* NOTE: Returns 0 when no console is attached to this process (WINDOWS subsystem,
		 * public release builds): there is nothing to switch. */
		const auto previousCodePage = GetConsoleOutputCP();

		if ( previousCodePage == 0 || previousCodePage == CP_UTF8 )
		{
			return;
		}

		/* NOTE: Only remember the previous code page once the switch actually succeeded,
		 * so the destructor never restores a value that was never replaced. Every CEF
		 * sub-process shares the same console: the first one switches it, the others take
		 * the early return above. */
		if ( SetConsoleOutputCP(CP_UTF8) != FALSE )
		{
			m_previousConsoleOutputCodePage = previousCodePage;
		}
	}

	void
	Tracer::restoreConsoleOutputCodePage () noexcept
	{
		if ( m_previousConsoleOutputCodePage == 0 )
		{
			return;
		}

		SetConsoleOutputCP(m_previousConsoleOutputCodePage);

		m_previousConsoleOutputCodePage = 0;
	}
#endif

	void
	Tracer::earlySetup (const Arguments & arguments, std::string processName, bool childProcess) noexcept
	{
		m_processName = std::move(processName);

		m_isChildProcess = childProcess;

		/* Ave robustus A.0: route emeraude-base diagnostics into this Tracer. Registered
		 * before the early returns (-q / --disable-log) so it is always installed; trace()
		 * applies the disabled/tag-filter state at call time. Reset in ~Tracer(). */
		Base::Logging::setSink([] (Severity severity, const char * tag, std::string_view message) {
			Tracer::getInstance().trace(severity, tag, message);
		});

		/* NOTE: Register once PPID and PID for this tracer. */
#if IS_LINUX || IS_MACOS
		m_parentProcessID = getppid();
		m_processID = getpid();
#elif IS_WINDOWS
		const auto PID = GetCurrentProcessId();

		m_parentProcessID = PlatformSpecific::getParentProcessId(PID);
		m_processID = static_cast< int >(PID);
#endif

		if ( const auto argument = arguments.get("--filter-tags") )
		{
			for ( const auto & term : String::explode(argument.value(), ',', false) )
			{
				this->addTagFilter(String::trim(term));
			}
		}

		if ( arguments.isSwitchPresent("-q", "--disable-tracing") )
		{
			std::cout << "Tracer disabled on startup !" "\n";

			m_isTracerDisabled = true;
		}

		m_serviceInitialized = true;
	}

	void
	Tracer::lateSetup (const Arguments & arguments, const FileSystem & fileSystem, Settings & settings) noexcept
	{
		if ( this->isTracerDisabled() )
		{
			return;
		}

		this->enablePrintOnlyErrors(settings.getOrSetDefault< bool >(TracerPrintOnlyErrorsKey, DefaultTracerPrintOnlyErrors));
		this->enableSourceLocation(settings.getOrSetDefault< bool >(TracerEnableSourceLocationKey, DefaultTracerEnableSourceLocation));
		this->enableThreadInfos(settings.getOrSetDefault< bool >(TracerEnableThreadInfosKey, DefaultTracerEnableThreadInfos));

		m_cacheDirectory = fileSystem.cacheDirectory();
		m_logFormat = to_LogFormat(settings.getOrSetDefault< std::string >(TracerLogFormatKey, DefaultTracerLogFormat));

		/* TODO: Clarify this behavior! */
		const auto argument = arguments.get("-l", "--enable-log");

		/* NOTE: Both keys are read on purpose (no short-circuit): Core/Tracer/EnableLogger must exist in the settings
		 * file, and keep the value the user left in it, even while the forcing key holds the decision — it rules again
		 * the moment that key becomes false. See setLoggerForcingSettingKey(). */
		const auto enabledBySetting = settings.getOrSetDefault< bool >(TracerEnableLoggerKey, m_loggerEnabledByDefault);
		const auto forcedBySetting = !m_loggerForcingSettingKey.empty() && settings.getOrSetDefault< bool >(m_loggerForcingSettingKey, m_loggerForcingSettingKeyDefault);

		if ( enabledBySetting || forcedBySetting || argument.has_value() )
		{
			m_loggerRequestedAtStartup = true;

			/* NOTE: Disable the logger creation at the startup. This is useful for multi-processes application. */
			if ( arguments.isSwitchPresent("--disable-log") )
			{
				return;
			}

			if ( argument.has_value() )
			{
				/* NOTE: IO::u8path(): the argument is UTF-8, and a path built from a std::string goes through the
				 * ANSI code page on Windows. */
				this->enableLogger(IO::u8path(argument.value()));
			}
			else
			{
				const auto logFilepath = this->generateLogFilepath(m_processName);

				this->enableLogger(logFilepath);
			}
		}

		TraceDebug{ClassId} << "The tracer is fully configured for the process '" << m_processName << "'.";
	}

	std::filesystem::path
	Tracer::generateLogFilepath (const std::string & name) const noexcept
	{
		std::stringstream filename;
		filename << "journal-" << name;

		switch ( m_logFormat )
		{
			case LogFormat::Text :
				filename << ".log";
				break;

			case LogFormat::JSON :
				filename << ".json";
				break;

			case LogFormat::HTML :
				filename << ".html";
				break;
		}

		auto cacheDirectory = m_cacheDirectory;

		return cacheDirectory /= Base::IO::u8path(filename.str());
	}

	std::filesystem::path
	Tracer::previousLogFilepath (const std::filesystem::path & logFilepath) noexcept
	{
		auto previousFilepath = logFilepath;
		previousFilepath.replace_filename(IO::u8path(IO::toU8String(logFilepath.stem()) + ".previous" + IO::toU8String(logFilepath.extension())));

		return previousFilepath;
	}

	std::filesystem::path
	Tracer::slotLogFilepath (const std::filesystem::path & logFilepath, uint32_t slot) noexcept
	{
		if ( slot <= 1 )
		{
			return logFilepath;
		}

		auto slotFilepath = logFilepath;
		slotFilepath.replace_filename(IO::u8path(IO::toU8String(logFilepath.stem()) + "_" + std::to_string(slot) + IO::toU8String(logFilepath.extension())));

		return slotFilepath;
	}

	std::filesystem::path
	Tracer::lockFilepath (const std::filesystem::path & logFilepath) noexcept
	{
		auto lockFilepath = logFilepath;
		lockFilepath.replace_filename(IO::u8path(IO::toU8String(logFilepath.filename()) + ".lock"));

		return lockFilepath;
	}

	bool
	Tracer::rotateLogFile (const std::filesystem::path & logFilepath) const noexcept
	{
		std::error_code errorCode;

		if ( !std::filesystem::exists(logFilepath, errorCode) )
		{
			return true;
		}

		/* NOTE: Keep the complete journal of the previous run instead of truncating it: after a crash, it is the only
		 * record of what happened, and the relaunch would otherwise erase it before anyone could read it. */
		const auto previousFilepath = previousLogFilepath(logFilepath);

		std::filesystem::rename(logFilepath, previousFilepath, errorCode);

		if ( !errorCode )
		{
			return true;
		}

		std::stringstream message;
		message << "Unable to keep the previous log file '" << IO::toU8String(logFilepath) << "' as '" << IO::toU8String(previousFilepath) << "' (" << Base::IO::systemErrorText(errorCode) << ") : it is not overwritten, the next journal name is tried.";

		this->trace(Severity::Warning, ClassId, message.str());

		return false;
	}

	bool
	Tracer::enableLogger (const std::filesystem::path & filepath) noexcept
	{
		if ( m_logger != nullptr )
		{
			return true;
		}

		/* NOTE: A journal belongs to ONE live process (engine item tracer-truncates-a-journal-another-process-writes,
		 * 2026-12-19: a second instance truncated the running one's journal on Windows, and moved it to ".previous" on
		 * Linux and macOS). The lock file is taken BEFORE the rotation: holding it, no other live process writes this
		 * journal, so renaming then truncating it is safe. */
		for ( uint32_t slot = 1; slot <= MaxLogFileSlots; ++slot )
		{
			const auto candidate = slotLogFilepath(filepath, slot);
			auto journalLock = Base::IO::FileLock::tryAcquire(lockFilepath(candidate));

			if ( journalLock.status() == Base::IO::FileLockStatus::Held )
			{
				continue;
			}

			if ( !journalLock.owns() )
			{
				std::stringstream message;
				message << "Unable to lock the log file '" << IO::toU8String(candidate) << "' (" << Base::IO::systemErrorText(journalLock.error()) << ") : it is used without a lock.";

				this->trace(Severity::Warning, ClassId, message.str());
			}

			if ( !this->rotateLogFile(candidate) )
			{
				continue;
			}

			m_logger = std::make_unique< TracerLogger >(candidate, m_logFormat, std::move(journalLock));

			if ( !m_logger->start() )
			{
				m_logger.reset();

				this->trace(Severity::Error, ClassId, "Unable to enable the tracer logger!");

				return false;
			}

			/* NOTE: Traced once the logger runs, so the journal itself tells a reader why it carries another name. */
			if ( slot > 1 )
			{
				std::stringstream message;
				message << "The log file '" << IO::toU8String(filepath) << "' belongs to another running process (or could not be rotated) : this run writes '" << IO::toU8String(candidate) << "'.";

				this->trace(Severity::Warning, ClassId, message.str());
			}

			return true;
		}

		std::stringstream message;
		message << "Every journal name of '" << IO::toU8String(filepath) << "' (" << MaxLogFileSlots << ") belongs to another running process or could not be rotated : this run writes no log file.";

		this->trace(Severity::Warning, ClassId, message.str());

		return false;
	}

	std::filesystem::path
	Tracer::logFilepath () const noexcept
	{
		if ( m_logger == nullptr )
		{
			return {};
		}

		return m_logger->filepath();
	}

	void
	Tracer::disableLogger () noexcept
	{
		m_logger.reset();
	}

	void
	Tracer::trace (Severity severity, const char * tag, std::string_view message, const std::source_location & location) const noexcept
	{
		if ( this->isTracerDisabled() || !this->filterTag(tag) )
		{
			return;
		}

		if ( m_logger != nullptr )
		{
			m_logger->push(severity, tag, std::string{message}, location);
		}

		{
			const Base::MutexLock sinkLock{m_consoleAccess};
			for (const auto& sink : m_sinks)
			{
				sink(severity, tag, message);
			}
		}

		std::stringstream trace;

		trace << '[' << to_string(severity) << "][" << tag << ']';

		Tracer::colorizeMessage(trace, severity, message);

		if ( this->isThreadInfosEnabled() )
		{
			this->injectProcessInfo(trace);
		}

		if ( this->isSourceLocationEnabled() )
		{
			trace << "[" << location.file_name() << ':' << location.line() << ':' << location.column() << " `" << location.function_name() << "`]";
		}

		const Base::MutexLock lock{m_consoleAccess};

		switch ( severity )
		{
			case Severity::Debug :
			case Severity::Info :
			case Severity::Success :
				if ( !m_printOnlyErrors )
				{
					std::cout << trace.str() << '\n';
				}
				break;

			case Severity::Warning :
			case Severity::Error :
			case Severity::Fatal :
				std::cerr << trace.str() << '\n';
				break;
		}
	}

	void
	Tracer::traceAPI (const char * tag, const char * functionName, std::string_view message, const std::source_location & location) const noexcept
	{
		if ( m_logger != nullptr )
		{
			std::stringstream logMessage{};
			logMessage << functionName << "() : " << message;

			m_logger->push(Severity::Info, tag, logMessage.str(), location);
		}

		{
			const Base::MutexLock sinkLock{m_consoleAccess};
			for (const auto& sink : m_sinks)
			{
				sink(Severity::Info, tag, message.empty() ? std::string(functionName) + "() called !" : std::string(functionName) + "() : " + std::string(message));
			}
		}

		std::stringstream trace;

		trace << "[" << tag << "] ";

		if ( message.empty() )
		{
			trace << "\033[1;93m" << functionName << "() called !" << "\033[0m ";
		}
		else
		{
			trace << "\033[1;93m" << functionName << "(), " << message << "\033[0m ";
		}

		if ( this->isSourceLocationEnabled() )
		{
			trace << "\n\t" "[" << location.file_name() << ':' << location.line() << ':' << location.column() << " `" << location.function_name() << "`]";
		}

		if ( this->isThreadInfosEnabled() )
		{
			this->injectProcessInfo(trace);
		}

		const Base::MutexLock lock{m_consoleAccess};

		std::cout << trace.str() << "\n";
	}

	void
	Tracer::injectProcessInfo (std::stringstream & stream) const noexcept
	{
		/* ⚠️ macOS printed -1 until 2026-10-03: a thread could not be told from another there. */
		stream << "\n\t" "[PPID:" << m_parentProcessID << "][PID:" << m_processID << "][TID:" << Tracer::currentThreadID() << ']';
	}

	uint64_t
	Tracer::currentThreadID () noexcept
	{
#if IS_LINUX
		return static_cast< uint64_t >(gettid());
#elif IS_MACOS
		uint64_t threadID = 0;

		static_cast< void >(pthread_threadid_np(nullptr, &threadID));

		return threadID;
#elif IS_WINDOWS
		return static_cast< uint64_t >(GetCurrentThreadId());
#else
		return 0;
#endif
	}

	bool
	Tracer::filterTag (const char * tag) const noexcept
	{
		/* There is no tag filtering at all. */
		if ( m_filters.empty() )
		{
			return true;
		}

		/* Checks if a term matches the filter. */
		return std::ranges::any_of(m_filters, [tag] (const auto & filteredTag) {
			return std::strcmp(tag, filteredTag.c_str()) == 0;
		});
	}

	void
	Tracer::colorizeMessage (std::stringstream & stream, Severity severity,  std::string_view message) noexcept
	{
		switch ( severity )
		{
			case Severity::Debug :
				stream << " \033[1;36m" << message << "\033[0m ";
				return;

			case Severity::Success :
				stream << " \033[1;92m" << message << "\033[0m ";
				return;

			case Severity::Warning :
				stream << " \033[1;35m" << message << "\033[0m ";
				return;

			case Severity::Error :
				stream << " \033[1;91m" << message << "\033[0m ";
				return;

			case Severity::Fatal :
				stream << " \033[1;41m" << message << "\033[0m ";
				return;

			case Severity::Info :
				break;
		}

		/* Info, or an out-of-range severity: the message without colour. */
		stream << ' ' << message << ' ';
	}

	void
	Tracer::addSink(Sink sink) noexcept
	{
		const Base::MutexLock lock{m_consoleAccess};
		m_sinks.emplace_back(std::move(sink));
	}

	void
	Tracer::removeAllSinks() noexcept
	{
		const Base::MutexLock lock{m_consoleAccess};

		m_sinks.clear();
	}

	void
	Tracer::traceGLFW (int error, const char * description) noexcept
	{
		std::stringstream message;
		message << description << " (errno:" << error << ')';

		Tracer::getInstance().trace(Severity::Error, "GLFW", message.str(), {});
	}

}

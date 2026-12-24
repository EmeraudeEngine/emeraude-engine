/*
 * src/Saphir/ShaderSourceWatcher.cpp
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

#include "ShaderSourceWatcher.hpp"

/* STL inclusions. */
#include <functional>
#include <memory>
#include <stop_token>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Mutex.hpp"
#include "ShaderSource.hpp"
#include "Tracer.hpp"

namespace EmEn::Saphir
{
	using namespace Base;

	bool
	ShaderSourceWatcher::start (std::function< void () > onUpdate) noexcept
	{
		if ( m_thread.joinable() )
		{
			return true;
		}

		/* NOTE: 'this' is safe here: this object owns the thread, and its destructor joins it. */
		return m_thread.start([this, callback = std::move(onUpdate)] (const std::stop_token & stopToken) {
			this->run(stopToken, callback);
		});
	}

	void
	ShaderSourceWatcher::stop () noexcept
	{
		m_thread.requestStop();
		m_thread.join();
	}

	void
	ShaderSourceWatcher::add (const std::shared_ptr< ShaderSource > & source) noexcept
	{
		if ( source == nullptr )
		{
			return;
		}

		const MutexLock lock{m_sourcesAccess};

		std::erase_if(m_sources, [] (const auto & known) {
			return known.expired();
		});

		m_sources.emplace_back(source);
	}

	std::vector< std::shared_ptr< ShaderSource > >
	ShaderSourceWatcher::livingSources () noexcept
	{
		std::vector< std::shared_ptr< ShaderSource > > sources;

		const MutexLock lock{m_sourcesAccess};

		sources.reserve(m_sources.size());

		std::erase_if(m_sources, [&sources] (const auto & known) {
			auto source = known.lock();

			if ( source == nullptr )
			{
				return true;
			}

			sources.emplace_back(std::move(source));

			return false;
		});

		return sources;
	}

	void
	ShaderSourceWatcher::reload (ShaderSource & source, Report & report) noexcept
	{
		switch ( source.read() )
		{
			case ShaderSource::ReadResult::Unchanged :
				break;

			case ShaderSource::ReadResult::Updated :
				++report.updatedCount;

				TraceInfo{ClassId} << "The shader source '" << source.path() << "' changed, version " << source.revision() << " is in use.";
				break;

			case ShaderSource::ReadResult::Refused :
				report.errors.emplace_back("'" + source.path() + "': " + source.lastError());

				TraceError{ClassId} << "The shader source '" << source.path() << "' is refused, the last valid version (if any) is kept: " << source.lastError() << " !";
				break;
		}
	}

	ShaderSourceWatcher::Report
	ShaderSourceWatcher::reloadAll () noexcept
	{
		const auto sources = this->livingSources();

		Report report{.sourceCount = sources.size(), .updatedCount = 0, .errors = {}};

		for ( const auto & source : sources )
		{
			ShaderSourceWatcher::reload(*source, report);
		}

		return report;
	}

	void
	ShaderSourceWatcher::run (const std::stop_token & stopToken, const std::function< void () > & onUpdate) noexcept
	{
		while ( !stopToken.stop_requested() )
		{
			Report report;

			for ( const auto & source : this->livingSources() )
			{
				if ( stopToken.stop_requested() )
				{
					return;
				}

				if ( source->isOutdated() )
				{
					ShaderSourceWatcher::reload(*source, report);
				}
			}

			if ( report.updatedCount > 0 && onUpdate )
			{
				onUpdate();
			}

			MutexLock lock{m_wakeUpAccess};

			/* NOTE: Waits for the whole period, or the stop. */
			static_cast< void >(m_wakeUp.wait_for(lock, stopToken, Period, [] {
				return false;
			}));
		}
	}
}

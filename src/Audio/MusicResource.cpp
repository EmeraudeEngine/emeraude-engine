/*
 * src/Audio/MusicResource.cpp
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

#include "MusicResource.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <stop_token>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "taglib/fileref.h"
#include "taglib/tag.h"
#include <taglib/tstring.h>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "IO/IO.hpp"
#include "Manager.hpp"
#include "MIDILevelCache.hpp"
#include "MIDIStream.hpp"
#include "PrimaryServices.hpp"
#include "Resources/Container.hpp"
#include "SettingKeys.hpp"
#include "Settings.hpp"
#include "SoundfontResource.hpp"
#include "Tracer.hpp"
#include "WaveFactory/FileIO.hpp"
#include "WaveFactory/Processor.hpp"
#include "WaveFactory/SFXScript.hpp"
#include "WaveFactory/Synthesizer.hpp"

namespace EmEn::Audio
{
	using namespace Base;

	bool
	MusicResource::onDependenciesLoaded (const std::stop_token & stopToken) noexcept
	{
		/* If we have a pending MIDI file, render it now that the soundfont is loaded. */
		if ( !m_pendingMidiPath.empty() )
		{
			if ( m_soundfontDependency == nullptr || !m_soundfontDependency->isValid() )
			{
				TraceError{ClassId} << "Soundfont dependency is not valid for MIDI rendering of '" << this->name() << "' !";

				return false;
			}

			if ( !this->prepareMidi(m_pendingMidiPath, m_soundfontDependency, stopToken) )
			{
				return false;
			}
		}

		/* NOTE: No OpenAL buffer is made here: the track mixer streams the samples through a few buffers of its own
		 * (TrackMixer::TrackStream). Every chunk of every loaded track used to be copied into OpenAL at this point. */

		/* Clear temporary references now that loading is complete. */
		m_pendingMidiPath.clear();
		m_soundfontDependency.reset();

		return true;
	}

	bool
	MusicResource::prepareMidi (const std::filesystem::path & filepath, const std::shared_ptr< SoundfontResource > & soundfont, const std::stop_token & stopToken) noexcept
	{
		auto song = std::make_shared< MIDISong >();
		song->soundfont = soundfont;
		song->frequency = m_frequency;

		if ( !Base::IO::fileGetContents(filepath, song->file) )
		{
			TraceError{ClassId} << "Unable to read the MIDI file '" << Base::IO::toU8String(filepath) << "' !";

			return false;
		}

		WaveFactory::ReadOptions options;
		options.synthesisFrequency = m_frequency;
		options.soundfont = soundfont != nullptr ? soundfont->handle() : nullptr;
		options.stopToken = stopToken;

		const auto level = this->serviceProvider().audioManager().midiLevelCache().estimate(song->file, soundfont != nullptr ? soundfont->contentHash() : 0, options);

		if ( !level.has_value() )
		{
			/* NOTE: A stopped rendering is the owner's doing, not an error (the cancelled loads get one summary line). */
			if ( !stopToken.stop_requested() )
			{
				TraceError{ClassId} << "Unable to render MIDI file '" << Base::IO::toU8String(filepath) << "' !";
			}

			return false;
		}

		song->gain = level->gain;
		song->frameCount = static_cast< size_t >(level->seconds * static_cast< double >(m_frequency.hz()));

		m_midiSong = std::move(song);

		return true;
	}

	size_t
	MusicResource::midiBytes () const noexcept
	{
		return m_midiSong != nullptr ? sizeof(MIDISong) + m_midiSong->file.capacity() : 0;
	}

	float
	MusicResource::duration () const noexcept
	{
		if ( !this->isLoaded() )
		{
			return 0.0F;
		}

		if ( m_midiSong != nullptr )
		{
			return static_cast< float >(m_midiSong->frameCount) / static_cast< float >(m_midiSong->frequency.hz());
		}

		return m_localData.seconds();
	}

	void
	MusicResource::readMetaData (const std::filesystem::path & filepath) noexcept
	{
		const TagLib::FileRef file{filepath.c_str()};

		/* NOTE: The tags are optional metadata: a file TagLib does not read is no error (it was one, 2026-10-18). */
		if ( file.isNull() )
		{
			TraceInfo{ClassId} << "No audio tag read from '" << Base::IO::toU8String(filepath) << "'.";

			return;
		}

		const auto * tag = file.tag();

		if ( tag == nullptr )
		{
			TraceWarning{ClassId} << "Unable to read audio metadata from '" << Base::IO::toU8String(filepath) << "' !";

			return;
		}

		m_title = tag->title().to8Bit(true);
		m_artist = tag->artist().to8Bit(true);
	}

	bool
	MusicResource::load () noexcept
	{
		if ( !Manager::isAudioSystemAvailable() )
		{
			return true;
		}

		const auto & audioManager = this->serviceProvider().audioManager();

		m_frequency = audioManager.frequencyPlayback();

		if ( !this->beginLoading() )
		{
			return false;
		}

		const auto sampleRate = static_cast< size_t >(m_frequency.hz());

		/* Music box arrangement of "Crocodile Tears", composed by Frank Klepacki
		 * for the video game "The Legend of Kyrandia: Hand of Fate" (1993).
		 * Notes extracted directly from the original MIDI (3 channels, 84 BPM).
		 * Looped 5 times (~71 seconds) with music box timbre. */
		constexpr float BPM = 72.0F;
		constexpr float SecondsPerBeat = 60.0F / BPM;
		const auto samplesPerBeat = static_cast< size_t >(SecondsPerBeat * static_cast< float >(sampleRate));

		/* The original piece spans ~19.05 beats. Tight loop with minimal
		 * gap so the next repetition starts almost immediately. */
		constexpr float LoopBeats = 19.10F;
		constexpr size_t Repetitions = 5;
		const auto loopSamples = static_cast< size_t >(LoopBeats * static_cast< float >(samplesPerBeat));
		const auto totalSamples = loopSamples * Repetitions;

		/* Note event: exact position and duration in beats, with frequency. */
		struct NoteEvent
		{
			float startBeat;
			float durationBeats;
			float frequency;
		};

		/* Main melody (channel 2 from the original MIDI). */
		constexpr std::array< NoteEvent, 47 > melodyNotes = {{
			{ 0.00F, 0.58F, 523.25F}, /* C5   */
			{ 0.58F, 0.31F, 783.99F}, /* G5   */
			{ 0.89F, 0.29F, 739.99F}, /* F#5  */
			{ 1.18F, 0.60F, 783.99F}, /* G5   */
			{ 1.78F, 0.60F, 880.00F}, /* A5   */
			{ 2.38F, 0.60F, 880.00F}, /* A5   */
			{ 2.97F, 0.29F, 698.46F}, /* F5   */
			{ 3.26F, 0.31F, 659.26F}, /* E5   */
			{ 3.57F, 1.18F, 698.46F}, /* F5   */
			{ 4.75F, 0.60F, 493.88F}, /* B4   */
			{ 5.35F, 0.31F, 783.99F}, /* G5   */
			{ 5.65F, 0.29F, 698.46F}, /* F5   */
			{ 5.94F, 0.60F, 783.99F}, /* G5   */
			{ 6.54F, 0.60F, 698.46F}, /* F5   */
			{ 7.14F, 0.60F, 659.26F}, /* E5   */
			{ 7.74F, 0.29F, 392.00F}, /* G4   */
			{ 8.03F, 0.29F, 659.26F}, /* E5   */
			{ 8.32F, 0.31F, 587.33F}, /* D5   */
			{ 8.62F, 0.29F, 493.88F}, /* B4   */
			{ 8.92F, 0.31F, 329.63F}, /* E4   */
			{ 9.22F, 0.29F, 493.88F}, /* B4   */
			{ 9.51F, 0.60F, 523.25F}, /* C5   */
			{10.11F, 0.29F, 440.00F}, /* A4   */
			{10.40F, 0.31F, 392.00F}, /* G4   */
			{10.71F, 0.60F, 440.00F}, /* A4   */
			{11.31F, 0.60F, 523.25F}, /* C5   */
			{11.90F, 0.58F, 493.88F}, /* B4   */
			{12.49F, 0.31F, 392.00F}, /* G4   */
			{12.79F, 0.29F, 329.63F}, /* E4   */
			{13.08F, 0.60F, 392.00F}, /* G4   */
			{13.68F, 0.60F, 493.88F}, /* B4   */
			{14.28F, 0.29F, 440.00F}, /* A4   */
			{14.57F, 0.31F, 493.88F}, /* B4   */
			{14.88F, 0.29F, 523.25F}, /* C5   */
			{15.17F, 0.31F, 587.33F}, /* D5   */
			{15.47F, 0.29F, 659.26F}, /* E5   */
			{15.76F, 0.31F, 587.33F}, /* D5   */
			{16.07F, 0.29F, 523.25F}, /* C5   */
			{16.36F, 0.29F, 493.88F}, /* B4   */
			{16.65F, 0.31F, 392.00F}, /* G4   */
			{16.96F, 0.29F, 493.88F}, /* B4   */
			{17.25F, 0.31F, 587.33F}, /* D5   */
			{17.56F, 0.29F, 698.46F}, /* F5   */
			{17.85F, 0.31F, 783.99F}, /* G5   */
			{18.15F, 0.29F, 698.46F}, /* F5   */
			{18.44F, 0.29F, 587.33F}, /* D5   */
			{18.74F, 0.31F, 493.88F}  /* B4   */
		}};

		/* Single mono synth piano sound, duplicated to stereo. */
		WaveFactory::Wave< int16_t > monoWave;
		WaveFactory::Synthesizer synth{monoWave, totalSamples, m_frequency};

		/* Convert beat position to sample index. */
		const auto beatToSample = [&samplesPerBeat] (float beat) -> size_t
		{
			return static_cast< size_t >(beat * static_cast< float >(samplesPerBeat));
		};

		/* Transpose one octave down for a warmer, deeper tone. */

		/* Place each melody note: single sine wave, transposed down. */
		for ( size_t rep = 0; rep < Repetitions; ++rep )
		{
			const auto loopOffset = rep * loopSamples;

			for ( const auto & note : melodyNotes )
			{
				constexpr float Transpose = 0.5F;
				const auto start = loopOffset + beatToSample(note.startBeat);
				auto length = beatToSample(note.durationBeats);

				if ( start >= totalSamples )
				{
					break;
				}

				length = std::min(length, totalSamples - start);

				synth.setRegion(start, length);
				synth.sineWave(note.frequency * Transpose, 0.55F);
				synth.applyADSR(0.01F, 0.03F, 0.60F, 0.01F);
				synth.applyFadeIn(0.005F);
				synth.applyFadeOut(0.005F);
			}
		}

		/* Smooth loop boundaries: short fade-out at the end of each repetition
		 * and fade-in at the start of the next to eliminate clicks. */
		constexpr float FadeTime = 0.03F; /* 30ms crossfade */
		const auto fadeSamples = static_cast< size_t >(FadeTime * static_cast< float >(sampleRate));

		for ( size_t rep = 0; rep < Repetitions; ++rep )
		{
			const auto loopOffset = rep * loopSamples;

			/* Fade-in at the start of each repetition (except the very first). */
			if ( rep > 0 )
			{
				synth.setRegion(loopOffset, std::min(fadeSamples, totalSamples - loopOffset));
				synth.applyFadeIn(FadeTime);
			}

			/* Fade-out at the end of each repetition (except the very last). */
			if ( rep < Repetitions - 1 )
			{
				const auto fadeStart = loopOffset + loopSamples - fadeSamples;

				if ( fadeStart < totalSamples )
				{
					synth.setRegion(fadeStart, std::min(fadeSamples, totalSamples - fadeStart));
					synth.applyFadeOut(FadeTime);
				}
			}
		}

		/* Apply global effects. */
		synth.resetRegion();

		/* Chorus for slight width. */
		synth.applyChorus(0.35F, 4.5F, 0.22F);

		/* Warm reverb for depth. */
		synth.applyReverb(0.55F, 0.35F, 0.30F);

		/* Final normalization. */
		synth.normalize();

		/* Duplicate mono to stereo. */
		m_localData.initialize(totalSamples, WaveFactory::Channels::Stereo, m_frequency);
		auto & stereoData = m_localData.data();
		const auto & monoData = monoWave.data();

		for ( size_t sampleIndex = 0; sampleIndex < totalSamples; ++sampleIndex )
		{
			stereoData[sampleIndex * 2] = monoData[sampleIndex];
			stereoData[(sampleIndex * 2) + 1] = monoData[sampleIndex];
		}

		return this->setLoadSuccess(true);
	}

	bool
	MusicResource::load (const std::filesystem::path & filepath) noexcept
	{
		if ( !Manager::isAudioSystemAvailable() )
		{
			return true;
		}

		const auto & audioManager = this->serviceProvider().audioManager();

		m_frequency = audioManager.frequencyPlayback();

		if ( !this->beginLoading() )
		{
			return false;
		}

		/* NOTE: The token of the task loading this resource (never stopped outside one): the decode and the resampling
		 * of a whole track give up as soon as the owner stops its background work, instead of holding the shutdown
		 * until the end of the file (4.3 s measured on a medley). A stopped load fails without an error line. */
		const auto stopToken = this->loadStopToken();

		WaveFactory::ReadOptions readOptions;
		readOptions.stopToken = stopToken;

		/* Check if this is a MIDI file that might need a soundfont. */
		const auto extension = Base::IO::getFileExtension(filepath, true);

		if ( extension == "mid" || extension == "midi" )
		{
			/* Query the soundfont name from settings. */
			const auto soundfontName = this->serviceProvider().primaryServices().settings().getOrSetDefault< std::string >(AudioMusicSoundfontKey, DefaultAudioMusicSoundfont);

			if ( !soundfontName.empty() )
			{
				/* Load the soundfont as a dependency. */
				m_soundfontDependency = this->serviceProvider().container< SoundfontResource >()->getResource(soundfontName, true);

				if ( m_soundfontDependency != nullptr )
				{
					/* Store the MIDI path for later rendering in onDependenciesLoaded(). */
					m_pendingMidiPath = filepath;

					/* Add the soundfont as a dependency - rendering will happen once it's loaded. */
					if ( !this->addDependency(m_soundfontDependency) )
					{
						TraceWarning{ClassId} <<
							"Failed to add soundfont '" << soundfontName << "' as dependency for music '" << this->name() << "'. "
							"Falling back to additive synthesis.";

						m_soundfontDependency.reset();
						m_pendingMidiPath.clear();
					}
					else
					{
						/* Dependency added successfully. Loading will complete in onDependenciesLoaded(). */
						return this->setLoadSuccess(true);
					}
				}
				else
				{
					TraceWarning{ClassId} <<
						"Soundfont '" << soundfontName << "' not found for music '" << this->name() << "'. "
						"Using additive synthesis fallback.";
				}
			}

			/* No soundfont configured or available - use additive synthesis. */
			return this->setLoadSuccess(this->prepareMidi(filepath, nullptr, stopToken));
		}

		/* Standard audio file loading (WAV, MP3, OGG, etc.). */
		if ( !WaveFactory::FileIO::read(filepath, m_localData, readOptions) )
		{
			if ( !stopToken.stop_requested() )
			{
				TraceError{ClassId} << "Unable to load the music file '" << Base::IO::toU8String(filepath) << "' !";
			}

			return this->setLoadSuccess(false);
		}

		/* Read optional metadata from the soundtrack. A procedural music (a JSON SFX script) carries none: TagLib was
		 * asked anyway and every script music logged an error (Windows peer, 2026-10-18). */
		if ( Base::IO::getFileExtension(filepath, true) != "json" )
		{
			this->readMetaData(filepath);
		}

		/* Check frequency for playback within the audio engine. */
		if ( m_localData.frequency() != m_frequency )
		{
			TraceWarning{ClassId} <<
				"Music '" << this->name() << "' frequency mismatch the system ! "
				"Resampling the wave from " << m_localData.frequency().hz() << "Hz to " << m_frequency.hz() << "Hz ...";

			/* Copy the buffer in float (single precision) format. */
			WaveFactory::Processor processor{m_localData};

			/* Launch a resampling process ... */
			if ( !processor.resample(m_frequency, stopToken) )
			{
				if ( !stopToken.stop_requested() )
				{
					TraceError{ClassId} << "Unable to resample the wave to " << m_frequency.hz() << "Hz !";
				}

				return this->setLoadSuccess(false);
			}

			/* Gets back the buffer in 16 bits integer format. */
			if ( !processor.toWave(m_localData) )
			{
				Tracer::error(ClassId, "Unable to copy the fixed wave format !");

				return this->setLoadSuccess(false);
			}
		}

		return this->setLoadSuccess(true);
	}

	bool
	MusicResource::load (const Json::Value & data) noexcept
	{
		if ( !Manager::isAudioSystemAvailable() )
		{
			return true;
		}

		const auto & audioManager = this->serviceProvider().audioManager();

		m_frequency = audioManager.frequencyPlayback();

		if ( !this->beginLoading() )
		{
			return false;
		}

		/* Use SFXScript to generate audio from JSON data. */
		WaveFactory::SFXScript script{m_localData, m_frequency};

		if ( !script.generateFromData(data) )
		{
			TraceError{ClassId} << "Failed to generate music '" << this->name() << "' from JSON data !";

			return this->setLoadSuccess(false);
		}

		return this->setLoadSuccess(true);
	}
}

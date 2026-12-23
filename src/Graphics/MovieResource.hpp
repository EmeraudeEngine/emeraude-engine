/*
 * src/Graphics/MovieResource.hpp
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
#include <cstddef> // IWYU pragma: keep (std::size_t: <cstdint> provides it with libstdc++ only)
#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "Resources/ResourceTrait.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "ImageResource.hpp"
#include "json/json.h"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "Resources/Types.hpp"

/* Forward declarations. */
namespace EmEn::Resources
{
	template< typename resource_t >
	class Container;
}

namespace EmEn::Base
{
	class ThreadPool;
}

namespace EmEn::Graphics
{
	/**
	 * @brief The movie resource class.
	 * @todo FIXME: There is a bug when unloading this resource at the engine shutdown.
	 * The main resources directory is "./data-stores/Movies/".
	 * @extends EmEn::Resources::ResourceTrait This is a loadable resource.
	 */
	class EMEN_API MovieResource final : public Resources::ResourceTrait
	{
		friend class Resources::Container< MovieResource >;

		public:

			/**
			 * @brief A frame from the movie: its pixels, either a store image's (shared, never copied) or its own
			 * (a generated frame), and its duration in milliseconds.
			 */
			class Frame final
			{
				public:

					/**
					 * @brief Constructs an empty frame, to be generated in place (ownedPixmap(), setDuration()).
					 */
					Frame () noexcept = default;

					/**
					 * @brief Constructs a frame owning its pixels.
					 * @param pixmap The pixels, moved in.
					 * @param duration The duration in milliseconds.
					 */
					Frame (Base::PixelFactory::Pixmap< uint8_t > && pixmap, uint32_t duration) noexcept
						: m_pixmap{std::move(pixmap)},
						m_duration{duration}
					{

					}

					/**
					 * @brief Constructs a frame showing a store image's pixels, without copying them.
					 * @param image The loaded image, kept alive by the frame.
					 * @param duration The duration in milliseconds.
					 */
					Frame (std::shared_ptr< ImageResource > image, uint32_t duration) noexcept
						: m_image{std::move(image)},
						m_duration{duration}
					{

					}

					/**
					 * @brief Returns the frame's pixels: the image's when the frame shows one, else its own.
					 * @return const Base::PixelFactory::Pixmap< uint8_t > &
					 */
					[[nodiscard]]
					const Base::PixelFactory::Pixmap< uint8_t > &
					pixmap () const noexcept
					{
						return m_image != nullptr ? m_image->data() : m_pixmap;
					}

					/**
					 * @brief Returns the store image the frame shows.
					 * @return const std::shared_ptr< ImageResource > & Null for a generated frame.
					 */
					[[nodiscard]]
					const std::shared_ptr< ImageResource > &
					image () const noexcept
					{
						return m_image;
					}

					/**
					 * @brief Returns the frame width in pixels: the image's kept metadata when the frame shows one (its
					 * pixels may be released).
					 * @return uint32_t
					 */
					[[nodiscard]]
					uint32_t
					width () const noexcept
					{
						return m_image != nullptr ? m_image->width() : m_pixmap.width();
					}

					/**
					 * @brief Returns the frame height in pixels, as width().
					 * @return uint32_t
					 */
					[[nodiscard]]
					uint32_t
					height () const noexcept
					{
						return m_image != nullptr ? m_image->height() : m_pixmap.height();
					}

					/**
					 * @brief Returns whether the frame is valid and grey-scale, as width().
					 * @return bool
					 */
					[[nodiscard]]
					bool
					isGrayScale () const noexcept
					{
						if ( m_image != nullptr )
						{
							return m_image->width() > 0 && m_image->isGrayScale();
						}

						return m_pixmap.isValid() && m_pixmap.isGrayScale();
					}

					/**
					 * @brief Returns the frame's average colour, as width().
					 * @return Base::PixelFactory::Color< float >
					 */
					[[nodiscard]]
					Base::PixelFactory::Color< float >
					averageColor () const noexcept
					{
						return m_image != nullptr ? m_image->averageColor() : m_pixmap.averageColor();
					}

					/**
					 * @brief Returns the frame's own pixels, to generate them in place.
					 * @note A frame showing an image ignores them (pixmap() answers the image's).
					 * @return Base::PixelFactory::Pixmap< uint8_t > &
					 */
					[[nodiscard]]
					Base::PixelFactory::Pixmap< uint8_t > &
					ownedPixmap () noexcept
					{
						return m_pixmap;
					}

					/**
					 * @brief Returns the bytes of the pixels the frame owns: 0 for a frame showing a store image (counted
					 * by the images' container).
					 * @return size_t
					 */
					[[nodiscard]]
					size_t
					ownedBytes () const noexcept
					{
						return m_pixmap.bytes< size_t >();
					}

					/**
					 * @brief Returns the frame duration in milliseconds.
					 * @return uint32_t
					 */
					[[nodiscard]]
					uint32_t
					duration () const noexcept
					{
						return m_duration;
					}

					/**
					 * @brief Sets the frame duration in milliseconds.
					 * @param duration The duration.
					 */
					void
					setDuration (uint32_t duration) noexcept
					{
						m_duration = duration;
					}

				private:

					std::shared_ptr< ImageResource > m_image;
					Base::PixelFactory::Pixmap< uint8_t > m_pixmap;
					uint32_t m_duration{0};
			};

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MovieResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::None};

			/**
			 * @brief Constructs a movie resource.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource [std::move].
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			explicit
			MovieResource (Resources::AbstractServiceProvider & serviceProvider, std::string name, uint32_t resourceFlags = 0) noexcept
				: ResourceTrait{serviceProvider, std::move(name), resourceFlags}
			{

			}

			/**
			 * @brief Returns the unique identifier for this class [Thread-safe].
			 * @return size_t
			 */
			static
			size_t
			getClassUID () noexcept
			{
				return Base::Hash::FNV1a(ClassId);
			}

			/** @copydoc EmEn::Base::ObservableTrait::classUID() const */
			[[nodiscard]]
			size_t
			classUID () const noexcept override
			{
				return getClassUID();
			}

			/** @copydoc EmEn::Base::ObservableTrait::is() const */
			[[nodiscard]]
			bool
			is (size_t classUID) const noexcept override
			{
				return classUID == getClassUID();
			}

			/** @copydoc EmEn::Resources::ResourceTrait::classLabel() const */
			[[nodiscard]]
			const char *
			classLabel () const noexcept override
			{
				return ClassId;
			}

			/** @copydoc EmEn::Resources::ResourceTrait::load() */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const std::filesystem::path &) */
			bool load (const std::filesystem::path & filepath) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t
			memoryOccupied () const noexcept override
			{
				size_t bytes = sizeof(*this);

				for ( const auto & frame : m_frames )
				{
					bytes += frame.ownedBytes();
				}

				return bytes;
			}

			/**
			 * @brief Returns the pixmap.
			 * @param frameIndex The frame number.
			 * @return const Libraries::PixelFactory::Pixmap< uint8_t > &
			 */
			[[nodiscard]]
			const Base::PixelFactory::Pixmap< uint8_t > & data (size_t frameIndex) const noexcept;

			/**
			 * @brief Returns the frames from the movie.
			 * @return const std::vector< Frame > &
			 */
			[[nodiscard]]
			const std::vector< Frame > &
			frames () const noexcept
			{
				return m_frames;
			}

			/**
			 * @brief Takes a lease on every store image the frames show, for an upload reading their pixels; a released
			 * image is reloaded first (ResourceTrait::acquireLocalData(): blocking, load-time readers only).
			 * @param leases The leases, appended.
			 * @return bool False when one of those images could not come back.
			 */
			[[nodiscard]]
			bool leaseFrameImages (std::vector< LocalDataLease > & leases) const noexcept;

			/**
			 * @brief Declares the store images the frames show releasable: an upload consumed their pixels.
			 */
			void markFrameImagesReleasable () const noexcept;

			/**
			 * @brief Returns the width of the movie.
			 * @note Returns the width of the first frame.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			width () const noexcept
			{
				return m_frames.empty() ? 0 : m_frames[0].width();
			}

			/**
			 * @brief Returns the height of the movie.
			 * @note Returns the height of the first frame.
			 * @return size_t
			 */
			[[nodiscard]]
			uint32_t
			height () const noexcept
			{
				return m_frames.empty() ? 0 : m_frames[0].height();
			}

			/**
			 * @brief Returns whether frames are all gray scale.
			 * @return bool
			 */
			[[nodiscard]]
			bool isGrayScale () const noexcept;

			/**
			 * @brief Generates procedural animated water normal maps using FBM Perlin noise.
			 * @param size The texture resolution in pixels (square). E.g. 256, 512.
			 * @param frameCount The number of animation frames to generate.
			 * @param frameDuration The duration of each frame in milliseconds.
			 * @param scale The noise frequency controlling visible ripple density. Default 8.0.
			 * @param seed The random seed for reproducibility. Default 0.
			 * @param octaves The FBM octave count (detail levels). Default 4.
			 * @param persistence The amplitude decay per octave in [0,1]. Default 0.5.
			 * @param strength The normal map intensity (bumpiness). Default 2.0.
			 * @param threadPool A pointer to a thread pool. Default sequential loading.
			 * @return bool
			 */
			bool loadWaterNormals (uint32_t size, uint32_t frameCount, uint32_t frameDuration, float scale = 8.0F, uint32_t seed = 0, uint32_t octaves = 4, float persistence = 0.5F, float strength = 2.0F, Base::ThreadPool * threadPool = nullptr) noexcept;

			/**
			 * @brief Loads the movie from frames the CALLER composed in memory.
			 * @note The in-memory counterpart of the JSON paths: a procedural or format-specific
			 * producer (a WAD materializer building a Doom flipbook out of palette-decoded patches,
			 * for instance) has no file to point at and no reason to serialize one.
			 * @warning EVERY frame must share the same dimensions and channel count, four (RGBA) or one
			 * (grey-scale). Vulkan::Image::create() takes the extent from frame 0 and concatenates every
			 * frame's bytes into one staging buffer WITHOUT validating the rest, so a mismatched frame
			 * silently corrupts the upload. This method rejects the load instead.
			 * @param frames The frames, each a pixmap and its duration in milliseconds. Moved from.
			 * @return bool
			 */
			bool load (std::vector< Frame > && frames) noexcept;

			/**
			 * @brief Returns the average color of the movie.
			 * @return Libraries::PixelFactory::Color< float >
			 */
			[[nodiscard]]
			Base::PixelFactory::Color< float > averageColor () const noexcept;

			/**
			 * @brief Returns the duration in milliseconds.
			 * @return size_t
			 */
			[[nodiscard]]
			uint32_t
			duration () const noexcept
			{
				return m_duration;
			}

			/**
			 * @brief Returns the number of frames.
			 * @return size_t
			 */
			[[nodiscard]]
			uint32_t
			frameCount () const noexcept
			{
				return static_cast< uint32_t >(m_frames.size());
			}

			/**
			 * @brief Returns the index of the frame at a specific time.
			 * @param timePoint A time point in milliseconds.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t frameIndexAt (uint32_t timePoint) const noexcept;

			/**
			 * @brief Sets whether the animation is looping.
			 * @param state The state.
			 */
			void
			setLoopState (bool state) noexcept
			{
				m_looping = state;
			}

			/**
			 * @brief Returns whether the animation is looping.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isLooping () const noexcept
			{
				return m_looping;
			}

		private:

			/**
			 * @brief Checks that the frames can be uploaded: frame 0 is not empty and has four channels or one, and every
			 * frame has its dimensions and its channel count. The upload reads the extent and the format from frame 0 and
			 * concatenates every frame (a grey-scale image file keeps one channel since graphics § 39, D8 step 2).
			 * @note Reads the pixels of the store images the frames show under a lease, reloading the released ones
			 * (blocking: a loading thread only).
			 * @param frames The frames.
			 * @return bool False, with an error naming the movie and the frame.
			 */
			[[nodiscard]]
			bool checkFrames (const std::vector< Frame > & frames) const noexcept;

			/**
			 * @brief Takes a lease on every store image some frames show, as leaseFrameImages().
			 * @param frames The frames.
			 * @param leases The leases, appended.
			 * @return bool False when one of those images could not come back.
			 */
			[[nodiscard]]
			static bool leaseImages (const std::vector< Frame > & frames, std::vector< LocalDataLease > & leases) noexcept;

			/** @copydoc EmEn::Resources::ResourceTrait::onDependenciesLoaded() */
			[[nodiscard]]
			bool onDependenciesLoaded (const std::stop_token & stopToken) noexcept override;

			/**
			 * @brief Loads a movie based on a numerical sequence of files.
			 * @param data A reference to a JSON value.
			 * @return bool
			 */
			bool loadParametric (const Json::Value & data) noexcept;

			/**
			 * @brief Loads a manual version of a movie.
			 * @param data A reference to a JSON value.
			 * @return bool
			 */
			bool loadManual (const Json::Value & data) noexcept;

			/**
			 * @brief Updates the full duration of the movie.
			 */
			void updateDuration () noexcept;

			/**
			 * @brief Returns the frame duration from the JSON resource description.
			 * @param data A reference to a JSON node.
			 * @param frameCount The animation frame count for calculation.
			 * @return uint32_t
			 */
			[[nodiscard]]
			static uint32_t extractFrameDuration (const Json::Value & data, uint32_t frameCount) noexcept;

			/**
			 * @brief extractCountWidth
			 * @param basename A reference to the frame filename pattern, holding the frame number width as a tag (e.g. "frame_{4}.png").
			 * @param replaceKey A reference to a string receiving the tag to substitute with the frame number (e.g. "{4}").
			 * @return uint32_t
			 */
			static uint32_t extractCountWidth (const std::string & basename, std::string & replaceKey) noexcept;

			static constexpr uint32_t BaseTime{1000};
			static constexpr uint32_t DefaultFrameDuration{BaseTime / 30};

			std::vector< Frame > m_frames;
			uint32_t m_duration{0};
			bool m_looping{true};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using Movies = Container< Graphics::MovieResource >;
}

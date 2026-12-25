/*
 * src/Graphics/FlameField.cpp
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

#include "FlameField.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <numbers>
#include <numeric>
#include <vector>

/* Local inclusions. */
#include "Algorithms/GradientNoise.hpp"
#include "Math/Base.hpp"
#include "PixelFactory/EmissionRamp.hpp"

namespace EmEn::Graphics
{
	using namespace Base;
	using namespace Base::Math;

	namespace
	{
		/** @brief The octaves of the noise. */
		constexpr uint32_t NoiseOctaves{3};
		/** @brief The seeds of its two channels. */
		constexpr std::array< uint32_t, FlameField::NoiseChannels > NoiseSeeds{0xF1A3E001U, 0xF1A3E002U};
		/** @brief The deviations the noise spans on each side of its middle before it is cut. */
		constexpr auto NoiseDeviations{2.2F};

		/** @brief The acceleration of gravity, in m/s². */
		constexpr auto Gravity{9.81F};
		/** @brief The apparent speed over the square root of gravity × height. */
		constexpr auto SpeedFactor{0.38F};

		/** @brief The cells the tongues rise by, for one width of rise. */
		constexpr auto RiseCells{0.42F};
		/** @brief The cells the folds rise by, for one width of rise and one fold across the width. */
		constexpr auto FoldCells{0.33F};

		constexpr auto VoxelsPerCell{static_cast< float >(FlameField::NoiseSize) / static_cast< float >(FlameField::NoiseCells)};

		using Noise = std::array< float, FlameField::NoiseChannels >;

		/** @brief GLSL's smoothstep(). */
		[[nodiscard]]
		float
		smoothStep (float low, float high, float value) noexcept
		{
			const auto t = std::clamp((value - low) / (high - low), 0.0F, 1.0F);

			return t * t * (3.0F - (2.0F * t));
		}

		/**
		 * @brief Grows one channel of the noise, brought to [0, 1] around 0.5.
		 * @param seed The seed.
		 * @param voxels A reference to the voxels.
		 * @param channel The channel to write.
		 */
		void
		growNoise (uint32_t seed, std::vector< uint8_t > & voxels, uint32_t channel) noexcept
		{
			constexpr auto Size = FlameField::NoiseSize;
			constexpr auto CellsPerVoxel{1.0F / VoxelsPerCell};

			const Algorithms::GradientNoise< float > noise{{.seed = seed, .period = FlameField::NoiseCells}};

			std::vector< float > values;
			values.reserve(static_cast< size_t >(Size) * Size * Size);

			for ( uint32_t z = 0; z < Size; ++z )
			{
				for ( uint32_t y = 0; y < Size; ++y )
				{
					for ( uint32_t x = 0; x < Size; ++x )
					{
						values.emplace_back(noise.generateOctaves(
							(static_cast< float >(x) + 0.5F) * CellsPerVoxel,
							(static_cast< float >(y) + 0.5F) * CellsPerVoxel,
							(static_cast< float >(z) + 0.5F) * CellsPerVoxel,
							NoiseOctaves
						));
					}
				}
			}

			const auto count = static_cast< float >(values.size());
			const auto mean = std::accumulate(values.cbegin(), values.cend(), 0.0F) / count;
			const auto variance = std::accumulate(values.cbegin(), values.cend(), 0.0F, [mean] (float sum, float value) {
				return sum + ((value - mean) * (value - mean));
			}) / count;
			const auto scale = 0.5F / (NoiseDeviations * std::sqrt(variance));

			auto voxel = voxels.begin() + static_cast< std::ptrdiff_t >(channel);

			for ( const auto value : values )
			{
				*voxel = static_cast< uint8_t >(std::lround(std::clamp(0.5F + ((value - mean) * scale), 0.0F, 1.0F) * 255.0F));

				if ( std::distance(voxel, voxels.end()) > static_cast< std::ptrdiff_t >(FlameField::NoiseChannels) )
				{
					std::advance(voxel, FlameField::NoiseChannels);
				}
			}
		}

		/** @brief One axis of a filtered read: the two voxels, wrapped, and the share of the second. */
		struct Axis
		{
			size_t low{0};
			size_t high{0};
			float share{0.0F};
		};

		/**
		 * @brief Places a coordinate between two voxels, as a repeating sampler does.
		 * @param cells The coordinate, in cells.
		 * @return Axis
		 */
		[[nodiscard]]
		Axis
		place (float cells) noexcept
		{
			constexpr auto Mask = static_cast< int32_t >(FlameField::NoiseSize - 1U);

			const auto voxel = (cells * VoxelsPerCell) - 0.5F;
			const auto floor = std::floor(voxel);
			const auto index = static_cast< int32_t >(floor);

			/* Two's complement: the mask of a power of two wraps a negative index too. */
			return {.low = static_cast< size_t >(index & Mask), .high = static_cast< size_t >((index + 1) & Mask), .share = voxel - floor};
		}

		/**
		 * @brief Reads the noise as the trilinear, repeating sampler of the march does, at its finest level.
		 * @param voxels The voxels.
		 * @param x The X coordinate, in cells.
		 * @param y The Y coordinate, in cells.
		 * @param z The Z coordinate, in cells.
		 * @return Noise In [0, 1].
		 */
		[[nodiscard]]
		Noise
		readNoise (std::span< const uint8_t > voxels, float x, float y, float z) noexcept
		{
			constexpr size_t Size = FlameField::NoiseSize;

			const auto axisX = place(x);
			const auto axisY = place(y);
			const auto axisZ = place(z);

			Noise result{};
			size_t channel = 0;

			for ( auto & value : result )
			{
				const auto row = [&] (size_t indexY, size_t indexZ) {
					const auto start = ((indexZ * Size) + indexY) * Size;
					const auto low = static_cast< float >(voxels[((start + axisX.low) * FlameField::NoiseChannels) + channel]);
					const auto high = static_cast< float >(voxels[((start + axisX.high) * FlameField::NoiseChannels) + channel]);

					return low + ((high - low) * axisX.share);
				};
				const auto slice = [&] (size_t indexZ) {
					const auto low = row(axisY.low, indexZ);

					return low + ((row(axisY.high, indexZ) - low) * axisY.share);
				};
				const auto low = slice(axisZ.low);

				value = (low + ((slice(axisZ.high) - low) * axisZ.share)) / 255.0F;
				++channel;
			}

			return result;
		}

		/** @brief How many points cut the box on each axis. */
		constexpr size_t GridWidth{16};
		constexpr size_t GridHeight{20};
		constexpr size_t GridDepth{16};
		constexpr size_t GridSlice{GridWidth * GridHeight};

		/** @brief What a point of the grid holds. */
		struct Point
		{
			/** @brief The light it emits, in linear sRGB. */
			Vector< 3, float > light;
			/** @brief Its density. */
			float density{0.0F};
			/** @brief The share of its light which leaves the flame, summed over the axes. */
			float escape{0.0F};
		};

		/** @brief One line of points among those of a grid. */
		struct Line
		{
			/** @brief How many points it holds. */
			size_t count{0};
			/** @brief How far apart they are. */
			size_t stride{1};
		};

		/**
		 * @brief Adds to the points of a line how much of their light leaves it by each end.
		 * @param points The points, from the first one of the line.
		 * @param line A reference to the line.
		 * @param depthPerDensity The optical depth of one step at full density.
		 */
		void
		addEscape (std::span< Point > points, const Line & line, float depthPerDensity) noexcept
		{
			auto total = 0.0F;

			for ( size_t index = 0; index < line.count; ++index )
			{
				total += points[index * line.stride].density * depthPerDensity;
			}

			auto before = 0.0F;

			for ( size_t index = 0; index < line.count; ++index )
			{
				auto & point = points[index * line.stride];
				const auto own = point.density * depthPerDensity;
				const auto middle = before + (own * 0.5F);

				point.escape += exponential(-middle) + exponential(middle - total);
				before += own;
			}
		}
	}

	std::span< const uint8_t >
	FlameField::noiseVoxels () noexcept
	{
		static const auto Voxels = [] {
			std::vector< uint8_t > voxels(static_cast< size_t >(NoiseSize) * NoiseSize * NoiseSize * NoiseChannels);
			uint32_t channel = 0;

			for ( const auto seed : NoiseSeeds )
			{
				growNoise(seed, voxels, channel);
				++channel;
			}

			return voxels;
		}();

		return Voxels;
	}

	float
	FlameField::naturalSpeed (float height) noexcept
	{
		return SpeedFactor * std::sqrt(Gravity * std::max(height, 0.0F));
	}

	FlameField::Phases
	FlameField::phasesAt (std::chrono::nanoseconds time, const Rise & flame) noexcept
	{
		constexpr auto Period = static_cast< double >(NoiseCells);

		const auto rise = std::chrono::duration< double >(time).count() * static_cast< double >(flame.widthsPerSecond);
		const auto shift = static_cast< double >(flame.seed);

		/* The two shifts are unrelated: two seeds are two fires, not one fire at two moments. */
		return {
			.rise = static_cast< float >(std::fmod((rise * static_cast< double >(RiseCells)) + (shift * 1.37), Period)),
			.folds = static_cast< float >(std::fmod((rise * static_cast< double >(FoldCells * flame.folds)) + (shift * 2.61), Period))
		};
	}

	FlameField::Sample
	FlameField::sample (const Vector< 3, float > & box, const Shape & shape, const Phases & phases) noexcept
	{
		/* The box holds the curls at their widest: a flame that sways more is narrower in the same box. */
		const auto margin = 0.5F + shape.turbulence;
		const auto x = box[X] * margin;
		const auto z = box[Z] * margin;
		const auto height = ((box[Y] * 0.5F) + 0.5F) * HeightMargin;
		const auto y = height * shape.aspect;
		const auto lift = std::clamp(height, 0.0F, 1.0F);

		const auto sway = shape.turbulence * (0.1F + (0.9F * lift));
		const auto reach = 0.485F - (0.25F * smoothStep(0.0F, 0.75F, height));
		const auto distanceSquared = (x * x) + (z * z);

		/* Out of the reach of the envelope, whatever the curls do. */
		if ( distanceSquared > (reach + (sway * std::numbers::sqrt2_v< float >)) * (reach + (sway * std::numbers::sqrt2_v< float >)) )
		{
			return {};
		}

		const auto voxels = noiseVoxels();

		/* 1. The curls. */
		const auto curls = readNoise(voxels, x * 1.3F, (y * 0.9F) - (phases.rise * 2.0F), z * 1.3F);
		const auto curlX = curls[0] - 0.5F;
		const auto curlZ = curls[1] - 0.5F;
		const auto swayedX = x + (curlX * 2.0F * sway);
		const auto swayedZ = z + (curlZ * 2.0F * sway);
		const auto radius = std::sqrt((swayedX * swayedX) + (swayedZ * swayedZ)) / reach;

		if ( radius >= 1.0F )
		{
			return {};
		}

		/* 2. The tongues: each column has its own height; the middle burns higher. */
		const auto column = readNoise(voxels, swayedX * shape.tongues, ((y * 0.18F) - phases.rise) + 1.1F, swayedZ * shape.tongues)[0];
		const auto centred = std::min((swayedX * swayedX) + (swayedZ * swayedZ), 0.25F) * 4.0F;
		const auto top = (0.16F + (1.05F * smoothStep(0.3F, 0.8F, column))) * (1.0F - (0.55F * centred));

		/* 3. The envelope. */
		auto core = std::min((1.0F - (radius * radius)) * 1.3F, 1.1F * (1.0F - (height / top)));

		if ( core <= -0.12F )
		{
			return {};
		}

		/* 4. The folds. */
		const auto folds = shape.folds;
		const auto wide = readNoise(voxels, (swayedX * folds) + (curlX * 1.2F), (y * folds * 0.34F) - phases.folds, (swayedZ * folds) + (curlZ * 1.2F))[0];
		const auto fine = readNoise(voxels, (swayedX * folds * 2.3F) + (curlZ * 2.0F), (y * folds * 0.8F) - (phases.folds * 2.0F), (swayedZ * folds * 2.3F) + (curlX * 2.0F))[1];
		const auto fold = (wide * 0.74F) + (fine * 0.26F);

		core += 0.12F - (shape.tearing * (0.22F + (0.6F * lift)) * (1.0F - fold));

		if ( core <= 0.0F )
		{
			return {};
		}

		/* 5. The sheets, around an almost empty middle. */
		const auto offset = (fold - 0.5F) * 18.2F;
		const auto sheet = exponential2(-(offset * offset));
		const auto shell = 1.0F - (shape.hollowness * smoothStep(0.25F, 0.7F, core));
		const auto foot = smoothStep(0.16F * (wide - 0.3F), 0.12F + (0.16F * wide), height);
		const auto heat = std::clamp((core * 1.1F) + (0.55F * sheet * smoothStep(0.0F, 0.3F, core)), 0.0F, 1.0F);

		return {
			.density = std::min(smoothStep(0.0F, 0.16F, core) * ((0.1F * shell) + (sheet * (0.35F + (0.65F * shell)))) * foot, 1.0F),
			.heat = power(heat, 0.8F) * (1.0F - (0.2F * lift))
		};
	}

	Vector< 3, float >
	FlameField::meanLight (const Shape & shape, const Phases & phases, const Glow & glow, const PixelFactory::EmissionRamp & ramp) noexcept
	{
		std::array< Point, GridSlice * GridDepth > points{};

		const std::span< Point > line{points};
		size_t index = 0;

		const auto middleOf = [] (size_t step, size_t count) {
			return (((static_cast< float >(step) + 0.5F) / static_cast< float >(count)) * 2.0F) - 1.0F;
		};

		for ( size_t z = 0; z < GridDepth; ++z )
		{
			for ( size_t y = 0; y < GridHeight; ++y )
			{
				for ( size_t x = 0; x < GridWidth; ++x )
				{
					const auto field = sample({middleOf(x, GridWidth), middleOf(y, GridHeight), middleOf(z, GridDepth)}, shape, phases);
					auto & point = line[index];

					if ( field.density > 0.0F )
					{
						point.density = field.density;
						point.light = ramp.at(glow.coldest + ((glow.hottest - glow.coldest) * field.heat)).radiance(glow.contrast) * field.density;
					}

					++index;
				}
			}
		}

		/* What a point hides from the next one, along each axis of the box, in widths of the flame. */
		const auto widths = 2.0F * (0.5F + shape.turbulence);
		const auto stepX = glow.opticalThickness * widths / static_cast< float >(GridWidth);
		const auto stepY = glow.opticalThickness * HeightMargin * shape.aspect / static_cast< float >(GridHeight);
		const auto stepZ = glow.opticalThickness * widths / static_cast< float >(GridDepth);

		for ( size_t z = 0; z < GridDepth; ++z )
		{
			for ( size_t y = 0; y < GridHeight; ++y )
			{
				addEscape(line.subspan((z * GridSlice) + (y * GridWidth)), {.count = GridWidth, .stride = 1}, stepX);
			}

			for ( size_t x = 0; x < GridWidth; ++x )
			{
				addEscape(line.subspan((z * GridSlice) + x), {.count = GridHeight, .stride = GridWidth}, stepY);
			}
		}

		for ( size_t start = 0; start < GridSlice; ++start )
		{
			addEscape(line.subspan(start), {.count = GridDepth, .stride = GridSlice}, stepZ);
		}

		Vector< 3, float > sum;

		for ( const auto & point : points )
		{
			sum += point.light * (point.escape / 6.0F);
		}

		return sum / static_cast< float >(points.size());
	}
}

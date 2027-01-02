/*
 * src/Graphics/Effects/Camera/LuminanceHistogram.hpp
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
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Forward declarations. */
namespace EmEn::Graphics
{
	class Renderer;
}

namespace EmEn::Vulkan
{
	class Buffer;
	class CommandBuffer;
	class ComputePipeline;
	class DescriptorSet;
	class DescriptorSetLayout;
	class GPUProfiler;
	class PipelineLayout;
	class TextureInterface;
}

namespace EmEn::Graphics::Effects::Camera
{
	/**
	 * @brief The histogram of the luminance of a whole picture: what the auto-exposure meters on.
	 * @details One compute dispatch reads EVERY texel of the scene colour once and files it by the logarithm of its
	 * absolute luminance, whatever the resolution. Each bin also sums where its texels stand inside it, in 64 steps, so the
	 * average of a bin is that of its texels, not its centre: the width of a bin (0.14 EV) never shows in the metering.
	 *
	 * Two kinds of texels are counted apart, and weigh nothing:
	 *  - BLACK, at MinLuminance or under: no exposure makes such a texel visible, and averaged it pulls the exposure of the rest;
	 *  - INVALID, a colour that is not a number.
	 * An infinite colour is an overflow, hence very bright: it is filed in the last bin.
	 *
	 * Every texel read falls in exactly one of them: bins + black + invalid = texelCount(), and the reader refuses a histogram
	 * where that is false (a corrupt read of the video memory).
	 *
	 * Ideas, no code: B. Opsenica, "Automatic Exposure Using a Luminance Histogram", 2019, https://bruop.github.io/exposure/;
	 * A. Tardif, "Adaptive Exposure from Luminance Histograms", https://www.alextardif.com/HistogramLuminance.html (256 bins
	 * reduced in the shared memory of a 16x16 workgroup, the black bin left out of the average).
	 * @note RENDER THREAD only. One buffer for all the frames in flight: they run in order on the graphics queue, and
	 * record() waits for the previous reader.
	 * @note Exported because the exported ToneMapping holds one by value, and its constructors are inline.
	 */
	class EMEN_API LuminanceHistogram final
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"LuminanceHistogram"};

			/** @brief The luminance, in nits, at and under which a texel is black and weighs nothing. */
			static constexpr float MinLuminance{1.0e-4F};

			/** @brief The natural logarithm of the floor: the low edge of the first bin. */
			static constexpr float MinLogLuminance{-9.210340F};

			/** @brief The natural logarithm of the high edge of the last bin: 8.9 million nits, above a sun disc. */
			static constexpr float MaxLogLuminance{16.0F};

			/** @brief The number of bins: one per invocation of a 16x16 workgroup, which adds its own to the buffer. */
			static constexpr uint32_t BinCount{256};

			/**
			 * @brief The most texels one histogram reads, above which one in four is read, then one in nine, and so on.
			 * @note The steps of a bin are summed in 32 bits: 2^26 texels x 63 steps stay under 2^32. An 8K picture is 33 million.
			 */
			static constexpr uint32_t MaxTexelCount{1U << 26U};

			/**
			 * @brief Constructs the histogram (no GPU resource).
			 * @note Out of line with the destructor: the members hold smart pointers to forward-declared Vulkan types.
			 */
			LuminanceHistogram () noexcept;

			/**
			 * @brief Destructs the histogram.
			 */
			~LuminanceHistogram () noexcept;

			LuminanceHistogram (const LuminanceHistogram & copy) noexcept = delete;
			LuminanceHistogram (LuminanceHistogram && copy) noexcept = delete;
			LuminanceHistogram & operator= (const LuminanceHistogram & copy) noexcept = delete;
			LuminanceHistogram & operator= (LuminanceHistogram && copy) noexcept = delete;

			/**
			 * @brief Creates the buffer, the compute pipeline and one descriptor set per frame in flight.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool False when one of them cannot be created; everything created so far is released.
			 */
			[[nodiscard]]
			bool create (Renderer & renderer) noexcept;

			/**
			 * @brief Releases every GPU resource. The caller guarantees that no frame in flight uses them any more.
			 */
			void destroy () noexcept;

			/**
			 * @brief Returns whether the GPU resources exist.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCreated () const noexcept
			{
				return m_pipeline != nullptr;
			}

			/**
			 * @brief Records the histogram of a picture, ready for a fragment shader to read.
			 * @pre Outside any render pass; the picture is complete and in its shader-read layout.
			 * @param commandBuffer The command buffer of the frame.
			 * @param frameIndex The index of the frame in flight.
			 * @param sceneColour The picture, linear.
			 * @param inversePreExposure What turns a texel back into nits: 1 / E_pre.
			 * @param profiler The GPU profiler, or nullptr.
			 * @return bool False when nothing was recorded: the buffer then holds the previous picture.
			 */
			[[nodiscard]]
			bool record (const Vulkan::CommandBuffer & commandBuffer, uint32_t frameIndex, const Vulkan::TextureInterface & sceneColour, float inversePreExposure, Vulkan::GPUProfiler * profiler) noexcept;

			/**
			 * @brief Returns the number of texels the last record() reads: what the histogram must add up to.
			 * @return uint32_t
			 */
			[[nodiscard]]
			uint32_t
			texelCount () const noexcept
			{
				return m_texelCount;
			}

			/**
			 * @brief Returns the buffer as a descriptor, for the shader that reads the histogram.
			 * @pre isCreated().
			 * @return VkDescriptorBufferInfo
			 */
			[[nodiscard]]
			VkDescriptorBufferInfo descriptorInfo () const noexcept;

			/**
			 * @brief Returns the GLSL of the storage block `histogram` and of its constants, for a shader that reads or writes it.
			 * @param set The descriptor set of the block.
			 * @param binding The binding of the block.
			 * @param readOnly Whether the shader only reads it.
			 * @return std::string
			 */
			[[nodiscard]]
			static std::string blockGLSL (uint32_t set, uint32_t binding, bool readOnly) noexcept;

		private:

			/** @brief The push constants of the compute shader. */
			struct PushConstants
			{
				uint32_t width;
				uint32_t height;
				/** @brief One texel out of this many is read, along each axis. */
				uint32_t stride;
				float inversePreExposure;
			};

			static_assert(sizeof(PushConstants) == 16, "The push constants of the histogram must stay 16 bytes (GLSL mirror).");

			/**
			 * @brief Creates the descriptor set layout, the pipeline layout and the compute pipeline.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createPipeline (Renderer & renderer) noexcept;

			/**
			 * @brief Creates the buffer and the descriptor sets.
			 * @param renderer A reference to the graphics renderer.
			 * @return bool
			 */
			[[nodiscard]]
			bool createBuffer (Renderer & renderer) noexcept;

			std::shared_ptr< Vulkan::DescriptorSetLayout > m_descriptorSetLayout;
			std::shared_ptr< Vulkan::PipelineLayout > m_pipelineLayout;
			std::unique_ptr< Vulkan::ComputePipeline > m_pipeline;
			std::unique_ptr< Vulkan::Buffer > m_buffer;
			/** @brief One set per frame in flight: the picture changes from a frame to the next. */
			std::vector< std::unique_ptr< Vulkan::DescriptorSet > > m_descriptorSets;
			uint32_t m_texelCount{0};
	};
}

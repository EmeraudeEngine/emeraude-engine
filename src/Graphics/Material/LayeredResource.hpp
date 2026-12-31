/*
 * src/Graphics/Material/LayeredResource.hpp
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
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"
#include "volk.h"

/* Local inclusions for inheritances. */
#include "AbstractSurface.hpp"

/* Local inclusions for usages. */
#include "Hash/FNV1a.hpp"
#include "LayerRules.hpp"
#include "Math/Vector.hpp"
#include "Mutex.hpp"
#include "PixelFactory/Types.hpp"
#include "Resources/ResourceTrait.hpp"
#include "Resources/Types.hpp"
#include "SurfaceProgram.hpp"
#include "ThreadSafety.hpp"

/* Forward declarations. */
namespace EmEn
{
	namespace Graphics
	{
		class ImageResource;
		class Renderer;

		namespace Material
		{
			class SurfaceDefinition;
		}

		namespace TextureResource
		{
			class Texture2DArray;
		}
	}

	namespace Resources
	{
		template< typename resource_t >
		class Container;
	}
}

namespace EmEn::Graphics::Material
{
	/**
	 * @brief A lit material made of an ordered stack of layers, each one a standard material of the store, and of a
	 * rule per layer which says where it covers what lies under it.
	 *
	 * A JSON file of the `Materials` data store, known by its "Layers" key:
	 *
	 * @code{.json}
	 * {
	 *   "SliceSize": 1024,
	 *   "Variation": { "Amplitude": 0.12, "Scale": 180, "Octaves": 3, "Seed": 3 },
	 *   "Layers": [
	 *     { "Material": "Grounds/Sand002", "Repeat": 4.0, "FarRepeat": 0.5 },
	 *     { "Material": "Grounds/Grass001", "Repeat": 6.0, "Rule": [
	 *       { "Type": "Slope", "Min": 0, "Max": 28, "FeatherMin": 0, "FeatherMax": 8 },
	 *       { "Type": "Altitude", "Min": 3, "Max": 900, "FeatherMin": 2, "FeatherMax": 150,
	 *         "Noise": { "Amplitude": 25, "Scale": 60 } },
	 *       { "Type": "Noise", "Scale": 40, "Seed": 7, "Min": 0.4, "Max": 1, "FeatherMin": 0.15 } ] }
	 *   ]
	 * }
	 * @endcode
	 *
	 * @note Layer 0 is the ground: it has no rule. Each following layer covers what is under it where EVERY term of
	 * its rule holds (the terms are multiplied), the border moved by the heights of the two (the higher one wins).
	 * @note "Mask": 0 to 3 names the mask of the surface which PAINTS a layer (a terrain gives four,
	 * Geometry::HeightfieldMasks; owner, 2026-12-29). The layers are first laid by their rules; then every painted layer
	 * covers the whole of it by its mask, the border moved by the heights like any other: where a mask is 1 its layer
	 * shows alone, whatever the rules drew. A painted layer without a "Rule" lies only where it is painted; the ground
	 * can be painted too (it shows through everything). A mask paints one layer. On a geometry without masks nothing is
	 * painted.
	 * @note A noise is a field of values from 0 to 1 read at the world position (X and Z, in metres): its "Scale" is
	 * the size of its largest features, "Octaves" (1 to 4, 3 by default) how many finer ones are added, "Seed" (0 to
	 * 65535) which field it is. A "Slope" or "Altitude" term with a "Noise" reads its measure moved by up to
	 * "Amplitude" (degrees, metres) either way: its border leaves the level line. A term of "Type": "Noise" is a band
	 * over the field itself: patches. "Variation" lightens and darkens the colour of the whole stack by up to its
	 * "Amplitude". Two noises of the same three numbers are one field, computed once; a material holds 8 at most.
	 * @note "FarRepeat" gives a layer a second, larger scale: where one of its tiles is narrower than "FarTileSize" of
	 * the height of the view (0.08 by default), the larger one is drawn instead, the two mixed up to twice that size.
	 * Measured in the picture, so the size of the view and the zoom count.
	 * @note Owner decisions of 2026-12-29 for both. Unreal Engine 5: the distance blend and the macro variation of a
	 * Landscape material, both wired by hand, the first on the distance to the camera.
	 * @note "Projection": "Triplanar" reads a layer at the position in the WORLD instead of the coordinates of the
	 * surface, on the three planes of the axes weighted by the normal of the geometry: a steep face is not stretched.
	 * Such a layer gives its scale in metres, "TileMetres" (mandatory) and "FarTileMetres", instead of "Repeat" and
	 * "FarRepeat"; the scale its material gives its textures is not taken. A plane which weighs nothing is not read:
	 * level ground costs one read, as a layer read at the coordinates. The picture does not follow an object which
	 * moves (written for a terrain). Owner decisions of 2026-12-29 ("Triplanaire, projections nulles sautées",
	 * "TileMetres et FarTileMetres"). Unity HDRP: the triplanar mapping of a LayeredLit layer; Unreal Engine 5: the
	 * WorldAligned material functions, wired by hand.
	 * @note The relief: on a mesh-shading surface (a terrain's detail window) the vertices are moved by the height maps
	 * of the layers. Each layer digs by its own depth, the 'Scale' of the height map of its material times the metres
	 * a unit of the coordinates of the surface covers, as a standard material; "ReliefDepth", in metres, replaces it.
	 * The depths are mixed by the shares the pictures of the layers are mixed by. A layer whose material has no height
	 * map moves nothing; a stack none of whose layers has one has no relief. Owner decisions of 2026-12-30 ("Mêmes
	 * parts que la couleur", "Du matériau, clé pour corriger", "Mesh shader d'abord": the parallax of the layers does
	 * not exist yet). Unreal Engine 5: the Displacement output of a Landscape material of layer blends, tessellated by
	 * Nanite.
	 * @note Every layer is brought to the same form, whatever its material declares: three 2D array textures of one
	 * size ("SliceSize": 512, 1024 or 2048), one slice per layer — the albedo (sRGB), the normal, and a data slice
	 * (occlusion R, roughness G, metalness B, height A). A component the material gives as a value, or does not give,
	 * fills its channel with that value or the neutral one. The fragment program therefore reads three samplers
	 * whatever the count of layers, and its text is generated per material (the count of layers and the terms of each
	 * rule), the numbers staying in the uniform block.
	 * @note Owner decisions of 2026-12-28 and 2026-12-29 (docs/subsystems/graphics, the layered material). Unreal
	 * Engine 5: a Landscape material of layer blends, or Material Layers; Unity HDRP: LayeredLit (4 layers), a terrain
	 * layer stack. Up to 16 layers here.
	 * @note Thread: loaded and created on a resource pool thread; its values are read under the level's lock.
	 * @extends EmEn::Graphics::Material::AbstractSurface The material of a surface.
	 */
	class EMEN_LEAN_API LayeredResource final : public AbstractSurface
	{
		friend class Resources::Container< LayeredResource >;

		using ResourceTrait::load;

		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"MaterialLayeredResource"};

			/** @brief Defines the resource dependency complexity. */
			static constexpr auto Complexity{Resources::DepComplexity::Few};

			/* JSON keys. */
			static constexpr auto JKLayers{"Layers"};
			static constexpr auto JKSliceSize{"SliceSize"};
			static constexpr auto JKBlendDepth{"BlendDepth"};
			static constexpr auto JKMaterial{"Material"};
			static constexpr auto JKRepeat{"Repeat"};
			/* The keys of what a rule holds are LayerRules's. */
			static constexpr auto JKRule{"Rule"};
			static constexpr auto JKMask{"Mask"};
			static constexpr auto JKVariation{"Variation"};
			static constexpr auto JKFarRepeat{"FarRepeat"};
			static constexpr auto JKFarTileSize{"FarTileSize"};
			static constexpr auto JKProjection{"Projection"};
			static constexpr auto JKTileMetres{"TileMetres"};
			static constexpr auto JKFarTileMetres{"FarTileMetres"};
			static constexpr auto JKWetness{"Wetness"};
			static constexpr auto JKPorosity{"Porosity"};
			static constexpr auto JKReliefDepth{"ReliefDepth"};
			static constexpr auto JKParallaxIterations{"ParallaxIterations"};
			static constexpr auto JKSheet{"Sheet"};
			static constexpr auto JKDepth{"Depth"};
			static constexpr auto JKRoughness{"Roughness"};

			/* The values of the key "Projection". */
			static constexpr std::string_view ProjectionUV{"UV"};
			static constexpr std::string_view ProjectionTriplanar{"Triplanar"};

			/**
			 * @brief What is taken off the three components of the normal before they weigh the planes of a triplanar
			 * layer: a plane the surface faces by less is not read. Level ground and a wall read one plane, a slope
			 * between 27 and 63 degrees two.
			 * @note Under 1 / sqrt(3), the largest component of the normal which is the least: a plane always weighs.
			 */
			static constexpr float TriplanarPlaneOffset{0.45F};

			/**
			 * @brief The wetness (owner, 2026-12-29: "Lagarde 2013, empirique"): what the colour of a wholly porous and wholly
			 * wet surface is multiplied by. S. Lagarde, "Water drop 3b - Physically based wet surfaces", 2013,
			 * https://seblagarde.wordpress.com/2013/04/14/water-drop-3b-physically-based-wet-surfaces/ (his
			 * "lerp(1, 0.2, Porosity)"); the physics under it: H. W. Jensen, J. Legakis, J. Dorsey, "Rendering of Wet
			 * Materials", Eurographics Workshop on Rendering, 1999.
			 */
			static constexpr float WetDarkestFactor{0.2F};

			/** @brief The share of the wetness which smooths the surface (the same article: "0.5 * WetLevel", empirical). */
			static constexpr float WetRoughnessShare{0.5F};

			/**
			 * @brief The porosity of a layer which does not write "Porosity" goes from 0 at the first roughness to 1 at the
			 * second, times what is not metal: the article's "saturate(-2.5 * Gloss + 1.25)", the gloss read as 1 - roughness.
			 */
			static constexpr float PorosityRoughnessStart{0.5F};
			static constexpr float PorosityRoughnessEnd{0.9F};

			/**
			 * @brief The depth under the level of the sea over which a wet surface stops being smoothed, in metres: a ground
			 * under the water is darker, never glossier (it has no film of water in the air).
			 */
			static constexpr float WetFilmFade{0.05F};

			/**
			 * @brief The sheet of water a wave leaves on a wet ground ("Sheet" of a "Wetness"; owner, 2026-12-29:
			 * "Brillance + normale aplanie"): the roughness it gives by default, the most its depth may be in metres,
			 * how far under the surface of the sea it ends (metres: the water itself hides that edge), and how many
			 * root-mean-square heights of the waves bound what the surface reaches (beyond, 6 pixels in 100 000 of a
			 * Gaussian surface: the surface of the sea is not read there).
			 */
			static constexpr float SheetDefaultRoughness{0.08F};
			static constexpr float SheetMaxDepth{4.0F};
			static constexpr float SheetUnderFade{0.02F};
			static constexpr float SheetCrestFactor{4.0F};

			/** @brief The most layers one material can stack (owner, 2026-12-27). */
			static constexpr size_t MaxLayers{LayerRules::MaxLayers};

			/** @brief The share of the view's height under which a tile gives way to its far scale, without "FarTileSize". */
			static constexpr float DefaultFarTileSize{0.08F};

			/** @brief The side of a slice when the file does not give "SliceSize" (owner, 2026-12-28). */
			static constexpr uint32_t DefaultSliceSize{1024};

			/** @brief The share of the height range over which two layers mix when the file does not give "BlendDepth". */
			static constexpr float DefaultBlendDepth{LayerRules::DefaultBlendDepth};

			/**
			 * @brief Constructs a layered material.
			 * @param serviceProvider A reference to the service provider.
			 * @param name The name of the resource.
			 * @param resourceFlags The resource flag bits. Default none. (Unused yet)
			 */
			LayeredResource (Resources::AbstractServiceProvider & serviceProvider, const std::string & name, uint32_t resourceFlags = 0) noexcept;

			/** @brief Deleted copy and move. */
			LayeredResource (const LayeredResource & copy) noexcept = delete;
			LayeredResource (LayeredResource && copy) noexcept = delete;
			LayeredResource & operator= (const LayeredResource & copy) noexcept = delete;
			LayeredResource & operator= (LayeredResource && copy) noexcept = delete;

			/** @brief Destructs the layered material: the descriptor sets first, then the textures they point to. */
			~LayeredResource () override;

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

			/** @copydoc EmEn::Graphics::Material::Interface::asLayered() const */
			[[nodiscard]]
			const LayeredResource *
			asLayered () const noexcept override
			{
				return this;
			}

			/**
			 * @copydoc EmEn::Resources::ResourceTrait::load()
			 * @note The neutral material has no file: one grey layer, 4 texels a side.
			 */
			bool load () noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::load(const Json::Value &) */
			bool load (const Json::Value & data) noexcept override;

			/** @copydoc EmEn::Resources::ResourceTrait::memoryOccupied() const noexcept */
			[[nodiscard]]
			size_t memoryOccupied () const noexcept override;

			/** @brief Returns the count of layers. */
			[[nodiscard]]
			size_t
			layerCount () const noexcept
			{
				return m_stack.layers.size();
			}

			/**
			 * @brief Returns the name of the material of a layer, as the file wrote it.
			 * @param layer The rank of the layer. @pre Below layerCount().
			 */
			[[nodiscard]]
			const std::string &
			layerMaterialName (size_t layer) const noexcept
			{
				return m_stack.layers[layer].materialName;
			}

			/**
			 * @brief Returns where the layers lie: the rules of the material, which answer for a point in C++.
			 * @note A copy, taken under the lock of the values: setNumber() replaces the rules of a material in use, and
			 * whoever holds a copy keeps the numbers it took. Empty before the material is loaded (isLoaded()). Take it
			 * once for a batch of points, not once a point.
			 * @warning Hold the copy in a variable which lives as long as its use: a reference bound to this answer inside
			 * a block, then a pointer to it kept after the block, reads a dead object (an application's planting aborted
			 * that way; no static tool reports it).
			 */
			[[nodiscard]]
			LayerRules rules () const noexcept EMEN_EXCLUDES(propertiesAccess());

			/** @brief One number of the definition of the material, which setNumber() changes. */
			struct TunedNumber final
			{
				/** @brief Where it is in the definition: the keys and the ranks down to it, joined by '/' ("Layers/1/Rule/0/Max"). */
				std::string path;
				/** @brief The number now. */
				Json::Value value;
				/** @brief The number the file gave. */
				Json::Value loaded;
			};

			/**
			 * @brief Returns every number of the definition which setNumber() can change, in the order of the definition
			 * (its keys sorted, as JSON holds them). Empty for the neutral material, which has no definition.
			 * @note Not listed: "SliceSize" (the slices are composed once) and "Mask" (which mask paints a layer).
			 */
			[[nodiscard]]
			std::vector< TunedNumber > numbers () const noexcept EMEN_EXCLUDES(m_tuningAccess);

			/**
			 * @brief Changes one number of the definition of a material in use: the definition with that number is read
			 * again by what reads the file, then the values of the block, the table of the rays and the rules (rules())
			 * are replaced together. Nothing is compiled, the file is not touched.
			 * @note Refused, nothing changed: a path which names no number, a number the reader of the file refuses (its
			 * sentence is returned), a value which would change the generated program and not its numbers alone (a relief
			 * which appears or disappears, a noise two terms shared which becomes two), a relief deeper than the deepest
			 * one the file gave (reliefDepth() bounds the surfaces drawn with the material), a number nothing reads.
			 * @note Unreal Engine 5: the scalar parameters of a material instance, changed live; a static switch is
			 * compiled again there, refused here. Unity: the properties of a material or of a TerrainLayer in the
			 * inspector.
			 * @note Thread: any; one change at a time. The picture takes it at the next frames.
			 * @param path Where the number is (numbers() lists them). The last key may be one the definition does not hold
			 * yet, in an object it holds ("BlendDepth", "Layers/2/Porosity"): the number is added, and listed from then on.
			 * @param value The number. Written in the definition as the shortest decimal which gives that float back; a
			 * whole value written where the definition holds an integer stays an integer.
			 * @return std::string Empty when the number is changed, or is already that one; otherwise why it is refused.
			 */
			[[nodiscard]]
			std::string setNumber (std::string_view path, float value) noexcept EMEN_EXCLUDES(m_tuningAccess, propertiesAccess());

			/**
			 * @brief Returns the definition of the material as it is now: what its file would hold with the numbers
			 * setNumber() changed. Null for the neutral material.
			 */
			[[nodiscard]]
			Json::Value definition () const noexcept EMEN_EXCLUDES(m_tuningAccess);

			/** @brief Returns the side of a slice, in texels. */
			[[nodiscard]]
			uint32_t
			sliceSize () const noexcept
			{
				return m_stack.sliceSize;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::isComplex() */
			[[nodiscard]]
			bool
			isComplex () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::useEnvironmentCubemap() */
			[[nodiscard]]
			bool
			useEnvironmentCubemap () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::samplesTexture() */
			[[nodiscard]]
			bool samplesTexture (const Vulkan::TextureInterface * texture) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::exportRTMaterialData()
			 * @note The record holds the means of the ground, for a program which reads no table, and says the
			 * material is a stack (GPURTMaterialData::IsLayered) once its table is written (prepareCreation()).
			 */
			void exportRTMaterialData (GPURTMaterialData & outData) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::exportRTTable()
			 * @note The table of LayeredRayTable: the rules, the noises and the wetness of the stack, and per layer
			 * its scales, the means of its slices and its rule.
			 */
			void exportRTTable (std::vector< float > & words) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::collectRTArrayTextures()
			 * @note The albedo, the data and the normal arrays, in that order (LayeredRayTable::SlotsWord).
			 */
			void collectRTArrayTextures (std::vector< std::shared_ptr< Vulkan::TextureInterface > > & textures) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::codegenIdentity()
			 * @note The hash of the generated text: the layout only tells the size of the block.
			 */
			[[nodiscard]]
			size_t
			codegenIdentity () const noexcept override
			{
				return m_codegenIdentity;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::setupLightGenerator() */
			[[nodiscard]]
			bool setupLightGenerator (Saphir::LightGenerator & lightGenerator) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::deferredLightingEligible()
			 * @note Always: opaque, no lobe the deferred resolve does not model.
			 */
			[[nodiscard]]
			bool
			deferredLightingEligible () const noexcept override
			{
				return true;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::deferredDirectionalLightingEligible() */
			[[nodiscard]]
			bool
			deferredDirectionalLightingEligible () const noexcept override
			{
				return true;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::reliefDepth()
			 * @note The deepest layer of the stack, as the file gave it: what bounds the relief wherever each layer lies.
			 * Constant once the material is loaded: setNumber() makes a relief shallower, never deeper than this.
			 */
			[[nodiscard]]
			float
			reliefDepth (float metresPerCoordinate) const noexcept override
			{
				return std::max(m_reliefScale * metresPerCoordinate, m_reliefMetres);
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::surfaceReliefReadsWorld()
			 * @note True with a relief: where a layer lies is told by the slope, the altitude, the noises and the masks.
			 */
			[[nodiscard]]
			bool
			surfaceReliefReadsWorld () const noexcept override
			{
				return !m_reliefGLSL.empty();
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::pixelsReadSurfaceReliefOffset()
			 * @note True for a stack with a relief and a triplanar layer: that layer is read where the mesh stage read its
			 * height, as a layer read at the coordinates of the surface is by construction.
			 */
			[[nodiscard]]
			bool
			pixelsReadSurfaceReliefOffset () const noexcept override
			{
				return ( m_requirements & static_cast< uint16_t >(SurfaceProgram::Requirement::ReliefOffset) ) != 0U;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::generateSurfaceDisplacementCode()
			 * @note The depth of each layer, mixed by the shares its picture is mixed by: emLayeredRelief(), the block and
			 * the data array given to the stage. False for a stack no layer of which has a relief.
			 */
			[[nodiscard]]
			bool generateSurfaceDisplacementCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & stage, const SurfaceDisplacementVariables & variables, std::string & code) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::generateSurfaceReliefBoundsCode()
			 * @note The deepest layer, read in the block; no band: the parallax of the layers does not exist, their relief
			 * is geometry at every distance the surface draws it.
			 */
			[[nodiscard]]
			bool generateSurfaceReliefBoundsCode (const Saphir::Generator::Abstract & generator, Saphir::AbstractShader & stage, const std::string & metresPerUV, SurfaceReliefBounds & bounds) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateVertexShaderCode() */
			[[nodiscard]]
			bool generateVertexShaderCode (Saphir::Generator::Abstract & generator, Saphir::AbstractVertexStage & vertexShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::generateFragmentShaderCode() */
			[[nodiscard]]
			bool generateFragmentShaderCode (Saphir::Generator::Abstract & generator, Saphir::LightGenerator & lightGenerator, Saphir::FragmentShader & fragmentShader) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::frameCount() */
			[[nodiscard]]
			uint32_t
			frameCount () const noexcept override
			{
				return 1;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::duration() */
			[[nodiscard]]
			uint32_t
			duration () const noexcept override
			{
				return 0;
			}

			/** @copydoc EmEn::Graphics::Material::Interface::frameIndexAt() */
			[[nodiscard]]
			uint32_t
			frameIndexAt (uint32_t /*sceneTime*/) const noexcept override
			{
				return 0;
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Interface::enableBlending()
			 * @note Refused with a warning: a layered material is opaque.
			 */
			void enableBlending (BlendingMode mode) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::fragmentColor() */
			[[nodiscard]]
			std::string fragmentColor () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Interface::getUniformBlock() */
			[[nodiscard]]
			Saphir::Declaration::UniformBlock getUniformBlock (uint32_t set, uint32_t binding) const noexcept override;

		private:

			/** @brief The three array textures. */
			enum class ArrayUsage : uint8_t
			{
				Albedo,
				Normal,
				Data
			};

			/** @brief The bindings of the three array textures in the material's set (the block is at BlockBinding). */
			static constexpr uint32_t AlbedoBinding{1};
			static constexpr uint32_t NormalBinding{2};
			static constexpr uint32_t DataBinding{3};

			/* Defined with the implementation: the slices of the three arrays while they are composed, what the
			 * reading of one layer's material carries from one component to the next, and what compose() writes the
			 * program of a stack with. */
			struct SliceSet;
			struct Intake;
			struct Composer;

			/** @brief The means of the slices of one layer: what a ray which reads no texture takes for the layer. */
			struct LayerMeans final
			{
				/** @brief The albedo, in linear light. */
				std::array< float, 3 > albedo{0.5F, 0.5F, 0.5F};
				/** @brief The occlusion, the roughness, the metalness and the height, as the data slice holds them. */
				std::array< float, 4 > data{1.0F, 0.5F, 0.0F, LayerRules::NeutralHeight};
			};

			/**
			 * @brief Returns the means of the last slices composed.
			 * @param slices The slices; the albedo is read as sRGB.
			 * @return LayerMeans
			 */
			[[nodiscard]]
			static LayerMeans meansOf (const SliceSet & slices) noexcept;

			struct Stack;

			/**
			 * @brief Returns the table the rays read (LayeredRayTable).
			 * @param stack The stack.
			 * @param means The means of every layer, in the order of the layers: known once the slices are composed.
			 */
			[[nodiscard]]
			static std::vector< float > rayTableOf (const Stack & stack, const std::vector< LayerMeans > & means) noexcept;

			/** @brief What fills one channel of a data slice: a channel of an image, or a constant. */
			struct ChannelSource final
			{
				std::shared_ptr< ImageResource > image;
				float factor{1.0F};
				Base::PixelFactory::Channel channel{Base::PixelFactory::Channel::Red};
				uint8_t constant{255};
				bool inverted{false};
			};

			/** @brief The deepest relief a layer may give itself by "ReliefDepth", in metres. */
			static constexpr float LargestReliefDepth{10.0F};

			/** @brief The porosity of a layer whose file does not give it: the fragment program derives it from the layer's roughness. */
			static constexpr float DerivedPorosity{-1.0F};

			/** @brief One layer, as the file and its material give it. */
			struct Layer final
			{
				std::string materialName;
				std::shared_ptr< ImageResource > albedo;
				std::shared_ptr< ImageResource > normal;
				ChannelSource occlusion;
				ChannelSource roughness;
				ChannelSource metalness;
				ChannelSource height;
				Base::Math::Vector< 2, float > scale{1.0F, 1.0F};
				/* What the material of the layer does to the coordinates of its textures: folded into 'scale' unless the
				 * layer is triplanar. Kept apart so that the scales of the layer can be read again (setNumber()). */
				Base::Math::Vector< 2, float > textureScale{1.0F, 1.0F};
				float normalScale{1.0F};
				/* The far scale over the near one; 0 for a layer of one scale. */
				float farRatio{0.0F};
				/* How much water the layer takes, from 0 to 1 ("Porosity"); DerivedPorosity when its roughness tells it. */
				float porosity{DerivedPorosity};
				/* How deep the relief of the layer digs on a mesh-shading surface, per unit of the coordinates of the surface:
				 * the 'Scale' of its material's height map; 0 for a layer without a height map, or which gives its depth. */
				float reliefScale{0.0F};
				/* That depth as the material gives it, whatever the layer says: 0 without a height map. */
				float materialReliefScale{0.0F};
				/* The same depth given in metres by the layer ("ReliefDepth"); 0 for a layer which does not give it. */
				float reliefMetres{0.0F};
				uint8_t albedoRed{255};
				uint8_t albedoGreen{255};
				uint8_t albedoBlue{255};
				/* Read at the position in the world, on three planes; 'scale' is then per metre. */
				bool triplanar{false};
			};

			/** @brief Everything a definition says: the layers, where they lie, and the numbers of the whole stack. */
			struct Stack final
			{
				std::vector< Layer > layers;
				/* One rule per layer of 'layers', and the noises, the variation's included. */
				LayerRules rules;
				uint32_t sliceSize{DefaultSliceSize};
				float farTileSize{DefaultFarTileSize};
				float variationAmplitude{0.0F};
				/* The depth of the sheet of water a wave leaves, in metres; 0 for none ("Sheet" of the wetness). */
				float sheetDepth{0.0F};
				float sheetRoughness{SheetDefaultRoughness};
				/* "ParallaxIterations": the count of layers of the march of the parallax at a grazing view, from 0 (no march)
				 * to ReliefMarchMaxLayers; negative: the file gives none, the engine-wide setting is taken at the creation. */
				int32_t parallaxIterations{-1};
				uint8_t variationField{LayerRules::NoField};

				/**
				 * @brief Takes the numbers of another reading of the same definition: the scales, the porosity and the
				 * relief of each layer, the rules, the numbers of the stack.
				 * @note In place: the names and the images of the layers are not written, other threads read them.
				 * @pre The other stack has as many layers.
				 */
				void takeNumbers (const Stack & other) noexcept;
			};

			/** @brief What a stack gives a program: the values of the block, the generated text and what it needs. */
			struct Composition final
			{
				/* The block, 4 floats a word (m_values). */
				std::vector< float > values;
				/* The text of surface() and of its helpers. */
				std::string surface;
				/* The text of emLayeredRelief() and of its helpers; empty when no layer has a relief. */
				std::string relief;
				/* The word of the block which bounds the relief of the stack; empty when no layer has a relief. */
				std::string reliefBoundWord;
				/* The rank of the word of the count of layers of the march; 0 when no layer has a relief. */
				size_t marchWord{0};
				/* The deepest relief of a layer: per unit of the coordinates of the surface, and in metres. */
				float reliefScale{0.0F};
				float reliefMetres{0.0F};
				uint16_t requirements{0};
			};

			/**
			 * @brief Reads a definition: the size of a slice, the blend depth, the wetness, the layers.
			 * @param data The JSON object of the material.
			 * @param stack Where it is read; emptied first.
			 * @param known nullptr when the file is loaded: the material of each layer is read and its images asked for.
			 * The layers of the material in use when its definition is read again (setNumber()): each layer keeps what it
			 * took from its material, nothing is asked for, nothing the load already said is traced again.
			 * @param why Why the definition is refused; empty when what refused it has traced it.
			 * @return bool False when the definition is refused.
			 */
			[[nodiscard]]
			bool read (const Json::Value & data, Stack & stack, const std::vector< Layer > * known, std::string & why) noexcept;

			/**
			 * @brief Reads one layer: its material, its projection, its scales and its rule.
			 * @param index The rank of the layer, 0 being the ground.
			 * @param node The JSON object of the layer.
			 * @param stack The stack which receives it.
			 * @param known The layers of the material in use, or nullptr (read()).
			 * @param why Why the layer is refused; empty when what refused it has traced it.
			 * @return bool False when the layer is refused.
			 */
			[[nodiscard]]
			bool parseLayer (size_t index, const Json::Value & node, Stack & stack, const std::vector< Layer > * known, std::string & why) noexcept;

			/**
			 * @brief Reads the name of the material of a layer.
			 * @param node The JSON value of the layer.
			 * @param name Where it is read.
			 * @return const char * nullptr, or why the layer is refused.
			 */
			[[nodiscard]]
			static const char * readLayerMaterialName (const Json::Value & node, std::string & name) noexcept;

			/**
			 * @brief Reads where a layer is read: its projection, then its repetitions or the metres of its tiles.
			 * @param node The JSON object of the layer.
			 * @param layer The layer which receives them.
			 * @return const char * nullptr, or why the layer is refused.
			 */
			[[nodiscard]]
			static const char * readLayerPlacement (const Json::Value & node, Layer & layer) noexcept;

			/**
			 * @brief Reads the porosity of a layer and the depth of its relief, when its JSON object gives them.
			 * @param index The rank of the layer, for the traces.
			 * @param node The JSON object of the layer.
			 * @param layer The layer which receives them.
			 * @param stack The stack the layer is read into: whether it has a wetness.
			 * @param loading Whether the file is being loaded: what it says for nothing is then traced, once.
			 * @return const char * nullptr, or why the layer is refused.
			 */
			[[nodiscard]]
			const char * readLayerOptions (size_t index, const Json::Value & node, Layer & layer, const Stack & stack, bool loading) const noexcept;

			/**
			 * @brief Reads what lays a layer over the ones under it, its rule or the mask which paints it, and adds it
			 * to the rules of the stack.
			 * @param index The rank of the layer, 0 being the ground.
			 * @param node The JSON object of the layer.
			 * @param stack The stack whose rules receive it.
			 * @param loading Whether the file is being loaded: a rule given to the ground is then traced, once.
			 * @param why Why the layer is refused.
			 * @return bool False when the layer is refused.
			 */
			[[nodiscard]]
			bool addLayerRule (size_t index, const Json::Value & node, Stack & stack, bool loading, std::string & why) const noexcept;

			/**
			 * @brief Reads the definition of the standard material a layer names, from its file of the store.
			 * @param materialName The name of the material.
			 * @param definition Where it is read.
			 * @return const char * nullptr, or why the material is refused.
			 */
			[[nodiscard]]
			const char * readLayerMaterial (const std::string & materialName, SurfaceDefinition & definition) const noexcept;

			/**
			 * @brief Reads what the file says of the whole stack beside its layers: the far tile size, the variation.
			 * @param data The JSON object of the material.
			 * @param stack The stack which receives it.
			 * @return const char * nullptr, or why the definition is refused.
			 */
			[[nodiscard]]
			static const char * readStackOptions (const Json::Value & data, Stack & stack) noexcept;

			/**
			 * @brief Reads the wetness of the stack, when the file has one: the rule which says where the surface is wet.
			 * @param data The JSON object of the material.
			 * @param stack The stack which receives it.
			 * @param why Why the wetness is refused.
			 * @return bool False when the wetness is refused.
			 */
			[[nodiscard]]
			static bool parseWetness (const Json::Value & data, Stack & stack, std::string & why) noexcept;

			/**
			 * @brief Returns the values of the block and the text of surface() of a stack, and what the program needs.
			 * @note Reads nothing of the material: the same stack gives the same text, whoever asks.
			 */
			[[nodiscard]]
			static Composition compose (const Stack & stack) noexcept;

			/**
			 * @brief Changes one number of the definition (setNumber()), under the lock of the tuning.
			 * @param path Where the number is.
			 * @param value The number.
			 * @param changed Set when the values of the material were replaced: the block is then to be sent again.
			 * @return std::string Empty when the values were replaced or are already those; otherwise why it is refused.
			 */
			[[nodiscard]]
			std::string tune (std::string_view path, float value, bool & changed) noexcept EMEN_EXCLUDES(m_tuningAccess, propertiesAccess());

			/**
			 * @brief Takes from the definition of a standard material what a layer reads, and asks for its images.
			 * @param index The rank of the layer.
			 * @param definition The definition of the layer's material.
			 * @param layer The layer which receives it.
			 * @return bool False, traced, when an image is unknown or cannot be a dependency.
			 */
			[[nodiscard]]
			bool takeDefinition (size_t index, const SurfaceDefinition & definition, Layer & layer) noexcept;

			/**
			 * @brief Asks for an image of the store and makes it a dependency of the material.
			 * @param index The rank of the layer, for the traces.
			 * @param imageName The name of the image.
			 * @return std::shared_ptr< ImageResource > nullptr, traced, when it is unknown or refused.
			 */
			[[nodiscard]]
			std::shared_ptr< ImageResource > requestImage (size_t index, const std::string & imageName) noexcept;

			/**
			 * @brief Composes the stack the load read (compose()) and publishes it: the values of the block, the text of
			 * surface(), the rules. Sets the flags of the vertex needs and the identity of the program.
			 */
			void finalize () noexcept EMEN_EXCLUDES(propertiesAccess());

			/**
			 * @brief Composes the three slices of one layer from the images of its material.
			 * @param index The rank of the layer, for the traces.
			 * @param layer The layer.
			 * @param slices The slices of the three arrays: the layer's are added at their end.
			 * @return bool False, traced, when a slice cannot be allocated or an image cannot be read.
			 */
			[[nodiscard]]
			bool composeLayer (size_t index, const Layer & layer, SliceSet & slices) const noexcept;

			/**
			 * @brief Makes one of the three array textures from its slices and creates it on the device.
			 * @param renderer A reference to the renderer.
			 * @param stopToken The stop request of the creation.
			 * @param usage Which array.
			 * @param slices The slices of the three arrays: the ones of this array are moved out.
			 * @return std::shared_ptr< TextureResource::Texture2DArray > nullptr, traced, on a failure.
			 */
			[[nodiscard]]
			std::shared_ptr< TextureResource::Texture2DArray > createArray (Renderer & renderer, const std::stop_token & stopToken, ArrayUsage usage, SliceSet & slices) noexcept;

			/**
			 * @brief Returns the GLSL of the block, of the three samplers and of surface().
			 * @param materialSet The index of the material's descriptor set in the program.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string declarationsGLSL (uint32_t materialSet) const noexcept;

			/**
			 * @brief Returns the GLSL declaration of the block of the material.
			 * @param materialSet The index of the material's descriptor set in the program.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string blockGLSL (uint32_t materialSet) const noexcept;

			/** @brief Returns what the shared functions of a surface function need to know of this material. */
			[[nodiscard]]
			SurfaceProgram::Description
			surfaceDescription () const noexcept
			{
				return {
					.classId = ClassId,
					.kind = "layered material",
					.name = this->name(),
					.requirements = m_requirements,
					.blended = false,
					.drawnAsError = false
				};
			}

			/**
			 * @copydoc EmEn::Graphics::Material::Abstract::prepareCreation()
			 * @note Composes the slices of every layer, makes the three array textures and creates them on the device.
			 */
			[[nodiscard]]
			bool prepareCreation (Renderer & renderer, const std::stop_token & stopToken) noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::getSharedUniformBufferIdentifier() */
			[[nodiscard]]
			std::string getSharedUniformBufferIdentifier () const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::declareDescriptorSetLayout() */
			[[nodiscard]]
			bool declareDescriptorSetLayout (Vulkan::DescriptorSetLayout & layout, VkShaderStageFlags meshStages) const noexcept override;

			/**
			 * @copydoc EmEn::Graphics::Material::Abstract::writeDescriptorSet()
			 * @note The three array textures, at AlbedoBinding, NormalBinding and DataBinding.
			 */
			[[nodiscard]]
			bool writeDescriptorSet (Vulkan::DescriptorSet & descriptorSet, uint32_t region) const noexcept override;

			/** @copydoc EmEn::Graphics::Material::Abstract::blockData() */
			[[nodiscard]]
			const void *
			blockData () const noexcept override EMEN_REQUIRES(propertiesAccess())
			{
				return m_values.data();
			}

			/** @brief What surface() reads of the geometry whatever the layers; a far scale adds the size of the view. */
			static constexpr uint16_t BaseRequirements{
				static_cast< uint16_t >(SurfaceProgram::Requirement::UV) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::TangentSpace) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::WorldPosition) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::WorldNormal)
			};

			/** @brief What the march of the parallax adds, with a relief: the view, the frame it is read in, the share of the
			 * relief which is the pixel's to draw. */
			static constexpr uint16_t ParallaxRequirements{
				static_cast< uint16_t >(SurfaceProgram::Requirement::ViewDirection) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::TangentFrame) |
				static_cast< uint16_t >(SurfaceProgram::Requirement::ReliefView)
			};

			/* What the definition says. Written by the load; read by the creation. Afterwards the names and the images of
			 * its layers are constant, and its numbers are only written by setNumber(), one change at a time
			 * (m_tuningAccess), on a created material. */
			Stack m_stack;
			/* Where each layer lies, as the C++ side reads it (rules()): the rules of m_stack, replaced with the values of
			 * the block. */
			LayerRules m_rules EMEN_GUARDED_BY(propertiesAccess());
			/* One change of a number at a time (setNumber()). Taken BEFORE the lock of the values, never after. */
			mutable Base::Mutex m_tuningAccess;
			/* The definition as it is now, and as the file gave it: null for the neutral material. */
			Json::Value m_definition EMEN_GUARDED_BY(m_tuningAccess);
			Json::Value m_loadedDefinition EMEN_GUARDED_BY(m_tuningAccess);
			/* The means of the slices of every layer: written once by the creation, what the table of the rays is written
			 * again from. */
			std::vector< LayerMeans > m_layerMeans EMEN_GUARDED_BY(m_tuningAccess);
			/* The block: 4 floats a word. Word 0 is (blend depth, count of layers, far tile size, twice it); one word
			 * per noise (1 / scale, octaves, seed, 0); one for the variation when there is one (amplitude, 0, 0, 0);
			 * then, per layer, one word (repeat X, repeat Y, normal scale, far ratio) followed, per term, by one word
			 * (min, max, feather min, feather max) and, for a term moved by a noise, one more (amplitude, 0, 0, 0).
			 * With a wetness: the words of the terms of its rule right after word 0 (before the noises: its bound is
			 * written before them), two words before the layers, (film fade, 0, 0, 0) then (darkest factor, roughness
			 * share, porosity start, porosity end), and one word after the first of each layer (porosity or
			 * DerivedPorosity, 0, 0, 0).
			 * With a relief (a layer whose material has a height map), at the very end: one word per layer (depth per
			 * unit of coordinate, depth in metres, 0, 0), in the order the layers are laid, then the word which bounds
			 * them (m_reliefBoundWord), then the one of the march of the parallax (m_marchWord): (count of layers of the
			 * march at a grazing view, 0, 0, 0). */
			std::vector< float > m_values EMEN_GUARDED_BY(propertiesAccess());
			/* The table of the rays (LayeredRayTable), four floats a word; empty until the slices are composed. Written
			 * once by the creation, read by the scene on the render thread. */
			std::vector< float > m_rayTable EMEN_GUARDED_BY(propertiesAccess());
			/* The text of surface() and of its helpers: generated at the load, constant afterwards. */
			std::string m_surfaceGLSL;
			/* The text of emLayeredRelief() and of its helpers, what the mesh stage of a mesh-shading surface displaces its
			 * vertices by: generated at the load, constant afterwards; empty when no layer has a relief. */
			std::string m_reliefGLSL;
			/* The word of the block which bounds the relief of the stack: (deepest scale per unit of coordinate, deepest
			 * depth in metres, 0, 0); empty when no layer has a relief. */
			std::string m_reliefBoundWord;
			/* The rank of the word of the block which holds the count of layers of the march of the parallax; 0 (the word
			 * of the stack itself) when no layer has a relief. Written by the load; the creation writes the engine-wide
			 * count in that word when the file gave none. */
			size_t m_marchWord{0};
			std::shared_ptr< TextureResource::Texture2DArray > m_albedoArray;
			std::shared_ptr< TextureResource::Texture2DArray > m_normalArray;
			std::shared_ptr< TextureResource::Texture2DArray > m_dataArray;
			size_t m_codegenIdentity{0};
			uint32_t m_wordCount{0};
			/* The deepest relief of a layer as the file gave it: per unit of the coordinates of the surface, and in metres
			 * ("ReliefDepth"). Constant after the load. */
			float m_reliefScale{0.0F};
			float m_reliefMetres{0.0F};
			uint16_t m_requirements{BaseRequirements};
			/* What the generated text depends on, and which no number changes: read by whoever generates a program. */
			bool m_painted{false};
			bool m_layersReadWater{false};
	};
}

/* Expose the resource manager as a convenient type. */
namespace EmEn::Resources
{
	using LayeredMaterials = Container< Graphics::Material::LayeredResource >;
}

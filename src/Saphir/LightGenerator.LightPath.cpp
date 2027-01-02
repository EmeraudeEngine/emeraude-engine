/*
 * src/Saphir/LightGenerator.LightPath.cpp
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

#include "LightGenerator.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <sstream>
#include <string>

/* Local inclusions. */
#include "AbstractShader.hpp"
#include "Declaration/Function.hpp"
#include "Graphics/Effects/Shared/SeaCausticsGLSL.hpp"
#include "Graphics/Effects/Shared/SeaWavesGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeShadowGLSL.hpp"
#include "Graphics/OceanWaves.hpp"
#include "Saphir/Keys.hpp"

/* What stands between a light and a surface — the clouds, the sea, the smoke of the explosions: ONE statement of each, for the light
 * passes which draw the objects again (LightGenerator.PBR.cpp) and for the one which reads the G-buffer (LightGenerator.Deferred.cpp). */

namespace EmEn::Saphir
{
	using namespace Saphir::Keys;

	namespace
	{
		/** @brief The end of a line, then the indentation of the body of main(): what Line::End gives to a Code. */
		constexpr auto NextLine{"\n\t"};
	}

	std::string
	LightGenerator::cloudShadowCode (const std::string & position) noexcept
	{
		/* ⚠️ THE VOLUMETRIC CLOUDS' SHADOW (Sep 2026) — a Beer shadow map (S. Hillaire, *Physically
		 * Based Sky, Atmosphere and Cloud Rendering in Frostbite*, SIGGRAPH 2016): per texel of a map
		 * seen from the sun, the depth along the light where the clouds START, their mean extinction
		 * and their total optical depth. A receiver at depth d sees
		 * exp(-min(total, mean * max(d - front, 0))): 1 above the clouds, the full optical depth
		 * under them, a ramp INSIDE one — a treetop in a low cloud is half shadowed, not black.
		 * The light carries the map's matrix and bindless slot (Scenes::Component::DirectionalLight);
		 * a slot of 0xFFFFFFFF (no cloud, or not the main sun) skips the lookup — a uniform branch. */
		std::stringstream code;

		code <<
			"{ const uint csIdx = floatBitsToUint(" << LightUB(UniformBlock::Component::CloudShadowIndex) << ");" << NextLine <<
			"  if ( csIdx != 0xFFFFFFFFu )" << NextLine <<
			"  { const vec4 csMap = " << LightUB(UniformBlock::Component::CloudShadowMatrix) << " * vec4(" << position << ", 1.0);" << NextLine <<
			"	if ( all(greaterThanEqual(csMap.xy, vec2(0.0))) && all(lessThanEqual(csMap.xy, vec2(1.0))) )" << NextLine <<
			"	{ const vec3 beer = textureLod(" << Bindless::Textures2D << "[" << GLSL::Functions::NonUniformEXT << "(csIdx)], csMap.xy, 0.0).rgb;" << NextLine <<
			"	  cloudShadow = exp(-min(beer.b, beer.g * max(csMap.z - beer.r, 0.0))); } } }" << NextLine;

		return code.str();
	}

	std::array< Declaration::Function, 2 >
	LightGenerator::seaCausticsFunctions () noexcept
	{
		/* The caustics' gain: the ONE statement the water volume's shafts share (SeaCausticsGLSL.hpp). */
		Declaration::Function level{"emSeaCurvatureLevel", GLSL::Float};
		level.addInParameter(GLSL::Float, "blur");
		level.addInParameter(GLSL::Float, "texels");
		level.addInParameter(GLSL::Float, "cascadeSize");
		level.addInstruction(Graphics::SeaCausticsGLSL::CurvatureLevelBody);

		Declaration::Function gain{"emSeaCausticGain", GLSL::Float};
		gain.addInParameter(GLSL::FloatVector3, "curvature");
		gain.addInParameter(GLSL::Float, "path");
		gain.addInstruction(Graphics::SeaCausticsGLSL::CausticGainBody);

		return {level, gain};
	}

	std::array< Declaration::Function, 2 >
	LightGenerator::seaWavesFunctions () noexcept
	{
		static_assert(Graphics::OceanWaves::Resolution == 256, "EMEN_SEA_RISE_BEFORE_GLSL writes this number.");

		/* Where the surface stands: the ONE statement a material's surface shares (SeaWavesGLSL.hpp). */
		Declaration::Function weights{Graphics::SeaWavesGLSL::CascadeWeightsFunction, GLSL::FloatVector3};
		weights.addInParameter(GLSL::FloatVector2, "position");
		weights.addInParameter(GLSL::FloatVector4, "shelter");
		weights.addInParameter(GLSL::FloatVector4, "shares");
		weights.addInParameter(GLSL::UnsignedInteger, "shelterSlot");
		weights.addInstruction(Graphics::SeaWavesGLSL::cascadeWeightsBody(Bindless::Textures2D));

		Declaration::Function rise{Graphics::SeaWavesGLSL::RiseFunction, GLSL::Float};
		rise.addInParameter(GLSL::FloatVector2, "position");
		rise.addInParameter(GLSL::FloatVector3, "weights");
		rise.addInParameter(GLSL::FloatVector4, "surface");
		rise.addInParameter(GLSL::FloatVector4, "cascades");
		rise.addInParameter(GLSL::Float, "cell");
		rise.addInstruction(Graphics::SeaWavesGLSL::riseBody(Bindless::Textures2D));

		return {weights, rise};
	}

	bool
	LightGenerator::declareSeaWavesFunctions (AbstractShader & shader) noexcept
	{
		for ( const auto & function : LightGenerator::seaWavesFunctions() )
		{
			const auto & declared = shader.functionDeclarations();

			if ( std::ranges::any_of(declared, [&function] (const auto & existing) { return existing.name() == function.name(); }) )
			{
				continue;
			}

			if ( !shader.declare(function) )
			{
				return false;
			}
		}

		return true;
	}

	std::string
	LightGenerator::seaLightCode (const std::string & position, const std::string & footprint) noexcept
	{
		/* ⚠️ THE SUN UNDER A SEA (Nov 2026, engine item underwater-caustics-and-depth-light; owner decisions 2026-11-23
		 * and 2026-11-25) — what the light's own path through the water does to it, on every surface under the sea
		 * level, seen from above through the surface as from under it:
		 *  - it crosses the surface (Schlick's transmission, F0 = 0.02) and refracts (n = 1.33);
		 *  - it is absorbed along its path, per channel: exp(-attenuation × depth / cos(refracted angle)) — the red goes
		 *    first, a deep seabed is dim and blue;
		 *  - the waves focus it — the CAUSTICS. A ray that crosses the surface at x lands at
		 *    x' = x + path × (the refracted direction - k ∇h(x)), k = 1 - 1/n, so the irradiance is
		 *    1 / |det(I - k × path × H)|, H the Hessian of the wave height: Graphics::OceanWaves' curvature cascades,
		 *    read through the bindless table at the point of the level the ray crossed. Each cascade is read at the mip
		 *    whose texel is the softening × the depth × the cascade's weight: the waves shorter than that have crossed
		 *    their focus above the receiver and their light is spread again — that low-pass is what turns the sharp net
		 *    of a shallow water into the soft dapple of a deep one. A sheltered water keeps the sheltered share of each
		 *    cascade (the shelter map), like the surface itself; its waves are that much flatter, so they focus that
		 *    much deeper and their low-pass is that much narrower (the weight above).
		 * The light carries it all (Scenes::SeaLight), as it carries the clouds' shadow;
		 * a light that carries no sea skips it on a uniform branch.
		 * The depth is taken from where the surface really STANDS near the level (owner, 2026-11-25, on screen: a beach
		 * a wave had just left still showed the caustics): the displacement cascades, read at the lattice point two
		 * rounds of x - D(x) land on, within the waves' reach of the level; deeper, the level at rest is close enough.
		 * ⚠️ One branch of the refraction map only: past the first fold the true irradiance is a sum over several
		 * surface points; the low-pass above is what keeps the single branch honest. ⚠️ The surface read here is the
		 * cascades' sum, not the drawn mesh's interpolation (Generator::ocSurfaceRiseAt()): the cascades the finest cell
		 * of the mesh leaves out are left out, the wider cells far from the eye leave out more.
		 * References: J. Guardado, D. Sánchez-Crespo, "Rendering Water Caustics", GPU Gems, ch. 2, 2004 (the
		 * refracted-ray model); E. Wallace, "WebGL Water", 2011 (the irradiance as an area ratio of the refracted
		 * wavefront). */
		const std::string textures{Bindless::Textures2D};
		const std::string nonUniform{GLSL::Functions::NonUniformEXT};
		const auto curvatureTexels = std::to_string(Graphics::OceanWaves::Resolution) + ".0";

		std::stringstream code;

		/* What the caustics ask of the temporal passes (the reactive mask, written by the scene generator): the
		 * pattern moves over a still receiver, no motion vector follows it, and a history nobody warns averages it —
		 * temporal anti-aliasing halved its contrast (graphics doc 45). The value is the caustics' WEIGHT at the
		 * fragment (their strength, their fade with the depth), not the gain of this frame: the dark gap a bright line
		 * has just left must give up its history as well. Bounded under 0.5: a GRADED request (the resolve keeps less
		 * of its history), never the mark that throws a history away (owner decision, 2026-11-25). */
		code <<
			"{ /* The pixel's footprint on the receiver, taken BEFORE any branch: a derivative inside non-uniform control" << NextLine <<
			"   * flow is undefined (Metal answered a coarser one: the caustics came out blurred on macOS, 2026-11-25). */" << NextLine <<
			"  const vec2 slFootprint = " << footprint << ";" << NextLine <<
			"  const float slPixel = max(slFootprint.x, slFootprint.y);" << NextLine <<
			"  const vec4 slWater = " << LightUB(UniformBlock::Component::SeaWater) << ";" << NextLine <<
			"  const vec4 slSurface = " << LightUB(UniformBlock::Component::SeaSurface) << ";" << NextLine <<
			"  const float slRest = slWater.w - (" << position << ").y;" << NextLine <<
			"  if ( " << LightUB(UniformBlock::Component::SeaTuning) << ".y > 0.5 && slRest > -slSurface.w )" << NextLine <<
			"  { const vec4 slCascades = " << LightUB(UniformBlock::Component::SeaCascades) << ";" << NextLine <<
			"	const vec4 slTextures = " << LightUB(UniformBlock::Component::SeaTextures) << ";" << NextLine <<
			"	const vec4 slShelter = " << LightUB(UniformBlock::Component::SeaShelter) << ";" << NextLine <<
			"	const vec4 slShares = " << LightUB(UniformBlock::Component::SeaShares) << ";" << NextLine <<
			"	const uint slShelterSlot = floatBitsToUint(slTextures.w);" << NextLine <<
			"	const bool slMoving = slShelterSlot != 0xFFFFFFFFu;" << NextLine <<
			"	/* Where the surface really stands over this point, near the level: the displacement cascades, read at the" << NextLine <<
			"	 * lattice point two rounds of x - D(x) land on. Past the waves' reach the level at rest is close enough. */" << NextLine <<
			"	float slRise = 0.0;" << NextLine <<
			"	if ( slMoving && slRest < slSurface.w )" << NextLine <<
			"	{ const vec3 slKeptHere = " << Graphics::SeaWavesGLSL::CascadeWeightsFunction << "((" << position << ").xz, slShelter, slShares, slShelterSlot);" << NextLine <<
			"	  slRise = " << Graphics::SeaWavesGLSL::RiseFunction << "((" << position << ").xz, slKeptHere, slSurface, slCascades, " << LightUB(UniformBlock::Component::SeaTuning) << ".w);" << NextLine <<
			"	  slRise *= 1.0 - smoothstep(0.5 * slSurface.w, slSurface.w, slRest); }" << NextLine <<
			"	const float slDepth = slRest + slRise;" << NextLine <<
			"	if ( slDepth > 0.0 )" << NextLine <<
			"	{ const vec3 slDown = normalize(" << LightUB(UniformBlock::Component::DirectionWorldSpace) << ".xyz);" << NextLine <<
			"	  const float slCosIncident = clamp(-slDown.y, 0.0, 1.0);" << NextLine <<
			"	  const float slSinRefracted = sqrt(max(1.0 - slCosIncident * slCosIncident, 0.0)) / 1.33;" << NextLine <<
			"	  const float slCosRefracted = sqrt(max(1.0 - slSinRefracted * slSinRefracted, 0.0));" << NextLine <<
			"	  const float slPath = slDepth / slCosRefracted;" << NextLine <<
			"	  seaLight = (1.0 - (0.02 + 0.98 * pow(1.0 - slCosIncident, 5.0))) * exp(-slWater.xyz * slPath);" << NextLine <<
			"	  if ( slCascades.w > 0.0 && slMoving )" << NextLine <<
			"	  { const float slHorizontal = length(slDown.xz);" << NextLine <<
			"		const vec2 slAxis = slHorizontal > 1.0e-5 ? slDown.xz / slHorizontal : vec2(0.0);" << NextLine <<
			"		const vec2 slCrossing = (" << position << ").xz - slAxis * (slSinRefracted / slCosRefracted) * slDepth;" << NextLine <<
			"		const vec3 slKept = " << Graphics::SeaWavesGLSL::CascadeWeightsFunction << "(slCrossing, slShelter, slShares, slShelterSlot);" << NextLine <<
			"		vec3 slCurvature = vec3(0.0);" << NextLine <<
			"		for ( int slCascade = 0; slCascade < 3; ++slCascade )" << NextLine <<
			"		{ const uint slSlot = floatBitsToUint(slTextures[slCascade]);" << NextLine <<
			"		  if ( slSlot != 0xFFFFFFFFu )" << NextLine <<
			"		  { const float slWeight = slKept[slCascade];" << NextLine <<
			"			const float slLevel = emSeaCurvatureLevel(max(slShares.w * slDepth * slWeight, slPixel), " << curvatureTexels << ", slCascades[slCascade]);" << NextLine <<
			"			slCurvature += slWeight * textureLod(" << textures << "[" << nonUniform << "(slSlot)], slCrossing / slCascades[slCascade], slLevel).xyz; } }" << NextLine <<
			"		const float slCaustic = emSeaCausticGain(slCurvature, slPath);" << NextLine <<
			"		const float slDrawn = clamp(slCascades.w, 0.0, 1.0) * exp(-slDepth / max(" << LightUB(UniformBlock::Component::SeaTuning) << ".x, 0.01));" << NextLine <<
			"		seaLight *= mix(1.0, slCaustic, slDrawn);" << NextLine <<
			"		" << SeaReactiveVariable << " = 0.49 * clamp(" << LightUB(UniformBlock::Component::SeaTuning) << ".z, 0.0, 1.0) * slDrawn; } } } }" << NextLine;

		return code.str();
	}

	Declaration::Function
	LightGenerator::smokeShadowFunction () noexcept
	{
		Declaration::Function smokeShadow{"emSmokeShadow", GLSL::Float};
		smokeShadow.addInParameter(GLSL::UIntVector3, "smoke");
		smokeShadow.addInParameter(GLSL::FloatVector3, "position");
		smokeShadow.addInParameter(GLSL::FloatVector3, "toLight");
		smokeShadow.addInParameter(GLSL::Float, "lightDistance");
		/* ⚠️ The name of the array, as Bindless::Textures3D gives it. */
		smokeShadow.addInstruction(EMEN_SMOKE_SHADOW_BODY_GLSL("uBindlessTextures3D"));

		return smokeShadow;
	}

	std::string
	LightGenerator::smokeShadowCode (const SmokeShadowTerms & terms) noexcept
	{
		/* ⚠️ THE SHADOW OF THE SMOKE (Dec 2026, owner decision: the sun AND the lamps) — what the smoke of the explosions lets
		 * through between the fragment and the light: a ray through the coarse density of each one it crosses
		 * (Graphics/Effects/Shared/SmokeShadowGLSL.hpp). A view without any smoke skips it on a uniform branch, a light too weak to
		 * be seen too. */
		std::stringstream code;

		code <<
			"if ( " << terms.smoke << ".x != 0u && " << terms.lightFactor << " * " << terms.intensity << " * " << terms.preExposure << " > " EMEN_SMOKE_SHADOW_LEAST_LIGHT_GLSL " )" << NextLine <<
			"{ const vec3 smokeToLight = " << terms.toLight << ";" << NextLine <<
			"  const float smokeLightDistance = max(length(smokeToLight), 1.0e-4);" << NextLine <<
			"  " << terms.lightFactor << " *= emSmokeShadow(" << terms.smoke << ".xyz, " << terms.position << ", smokeToLight / smokeLightDistance, smokeLightDistance); }" << NextLine;

		return code.str();
	}
}

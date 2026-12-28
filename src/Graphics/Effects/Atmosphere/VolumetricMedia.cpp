/*
 * src/Graphics/Effects/Atmosphere/VolumetricMedia.cpp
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

#include "VolumetricMedia.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <numbers>
#include <optional>
#include <ranges>
#include <ratio>
#include <span>
#include <stop_token>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "volk.h"

/* Local inclusions. */
#include "Algorithms/WorleyNoise.hpp"
#include "BlobTrait.hpp"
#include "Graphics/BindlessTextureManager.hpp"
#include "Graphics/BlastField.hpp"
#include "Graphics/CloudShapeResource.hpp"
#include "Graphics/DepthConvention.hpp"
#include "Graphics/Effects/Atmosphere/BlastFilms.hpp"
#include "Graphics/Effects/Atmosphere/BlastLevels.hpp"
#include "Graphics/Effects/Shared/BlastCardGLSL.hpp"
#include "Graphics/Effects/Shared/BlastDustGLSL.hpp"
#include "Graphics/Effects/Shared/BlastFieldGLSL.hpp"
#include "Graphics/Effects/Shared/CSMSamplingGLSL.hpp"
#include "Graphics/Effects/Shared/EnvironmentBRDFGLSL.hpp"
#include "Graphics/Effects/Shared/FlameFieldGLSL.hpp"
#include "Graphics/Effects/Shared/LightFalloffGLSL.hpp"
#include "Graphics/Effects/Shared/MarchDitherGLSL.hpp"
#include "Graphics/Effects/Shared/MediumVolumeGLSL.hpp"
#include "Graphics/Effects/Shared/SmokeLightGLSL.hpp"
#include "Graphics/Effects/Shared/ViewDepthGLSL.hpp"
#include "Graphics/EmissionRampResource.hpp"
#include "Graphics/FlameField.hpp"
#include "Graphics/FrameView.hpp"
#include "Graphics/Frustum.hpp"
#include "Graphics/PerceptualQualityFactor.hpp"
#include "Graphics/Renderer.hpp"
#include "Graphics/RenderTarget/Abstract.hpp"
#include "Graphics/SmokeShadow.hpp"
#include "Graphics/ViewMatricesCascadedUBO.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Matrix.hpp"
#include "Math/Plane.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/Color.hpp"
#include "PixelFactory/EmissionRamp.hpp"
#include "PixelFactory/Reduction.hpp"
#include "PrimaryServices.hpp"
#include "Saphir/ShaderManager.hpp"
#include "Saphir/Types.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/BlastPresetResource.hpp"
#include "Scenes/Component/AbstractLightEmitter.hpp"
#include "Scenes/Component/AbstractMediumVolume.hpp"
#include "Scenes/Component/BlastVolume.hpp"
#include "Scenes/Component/CloudVolume.hpp"
#include "Scenes/Component/DirectionalLight.hpp"
#include "Scenes/Component/FlameVolume.hpp"
#include "Scenes/LightSet.hpp"
#include "Scenes/MediumVolumeSet.hpp"
#include "StaticVector.hpp"
#include "Tracer.hpp"
#include "Vulkan/CommandBuffer.hpp"
#include "Vulkan/DeferredDestructor.hpp"
#include "Vulkan/DescriptorSet.hpp"
#include "Vulkan/DescriptorSetLayout.hpp"
#include "Vulkan/Framebuffer.hpp"
#include "Vulkan/GPUProfiler.hpp"
#include "Vulkan/Image.hpp"
#include "Vulkan/ImageView.hpp"
#include "Vulkan/LayoutManager.hpp"
#include "Vulkan/MemoryFamily.hpp"
#include "Vulkan/PipelineLayout.hpp"
#include "Vulkan/RenderPass.hpp"
#include "Vulkan/RenderSubPass.hpp"
#include "Vulkan/UniformBufferObject.hpp"

/* Forward declarations. */
namespace EmEn
{
	class Settings;
}

static constexpr auto TracerTag{"VolumetricMediaEffect"};

namespace
{
	using namespace EmEn;

	/* ---- GLSL Shader Sources ----
	 * The body is shared by the two variants; the C++ side prepends `#version`, the extension and the
	 * variant defines. Bindings, set 0:
	 *   with cascades:    0 scene, 1 depth, 2 detail noise, 3 cascaded shadow map, 4 frame block, 5 cascade block
	 *   without cascades: 0 scene, 1 depth, 2 detail noise,                        3 frame block
	 *   with what burns, six samplers come before the blocks: the noise of the flames, the ramps, the two images of the reduced pass and the two
	 *   grids of the light of the smoke; the lamps of the smoke come after them:
	 *   with cascades:    … 3 cascaded shadow map, 4 – 9 the flames, 10 frame block, 11 cascade block, 12 lamps
	 *   without cascades: …                        3 – 8 the flames, 9 frame block, 10 lamps
	 *   the reduced pass, with cascades:    0 depth, 1 flame noise, 2 ramps, 3 cascaded shadow map, 4 – 5 the films, 6 – 7 the grids, 8 frame block, 9 cascade block, 10 lamps
	 *   the reduced pass, without cascades: 0 depth, 1 flame noise, 2 ramps,                        3 – 4 the films, 5 – 6 the grids, 7 frame block, 8 lamps
	 *   the reflected pass, with cascades:    0 depth, 1 flame noise, 2 ramps, 3 normals, 4 the traced rays, 5 cascaded shadow map, 6 – 7 the films, 8 – 9 the grids, 10 frame block, 11 cascade block, 12 lamps
	 *   the reflected pass, without cascades: 0 depth, 1 flame noise, 2 ramps, 3 normals, 4 the traced rays,                        5 – 6 the films, 7 – 8 the grids, 9 frame block, 10 lamps
	 *   what finishes the reflections: 0 depth, 1 normals, 2 albedo, 3 the light marched, 4 the width of its cone, 5 frame block
	 *   the sparks:       0 depth, 1 flame noise, 2 ramps, 3 frame block
	 * ⚠️ Without EMEN_MEDIA_COMBUSTION the preprocessor leaves the clouds' shader exactly as it was before the flames.
	 * Set 1 is the bindless table: the cloud SHAPES live in its 3D array, the baked irradiance cubemap
	 * in its reserved cube slot 1. */
	constexpr auto MediaVolumesGLSL = R"GLSL(
)GLSL" EMEN_MEDIUM_VOLUME_GLSL R"GLSL(
#ifdef EMEN_MEDIA_COMBUSTION
)GLSL" EMEN_FLAME_FIELD_GLSL(EMEN_FLAME_NOISE_BINDING) EMEN_BLAST_FIELD_GLSL R"GLSL(
layout(set = 0, binding = EMEN_FLAME_RAMP_BINDING) uniform sampler2D emRampTex;

/* The volumes of the block: the clouds, then what burns from MaxClouds on. Must match Graphics::MaxMediumVolumes. */
const int MaxVolumes = 64;
#else
const int MaxVolumes = MaxClouds;
#endif

)GLSL";

	constexpr auto MediaFrameBlockGLSL = EMEN_VIEW_DEPTH_GLSL R"GLSL(
layout(set = 0, binding = EMEN_CLOUDS_FRAME_BINDING, std140) uniform EmCloudFrame
{
	mat4 inverseRelativeViewProjection;	/* Projection x view ROTATION, inverted: eye-relative, never world. */
	vec4 cameraPosition;	/* w = cloud count. */
	vec4 cameraForward;		/* w = step count. */
	vec4 sunDirection;		/* xyz = direction of PROPAGATION, w = light step count. */
	vec4 sunIlluminance;	/* rgb = colour x lux, 0 = no sun; w = shadow bias. */
	vec4 ambient;			/* x = sky luminance (nits), y = ground albedo, z = cascade count, w = the frame's IBL group (uint bits, BindlessTextureManager::iblSlotBase()). */
	vec4 layer;				/* x = 1: the media are written apart, y = where a pixel stands which holds sparks alone, in metres, z = 1: a film stands for some
							 * explosions, wholly or partly (EmBlast.film), w = how far the largest film in view reaches, in metres, 0 = none. */
	EmCloud clouds[MaxVolumes];
#ifdef EMEN_MEDIA_COMBUSTION
	vec4 combustion;		/* x = combustion volume count, y = their step count, z = how many of them, the first ones, are marched at a
							 * reduced resolution, w = the reduction (1 pixel out of w, both ways). */
	vec4 view;				/* x = the width of a pixel, in metres per metre of distance, yz = its size, as a share of the image, w = how many
							 * combustion volumes a reflected ray may cross: those in view, then the nearest ones out of it. */
	mat4 relativeViewProjection;	/* The one inverted above. */
	EmBlast blasts[MaxVolumes - MaxClouds];	/* What the volumes from MaxClouds on hold more when they are explosions. */
#endif
} emFrame;

)GLSL";

	constexpr auto CloudsHeadGLSL = R"GLSL(
layout(location = 0) in vec2 vUV;
/* The scene with the media over it; written apart (emFrame.layer.x), their light alone. a = where they stand, in metres (mediaStandingTexture()). */
layout(location = 0) out vec4 outColor;
/* R = the view transmittance through the media, read by the light shafts and the lens flare; G = how far the temporal
 * anti-aliasing must forget this pixel's history (flameResponse()), 0 without a flame. */
layout(location = 1) out vec4 outTransmittance;

layout(set = 0, binding = 0) uniform sampler2D sceneTex;
layout(set = 0, binding = 1) uniform sampler2D depthTex;
layout(set = 0, binding = 2) uniform sampler3D detailNoiseTex;

layout(set = 1, binding = 2) uniform sampler3D textures3D[];
layout(set = 1, binding = 3) uniform samplerCube texturesCube[];

/* Reserved bindless slot of the scene's baked irradiance cubemap (BindlessTextureManager). It stores
 * E/pi, normalized; the sky luminance scales it to nits and doubles as the "there is a sky" flag. */
const uint IrradianceCubemapSlot = 1u;

const int MaxHits = 8;
/* Must match VolumetricMedia::DetailNoiseCells. */
const float DetailNoiseCells = 4.0;
/* Below this transmittance nothing behind the cloud can show through the tone mapper. */
const float MinTransmittance = 0.01;
/* The view step grows with the distance, 1.5 % of it, from an eighth of the base step up to FarStepScale base
 * steps, and a step k base steps long samples the shape's mip log2(k) (viewStepLod()): the DISTANCE LOD, -9 %
 * toward the horizon on `terrain` (2026-09-25). Band-limited to the step, the field keeps the base step's ratio
 * to its voxels at any distance. ⚠️ 4x saved no more and showed a dither weave (the dither spans the step).
 * ⚠️⚠️ The contour rings the first attempt drew were NOT the step: an UNDITHERED box entry inside a step (see the
 * march) re-aligned every pixel.
 * docs/caution-points.md § The cloud march: a distance LOD that works. */
const float DistanceStepFactor = 0.015;
const float FarStepScale = 2.0;
/* ⚠️ In the dense part the step follows the OPTICAL depth instead: up to 0.4 per step. Measured on
 * `forest` (2026-09-24), a camera inside a 100 m cloud marched 0.28 m steps with six sun samples
 * each: 13.3 ms for a uniform white-out. The energy-conserving step is exact for a constant source,
 * so a thick step inside the uniform core costs nothing visible; the shell, where the density varies,
 * keeps its distance-driven fine steps (its extinction is low there). */
const float MaxStepOpticalDepth = 0.4;
const float EmPi = 3.14159265358979323846;

)GLSL";

	/* The functions of the clouds and the march, after the frame block. */
	constexpr auto CloudsMarchGLSL = R"GLSL(
#ifdef EMEN_CLOUDS_CASCADES
#ifdef EMEN_MEDIA_COMBUSTION
)GLSL" EMEN_CSM_SAMPLING_GLSL(3, 11) R"GLSL(
#else
)GLSL" EMEN_CSM_SAMPLING_GLSL(3, 5) R"GLSL(
#endif
#endif
)GLSL" EMEN_MARCH_DITHER_GLSL R"GLSL(

/* The view step at a distance t along the ray, for a cloud whose base step is baseStep. */
float
viewStep (float t, float baseStep)
{
	return clamp(t * DistanceStepFactor, baseStep * 0.125, baseStep * FarStepScale);
}

/* The shape mip a view step samples: 0 up to the base step, log2 of how many base steps it spans beyond. */
float
viewStepLod (float step, float baseStep)
{
	return log2(max(step / baseStep, 1.0));
}

/* Henyey-Greenstein phase function, normalised over the sphere.
 * L. G. Henyey & J. L. Greenstein, "Diffuse radiation in the galaxy", 1941. */
float
henyeyGreenstein (float cosTheta, float anisotropy)
{
	float g = clamp(anisotropy, -0.95, 0.95);
	float g2 = g * g;
	float denominator = 1.0 + g2 - 2.0 * g * cosTheta;

	return (1.0 - g2) / (4.0 * EmPi * pow(max(denominator, 1.0e-4), 1.5));
}

/* A strong forward lobe (the silver lining toward the sun) and a weak backward one (the glow of a
 * cloud lit from behind the viewer). 'scale' shrinks both anisotropies: the octaves of multiple
 * scattering are less directional than single scattering. */
float
cloudPhase (float cosTheta, float scale)
{
	return mix(henyeyGreenstein(cosTheta, -0.3 * scale), henyeyGreenstein(cosTheta, 0.8 * scale), 0.7);
}

/* The shape density eroded by the detail noise at the shell (Schneider & Vos 2015 remap): a voxel at
 * full density is untouched, a voxel of the ramp loses what the noise takes. The noise coordinate is
 * in SHAPE units, so it scales with the cloud — the look is kept. It drifts UPWARD: convection. */
float
erodedDensity (EmCloud cloud, vec3 box, float base)
{
	vec3 shapePosition = box * cloud.shape.xyz;
	vec3 noisePosition = shapePosition * (cloud.look.y / (2.0 * DetailNoiseCells)) - vec3(0.0, cloud.look.z, 0.0);
	float erosion = texture(detailNoiseTex, noisePosition).r * cloud.look.x;

	return clamp((base - erosion) / max(1.0 - erosion, 1.0e-3), 0.0, 1.0);
}

/* The radiance a cloud sample scatters toward the eye, per unit of extinction and before its albedo:
 * the sun seen through THIS cloud and past what occludes it outside (the cascades), through the
 * multiple-scattering octaves, plus the isotropic ambient. */
vec3
cloudLightRadiance (EmCloud cloud, uint shapeIndex, vec3 box, vec3 worldPosition, float viewDepth, bool hasSun, vec3 toSun, vec3 sunIlluminance, int lightStepCount, float octavePhase[4], vec3 groundRadiance, vec3 skyRadiance)
{
	vec3 lightRadiance = vec3(0.0);

	if ( hasSun )
	{
		/* The optical depth toward the sun INSIDE this cloud, on a coarser, smoother mip. */
		vec3 boxToSun = toBoxDirection(cloud, toSun);
		float extinction = cloud.centerAndExtinction.w;
		float sunExit = max(intersectBox(box, boxToSun).y, 0.0);
		float lightStep = sunExit / float(lightStepCount);
		float sunOpticalDepth = 0.0;

		for ( int lightIndex = 0; lightIndex < lightStepCount; ++lightIndex )
		{
			vec3 lightBox = box + boxToSun * (lightStep * (float(lightIndex) + 0.5));

			sunOpticalDepth += textureLod(textures3D[nonuniformEXT(shapeIndex)], lightBox * 0.5 + 0.5, 1.5).r * extinction * lightStep;
		}

		float visibility = 1.0;

#ifdef EMEN_CLOUDS_CASCADES
		/* What occludes the sun OUTSIDE the cloud: the trees, the terrain. */
		visibility = emCSMVisibility(worldPosition, viewDepth, int(emFrame.ambient.z), emFrame.sunIlluminance.w);
#endif

		/* Multiple scattering, Wrenninge et al. 2013: every octave halves the energy, the extinction
		 * seen toward the light and the anisotropy (a <= b keeps it conservative). */
		float sunScattering = 0.0;
		float octaveWeight = 1.0;
		float octaveExtinction = 1.0;

		for ( int octave = 0; octave < 4; ++octave )
		{
			sunScattering += octaveWeight * exp(-sunOpticalDepth * octaveExtinction) * octavePhase[octave];
			octaveWeight *= 0.5;
			octaveExtinction *= 0.5;
		}

		lightRadiance += sunIlluminance * (visibility * sunScattering);
	}

	/* The isotropic ambient integrates to itself over the sphere. ⚠️ The sky is read at the ZENITH on purpose:
	 * a directional read (the dome each side of the cloud faces, 2026-09-25) changed NOTHING on `terrain` (cloud
	 * colour identical to 0.1/255) for +0.6 ms — a store sky's hue barely varies with the direction, and the sun
	 * dominates a lit cloud ~7:1. docs/caution-points.md § The cloud march: a distance LOD that works. */
	return lightRadiance + mix(groundRadiance, skyRadiance, clamp(box.y * 0.5 + 0.5, 0.0, 1.0));
}

)GLSL";

	constexpr auto CloudsMainGLSL = R"GLSL(
/* What the pass writes for the media of a pixel. Apart, the fog lays them where they stand, never past what stops the ray; 65504 is the end of a 16-bit
 * float. */
vec4
mediaOutput (vec3 sceneColor, vec3 light, float transmittance, float standing, float sceneDistance)
{
	float metres = min(standing, min(sceneDistance, 65504.0));

	return emFrame.layer.x > 0.5 ? vec4(light, metres) : vec4(sceneColor * transmittance + light, metres);
}

void main()
{
	vec3 sceneColor = texture(sceneTex, vUV).rgb;
	float depth = texture(depthTex, vUV).r;

	/* ⚠️ The matrix form: the inverse view-projection of the frame that produced this depth buffer
	 * (read state), so the Y flip of the projection comes for free — no signed tanHalfFovY here.
	 * ⚠️⚠️ CAMERA-RELATIVE (view ROTATION only): the unprojected points are offsets from the eye,
	 * never world positions. The inverse of the full view-projection, in float, carried the camera
	 * translation into a near/far = 1e5 projection: the far point's w (1/far) is the difference of
	 * two ±1/near terms, and its error moved the reconstructed rays by ±1-2 px at 1.3 km from the
	 * world origin, ±5-13 px at 7.8 km, differently at every pose — the `terrain` clouds slid
	 * against the relief whenever the camera turned or moved (2026-09-25). */
	vec2 ndc = vUV * 2.0 - 1.0;
	vec3 cameraPosition = emFrame.cameraPosition.xyz;
	vec4 farPoint = emFrame.inverseRelativeViewProjection * vec4(ndc, EmFarPlaneDepth, 1.0);
	vec3 rayDirection = normalize(farPoint.xyz / farPoint.w);

	/* The march stops at the surface: a tree inside a cloud is buried in it, not drawn over it.
	 * ⚠️⚠️ The sky is the CLEAR value, exactly (the background writes no depth). A threshold beside
	 * it is a DISTANCE in disguise: everything past it reads as sky, and the clouds of `terrain`
	 * were drawn over every mountain they stood behind (2026-09-25). */
	float sceneDistance = 3.0e38;

	if ( !emNothingDrawn(depth) )
	{
		vec4 surface = emFrame.inverseRelativeViewProjection * vec4(ndc, depth, 1.0);

		sceneDistance = length(surface.xyz / surface.w);
	}

	/* ---- The clouds this ray crosses, sorted front to back. ---- */
	float hitEnter[MaxHits];
	float hitExit[MaxHits];
	int hitCloud[MaxHits];
	int hitCount = 0;

	int cloudCount = min(int(emFrame.cameraPosition.w), MaxClouds);

	for ( int cloudIndex = 0; cloudIndex < cloudCount; ++cloudIndex )
	{
		vec2 range = intersectBox(toBox(emFrame.clouds[cloudIndex], cameraPosition), toBoxDirection(emFrame.clouds[cloudIndex], rayDirection));

		range.x = max(range.x, 0.0);
		range.y = min(range.y, sceneDistance);

		if ( range.y <= range.x )
		{
			continue;
		}

		/* Full: keep the nearest ones, the farthest is the least visible. */
		if ( hitCount == MaxHits )
		{
			if ( range.x >= hitEnter[MaxHits - 1] )
			{
				continue;
			}

			hitCount = MaxHits - 1;
		}

		int slot = hitCount;

		while ( slot > 0 && hitEnter[slot - 1] > range.x )
		{
			hitEnter[slot] = hitEnter[slot - 1];
			hitExit[slot] = hitExit[slot - 1];
			hitCloud[slot] = hitCloud[slot - 1];
			--slot;
		}

		hitEnter[slot] = range.x;
		hitExit[slot] = range.y;
		hitCloud[slot] = cloudIndex;
		++hitCount;
	}

#ifdef EMEN_MEDIA_COMBUSTION
	EmSheet flames = combustionSheet(cameraPosition, rayDirection, sceneDistance);
	/* Without anything which stops the ray, sparks may still cross it. */
	float clearStanding = flames.distance < 1.0e30 ? flames.distance : emFrame.layer.y;

	if ( hitCount == 0 )
	{
		outColor = mediaOutput(sceneColor, flames.light, flames.transmittance, clearStanding, sceneDistance);
		outTransmittance = vec4(flames.transmittance, flameResponse(flames.light, flames.transmittance, sceneColor * flames.transmittance + flames.light), 0.0, 0.0);

		return;
	}
#else
	float clearStanding = 0.0;

	if ( hitCount == 0 )
	{
		outColor = mediaOutput(sceneColor, vec3(0.0), 1.0, clearStanding, sceneDistance);
		outTransmittance = vec4(1.0, 0.0, 0.0, 0.0);

		return;
	}
#endif

	/* ---- Per-pixel constants. ---- */
	vec3 sunDirection = emFrame.sunDirection.xyz;
	vec3 toSun = -sunDirection;
	vec3 sunIlluminance = emFrame.sunIlluminance.rgb;
	bool hasSun = max(max(sunIlluminance.r, sunIlluminance.g), sunIlluminance.b) > 0.0;

	/* The light propagates along sunDirection and leaves toward the camera (-rayDirection). */
	float cosTheta = -dot(sunDirection, rayDirection);

	/* The phase of each multiple-scattering octave depends on the pixel only. */
	float octavePhase[4];
	float anisotropyScale = 1.0;

	for ( int octave = 0; octave < 4; ++octave )
	{
		octavePhase[octave] = cloudPhase(cosTheta, anisotropyScale);
		anisotropyScale *= 0.5;
	}

	/* The ambient: the sky over the cloud, the ground bounce under it (L = albedo . E / pi). */
	float skyLuminance = emFrame.ambient.x;
	vec3 skyRadiance = skyLuminance > 0.0 ? textureLod(texturesCube[floatBitsToUint(emFrame.ambient.w) + IrradianceCubemapSlot], vec3(0.0, 1.0, 0.0), 0.0).rgb * skyLuminance : vec3(0.0);
	vec3 groundIrradiance = sunIlluminance * max(-sunDirection.y, 0.0) + skyRadiance * EmPi;

	/* The sky's HUE, normalised by its brightest channel so a tint never boosts one (Look::skyTint). */
	float skyPeak = max(max(skyRadiance.r, skyRadiance.g), skyRadiance.b);
	vec3 skyHue = skyPeak > 0.0 ? skyRadiance / skyPeak : vec3(1.0);
	vec3 groundRadiance = emFrame.ambient.y * groundIrradiance / EmPi;

	int stepCount = max(int(emFrame.cameraForward.w), 1);
	int lightStepCount = max(int(emFrame.sunDirection.w), 1);
	float viewDepthPerMetre = dot(rayDirection, emFrame.cameraForward.xyz);

	/* ⚠️ Static per pixel, one step's worth — the engine rule (MarchDitherGLSL.hpp). */
	float dither = emInterleavedGradientNoise(gl_FragCoord.xy);

	/* ---- ONE march over the UNION of the crossed boxes. ----
	 * ⚠️⚠️ Overlapping clouds are ONE medium: at every step, every cloud whose interval holds the sample
	 * adds its extinction and its source. The first version marched the sorted clouds one after the
	 * other, and two overlapping clouds swapped their compositing order along the line where their box
	 * entries meet — a STRAIGHT SEAM through both, seen on `forest` once the clouds were made 70-130 m
	 * wide and started to overlap (2026-09-24). */
	float hitBaseStep[MaxHits];
	float tEnd = 0.0;

	for ( int hit = 0; hit < hitCount; ++hit )
	{
		EmCloud cloud = emFrame.clouds[hitCloud[hit]];

		hitBaseStep[hit] = 2.0 * length(vec3(cloud.axisX.w, cloud.axisY.w, cloud.axisZ.w)) / float(stepCount);
		tEnd = max(tEnd, hitExit[hit]);
	}

	float transmittance = 1.0;
	vec3 inscatter = vec3(0.0);
	/* What each step stops of the ray, times where it stands: over the whole, the distance of the media. */
	float standing = 0.0;
#ifdef EMEN_MEDIA_COMBUSTION
	/* What the flames bring to the pixel once the clouds in front of them have taken their share. */
	vec3 flameLight = vec3(0.0);
	float flameTransmittance = flames.transmittance;
#endif

	float t = hitEnter[0] + dither * viewStep(hitEnter[0], hitBaseStep[0]);

	for ( int iteration = 0; iteration < stepCount * 6 && t < tEnd; ++iteration )
	{
		vec3 samplePosition = cameraPosition + rayDirection * t;

#ifdef EMEN_MEDIA_COMBUSTION
		/* The flames, as a sheet: over what the march has crossed so far, under what comes next. */
		if ( t >= flames.distance )
		{
			flameLight = transmittance * flames.light;
			inscatter += flameLight;
			standing += transmittance * (1.0 - flames.transmittance) * flames.distance;
			transmittance *= flames.transmittance;
			flames = EmSheet(vec3(0.0), 1.0, 3.0e38);
		}
#endif

		float stepLength = 3.0e38;
		float nextEnter = tEnd;
		float nextEnterStep = 0.0;
		float sigmaT = 0.0;
		/* Sum of sigma_s . L over the clouds holding the sample, in nits per metre. */
		vec3 source = vec3(0.0);
		bool inside = false;

		for ( int hit = 0; hit < hitCount; ++hit )
		{
			if ( t < hitEnter[hit] )
			{
				if ( hitEnter[hit] < nextEnter )
				{
					nextEnter = hitEnter[hit];
					nextEnterStep = hitBaseStep[hit];
				}

				continue;
			}

			if ( t >= hitExit[hit] )
			{
				continue;
			}

			inside = true;

			EmCloud cloud = emFrame.clouds[hitCloud[hit]];

			uint shapeIndex = uint(cloud.shape.w + 0.5);
			float cloudStep = viewStep(t, hitBaseStep[hit]);
			float shapeLod = viewStepLod(cloudStep, hitBaseStep[hit]);
			vec3 box = toBox(cloud, samplePosition);

			vec2 shape = textureLod(textures3D[nonuniformEXT(shapeIndex)], box * 0.5 + 0.5, shapeLod).rg;

			if ( shape.r <= 0.0 )
			{
				/* ⚠️ The skip channel at mip 0 ONLY: an average of distances is not a distance. Empty at a coarse mip is
				 * empty at mip 0 (every child is), so only the distance is read again, and only in the far field. */
				float skip = shapeLod > 0.0 ? textureLod(textures3D[nonuniformEXT(shapeIndex)], box * 0.5 + 0.5, 0.0).g : shape.g;

				stepLength = min(stepLength, max(skip * MaxSkipDistance * cloud.look.w, cloudStep));

				continue;
			}

			float density = erodedDensity(cloud, box, shape.r);

			if ( density <= 0.0 )
			{
				stepLength = min(stepLength, cloudStep);

				continue;
			}

			float cloudSigmaT = density * cloud.centerAndExtinction.w;

			stepLength = min(stepLength, min(max(cloudStep, MaxStepOpticalDepth / cloudSigmaT), max(cloudStep, hitBaseStep[hit])));

			sigmaT += cloudSigmaT;
			source += cloudSigmaT * cloud.albedo.rgb * mix(vec3(1.0), skyHue, cloud.albedo.w) * cloudLightRadiance(cloud, shapeIndex, box, samplePosition, t * viewDepthPerMetre, hasSun, toSun, sunIlluminance, lightStepCount, octavePhase, groundRadiance, skyRadiance);
		}

		/* Between two boxes: jump to the next one, dithered like the first entry. */
		if ( !inside )
		{
			t = nextEnter + dither * viewStep(nextEnter, nextEnterStep);

			continue;
		}

		/* A box starting inside this step would lose its front: stop at its entry — DITHERED like every other entry.
		 * ⚠️ Stopping exactly on it re-aligned every pixel on the same sample positions from there on: the dither is a
		 * phase along the ray, and overlapping boxes (every cloud at the horizon) lost it at each entry, which drew
		 * contour rings one step apart on the far clouds (2026-09-25). */
		if ( nextEnter > t )
		{
			stepLength = min(stepLength, max(nextEnter - t + dither * viewStep(nextEnter, nextEnterStep), 1.0e-3));
		}

		if ( sigmaT > 0.0 )
		{
			/* Energy-conserving integration of the source over the step (Hillaire 2016). */
			float stepTransmittance = exp(-sigmaT * stepLength);

			inscatter += transmittance * (source / sigmaT) * (1.0 - stepTransmittance);
			standing += transmittance * (1.0 - stepTransmittance) * t;
			transmittance *= stepTransmittance;

			if ( transmittance <= MinTransmittance )
			{
				break;
			}
		}

		t += stepLength;
	}

#ifdef EMEN_MEDIA_COMBUSTION
	/* Farther than every cloud. */
	flameLight += transmittance * flames.light;
	inscatter += transmittance * flames.light;

	if ( flames.transmittance < 1.0 )
	{
		standing += transmittance * (1.0 - flames.transmittance) * flames.distance;
	}

	transmittance *= flames.transmittance;
#endif

	standing = transmittance < 1.0 ? standing / (1.0 - transmittance) : clearStanding;

	outColor = mediaOutput(sceneColor, inscatter, transmittance, standing, sceneDistance);
#ifdef EMEN_MEDIA_COMBUSTION
	outTransmittance = vec4(transmittance, flameResponse(flameLight, flameTransmittance, sceneColor * transmittance + inscatter), 0.0, 0.0);
#else
	outTransmittance = vec4(transmittance, 0.0, 0.0, 0.0);
#endif
}
)GLSL";

	/* The light of a heat. It follows the frame block. */
	constexpr auto CombustionTexelGLSL = R"GLSL(
/* What the ramp of a volume holds at a heat: a colour of luminance 1, and the base-2 logarithm of the luminance. */
vec4
combustionTexel (EmCloud volume, float heat)
{
	return textureLod(emRampTex, vec2((mix(volume.look.z, volume.look.w, heat) * 255.0 + 0.5) / 256.0, (volume.shape.x + 0.5) / float(textureSize(emRampTex, 0).y)), 0.0);
}
)GLSL";

	/* The light of a heat, apart from the exposure. It follows CombustionTexelGLSL. */
	constexpr auto CombustionGlowGLSL = R"GLSL(
/* The light of a heat over the one of the hottest soot, which a 16-bit float holds whatever the exposure; combustionScale() gives it back. */
vec3
combustionGlow (EmCloud volume, float heat)
{
	vec4 texel = combustionTexel(volume, heat);

	return texel.rgb * exp2(volume.shape.z * (texel.a - combustionTexel(volume, 1.0).a));
}

/* What turns combustionGlow() into the light of the volume, in chain units per metre at full density. */
float
combustionScale (EmCloud volume)
{
	return exp2(volume.shape.z * combustionTexel(volume, 1.0).a) * volume.shape.w;
}
)GLSL";

	/* The light of the sky, for the shaders which do not begin as the clouds' (CloudsHeadGLSL). */
	constexpr auto SkyTableGLSL = R"GLSL(
layout(set = 1, binding = 3) uniform samplerCube texturesCube[];

const uint IrradianceCubemapSlot = 1u;
const float EmPi = 3.14159265358979323846;
)GLSL";

	/* What stands around the smoke. It follows the light of the sky and the frame block. */
	constexpr auto LightAroundGLSL = R"GLSL(
/* The light around: the sky above, the ground under (as the clouds). */
struct EmAround
{
	vec3 sky;
	vec3 ground;
};

EmAround
lightAround ()
{
	float skyLuminance = emFrame.ambient.x;
	vec3 sky = skyLuminance > 0.0 ? textureLod(texturesCube[floatBitsToUint(emFrame.ambient.w) + IrradianceCubemapSlot], vec3(0.0, 1.0, 0.0), 0.0).rgb * skyLuminance : vec3(0.0);
	vec3 groundIrradiance = emFrame.sunIlluminance.rgb * max(-emFrame.sunDirection.y, 0.0) + sky * EmPi;

	return EmAround(sky, emFrame.ambient.y * groundIrradiance / EmPi);
}
)GLSL";

	/* What marches the flames, in the pass of the clouds and in the reduced one. It follows CombustionTexelGLSL and the light of the smoke. */
	constexpr auto CombustionMarchGLSL = R"GLSL(
/* What a ray meets of the flames, as ONE sheet: the light it sends, what it lets through, and where it stands. */
struct EmSheet
{
	vec3 light;
	float transmittance;
	float distance;		/* The mean distance of the soot, in metres. */
};

/* The flames of one ray; past it the farthest one gives way. */
const int MaxFlameHits = 8;
/* Below this transmittance nothing behind a flame can show through the tone mapper. */
const float FlameMinTransmittance = 0.01;
/* The step in a flame: a share of the distance, between a share of the base step and the base step. The base step is a fifth
 * of a fold: a longer one draws the weave of the dither over the folds. Where a pixel is wider than a fold, a quarter of the pixel. */
const float FlameDistanceStepFactor = 0.0075;
const float FlameNearestStep = 0.125;
const float FlamePixelStep = 0.25;
/* The steps across an explosion are counted over this many radii of its ball: over three in a cell of its finest billows. */
const float BlastStepRadii = 8.0;
/* The share of the distance a step may reach in an explosion. It is metres wide where a flame is a foot wide: with the share of a flame it
 * was marched far finer than what it shows, up to tens of metres away. Four times as long, the picture stays within 1.3 / 255 of a
 * march ten times as costly, and the pass takes a third to a quarter of its time at 15 m. */
const float BlastDistanceStepFactor = 0.03;
/* The brightest light kept, in the exposed unit of the scene colour: a 16-bit float ends at 65504, and the flash of an
 * explosion seen with an exposure made for the night goes past it. */
const float MaxMediumLight = 60000.0;
/* The longest march, in widths of a flame: only what bounds the loop. */
const int MaxFlameWidths = 16;

#ifdef EMEN_MEDIA_REFLECTED
/* A reflected ray is marched from the eye seen in the mirror: this far from it stands the surface, and nothing before counts. */
float emMarchStart = 0.0;
/* The width the lobe of the surface gives to the ray, in metres per metre past the surface. */
float emMarchLobe = 0.0;
/* A reflection is marched at half the resolution, then blurred by its surface: it does with steps this many times as long. */
const float MarchStepScale = 2.0;
#else
const float emMarchStart = 0.0;
const float emMarchLobe = 0.0;
const float MarchStepScale = 1.0;
#endif

/* The width of what the ray stands for at a distance, in metres. */
float
rayWidth (float t, float pixelWidth)
{
	return t * pixelWidth + (t - emMarchStart) * emMarchLobe;
}

float
combustionStep (float t, float distanceFactor, float baseStep, float pixelWidth)
{
	return clamp(t * distanceFactor, baseStep * FlameNearestStep, max(baseStep, rayWidth(t, pixelWidth) * FlamePixelStep));
}

/* The light a flame sends at a heat, in chain units per metre at full density. */
vec3
combustionLight (EmCloud volume, float heat)
{
	vec4 texel = combustionTexel(volume, heat);

	return texel.rgb * (exp2(volume.shape.z * texel.a) * volume.shape.w);
}

/* How deep a point stands in the view: the way along the ray says it, but for a reflected one. */
#ifdef EMEN_MEDIA_REFLECTED
#define EMEN_VIEW_DEPTH(point, alongRay) dot((point) - emFrame.cameraPosition.xyz, emFrame.cameraForward.xyz)
#else
#define EMEN_VIEW_DEPTH(point, alongRay) (alongRay)
#endif

/* The illuminance of the sun at a point, shaded by what stands outside of the smoke (a wall, a tree); what the smoke itself stops is in its
 * grid of light. */
vec3
sunOnSmoke (vec3 worldPosition, float viewDepth)
{
	vec3 sun = emFrame.sunDirection.y < 0.0 ? emFrame.sunIlluminance.rgb : vec3(0.0);

#ifdef EMEN_CLOUDS_CASCADES
	if ( max(max(sun.r, sun.g), sun.b) > 0.0 )
	{
		sun *= emCSMVisibility(worldPosition, viewDepth, int(emFrame.ambient.z), emFrame.sunIlluminance.w);
	}
#endif

	return sun;
}

/* Where a ray crosses the box of a flame, before the surface: (enter, exit), exit <= enter when it does not. */
vec2
crossFlame (int index, vec3 origin, vec3 direction, float sceneDistance)
{
	/* Its film alone stands for it (emWithCards()). */
	if ( emFrame.blasts[index].film.y >= 1.0 )
	{
		return vec2(0.0);
	}

	EmCloud volume = emFrame.clouds[MaxClouds + index];
	vec2 range = intersectBox(toBox(volume, origin), toBoxDirection(volume, direction));

	return vec2(max(range.x, emMarchStart), min(range.y, sceneDistance));
}

/* The stretch of a ray the flames [first, last) may fill; exit <= enter when it meets none. */
vec2
combustionRange (int first, int last, vec3 origin, vec3 direction, float sceneDistance)
{
	vec2 whole = vec2(3.0e38, 0.0);

	for ( int index = first; index < last; ++index )
	{
		vec2 range = crossFlame(index, origin, direction, sceneDistance);

		if ( range.y > range.x )
		{
			whole = vec2(min(whole.x, range.x), max(whole.y, range.y));
		}
	}

	return whole;
}

/* Marches the flames and the explosions [first, last) along a ray, as ONE medium: they add up where they overlap (see the march
 * of the clouds).
 * 'pixelWidth' is the width of what the ray stands for, in metres per metre of distance. */
EmSheet
marchCombustion (int first, int last, vec3 origin, vec3 direction, float sceneDistance, float dither, float pixelWidth)
{
	float hitEnter[MaxFlameHits];
	float hitExit[MaxFlameHits];
	float hitBaseStep[MaxFlameHits];
	float hitDistanceFactor[MaxFlameHits];
	int hitVolume[MaxFlameHits];
	int hitCount = 0;
	float viewDepthPerMetre = dot(direction, emFrame.cameraForward.xyz);

	int stepCount = max(int(emFrame.combustion.y), 1);

	for ( int index = first; index < last; ++index )
	{
		vec2 range = crossFlame(index, origin, direction, sceneDistance);

		if ( range.y <= range.x )
		{
			continue;
		}

		int slot = hitCount;

		if ( hitCount == MaxFlameHits )
		{
			slot = 0;

			for ( int hit = 1; hit < MaxFlameHits; ++hit )
			{
				slot = hitEnter[hit] > hitEnter[slot] ? hit : slot;
			}

			if ( range.x >= hitEnter[slot] )
			{
				continue;
			}
		}
		else
		{
			++hitCount;
		}

		EmCloud volume = emFrame.clouds[MaxClouds + index];
		vec4 ball = emFrame.blasts[index].ball;

		hitEnter[slot] = range.x;
		hitExit[slot] = range.y;

		if ( ball.x > 0.0 )
		{
			hitBaseStep[slot] = MarchStepScale * BlastStepRadii * ball.x * ball.z / float(stepCount);
			hitDistanceFactor[slot] = MarchStepScale * BlastDistanceStepFactor;
		}
		else
		{
			/* The width of the flame itself, without the room its box leaves to the turbulence: its folds are a share of it. */
			hitBaseStep[slot] = MarchStepScale * min(volume.axisX.w, volume.axisZ.w) / ((0.5 + volume.albedo.x) * float(stepCount));
			hitDistanceFactor[slot] = MarchStepScale * FlameDistanceStepFactor;
		}

		hitVolume[slot] = MaxClouds + index;
	}

	vec3 light = vec3(0.0);
	float transmittance = 1.0;
	/* The soot met, and the same times its distance. */
	float soot = 0.0;
	float sootDistance = 0.0;

	/* Before every box: the first turn enters the nearest one. */
	float t = -1.0;
	float tEnd = 0.0;

	for ( int hit = 0; hit < hitCount; ++hit )
	{
		tEnd = max(tEnd, hitExit[hit]);
	}

	for ( int iteration = 0; iteration < stepCount * MaxFlameWidths && t < tEnd; ++iteration )
	{
		vec3 samplePosition = origin + direction * t;

		float stepLength = 3.0e38;
		float nextEnter = tEnd;
		float nextEnterStep = 0.0;
		float density = 0.0;
		float sigmaT = 0.0;
		vec3 source = vec3(0.0);
		bool inside = false;

		for ( int hit = 0; hit < hitCount; ++hit )
		{
			if ( t < hitEnter[hit] )
			{
				if ( hitEnter[hit] < nextEnter )
				{
					nextEnter = hitEnter[hit];
					nextEnterStep = combustionStep(nextEnter, hitDistanceFactor[hit], hitBaseStep[hit], pixelWidth);
				}

				continue;
			}

			if ( t >= hitExit[hit] )
			{
				continue;
			}

			inside = true;

			EmCloud volume = emFrame.clouds[hitVolume[hit]];
			float flameStep = combustionStep(t, hitDistanceFactor[hit], hitBaseStep[hit], pixelWidth);
			float footprint = max(flameStep, rayWidth(t, pixelWidth));
			vec3 box = toBox(volume, samplePosition);
			int blastIndex = hitVolume[hit] - MaxClouds;
			float empty;

			if ( emFrame.blasts[blastIndex].ball.x > 0.0 )
			{
				EmBlast blast = emFrame.blasts[blastIndex];
				EmBlastSample soot = emBlastField(volume, blast, box, footprint, empty);

				stepLength = min(stepLength, flameStep * max(floor(empty / flameStep), 1.0));

				if ( soot.density + soot.dust <= 0.0 )
				{
					continue;
				}

				vec3 received = emSmokeLight(blastIndex, int(blast.middle.w), box, samplePosition, sunOnSmoke(samplePosition, EMEN_VIEW_DEPTH(samplePosition, t * viewDepthPerMetre)));

				if ( soot.density > 0.0 )
				{
					float smokeSigmaT = soot.density * volume.centerAndExtinction.w;

					density += soot.density;
					sigmaT += smokeSigmaT;
					/* Its fire goes out before its coldest soot: the smoke does not glow. */
					source += soot.density * combustionLight(volume, soot.heat) * smoothstep(0.0, 0.1, soot.heat);
					/* The folds the grid cannot hold are darker inside. */
					source += smokeSigmaT * volume.albedo.rgb * received * mix(1.0, soot.shade, EmSmokeFoldShade);
				}

				if ( soot.dust > 0.0 )
				{
					float dustSigmaT = soot.dust * blast.ring.w;

					density += soot.dust;
					sigmaT += dustSigmaT;
					source += dustSigmaT * blast.dustColor.rgb * received;
				}

				continue;
			}

			vec2 flame = emFlameField(volume, box, footprint, empty);

			/* Whole steps only: a jump of the exact distance would land every pixel on the same surface and undo the dither. */
			stepLength = min(stepLength, flameStep * max(floor(empty / flameStep), 1.0));

			if ( flame.x > 0.0 )
			{
				density += flame.x;
				sigmaT += flame.x * volume.centerAndExtinction.w;
				source += flame.x * combustionLight(volume, flame.y);
			}
		}

		/* Every entry is dithered, as in the march of the clouds. */
		if ( !inside )
		{
			t = nextEnter + dither * nextEnterStep;

			continue;
		}

		if ( nextEnter > t && nextEnter < tEnd )
		{
			stepLength = min(stepLength, max(nextEnter - t + dither * nextEnterStep, 1.0e-3));
		}

		if ( density > 0.0 )
		{
			float stepTransmittance = exp(-sigmaT * stepLength);

			/* The energy-conserving step (Hillaire 2016). A flame may shine and hide almost nothing: under a thousandth the quotient
			 * loses its digits, and its limit is the step. */
			light += transmittance * source * (sigmaT * stepLength > 1.0e-3 ? (1.0 - stepTransmittance) / sigmaT : stepLength);
			soot += transmittance * density * stepLength;
			sootDistance += transmittance * density * stepLength * t;
			transmittance *= stepTransmittance;

			if ( transmittance <= FlameMinTransmittance )
			{
				break;
			}
		}

		t += stepLength;
	}

	light *= min(1.0, MaxMediumLight / max(max(light.r, light.g), max(light.b, 1.0e-3)));

	return EmSheet(light, transmittance, soot > 0.0 ? sootDistance / soot : 3.0e38);
}
)GLSL";

	/* Where the reduced pass may meet something: that pass and the one which reads it back must agree on it. */
	constexpr auto ReducedRangeGLSL = R"GLSL(
/* The stretch of a ray where the reduced pass may meet something: its volumes, and what its films reach. */
vec2
reducedRange (int reducedCount, int count, vec3 origin, vec3 direction, float sceneDistance)
{
	vec2 whole = combustionRange(0, reducedCount, origin, direction, sceneDistance);

	if ( emFrame.layer.w <= 0.0 )
	{
		return whole;
	}

	for ( int index = 0; index < count; ++index )
	{
		float reach = emFrame.blasts[index].light.w;
		vec3 toCentre = emFrame.clouds[MaxClouds + index].centerAndExtinction.xyz - origin;
		float nearest = dot(toCentre, direction);
		float inside = reach * reach - (dot(toCentre, toCentre) - nearest * nearest);

		if ( reach <= 0.0 || inside <= 0.0 )
		{
			continue;
		}

		float halfWay = sqrt(inside);
		vec2 range = vec2(max(nearest - halfWay, emMarchStart), min(nearest + halfWay, sceneDistance));

		if ( range.y > range.x )
		{
			whole = vec2(min(whole.x, range.x), max(whole.y, range.y));
		}
	}

	return whole;
}
)GLSL";

	/* The flames of a pixel at full resolution: those of the reduced pass read back, the others marched here. */
	constexpr auto CombustionSheetGLSL = R"GLSL(
layout(set = 0, binding = EMEN_REDUCED_LIGHT_BINDING) uniform sampler2D emReducedLightTex;
layout(set = 0, binding = EMEN_REDUCED_RANGE_BINDING) uniform sampler2D emReducedRangeTex;

/* Under this share of valid neighbours, a pixel marches its own ray. */
const float ReducedLeastWeight = 0.05;
/* How far apart two marches may stop and still say the same thing, as a share of the way through the flames, or through the largest film: films stand
 * far apart from each other, and the whole way through them would let a wall take the smoke of its neighbour. */
const float ReducedEndTolerance = 0.1;
/* How thick the smoke and the dust of a film are around their distance, as a share of how far it reaches. */
const float ReducedFilmDepth = 0.25;

/* The weight of a reduced ray at this distance from the pixel, in reduced pixels along each axis: the quadratic B-spline. */
vec2
reducedWeight (vec2 away)
{
	vec2 tail = max(1.5 - away, 0.0);

	return mix(0.5 * tail * tail, 0.75 - away * away, lessThan(away, vec2(0.5)));
}

/* Reads the reduced pass back between its nine rays around this pixel. ⚠️ Nine, not four: the dither of the march spreads its values evenly
 * over three by three pixels, and the bilinear mean of four of them left its weave over the smoke and the dust.
 * Each ray counts as far as it stopped where this pixel's own ray stops: across the outline of an object it tells about another surface.
 * False when none does, and the pixel marches its own ray. */
bool
readReducedSheet (vec2 range, float sceneDistance, out EmSheet sheet)
{
	/* Written on every way out: an 'out' parameter left alone holds anything, and the caller draws it. */
	sheet = EmSheet(vec3(0.0), 1.0, 3.0e38);

	int reduction = int(emFrame.combustion.w);
	ivec2 last = (textureSize(depthTex, 0) + reduction - 1) / reduction - 1;
	/* The ray of a reduced pixel is the one of the FIRST full pixel of its block (GBufferTexelGLSL.hpp). */
	vec2 place = vec2(ivec2(gl_FragCoord.xy)) / float(reduction);
	ivec2 nearest = ivec2(place + 0.5);
	float way = range.y - range.x;
	float tolerance = ReducedEndTolerance * (emFrame.layer.w > 0.0 ? min(way, 2.0 * emFrame.layer.w) : way);

	vec4 light = vec4(0.0);
	float standing = 0.0;
	float standingWeight = 0.0;
	float weightSum = 0.0;
	/* The ray which stopped the nearest to this one. */
	ivec2 alike = nearest;
	vec2 alikeRange = vec2(0.0);
	float apart = 3.0e38;

	for ( int neighbour = 0; neighbour < 9; ++neighbour )
	{
		ivec2 texel = nearest + ivec2(neighbour % 3, neighbour / 3) - 1;
		vec2 side = reducedWeight(abs(vec2(texel) - place));

		texel = clamp(texel, ivec2(0), last);

		/* x = where the sheet stands (0 = no soot), y = where the march stopped (0 = no flame on the way). */
		vec2 reducedRange = texelFetch(emReducedRangeTex, texel, 0).rg;
		float away = abs(reducedRange.y - range.y);
		float weight = side.x * side.y * clamp(2.0 - away / tolerance, 0.0, 1.0);

		if ( away < apart )
		{
			alike = texel;
			alikeRange = reducedRange;
			apart = away;
		}

		if ( weight <= 0.0 )
		{
			continue;
		}

		light += weight * texelFetch(emReducedLightTex, texel, 0);
		weightSum += weight;

		if ( reducedRange.x > 0.0 )
		{
			standing += weight * reducedRange.x;
			standingWeight += weight;
		}
	}

	if ( weightSum < ReducedLeastWeight )
	{
		/* The volumes are marched again. The films are not: their code is as long as the march, and this pass carries it for every pixel. The ray which
		 * stopped the nearest to this one is taken (the nearest-depth filter of J. Jansen and L. Bavoil, Fast Rendering of
		 * Opacity-Mapped Particles using DirectX 11 Tessellation and Mixed Resolutions, NVIDIA 2011), as far as
		 * what it met stands before this surface: a lamp post before the smoke stays before it. */
		if ( emFrame.layer.w <= 0.0 )
		{
			return false;
		}

		float reach = ReducedFilmDepth * emFrame.layer.w;
		float left = alikeRange.x > 0.0 ? clamp(0.5 + 0.5 * (sceneDistance - alikeRange.x) / reach, 0.0, 1.0) : 1.0;
		vec4 taken = texelFetch(emReducedLightTex, alike, 0);

		sheet = EmSheet(taken.rgb * left, mix(1.0, taken.a, left), alikeRange.x > 0.0 ? alikeRange.x : 3.0e38);

		return true;
	}

	sheet = EmSheet(light.rgb / weightSum, light.a / weightSum, standingWeight > 0.0 ? standing / standingWeight : 3.0e38);

	return true;
}

/* A tenth of the pixel lit by a flame is enough to ask for everything. From half of the answer (a twentieth) the history is tagged, so
 * what a flame leaves behind it is a twentieth of the pixel at most. */
const float ResponseGain = 10.0;
/* The light below which a flame does not show, in the exposed unit of the scene colour. */
const float ResponseFloor = 0.01;

float
luminanceOf (vec3 color)
{
	return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

/* How far the temporal anti-aliasing must forget the history of this pixel, from 0 to 1. A flame moves with no depth and no
 * motion vector: averaged over the past frames everywhere, and shown as it is where the depth changes, it was cut by thin
 * lines along every edge behind it. What counts is its share of the pixel: a faint flame before a bright wall leaves the
 * wall its anti-aliasing.
 * What GLOWS asks for everything at once: the light it sends beyond what it hides. What only veils (the dust and the smoke of an
 * explosion) asks in step with its opacity: under it the ground is shown as it is now, beside it the history still holds the flash
 * that has just died, and a full answer from the first tenth of opacity cut the dust out of the ground with a hard outline. */
float
flameResponse (vec3 flameLight, float flameTransmittance, vec3 color)
{
	float share = luminanceOf(flameLight) / (luminanceOf(color) + ResponseFloor);
	float opacity = 1.0 - flameTransmittance;

	return clamp(max(ResponseGain * (share - opacity), opacity), 0.0, 1.0);
}

/* Every flame of this pixel's ray. The reduced ones and the others are marched apart: two sheets, laid one over the other. No volume of
 * one group overlaps a volume of the other (gatherCombustion()): on any ray one sheet stands whole before the other. */
EmSheet
combustionSheet (vec3 origin, vec3 direction, float sceneDistance)
{
	int count = min(int(emFrame.combustion.x), MaxVolumes - MaxClouds);
	int reducedCount = min(int(emFrame.combustion.z), count);
	float dither = emInterleavedGradientNoise(gl_FragCoord.xy);

	EmSheet front = EmSheet(vec3(0.0), 1.0, 3.0e38);
	/* Nothing in the reduced pass speaks for this pixel: it draws for itself what that pass holds. */
	bool isMissed = false;

	if ( reducedCount > 0 || emFrame.layer.w > 0.0 )
	{
		vec2 range = reducedRange(reducedCount, count, origin, direction, sceneDistance);

		isMissed = range.y > range.x && !readReducedSheet(range, sceneDistance, front);
	}

	/* ⚠️ ONE call of the march, whatever is drawn here: each call is a copy of its code, and it slows every pixel of the pass down, those which draw
	 * nothing included. Marched together, the two groups are as they are apart: they share no stretch of a ray. */
	int first = isMissed ? 0 : reducedCount;
	EmSheet back = EmSheet(vec3(0.0), 1.0, 3.0e38);

	if ( first < count )
	{
		back = marchCombustion(first, count, origin, direction, sceneDistance, dither, emFrame.view.x);
	}

	/* A film may stand among the volumes marched here: each one is hidden by the other as far as it stands behind it (see emWithCards()). */
	if ( emFrame.layer.w > 0.0 && front.distance < 1.0e30 && back.distance < 1.0e30 )
	{
		float reach = 0.5 * emFrame.layer.w;
		float behind = smoothstep(-reach, reach, back.distance - front.distance);
		float frontSeen = mix(back.transmittance, 1.0, behind);
		float backSeen = mix(1.0, front.transmittance, behind);
		float frontHides = (1.0 - front.transmittance) * frontSeen;
		float backHides = (1.0 - back.transmittance) * backSeen;
		float hidden = max(frontHides + backHides, 1.0e-4);
		float through = front.transmittance * back.transmittance;

		return EmSheet((front.light * frontSeen + back.light * backSeen) * ((1.0 - through) / hidden), through, (frontHides * front.distance + backHides * back.distance) / hidden);
	}

	if ( back.distance < front.distance )
	{
		EmSheet swapped = front;
		front = back;
		back = swapped;
	}

	return EmSheet(front.light + front.transmittance * back.light, front.transmittance * back.transmittance, front.distance);
}
)GLSL";

	/* The reduced pass: one ray for a block of pixels, through the first one of the block. */
	constexpr auto ReducedFragmentShaderHead = R"GLSL(
layout(location = 0) out vec4 outLight;		/* rgb = the light of the flames, a = what they let through. */
layout(location = 1) out vec4 outRange;		/* x = where they stand, y = where the march stopped; 0 = nothing. */

layout(set = 0, binding = 0) uniform sampler2D depthTex;
)GLSL";

	constexpr auto ReducedFragmentShaderMain = R"GLSL(
/* The volumes of the reduced pass, and its films, along a ray. */
EmSheet
reducedSheet (int reducedCount, int count, vec3 origin, vec3 direction, float sceneDistance, float dither, float pixelWidth)
{
	EmSheet sheet = EmSheet(vec3(0.0), 1.0, 3.0e38);

	if ( reducedCount > 0 )
	{
		sheet = marchCombustion(0, reducedCount, origin, direction, sceneDistance, dither, pixelWidth);
	}

	if ( emFrame.layer.w > 0.0 )
	{
		sheet = emWithCards(sheet, count, origin, direction, sceneDistance, pixelWidth);
	}

	return sheet;
}

void main()
{
	outLight = vec4(0.0, 0.0, 0.0, 1.0);
	outRange = vec4(0.0);

	int reduction = int(emFrame.combustion.w);
	ivec2 size = textureSize(depthTex, 0);
	ivec2 texel = ivec2(gl_FragCoord.xy) * reduction;

	/* The target is sized for the least reduction: a stronger one fills a corner of it. */
	if ( any(greaterThanEqual(texel, size)) )
	{
		return;
	}

	/* The same ray as the full pass (see its main()). */
	vec2 ndc = (vec2(texel) + 0.5) / vec2(size) * 2.0 - 1.0;
	float depth = texelFetch(depthTex, texel, 0).r;
	vec4 farPoint = emFrame.inverseRelativeViewProjection * vec4(ndc, EmFarPlaneDepth, 1.0);
	vec3 direction = normalize(farPoint.xyz / farPoint.w);
	vec3 origin = emFrame.cameraPosition.xyz;
	float sceneDistance = 3.0e38;

	if ( !emNothingDrawn(depth) )
	{
		vec4 surface = emFrame.inverseRelativeViewProjection * vec4(ndc, depth, 1.0);

		sceneDistance = length(surface.xyz / surface.w);
	}

	int count = min(int(emFrame.combustion.x), MaxVolumes - MaxClouds);
	int reducedCount = min(int(emFrame.combustion.z), count);
	vec2 range = reducedRange(reducedCount, count, origin, direction, sceneDistance);

	if ( range.y <= range.x )
	{
		return;
	}

	EmSheet sheet = reducedSheet(reducedCount, count, origin, direction, sceneDistance, emInterleavedGradientNoise(gl_FragCoord.xy), emFrame.view.x * float(reduction));

	outLight = vec4(sheet.light, sheet.transmittance);
	outRange = vec4(sheet.distance < 1.0e30 ? sheet.distance : 0.0, range.y, 0.0, 0.0);
}
)GLSL";

	/* The reflected pass: what burns along the rays a reflection effect traced (IndirectPostProcessEffect::recordReflectedMedia()). */
	constexpr auto ReflectedFragmentShaderHead = R"GLSL(
#define EMEN_MEDIA_REFLECTED 1

layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outLight;		/* rgb = the light, a = what it lets through. */
layout(location = 1) out vec4 outCone;		/* x = the width of the glossy cone, in texels of this pass; below 0 = nothing is reflected here. */

layout(set = 0, binding = 0) uniform sampler2D depthTex;
layout(set = 0, binding = 3) uniform sampler2D normalTex;
layout(set = 0, binding = 4) uniform sampler2D raysTex;
)GLSL";

	/* What reflects, in a pixel: shared by the march and by the pass which finishes it. */
	constexpr auto ReflectingSurfaceGLSL = R"GLSL(
layout(push_constant) uniform EmReflectedRays
{
	vec4 viewToWorldX;	/* w = the distance past which a ray met nothing. */
	vec4 viewToWorldY;	/* w = the channel of the rays holding their length. */
	vec4 viewToWorldZ;	/* w = the texels of this pass per radian. */
	vec4 lobe;			/* xy = the roughness over which the image of a fire fades, z = how many pixels of the frame a texel of this pass spans, w = 1 in the last
						 * pass of the blur, which weights what it blurred. */
} emRays;

struct EmMirror
{
	vec3 position;		/* From the eye. */
	vec3 viewDirection;
	vec3 normal;
	float roughness;
	float metalness;
	float presence;		/* How much of the image of a fire it shows. */
};

/* Reads the surface as the traces read it. False when nothing there reflects a fire. */
bool
emReadMirror (vec2 uv, out EmMirror mirror)
{
	ivec2 size = textureSize(depthTex, 0);
	ivec2 texel = ivec2(uv * vec2(size));
	float depth = texelFetch(depthTex, texel, 0).r;
	vec4 surface = texelFetch(normalTex, texel, 0);

	if ( emNothingDrawn(depth) || dot(surface.xyz, surface.xyz) < 1.0e-4 )
	{
		return false;
	}

	/* The alpha holds the roughness, plus 2 on a metal. */
	mirror.metalness = surface.w >= 2.0 ? 1.0 : 0.0;
	mirror.roughness = clamp(surface.w - mirror.metalness * 2.0, 0.0, 1.0);
	/* On a rough surface the light of the fire already draws the wide glow its image would be. */
	mirror.presence = 1.0 - smoothstep(emRays.lobe.x, emRays.lobe.y, mirror.roughness);

	if ( mirror.presence <= 0.0 )
	{
		return false;
	}

	vec4 relative = emFrame.inverseRelativeViewProjection * vec4((vec2(texel) + 0.5) / vec2(size) * 2.0 - 1.0, depth, 1.0);

	mirror.position = relative.xyz / relative.w;
	mirror.viewDirection = mirror.position / max(length(mirror.position), 1.0e-6);
	mirror.normal = normalize(mat3(emRays.viewToWorldX.xyz, emRays.viewToWorldY.xyz, emRays.viewToWorldZ.xyz) * surface.xyz);

	return true;
}
)GLSL";

	constexpr auto ReflectedFragmentShaderMain = R"GLSL(
/* How wide the glossy cone of a ray is where it passes a volume, in texels of this pass; 0 when it misses them all. The lobe paints a
 * footprint of 2 x tan x leg, seen from the whole way (the cone of the reflection effects). */
float
coneAcrossVolumes (int count, vec3 origin, vec3 direction, float sceneDistance)
{
	float widest = 0.0;

	for ( int index = 0; index < count; ++index )
	{
		EmCloud volume = emFrame.clouds[MaxClouds + index];
		vec3 toCentre = volume.centerAndExtinction.xyz - origin;
		float radius = length(vec3(volume.axisX.w, volume.axisY.w, volume.axisZ.w));
		float along = dot(toCentre, direction);

		if ( along + radius <= emMarchStart || along - radius >= sceneDistance )
		{
			continue;
		}

		float t = max(along, emMarchStart);
		float footprint = 2.0 * emMarchLobe * (t - emMarchStart);

		/* The blur must reach past the outline: a ray which misses the fire by less than its cone gathers some of it. */
		if ( length(toCentre - direction * t) < radius + footprint )
		{
			widest = max(widest, footprint * emRays.viewToWorldZ.w / max(t, 1.0e-3));
		}
	}

	return widest;
}

void main()
{
	outLight = vec4(0.0, 0.0, 0.0, 1.0);
	outCone = vec4(-1.0, 0.0, 0.0, 0.0);

	float leg = texelFetch(raysTex, ivec2(vUV * vec2(textureSize(raysTex, 0))), 0)[int(emRays.viewToWorldY.w)];
	EmMirror mirror;

	if ( leg <= 0.0 || !emReadMirror(vUV, mirror) )
	{
		return;
	}

	float surfaceDistance = length(mirror.position);
	vec3 direction = reflect(mirror.viewDirection, mirror.normal);
	/* The eye seen in the mirror: along this ray everything stands at the distance it is seen from, and its steps follow. */
	vec3 origin = emFrame.cameraPosition.xyz + mirror.position - direction * surfaceDistance;
	float sceneDistance = leg >= emRays.viewToWorldX.w ? 3.0e38 : surfaceDistance + leg;
	/* The half width of the lobe, as the reflection effects take it (see their cone). */
	float halfAngleTangent = 0.6436 * mirror.roughness * mirror.roughness;
	int count = min(int(emFrame.view.w), MaxVolumes - MaxClouds);

	emMarchStart = surfaceDistance;
	emMarchLobe = 2.0 * halfAngleTangent / max(1.0 - halfAngleTangent * halfAngleTangent, 1.0e-3);

	outCone.x = coneAcrossVolumes(count, origin, direction, sceneDistance);

	vec2 range = combustionRange(0, count, origin, direction, sceneDistance);

	EmSheet sheet = EmSheet(vec3(0.0), 1.0, 3.0e38);

	if ( range.y > range.x )
	{
		sheet = marchCombustion(0, count, origin, direction, sceneDistance, emInterleavedGradientNoise(gl_FragCoord.xy), emFrame.view.x * emRays.lobe.z);
	}

	if ( emFrame.layer.z > 0.5 )
	{
		sheet = emWithCards(sheet, count, origin, direction, sceneDistance, emFrame.view.x * emRays.lobe.z);
	}

	outLight = vec4(sheet.light, sheet.transmittance);
}
)GLSL";

	/* What finishes it: the blur of the surface, which never crosses an outline, then its weight. Not the blur of the reflection effects: it
	 * looks at no depth, and a fire thousands of times brighter than what stands around leaked out of the body which reflects it. */
	constexpr auto ReflectionFinishFragmentShaderHead = R"GLSL(
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outMedia;		/* rgb = the light, a = how much of the reflection the smoke replaces, both weighted by the surface. */

layout(set = 0, binding = 0) uniform sampler2D depthTex;
layout(set = 0, binding = 1) uniform sampler2D normalTex;
layout(set = 0, binding = 2) uniform sampler2D albedoTex;
layout(set = 0, binding = 3) uniform sampler2D lightTex;
layout(set = 0, binding = 4) uniform sampler2D coneTex;
/* The head of the block of the volumes: nothing here reads the rest. */
layout(set = 0, binding = EMEN_CLOUDS_FRAME_BINDING, std140) uniform EmCloudFrame
{
	mat4 inverseRelativeViewProjection;
} emFrame;
)GLSL" EMEN_VIEW_DEPTH_GLSL;

	constexpr auto ReflectionFinishFragmentShaderMain = R"GLSL(
/* The Gaussian of a surface is drawn in two passes: sixteen taps over the whole cone leave blots, and twelve more between them fill the gaps
 * (0.94^2 + 0.34^2 = 1: together they are as wide as the cone). x = how many, y = the share of the cone. */
const vec2 GatherPass = vec2(16.0, 0.94);
const vec2 SmoothPass = vec2(12.0, 0.34);

/* What the same surface reflects around a pixel: a disk turned from pixel to pixel, cut at 2.5 sigma. */
vec4
emGather (ivec2 here, EmMirror mirror, float sigma, int taps, float noise)
{
	vec4 sum = texelFetch(lightTex, here, 0);
	float total = 1.0;
	vec2 size = vec2(textureSize(lightTex, 0));

	for ( int tap = 0; tap < taps; ++tap )
	{
		float reach = sqrt((float(tap) + 0.5) / float(taps)) * 2.5 * sigma;
		float angle = 6.2831853 * noise + float(tap) * 2.39996323;
		ivec2 texel = here + ivec2(round(vec2(cos(angle), sin(angle)) * reach));
		EmMirror other;

		if ( any(lessThan(texel, ivec2(0))) || any(greaterThanEqual(texel, ivec2(size))) || !emReadMirror((vec2(texel) + 0.5) / size, other) )
		{
			continue;
		}

		/* The same surface: in the same plane, turned the same way. */
		float apart = abs(dot(other.position - mirror.position, mirror.normal)) / max(length(mirror.position) * 0.02, 1.0e-3);
		float alike = pow(max(dot(other.normal, mirror.normal), 0.0), 16.0) * exp(-apart * apart) * exp(-0.5 * reach * reach / (sigma * sigma));

		sum += texelFetch(lightTex, texel, 0) * alike;
		total += alike;
	}

	return sum / total;
}

void main()
{
	bool isLast = emRays.lobe.w > 0.5;
	ivec2 here = ivec2(gl_FragCoord.xy);
	float cone = texelFetch(coneTex, here, 0).r;
	vec4 media = texelFetch(lightTex, here, 0);
	EmMirror mirror;

	outMedia = isLast ? vec4(0.0) : media;

	if ( cone < 0.0 || (cone <= 0.0 && media == vec4(0.0, 0.0, 0.0, 1.0)) || !emReadMirror(vUV, mirror) )
	{
		return;
	}

	/* Below half a texel, nothing to blur. */
	if ( cone > 0.5 )
	{
		/* The width of the Gaussian at half its height is the cone. */
		vec2 pass = isLast ? SmoothPass : GatherPass;

		media = emGather(here, mirror, 0.5 * cone * 0.8493 * pass.y, int(pass.x), emInterleavedGradientNoise(gl_FragCoord.xy + (isLast ? vec2(47.0, 17.0) : vec2(0.0))));
	}

	if ( !isLast )
	{
		outMedia = media;

		return;
	}

	vec3 albedo = texelFetch(albedoTex, ivec2(vUV * vec2(textureSize(albedoTex, 0))), 0).rgb;
	vec3 weight = environmentBRDF(mix(vec3(0.04), albedo, mirror.metalness), mirror.roughness, max(dot(mirror.normal, -mirror.viewDirection), 0.0)) * mirror.presence;

	outMedia = vec4(media.rgb * weight, (1.0 - media.a) * max(weight.r, max(weight.g, weight.b)));
}
)GLSL";

	/** @brief The solid angle of the whole sphere. */
	constexpr auto FullSphere{4.0F * std::numbers::pi_v< float >};

	/** @brief How thick the folds of a flame are, as a share of its width: the finest thing a pixel must show of it. */
	constexpr auto FoldThickness{0.028F};

	/** @brief The same for the billows of an explosion, as a share of the radius of its ball. */
	constexpr auto BillowThickness{0.05F};

	/** @brief How many points a ray reads of the smoke, toward a lamp or the sun, to fill its grid of light. */
	constexpr uint32_t SmokeLampStepCount{12};

	/** @brief How many reduced pixels a fold spans at least. */
	constexpr auto LeastFoldPixels{1.75F};

	/**
	 * @brief Several explosions march together no more pixels, each one its own ray, than ONE of them may before it is reduced.
	 * @note Young ones are small on screen: each stood under the size where the reduced pass begins, and four of them were the dearest frame of an
	 * explosion (Dec 2026). What an explosion stands is proportional to its width on screen, so the squares add up as the pixels do.
	 * @note One explosion alone keeps the reduction it had. So does a frame where a nearer one stands three or more: the small ones would hold it down to two.
	 * @param reductions The reduction of each volume of the frame.
	 * @param stands What the billows of each one stand, 2 = one pixel out of two both ways; 0 for what is no marched explosion.
	 */
	void
	shareEveryPixel (std::span< uint32_t > reductions, std::span< const float > stands) noexcept
	{
		if ( std::ranges::any_of(reductions, [] (uint32_t reduction) { return reduction > 2U; }) )
		{
			return;
		}

		float together = 0.0F;

		for ( size_t index = 0; index < reductions.size(); ++index )
		{
			together += stands[index] * stands[index];
		}

		if ( together < 4.0F )
		{
			return;
		}

		for ( size_t index = 0; index < reductions.size(); ++index )
		{
			if ( stands[index] > 0.0F )
			{
				reductions[index] = std::max(reductions[index], 2U);
			}
		}
	}

	/**
	 * @brief Returns the readiness of what needs every part: a failure is told once no part is being built any more.
	 * @param parts The readiness of each part.
	 * @return Graphics::IndirectPostProcessEffect::Readiness
	 */
	[[nodiscard]]
	Graphics::IndirectPostProcessEffect::Readiness
	together (std::initializer_list< Graphics::IndirectPostProcessEffect::Readiness > parts) noexcept
	{
		using Readiness = Graphics::IndirectPostProcessEffect::Readiness;

		for ( const auto worst : {Readiness::Preparing, Readiness::Failed} )
		{
			if ( std::ranges::find(parts, worst) != parts.end() )
			{
				return worst;
			}
		}

		return Readiness::Ready;
	}

	/** @brief The grids of the light of the smoke: the last samplers of a set which holds them. */
	constexpr uint32_t SmokeSamplerCount{2};

	/** @brief The films of the explosions: the samplers before those grids, in the passes which draw them. */
	constexpr uint32_t FilmSamplerCount{Graphics::Effects::Atmosphere::BlastFilms::SamplerCount};

	/** @brief The samplers what burns adds to the pass of the clouds: its noise, its ramps, the two images of the reduced pass, the grids of the
	 * light of the smoke. */
	constexpr uint32_t CombustionSamplerCount{4 + SmokeSamplerCount};

	/**
	 * @brief Returns the samplers of a variant of the reduced pass: the depth, the noise of the flames, the ramps, the cascaded shadow map if any,
	 * then the grids of the light of the smoke. The frame's uniform block comes right after, then the cascades' and the lamps'.
	 * @param withCascades Whether the variant samples the cascaded shadow map.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	reducedSamplerCount (bool withCascades) noexcept
	{
		return (withCascades ? 4U : 3U) + FilmSamplerCount + SmokeSamplerCount;
	}

	/** @brief The samplers of the pass which finishes the reflections: the depth, the normals, the albedo, the light marched, the width of its cone. */
	constexpr uint32_t ReflectionFinishSamplerCount{5};

	/**
	 * @brief Returns the samplers of a variant of the reflected pass: the depth, the noise of the flames, the ramps, the normals, the
	 * traced rays, the cascaded shadow map if any, the films of the explosions, then the grids of the light of the smoke. Its uniform blocks
	 * come right after.
	 * @param withCascades Whether the variant samples the cascaded shadow map.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	reflectedSamplerCount (bool withCascades) noexcept
	{
		return (withCascades ? 6U : 5U) + FilmSamplerCount + SmokeSamplerCount;
	}

	/**
	 * @brief Returns the samplers of a variant's own set; its uniform blocks come right after.
	 * @param withCascades Whether the variant samples the cascaded shadow map.
	 * @param withCombustion Whether the variant draws what burns.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	samplerCount (bool withCascades, bool withCombustion) noexcept
	{
		return 3U + (withCascades ? 1U : 0U) + (withCombustion ? CombustionSamplerCount : 0U);
	}

	/**
	 * @brief Returns a preprocessor line naming a binding.
	 * @param name The name.
	 * @param binding The binding.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	defineBinding (std::string_view name, uint32_t binding) noexcept
	{
		std::string line{"#define "};
		line += name;
		line += ' ';
		line += std::to_string(binding);
		line += '\n';

		return line;
	}

	/**
	 * @brief Returns the binding of the lamps of the smoke: after the frame's block, and the cascades' if any.
	 * @param samplers How many samplers the set holds.
	 * @param withCascades Whether it holds the block of the cascades.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	smokeLampBinding (uint32_t samplers, bool withCascades) noexcept
	{
		return samplers + (withCascades ? 2U : 1U);
	}

	/**
	 * @brief Returns the preprocessor lines naming the bindings of the light of the smoke.
	 * @param samplers How many samplers the set holds: the grids are the last ones.
	 * @param withCascades Whether it holds the block of the cascades.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	smokeBindings (uint32_t samplers, bool withCascades) noexcept
	{
		return
			defineBinding("EMEN_SMOKE_LIGHT_BINDING", samplers - SmokeSamplerCount) +
			defineBinding("EMEN_SMOKE_OPENINGS_BINDING", samplers - SmokeSamplerCount + 1U) +
			defineBinding("EMEN_SMOKE_LAMPS_BINDING", smokeLampBinding(samplers, withCascades));
	}

	/**
	 * @brief Returns the first binding of the films of the explosions: before the grids of the light of the smoke.
	 * @param samplers How many samplers the set holds.
	 * @return uint32_t
	 */
	[[nodiscard]]
	constexpr
	uint32_t
	filmBinding (uint32_t samplers) noexcept
	{
		return samplers - SmokeSamplerCount - FilmSamplerCount;
	}

	/**
	 * @brief Returns the preprocessor lines naming the bindings of the films of the explosions.
	 * @param samplers How many samplers the set holds.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	filmBindings (uint32_t samplers) noexcept
	{
		return defineBinding("EMEN_FILM_LIGHT_BINDING", filmBinding(samplers)) + defineBinding("EMEN_FILM_ANSWER_BINDING", filmBinding(samplers) + 1U);
	}

	/**
	 * @brief Assembles what the shaders which film the explosions read of one (BlastFilms::create()).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	filmDeclarations () noexcept
	{
		using Graphics::Effects::Atmosphere::BlastFilms;

		std::string source{"#version 450\n#define EMEN_MEDIA_COMBUSTION 1\n"};

		source += defineBinding("EMEN_FLAME_NOISE_BINDING", BlastFilms::NoiseBinding);
		source += defineBinding("EMEN_FLAME_RAMP_BINDING", BlastFilms::RampBinding);
		source += MediaVolumesGLSL;
		source += CombustionTexelGLSL;
		source += CombustionGlowGLSL;

		return source;
	}

	/**
	 * @brief Assembles what the shaders of the light of the smoke read of the frame (SmokeLightGrid::create()).
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	smokeLightDeclarations () noexcept
	{
		using Graphics::Effects::Atmosphere::SmokeLightGrid;

		std::string source{"#version 450\n#extension GL_EXT_nonuniform_qualifier : require\n#define EMEN_MEDIA_COMBUSTION 1\n"};

		source += defineBinding("EMEN_FLAME_NOISE_BINDING", SmokeLightGrid::NoiseBinding);
		source += defineBinding("EMEN_FLAME_RAMP_BINDING", SmokeLightGrid::RampBinding);
		source += defineBinding("EMEN_CLOUDS_FRAME_BINDING", SmokeLightGrid::FrameBinding);
		source += MediaVolumesGLSL;
		source += MediaFrameBlockGLSL;
		source += CombustionTexelGLSL;
		source += CombustionGlowGLSL;
		source += SkyTableGLSL;
		source += LightAroundGLSL;

		return source;
	}

	/**
	 * @brief Assembles one variant of the fragment shader.
	 * @param withCascades Whether the variant samples the cascaded shadow map.
	 * @param withCombustion Whether the variant draws what burns.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	cloudsFragmentShader (bool withCascades, bool withCombustion) noexcept
	{
		std::string source{"#version 450\n#extension GL_EXT_nonuniform_qualifier : require\n"};

		if ( withCascades )
		{
			source += "#define EMEN_CLOUDS_CASCADES 1\n";
		}

		if ( withCombustion )
		{
			const auto first = samplerCount(withCascades, false);

			source += "#define EMEN_MEDIA_COMBUSTION 1\n";
			source += defineBinding("EMEN_FLAME_NOISE_BINDING", first);
			source += defineBinding("EMEN_FLAME_RAMP_BINDING", first + 1U);
			source += defineBinding("EMEN_REDUCED_LIGHT_BINDING", first + 2U);
			source += defineBinding("EMEN_REDUCED_RANGE_BINDING", first + 3U);
			source += smokeBindings(samplerCount(withCascades, true), withCascades);
		}

		source += defineBinding("EMEN_CLOUDS_FRAME_BINDING", samplerCount(withCascades, withCombustion));
		source += CloudsHeadGLSL;
		source += MediaVolumesGLSL;
		source += MediaFrameBlockGLSL;
		source += CloudsMarchGLSL;

		if ( withCombustion )
		{
			source += CombustionTexelGLSL;
			source += EMEN_LIGHT_FALLOFF_GLSL;
			source += Graphics::SmokeScatteringGLSL;
			source += Graphics::SmokeLampsGLSL;
			source += Graphics::SmokeLightGLSL;
			source += CombustionMarchGLSL;
			source += ReducedRangeGLSL;
			source += CombustionSheetGLSL;
		}

		source += CloudsMainGLSL;

		return source;
	}

	/* The cascaded shadow map of the passes which march what burns alone: the reduced one, then the reflected one.
	 * ⚠️ The bindings are literals of the macro: they follow the samplers of each pass. */
	constexpr auto CombustionCascadesGLSL = EMEN_CSM_SAMPLING_GLSL(3, 9);
	constexpr auto ReflectedCascadesGLSL = EMEN_CSM_SAMPLING_GLSL(5, 11);

	/**
	 * @brief Assembles one variant of the fragment shader of a pass which marches what burns alone: the reduced one, or the reflected one.
	 * @param withCascades Whether the variant samples the cascaded shadow map.
	 * @param reflected Whether it follows the reflected rays.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	combustionFragmentShader (bool withCascades, bool reflected) noexcept
	{
		std::string source{"#version 450\n#extension GL_EXT_nonuniform_qualifier : require\n#define EMEN_MEDIA_COMBUSTION 1\n"};

		const auto samplers = reflected ? reflectedSamplerCount(withCascades) : reducedSamplerCount(withCascades);

		source += defineBinding("EMEN_FLAME_NOISE_BINDING", 1);
		source += defineBinding("EMEN_FLAME_RAMP_BINDING", 2);
		source += defineBinding("EMEN_CLOUDS_FRAME_BINDING", samplers);
		source += smokeBindings(samplers, withCascades);
		source += filmBindings(samplers);

		if ( withCascades )
		{
			source += "#define EMEN_CLOUDS_CASCADES 1\n";
		}

		source += reflected ? ReflectedFragmentShaderHead : ReducedFragmentShaderHead;
		source += MediaVolumesGLSL;
		source += MediaFrameBlockGLSL;

		if ( reflected )
		{
			source += ReflectingSurfaceGLSL;
		}

		if ( withCascades )
		{
			/* cppcheck-suppress duplicateExpressionTernary ; the two texts differ by their bindings, which cppcheck does not read in a raw string. */
			source += reflected ? ReflectedCascadesGLSL : CombustionCascadesGLSL;
		}

		source += EMEN_MARCH_DITHER_GLSL;
		source += CombustionTexelGLSL;
		source += EMEN_LIGHT_FALLOFF_GLSL;
		source += Graphics::SmokeScatteringGLSL;
		source += Graphics::SmokeLampsGLSL;
		source += Graphics::SmokeLightGLSL;
		source += CombustionMarchGLSL;
		source += SkyTableGLSL;
		source += LightAroundGLSL;
		source += Graphics::SmokeSurfaceLightGLSL;
		source += Graphics::BlastDustGLSL;
		source += Graphics::BlastCardGLSL;

		if ( !reflected )
		{
			source += ReducedRangeGLSL;
		}

		source += reflected ? ReflectedFragmentShaderMain : ReducedFragmentShaderMain;

		return source;
	}

	/**
	 * @brief Assembles the fragment shader of the pass which blurs and weights what the reflected one marched.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	reflectionFinishFragmentShader () noexcept
	{
		std::string source{"#version 450\n"};

		source += defineBinding("EMEN_CLOUDS_FRAME_BINDING", ReflectionFinishSamplerCount);
		source += ReflectionFinishFragmentShaderHead;
		source += ReflectingSurfaceGLSL;
		source += EMEN_MARCH_DITHER_GLSL;
		source += EMEN_ENVIRONMENT_BRDF_GLSL;
		source += ReflectionFinishFragmentShaderMain;

		return source;
	}

	/* What draws the sparks, after the frame block: one instance each, a strip of four vertices around the streak it leaves on screen. */
	constexpr auto SparksVertexShaderMain = R"GLSL(
layout(location = 0) noperspective out vec2 vLocal;	/* Along the streak from its tail, and across it, in pixels. */
layout(location = 1) flat out vec2 vShape;	/* x = the length of the streak, y = its radius, in pixels. */
layout(location = 2) flat out vec4 vLight;	/* rgb = the light of the spark, exposed, a = the share of a pixel it covers. */

/* Where a profile which falls as a bell is still a line, a pixel wide or so. */
const float LeastRadius = 0.6;
/* The bell is over three radii away. */
const float Margin = 3.0;
/* The nearest spark drawn, in metres: nearer, the streak goes behind the eye. */
const float NearestSpark = 0.1;
/* How many times the smoke between the eye and a spark is read. */
const int OcclusionSteps = 24;
/* The brightest a spark shows, in the exposed unit of the scene colour. An exposure made for the night turns the light of a spark into
 * tens of thousands: its halo hides its streak, and hundreds of them were as many lanterns (2026-12-26). By day nothing is held back. */
const float MaxSparkLight = 1000.0;

vec4
emSparkGlow (float heat)
{
	return textureLod(emRampTex, vec2((mix(emSparks.glow.y, emSparks.glow.z, heat) * 255.0 + 0.5) / 256.0, (emSparks.glow.x + 0.5) / float(textureSize(emRampTex, 0).y)), 0.0);
}

/* What the smoke and the dust of the explosions let through up to a point, relative to the eye. The flames hide next to nothing. */
float
emSparkTransmittance (vec3 relative, float dither)
{
	float distanceToSpark = length(relative);
	vec3 direction = relative / distanceToSpark;
	vec3 eye = emFrame.cameraPosition.xyz;
	int count = min(int(emFrame.combustion.x), MaxVolumes - MaxClouds);
	float opticalDepth = 0.0;

	for ( int index = 0; index < count; ++index )
	{
		if ( emFrame.blasts[index].ball.x <= 0.0 )
		{
			continue;
		}

		EmCloud volume = emFrame.clouds[MaxClouds + index];
		EmBlast blast = emFrame.blasts[index];
		vec2 range = intersectBox(toBox(volume, eye), toBoxDirection(volume, direction));
		range = vec2(max(range.x, 0.0), min(range.y, distanceToSpark));

		if ( range.y <= range.x )
		{
			continue;
		}

		float stepLength = (range.y - range.x) / float(OcclusionSteps);

		for ( int iteration = 0; iteration < OcclusionSteps; ++iteration )
		{
			float empty;
			vec3 point = eye + direction * (range.x + (float(iteration) + dither) * stepLength);
			EmBlastSample soot = emBlastField(volume, blast, toBox(volume, point), stepLength, empty);

			opticalDepth += (soot.density * volume.centerAndExtinction.w + soot.dust * blast.ring.w) * stepLength;
		}
	}

	return exp(-opticalDepth);
}

void
main ()
{
	/* Out of the view, until the spark proves it shows. */
	gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
	vLocal = vec2(0.0);
	vShape = vec2(0.0, 1.0);
	vLight = vec4(0.0);

	uint rank = uint(gl_InstanceIndex);
	EmSpark spark = emSparkOf(rank);

	if ( spark.luminance <= 0.0 )
	{
		return;
	}

	vec3 head = emSparks.origin.xyz + spark.head * emSparks.origin.w;
	vec4 headClip = emFrame.relativeViewProjection * vec4(head, 1.0);
	vec4 tailClip = emFrame.relativeViewProjection * vec4(emSparks.origin.xyz + spark.tail * emSparks.origin.w, 1.0);

	if ( min(headClip.w, tailClip.w) < NearestSpark )
	{
		return;
	}

	vec2 headPoint = headClip.xy / headClip.w;
	vec2 tailPoint = tailClip.xy / tailClip.w;

	/* On one side of the image. */
	if ( any(greaterThan(min(headPoint, tailPoint), vec2(1.1))) || any(lessThan(max(headPoint, tailPoint), vec2(-1.1))) )
	{
		return;
	}

	vec2 halfImage = 0.5 / emFrame.view.yz;
	vec2 streak = (headPoint - tailPoint) * halfImage;
	float streakLength = length(streak);
	vec2 along = streakLength > 1.0e-3 ? streak / streakLength : vec2(1.0, 0.0);

	/* Never under a pixel: what it lacks in width, it lacks in light. */
	float trueRadius = spark.radius * emSparks.light.w / (length(head) * emFrame.view.x);
	float radius = max(trueRadius, LeastRadius);

	/* The body covers the pixels its streak goes through, each one for a share of the time the shutter is open. */
	float coverage = trueRadius / radius * 2.0 * radius / (2.0 * radius + streakLength);

	/* All held back alike: they still fade one after the other. */
	float fire = min(emSparks.light.x * exp2(emSparks.glow.w * emSparkGlow(1.0).a), MaxSparkLight / EmSparkBrightest);
	vec3 light = emSparkGlow(spark.heat).rgb * (spark.luminance * fire);

	vec2 corner = vec2(float(gl_VertexIndex & 1), float(gl_VertexIndex >> 1));

	vLocal = vec2(mix(-Margin * radius, streakLength + Margin * radius, corner.x), mix(-Margin * radius, Margin * radius, corner.y));
	vShape = vec2(streakLength, radius);
	vLight = vec4(light, coverage * emSparkTransmittance(head, emSparkRandom(rank, 3u).x));

	vec4 end = corner.x > 0.5 ? headClip : tailClip;

	gl_Position = vec4(tailPoint + (along * vLocal.x + vec2(-along.y, along.x) * vLocal.y) / halfImage, end.z / end.w, 1.0);
}
)GLSL";

	constexpr auto SparksFragmentShaderMain = R"GLSL(
layout(location = 0) noperspective in vec2 vLocal;
layout(location = 1) flat in vec2 vShape;
layout(location = 2) flat in vec4 vLight;

layout(location = 0) out vec4 outColor;
layout(location = 1) out vec4 outResponse;	/* G alone is written: what the temporal anti-aliasing must forget (flameResponse()). */

layout(set = 0, binding = 0) uniform sampler2D depthTex;

/* The light which asks for half of the answer, in the exposed unit of the scene colour: a dim spark leaves its pixel to the history. */
const float ResponseHalf = 0.5;

void
main ()
{
	if ( emIsNearer(texture(depthTex, gl_FragCoord.xy * emFrame.view.yz).r, gl_FragCoord.z) )
	{
		discard;
	}

	vec2 apart = vec2(vLocal.x - clamp(vLocal.x, 0.0, vShape.x), vLocal.y) / vShape.y;
	float coverage = vLight.a * exp(-0.5 * dot(apart, apart));
	float light = dot(vLight.rgb, vec3(0.2126, 0.7152, 0.0722)) * coverage;

	outColor = vec4(vLight.rgb * coverage, coverage);
	outResponse = vec4(0.0, light / (light + ResponseHalf), 0.0, 0.0);
}
)GLSL";

	/**
	 * @brief Assembles a shader of the sparks.
	 * @param main What follows the frame block.
	 * @param isVertex Whether it is the vertex shader, which computes the sparks.
	 * @return std::string
	 */
	[[nodiscard]]
	std::string
	sparksShader (std::string_view main, bool isVertex) noexcept
	{
		std::string source{"#version 450\n#define EMEN_MEDIA_COMBUSTION 1\n"};

		source += defineBinding("EMEN_FLAME_NOISE_BINDING", 1);
		source += defineBinding("EMEN_FLAME_RAMP_BINDING", 2);
		source += defineBinding("EMEN_CLOUDS_FRAME_BINDING", 3);
		source += MediaVolumesGLSL;
		source += MediaFrameBlockGLSL;

		if ( isVertex )
		{
			source += Graphics::SparkBlockGLSL;
			source += Graphics::SparkFieldGLSL;
		}

		source += main;

		return source;
	}

	/**
	 * @brief Returns whether a sphere touches the pyramid of a view: its four side planes only.
	 * @note The planes pass through the eye, so what is behind it is out. Neither the near plane (the march starts at the
	 * eye) nor the far one (a cloud past it is drawn over the sky) may exclude a cloud.
	 * @param frustum A reference to the frustum.
	 * @param center A reference to the centre of the sphere, in the space of the frustum.
	 * @param radius The radius of the sphere.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	isInsideViewPyramid (const Graphics::Frustum & frustum, const Base::Math::Vector< 3, float > & center, float radius) noexcept
	{
		return std::ranges::all_of(std::array{Graphics::Frustum::Right, Graphics::Frustum::Left, Graphics::Frustum::Bottom, Graphics::Frustum::Top}, [&] (auto side) {
			return frustum.plane(static_cast< size_t >(side)).getSignedDistanceTo(center) >= -radius;
		});
	}

	/**
	 * @brief Returns the half extents of a volume's box in the world, in metres.
	 * @param volume A reference to the volume.
	 * @param frame A reference to the frame of its entity.
	 * @return Base::Math::Vector< 3, float >
	 */
	[[nodiscard]]
	Base::Math::Vector< 3, float >
	worldHalfExtentsOf (const Scenes::Component::AbstractMediumVolume & volume, const Base::Math::CartesianFrame< float > & frame) noexcept
	{
		using namespace Base::Math;

		const auto & scale = frame.scalingFactor();
		const auto & halfExtents = volume.halfExtents();

		return {
			halfExtents[X] * std::abs(scale[X]),
			halfExtents[Y] * std::abs(scale[Y]),
			halfExtents[Z] * std::abs(scale[Z])
		};
	}

	/**
	 * @brief Returns whether a box is too thin to be crossed.
	 * @param worldHalfExtents A reference to its half extents, in metres.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	isDegenerate (const Base::Math::Vector< 3, float > & worldHalfExtents) noexcept
	{
		using namespace Base::Math;

		return worldHalfExtents[X] <= 1.0e-4F || worldHalfExtents[Y] <= 1.0e-4F || worldHalfExtents[Z] <= 1.0e-4F;
	}

	/**
	 * @brief Returns how far the box of a volume reaches from its centre along an axis of the world.
	 * @tparam axis_t The axis of the world, 0 to 2.
	 * @param block A reference to the block of the volume.
	 * @return float
	 */
	template< size_t axis_t >
	[[nodiscard]]
	float
	boxReach (const Graphics::MediumVolumeBlock & block) noexcept
	{
		return
			(std::abs(std::get< axis_t >(block.axisX)) * std::get< 3 >(block.axisX)) +
			(std::abs(std::get< axis_t >(block.axisY)) * std::get< 3 >(block.axisY)) +
			(std::abs(std::get< axis_t >(block.axisZ)) * std::get< 3 >(block.axisZ));
	}

	/**
	 * @brief Returns whether the boxes of two volumes meet along an axis of the world.
	 * @tparam axis_t The axis of the world, 0 to 2.
	 * @param first A reference to the block of a volume.
	 * @param second A reference to the block of another one.
	 * @return bool
	 */
	template< size_t axis_t >
	[[nodiscard]]
	bool
	boxesMeetAlong (const Graphics::MediumVolumeBlock & first, const Graphics::MediumVolumeBlock & second) noexcept
	{
		const auto apart = std::abs(std::get< axis_t >(first.centerAndExtinction) - std::get< axis_t >(second.centerAndExtinction));

		return apart <= boxReach< axis_t >(first) + boxReach< axis_t >(second);
	}

	/**
	 * @brief Returns whether the boxes of two volumes may overlap: whether the boxes around them along the axes of the world do.
	 * @param first A reference to the block of a volume.
	 * @param second A reference to the block of another one.
	 * @return bool
	 */
	[[nodiscard]]
	bool
	boxesMayOverlap (const Graphics::MediumVolumeBlock & first, const Graphics::MediumVolumeBlock & second) noexcept
	{
		return boxesMeetAlong< 0 >(first, second) && boxesMeetAlong< 1 >(first, second) && boxesMeetAlong< 2 >(first, second);
	}

	/**
	 * @brief Returns the radius of an explosion in the world, in metres.
	 * @param blast A reference to the explosion.
	 * @param frame A reference to the frame of its entity.
	 * @return float
	 */
	[[nodiscard]]
	float
	worldRadiusOf (const Scenes::Component::BlastVolume & blast, const Base::Math::CartesianFrame< float > & frame) noexcept
	{
		using namespace Base::Math;

		const auto & scale = frame.scalingFactor();

		return blast.radius() * (std::abs(scale[X]) + std::abs(scale[Y]) + std::abs(scale[Z])) / 3.0F;
	}

	/**
	 * @brief Returns the age of an explosion on a frame, in natural times.
	 * @param state A reference to its published state.
	 * @param time The animation time of the frame.
	 * @param radius Its radius in the world, in metres. @pre Above 0.
	 * @return float
	 */
	[[nodiscard]]
	float
	naturalAgeOf (const Scenes::Component::BlastVolume::RenderState & state, std::chrono::nanoseconds time, float radius) noexcept
	{
		return std::chrono::duration< float >(state.heldAge.value_or(std::max(time - state.start, std::chrono::nanoseconds{0}))).count() / Graphics::BlastField::naturalTime(radius);
	}

	/** @brief The box of an explosion at a moment, along the axes of the world. Lengths in radii, from the point of the surface it bursts
	 * against. */
	struct BlastBox
	{
		Base::Math::Vector< 3, float > halfExtents;
		Base::Math::Vector< 3, float > middle;
	};

	/**
	 * @brief Returns the smallest box the ball of an explosion, its jets and its dust fit in at a moment.
	 * @param shape A reference to the shape of the explosion: it shows nothing far behind its surface.
	 * @param moment A reference to its state at that moment.
	 * @return BlastBox
	 */
	[[nodiscard]]
	BlastBox
	blastBoxOf (const Graphics::BlastField::Shape & shape, const Graphics::BlastField::Moment & moment) noexcept
	{
		using namespace Base::Math;

		const auto reach = Graphics::BlastField::reachOf(moment);
		const auto dustReach = Graphics::BlastField::dustReachOf(moment);
		/* ⚠️ What the ring reaches over its surface: emBlastDust(). */
		const auto dustHeight = dustReach > 0.0F ? 2.53F * moment.ringWidth : 0.0F;

		/* The ball and its jets, then the disc of the dust. */
		const auto extentAlong = [&] (float centre, float normal) {
			const auto dust = (dustReach * std::sqrt(std::max(1.0F - (normal * normal), 0.0F))) + (dustHeight * std::abs(normal));

			return Vector< 2, float >{std::min(centre - reach, -dust), std::max(centre + reach, dust)};
		};

		auto alongX = extentAlong(moment.centre[X], shape.normal[X]);
		auto alongY = extentAlong(moment.centre[Y], shape.normal[Y]);
		auto alongZ = extentAlong(moment.centre[Z], shape.normal[Z]);

		/* Cut by the surface: along an axis, a point in front of it lies no lower than where the two others help the most. */
		const auto depth = Graphics::BlastField::depthOf(shape);
		const auto helpX = std::max(shape.normal[X] * alongX[X], shape.normal[X] * alongX[Y]);
		const auto helpY = std::max(shape.normal[Y] * alongY[X], shape.normal[Y] * alongY[Y]);
		const auto helpZ = std::max(shape.normal[Z] * alongZ[X], shape.normal[Z] * alongZ[Y]);

		const auto cut = [depth] (Vector< 2, float > & extent, float normal, float help) {
			/* Nearly along the surface: it cuts nothing. */
			constexpr auto LeastNormal{0.05F};

			if ( normal > LeastNormal )
			{
				extent[X] = std::clamp((-depth - help) / normal, extent[X], extent[Y]);
			}
			else if ( normal < -LeastNormal )
			{
				extent[Y] = std::clamp((-depth - help) / normal, extent[X], extent[Y]);
			}
		};

		cut(alongX, shape.normal[X], helpY + helpZ);
		cut(alongY, shape.normal[Y], helpX + helpZ);
		cut(alongZ, shape.normal[Z], helpX + helpY);

		return {
			.halfExtents = Vector< 3, float >{alongX[Y] - alongX[X], alongY[Y] - alongY[X], alongZ[Y] - alongZ[X]} * 0.5F,
			.middle = Vector< 3, float >{alongX[Y] + alongX[X], alongY[Y] + alongY[X], alongZ[Y] + alongZ[X]} * 0.5F
		};
	}

	/** @brief The smoke and the dust of an explosion on a frame, in view or not: all but their colours and their light. */
	struct BlastBody
	{
		Graphics::MediumVolumeBlock volume{};
		Graphics::BlastBlock blast{};
		Graphics::BlastField::Moment moment{};
		Base::Math::Vector< 3, float > centre;
		Base::Math::Vector< 3, float > halfExtents;
		/** @brief Its radius, in metres, and its age, in natural times. */
		float radius{0.0F};
		float age{0.0F};
	};

	/**
	 * @brief Returns the smoke and the dust of an explosion on a frame, or nothing: before its first tick, or once they are over.
	 * @param blast A reference to the explosion.
	 * @param state A reference to its published state.
	 * @param frame A reference to the published frame of its entity.
	 * @param time The animation time of the frame.
	 * @return std::optional< BlastBody >
	 */
	[[nodiscard]]
	std::optional< BlastBody >
	bodyOf (const Scenes::Component::BlastVolume & blast, const Scenes::Component::BlastVolume::RenderState & state, const Base::Math::CartesianFrame< float > & frame, std::chrono::nanoseconds time) noexcept
	{
		using namespace Base::Math;

		const auto radius = worldRadiusOf(blast, frame);

		/* Its first tick, or an entity scaled down to nothing. */
		if ( state.lightCurve == nullptr || radius <= 1.0e-4F )
		{
			return std::nullopt;
		}

		const auto age = naturalAgeOf(state, time, radius);
		const auto moment = Graphics::BlastField::momentAt(state.shape, age);

		/* Its smoke is over: its embers may still fly (gatherSparks()). */
		if ( moment.radius <= 0.0F )
		{
			return std::nullopt;
		}

		const auto & shape = state.shape;
		const auto box = blastBoxOf(shape, moment);

		BlastBody body;
		body.moment = moment;
		body.halfExtents = box.halfExtents * radius;
		body.radius = radius;
		body.age = age;
		/* The entity stands off the surface: the ball is there once it has burst. */
		body.centre = frame.position() + ((box.middle - (shape.normal * Graphics::BlastField::CentreHeight)) * radius);

		body.volume.centerAndExtinction = {body.centre[X], body.centre[Y], body.centre[Z], moment.opticalThickness / radius};
		body.volume.axisX = {1.0F, 0.0F, 0.0F, body.halfExtents[X]};
		body.volume.axisY = {0.0F, 1.0F, 0.0F, body.halfExtents[Y]};
		body.volume.axisZ = {0.0F, 0.0F, 1.0F, body.halfExtents[Z]};

		body.blast.ball = {moment.radius, shape.groundContact, radius, Graphics::BlastField::depthOf(shape)};
		body.blast.centre = {moment.centre[X], moment.centre[Y], moment.centre[Z], shape.seed};
		body.blast.middle = {box.middle[X], box.middle[Y], box.middle[Z], 0.0F};
		body.blast.normal = {shape.normal[X], shape.normal[Y], shape.normal[Z], 0.0F};
		body.blast.motion = {moment.roll, moment.stem, moment.drift, moment.erosion};
		body.blast.fire = {moment.heat, moment.jets, shape.jetCount, moment.streaks};
		body.blast.ring = {moment.ringRadius, moment.ringWidth, moment.dust, Graphics::BlastDustOpticalThickness / radius};

		return body;
	}

	/**
	 * @brief Returns the look the film of an explosion is taken of.
	 * @param state A reference to its published state.
	 * @return BlastFilms::Look
	 */
	[[nodiscard]]
	Graphics::Effects::Atmosphere::BlastFilms::Look
	filmLookOf (const Scenes::Component::BlastVolume::RenderState & state) noexcept
	{
		return Graphics::Effects::Atmosphere::BlastFilms::lookOf(
			state.shape,
			{.contrast = state.contrast, .coldest = state.heat.coldest, .hottest = state.heat.hottest},
			state.ramp,
			{state.smokeColor.red(), state.smokeColor.green(), state.smokeColor.blue()}
		);
	}

	/**
	 * @brief Gives an explosion to its film, wholly or partly: its card, and what the march leaves to it.
	 * @param volume A reference to its box, written as if it was marched.
	 * @param block A reference to its state, written the same way.
	 * @param body A reference to its smoke and its dust.
	 * @param look A reference to the look of the film.
	 * @param choice A reference to the film and to its share.
	 */
	void
	writeFilm (Graphics::MediumVolumeBlock & volume, Graphics::BlastBlock & block, const BlastBody & body, const Graphics::Effects::Atmosphere::BlastFilms::Look & look, const Graphics::Effects::Atmosphere::BlastLevels::Choice & choice) noexcept
	{
		using namespace Base::Math;
		using Graphics::Effects::Atmosphere::BlastFilms;

		const auto card = BlastFilms::cardAt(look, body.age);
		const auto radius = body.radius;
		/* The point of the surface under it, or the centre of its ball in the air. */
		const Vector< 3, float > middle{block.middle[X], block.middle[Y], block.middle[Z]};
		const auto surfacePoint = body.centre - (middle * radius);
		const auto pivot = BlastFilms::isOnGround(look.shape) ? surfacePoint : surfacePoint + (body.moment.centre * radius);
		/* Half of them are turned round: two of the same age side by side are not the same picture. */
		const auto isTurned = std::fmod(std::abs(block.centre[W]) * 0.5F, 1.0F) >= 0.5F;

		block.film = {BlastFilms::sliceOf(choice.film, card.image), choice.share, volume.shape[W] * radius, card.halfHeight * radius};
		block.card = {pivot[X], pivot[Y], pivot[Z], card.halfWidth * radius * (isTurned ? -1.0F : 1.0F)};
		block.normal[W] = card.lift * radius;
		block.dustColor[W] = choice.share;

		/* What the march leaves to it; a film alone is not marched, and its volume stays whole for what still reads it: the sparks. */
		if ( choice.share < 1.0F )
		{
			const auto left = 1.0F - choice.share;

			volume.centerAndExtinction[W] *= left;
			volume.shape[W] *= left;
			block.ring[W] *= left;
		}
	}

	/**
	 * @brief Returns how far from the centre of the box of an explosion its film and its dust reach: the reduced pass meets them within it.
	 * @param volume A reference to the block of its box.
	 * @param blast A reference to its own block, with its film.
	 * @return float In metres.
	 */
	[[nodiscard]]
	float
	filmReachOf (const Graphics::MediumVolumeBlock & volume, const Graphics::BlastBlock & blast) noexcept
	{
		using namespace Base::Math;

		const Vector< 3, float > centre{volume.centerAndExtinction[X], volume.centerAndExtinction[Y], volume.centerAndExtinction[Z]};
		const Vector< 3, float > pivot{blast.card[X], blast.card[Y], blast.card[Z]};
		/* Its box holds the ball and the ring; its card turns and leans around the pivot. */
		const auto box = Vector< 3, float >{volume.axisX[W], volume.axisY[W], volume.axisZ[W]}.length();
		const auto card = std::abs(blast.normal[W]) + std::hypot(blast.card[W], blast.film[W]);

		return std::max(box, (pivot - centre).length() + card);
	}

	/**
	 * @brief Writes what every volume has in common: its box, and its extinction.
	 * @param block A reference to the block.
	 * @param frame A reference to the frame of the entity.
	 * @param worldHalfExtents A reference to the half extents of the box, in metres.
	 * @param extinction The extinction at full density, in 1/m.
	 */
	void
	writeBox (Graphics::MediumVolumeBlock & block, const Base::Math::CartesianFrame< float > & frame, const Base::Math::Vector< 3, float > & worldHalfExtents, float extinction) noexcept
	{
		using namespace Base::Math;

		const auto & position = frame.position();
		const auto & axisX = frame.rightVector();
		const auto & axisY = frame.localYAxis();
		const auto & axisZ = frame.backwardVector();

		block.centerAndExtinction = {position[X], position[Y], position[Z], extinction};
		block.axisX = {axisX[X], axisX[Y], axisX[Z], worldHalfExtents[X]};
		block.axisY = {axisY[X], axisY[Y], axisY[Z], worldHalfExtents[Y]};
		block.axisZ = {axisZ[X], axisZ[Y], axisZ[Z], worldHalfExtents[Z]};
	}

	/**
	 * @brief The volumes of one family a frame keeps: those in view and, past the quota, the nearest ones.
	 * @tparam quota The most volumes kept.
	 */
	template< uint32_t quota >
	class NearestVolumes final
	{
		public:

			/**
			 * @brief Offers a volume.
			 * @param relativePosition A reference to its centre, relative to the eye.
			 * @param worldHalfExtents A reference to the half extents of its box, in metres.
			 * @param relativeFrustum The frustum of the view, relative to the eye, or nullptr to keep what is out of view too.
			 * @return std::optional< uint32_t > The slot it takes, the farthest one's past the quota; nothing when it is not kept.
			 */
			[[nodiscard]]
			std::optional< uint32_t >
			take (const Base::Math::Vector< 3, float > & relativePosition, const Base::Math::Vector< 3, float > & worldHalfExtents, const Graphics::Frustum * relativeFrustum) noexcept
			{
				/* The sphere around the oriented box: never smaller than what a ray can hit. */
				const auto radius = worldHalfExtents.length();

				if ( relativeFrustum != nullptr && !isInsideViewPyramid(*relativeFrustum, relativePosition, radius) )
				{
					return std::nullopt;
				}

				const auto distance = std::max(relativePosition.length() - radius, 0.0F);
				auto slot = static_cast< std::ptrdiff_t >(m_count);

				if ( m_count < quota )
				{
					++m_count;
				}
				else
				{
					slot = std::distance(m_distances.begin(), std::ranges::max_element(m_distances));

					const auto farthest = *std::next(m_distances.begin(), slot);

					m_nearestLeftOut = std::min(m_hasOverflowed ? m_nearestLeftOut : farthest, std::max(distance, farthest));
					m_hasOverflowed = true;

					if ( distance >= farthest )
					{
						return std::nullopt;
					}
				}

				*std::next(m_distances.begin(), slot) = distance;

				return static_cast< uint32_t >(slot);
			}

			/** @brief Returns how many volumes are kept. */
			[[nodiscard]]
			uint32_t
			count () const noexcept
			{
				return m_count;
			}

			/** @brief Returns whether more volumes were in view than the quota holds. */
			[[nodiscard]]
			bool
			hasOverflowed () const noexcept
			{
				return m_hasOverflowed;
			}

			/**
			 * @brief Returns how much of a kept volume is to be seen: 0 where the nearest one left out stands, 1 from 6 % nearer.
			 * @note Two volumes which change places at the edge of the quota are then both at 0: neither one appears nor vanishes at once.
			 * @param slot The slot of the volume.
			 * @return float
			 */
			[[nodiscard]]
			float
			presence (uint32_t slot) const noexcept
			{
				if ( !m_hasOverflowed || m_nearestLeftOut <= 0.0F )
				{
					return 1.0F;
				}

				return std::clamp((m_nearestLeftOut - *std::next(m_distances.begin(), static_cast< std::ptrdiff_t >(slot))) / (0.06F * m_nearestLeftOut), 0.0F, 1.0F);
			}

		private:

			/** @brief How far each kept volume is, to replace the farthest one past the quota. */
			std::array< float, quota > m_distances{};
			/** @brief How far the nearest volume left out is, once there is one. */
			float m_nearestLeftOut{0.0F};
			uint32_t m_count{0};
			bool m_hasOverflowed{false};
	};
}

namespace EmEn::Graphics::Effects::Atmosphere
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Vulkan;

	/* ---- Lifecycle ---- */

	bool
	VolumetricMedia::create (uint32_t width, uint32_t height) noexcept
	{
		if ( this->createResources(width, height) )
		{
			return true;
		}

		/* What was built so far goes, and the jobs started with it. */
		this->destroy();

		return false;
	}

	bool
	VolumetricMedia::createResources (uint32_t width, uint32_t height) noexcept
	{
		if ( this->renderer().bindlessTextureManager().descriptorSetLayout() == nullptr )
		{
			TraceError{TracerTag} << "The bindless texture table is not available: the cloud shapes cannot be read !";

			return false;
		}

		if ( !this->createTargets(width, height) )
		{
			return false;
		}

		/* REPEAT: the noises tile, and are sampled far outside [0, 1]. */
		m_noiseSampler = this->renderer().getSampler("CloudDetailNoise", [] (Settings & /*settings*/, VkSamplerCreateInfo & createInfo) {
			createInfo.magFilter = VK_FILTER_LINEAR;
			createInfo.minFilter = VK_FILTER_LINEAR;
			createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
			createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
			createInfo.mipLodBias = 0.0F;
			createInfo.anisotropyEnable = VK_FALSE;
			createInfo.maxAnisotropy = 1.0F;
			createInfo.compareEnable = VK_FALSE;
			createInfo.minLod = 0.0F;
			createInfo.maxLod = VK_LOD_CLAMP_NONE;
		});

		m_frameUBOs = this->createPerFrameUniformBuffers(sizeof(FrameBlock), ClassId, "VC_Frame_UBO");
		m_cascadeUBOs = this->createPerFrameUniformBuffers(sizeof(CSMCascadeBlock), ClassId, "VC_Cascade_UBO");

		if ( m_noiseSampler == nullptr || m_frameUBOs.empty() || m_cascadeUBOs.empty() )
		{
			return false;
		}

		if ( m_parameters.drawCombustion && !this->createRamps() )
		{
			return false;
		}

		/* ---- From here on, the thread pool: a shader takes up to 0.3 s to compile, and this is the middle of a frame. ---- */
		m_preparedSince = std::chrono::steady_clock::now();

		this->runInBackground(m_detailNoise.job, [this] (const std::stop_token & /*stopToken*/) {
			this->buildDetailNoise();
		});

		if ( !this->prepareVariant(m_withCascades, March::Clouds, true) || !this->prepareVariant(m_withoutCascades, March::Clouds, false) )
		{
			return false;
		}

		if ( !m_parameters.drawCombustion )
		{
			return true;
		}

		if ( !m_smokeLight.create(smokeLightDeclarations()) )
		{
			return false;
		}

		/* Without it the explosions are drawn all the same, and shade nothing: it said why. */
		if ( m_parameters.castSmokeShadows && !m_smokeShadow.create() )
		{
			m_smokeShadow.destroy();
		}

		/* Without it every explosion is a volume: it said why. */
		if ( m_parameters.combustionVolumeCount < MaxCombustions && !m_blastFilms.create(filmDeclarations()) )
		{
			m_blastFilms.destroy();
		}

		this->runInBackground(m_flameNoise.job, [this] (const std::stop_token & /*stopToken*/) {
			this->buildFlameNoise();
		});

		/* Not one of the parts what burns waits for: until it is there, the reflections go without. */
		if ( m_parameters.drawInReflections && (!this->prepareVariant(m_reflectedWithCascades, March::Reflected, true) || !this->prepareVariant(m_reflectedWithoutCascades, March::Reflected, false) || !this->prepareReflectionFinish()) )
		{
			return false;
		}

		return
			this->prepareVariant(m_reducedWithCascades, March::Reduced, true) && this->prepareVariant(m_reducedWithoutCascades, March::Reduced, false) &&
			this->prepareVariant(m_combustionWithCascades, March::Media, true) && this->prepareVariant(m_combustionWithoutCascades, March::Media, false) &&
			this->prepareSparks();
	}

	bool
	VolumetricMedia::resize (uint32_t width, uint32_t height) noexcept
	{
		/* A job still running holds the render pass it builds for, and the new one is compatible with it: the same formats. */
		this->destroyTargets();

		if ( this->createTargets(width, height) )
		{
			return true;
		}

		this->destroy();

		return false;
	}

	bool
	VolumetricMedia::createTargets (uint32_t width, uint32_t height) noexcept
	{
		if ( !m_outputTarget.create(this->renderer(), width, height, VK_FORMAT_R16G16B16A16_SFLOAT, "VC_Output") )
		{
			TraceError{TracerTag} << "Failed to create output target !";

			return false;
		}

		if ( !m_transmittanceTarget.create(this->renderer(), width, height, VK_FORMAT_R16G16_SFLOAT, "VC_Transmittance") )
		{
			TraceError{TracerTag} << "Failed to create the transmittance target !";

			return false;
		}

		if ( !this->createPairPass(m_outputTarget, m_transmittanceTarget, "VC_Targets", m_targetsRenderPass, m_framebuffer) )
		{
			return false;
		}

		if ( !m_parameters.drawCombustion )
		{
			return true;
		}

		/* The reduced pass, sized for the least reduction; a stronger one fills a corner of it. */
		const auto reducedWidth = std::max((width + 1U) / 2U, 1U);
		const auto reducedHeight = std::max((height + 1U) / 2U, 1U);

		if ( !m_reducedLightTarget.create(this->renderer(), reducedWidth, reducedHeight, VK_FORMAT_R16G16B16A16_SFLOAT, "VC_ReducedLight") || !m_reducedRangeTarget.create(this->renderer(), reducedWidth, reducedHeight, VK_FORMAT_R16G16_SFLOAT, "VC_ReducedRange") )
		{
			TraceError{TracerTag} << "Failed to create the targets of the reduced pass !";

			return false;
		}

		m_isReducedWritten = false;

		if ( !this->createPairPass(m_reducedLightTarget, m_reducedRangeTarget, "VC_Reduced", m_reducedRenderPass, m_reducedFramebuffer) )
		{
			return false;
		}

		if ( !m_parameters.drawInReflections )
		{
			return true;
		}

		/* One ray out of two, both ways. */
		const auto reflectedWidth = traceSize(width, true);
		const auto reflectedHeight = traceSize(height, true);

		if ( !m_reflectedLightTarget.create(this->renderer(), reflectedWidth, reflectedHeight, VK_FORMAT_R16G16B16A16_SFLOAT, "VC_ReflectedLight") || !m_reflectedConeTarget.create(this->renderer(), reflectedWidth, reflectedHeight, VK_FORMAT_R16_SFLOAT, "VC_ReflectedCone") || !m_reflectionTarget.create(this->renderer(), reflectedWidth, reflectedHeight, VK_FORMAT_R16G16B16A16_SFLOAT, "VC_Reflection") )
		{
			TraceError{TracerTag} << "Failed to create the targets of the reflected pass !";

			return false;
		}

		return this->createPairPass(m_reflectedLightTarget, m_reflectedConeTarget, "VC_Reflected", m_reflectedRenderPass, m_reflectedFramebuffer);
	}

	void
	VolumetricMedia::runInBackground (TaskHandle & job, std::function< void (const std::stop_token &) > work) const noexcept
	{
		if ( const auto threadPool = this->renderer().primaryServices().threadPool(); threadPool != nullptr )
		{
			job = threadPool->submit(std::move(work));
		}
		else
		{
			work(std::stop_token{});
		}
	}

	bool
	VolumetricMedia::prepareVariant (Variant & variant, March march, bool withCascades) noexcept
	{
		const auto isReduced = march == March::Reduced;
		const auto isReflected = march == March::Reflected;
		const auto withCombustion = march == March::Media;

		/* Samplers first, then the uniform buffers: the frame's, the cascades', and the lamps' of the smoke. */
		auto samplers = samplerCount(withCascades, withCombustion);

		if ( isReduced )
		{
			samplers = reducedSamplerCount(withCascades);
		}
		else if ( isReflected )
		{
			samplers = reflectedSamplerCount(withCascades);
		}

		const auto uniformBlocks = (withCascades ? 2U : 1U) + (march == March::Clouds ? 0U : 1U);
		const auto inputLayout = this->getInputLayout(samplers, uniformBlocks);

		if ( inputLayout == nullptr )
		{
			return false;
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(inputLayout);
		/* Set 1 = the bindless table, where recordFullscreenPass() binds it. */
		sets.emplace_back(this->renderer().bindlessTextureManager().descriptorSetLayout());

		StaticVector< VkPushConstantRange, 4 > ranges;

		if ( isReflected )
		{
			ranges.emplace_back(VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = sizeof(ReflectedRaysBlock)});
		}

		variant.layout = this->renderer().layoutManager().getPipelineLayout(sets, ranges);

		if ( variant.layout == nullptr )
		{
			return false;
		}

		std::string name{"VC_Clouds"};

		if ( isReduced )
		{
			name = "VC_Reduced";
		}
		else if ( isReflected )
		{
			name = "VC_Reflected";
		}
		else if ( withCombustion )
		{
			name = "VC_Media";
		}

		if ( withCascades )
		{
			name += "_CSM";
		}

		variant.perFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, name + "_DescSet");

		if ( variant.perFrame.empty() )
		{
			return false;
		}

		const auto * target = &m_outputTarget;
		auto renderPass = m_targetsRenderPass;

		if ( isReduced )
		{
			target = &m_reducedLightTarget;
			renderPass = m_reducedRenderPass;
		}
		else if ( isReflected )
		{
			target = &m_reflectedLightTarget;
			renderPass = m_reflectedRenderPass;
		}

		/* NOTE: `this` and the variant outlive the job: its handle, in the variant, stops and waits for it. What a resize replaces is held. */
		this->runInBackground(variant.job, [this, &variant, march, withCascades, movedName = std::move(name), layout = variant.layout, movedPass = std::move(renderPass), width = target->width(), height = target->height()] (const std::stop_token & stopToken) {
			const auto alone = march == March::Reduced || march == March::Reflected;
			const auto vertexModule = this->getFullscreenVertexShader();
			const auto fragmentModule = this->renderer().shaderManager().getShaderModuleFromSourceCode(
				this->renderer().device(),
				movedName + "_FS",
				Saphir::ShaderType::FragmentShader,
				alone ? combustionFragmentShader(withCascades, march == March::Reflected) : cloudsFragmentShader(withCascades, march == March::Media)
			);

			if ( vertexModule == nullptr || fragmentModule == nullptr )
			{
				TraceError{TracerTag} << "Failed to compile the shaders of '" << movedName << "' !";

				return;
			}

			/* The driver's compilation is the longest part. */
			if ( stopToken.stop_requested() )
			{
				return;
			}

			/* Two attachments: the light and the transmittance, or what the reduced pass gives. */
			variant.pipeline = this->createFullscreenPipeline(ClassId, movedName, vertexModule, fragmentModule, layout, movedPass, width, height, 2);
		});

		return true;
	}

	bool
	VolumetricMedia::prepareReflectionFinish () noexcept
	{
		const auto inputLayout = this->getInputLayout(ReflectionFinishSamplerCount, 1);

		if ( inputLayout == nullptr )
		{
			return false;
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(inputLayout);

		m_reflectionFinish.layout = this->renderer().layoutManager().getPipelineLayout(sets, {VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = sizeof(ReflectedRaysBlock)}});
		m_reflectionFinish.perFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, "VC_ReflectionFinish_DescSet");

		m_reflectionLastSets = this->createPerFrameDescriptorSets(inputLayout, ClassId, "VC_ReflectionLast_DescSet");

		if ( m_reflectionFinish.layout == nullptr || m_reflectionFinish.perFrame.empty() || m_reflectionLastSets.empty() )
		{
			return false;
		}

		/* NOTE: As the variants: the handle of the job stops and waits for it. The render pass is the target's. */
		this->runInBackground(m_reflectionFinish.job, [this, layout = m_reflectionFinish.layout, renderPass = m_reflectionTarget.sharedRenderPass(), width = m_reflectionTarget.width(), height = m_reflectionTarget.height()] (const std::stop_token & stopToken) {
			const auto vertexModule = this->getFullscreenVertexShader();
			const auto fragmentModule = this->renderer().shaderManager().getShaderModuleFromSourceCode(this->renderer().device(), "VC_ReflectionFinish_FS", Saphir::ShaderType::FragmentShader, reflectionFinishFragmentShader());

			if ( vertexModule == nullptr || fragmentModule == nullptr )
			{
				TraceError{TracerTag} << "Failed to compile the shaders which finish the reflected flames and explosions !";

				return;
			}

			if ( stopToken.stop_requested() )
			{
				return;
			}

			m_reflectionFinish.pipeline = this->createFullscreenPipeline(ClassId, "VC_ReflectionFinish", vertexModule, fragmentModule, layout, renderPass, width, height, 1);
		});

		return true;
	}

	bool
	VolumetricMedia::prepareSparks () noexcept
	{
		/* The vertex shader computes a spark, and reads the smoke in front of it. */
		constexpr auto LayoutId{"VC_Sparks"};
		auto & layoutManager = this->renderer().layoutManager();
		auto inputLayout = layoutManager.getDescriptorSetLayout(LayoutId);

		if ( inputLayout == nullptr )
		{
			inputLayout = layoutManager.prepareNewDescriptorSetLayout(LayoutId);
			inputLayout->setIdentifier(ClassId, LayoutId, "DescriptorSetLayout");
			inputLayout->declareCombinedImageSampler(0, VK_SHADER_STAGE_FRAGMENT_BIT);
			inputLayout->declareCombinedImageSampler(1, VK_SHADER_STAGE_VERTEX_BIT);
			inputLayout->declareCombinedImageSampler(2, VK_SHADER_STAGE_VERTEX_BIT);
			inputLayout->declareUniformBuffer(3, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT);

			if ( !layoutManager.createDescriptorSetLayout(inputLayout) )
			{
				return false;
			}
		}

		StaticVector< std::shared_ptr< DescriptorSetLayout >, 6 > sets;
		sets.emplace_back(inputLayout);

		m_sparks.layout = layoutManager.getPipelineLayout(sets, {VkPushConstantRange{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT, .offset = 0, .size = sizeof(SparkBlock)}});
		m_sparks.perFrame = this->createPerFrameDescriptorSets(inputLayout, ClassId, "VC_Sparks_DescSet");

		if ( m_sparks.layout == nullptr || m_sparks.perFrame.empty() )
		{
			return false;
		}

		/* NOTE: As the variants: the handle of the job stops and waits for it. */
		this->runInBackground(m_sparks.job, [this, layout = m_sparks.layout, renderPass = m_targetsRenderPass, width = m_outputTarget.width(), height = m_outputTarget.height()] (const std::stop_token & stopToken) {
			auto & shaderManager = this->renderer().shaderManager();
			const auto & device = this->renderer().device();
			const auto vertexModule = shaderManager.getShaderModuleFromSourceCode(device, "VC_Sparks_VS", Saphir::ShaderType::VertexShader, sparksShader(SparksVertexShaderMain, true));
			const auto fragmentModule = shaderManager.getShaderModuleFromSourceCode(device, "VC_Sparks_FS", Saphir::ShaderType::FragmentShader, sparksShader(SparksFragmentShaderMain, false));

			if ( vertexModule == nullptr || fragmentModule == nullptr )
			{
				TraceError{TracerTag} << "Failed to compile the shaders of the sparks !";

				return;
			}

			if ( stopToken.stop_requested() )
			{
				return;
			}

			DrawState drawState{.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, .attachments = {}};
			/* A spark is an opaque body: laid over its share of the pixel, never added. However many overlap, nothing goes past what the
			 * brightest of them holds, nor past what a 16-bit float does. */
			drawState.attachments.emplace_back(VkPipelineColorBlendAttachmentState{
				.blendEnable = VK_TRUE,
				.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
				.colorBlendOp = VK_BLEND_OP_ADD,
				.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstAlphaBlendFactor = VK_BLEND_FACTOR_ZERO,
				.alphaBlendOp = VK_BLEND_OP_ADD,
				.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT
			});
			/* The transmittance stays; what the temporal anti-aliasing must forget is the most any of them asks. */
			drawState.attachments.emplace_back(VkPipelineColorBlendAttachmentState{
				.blendEnable = VK_TRUE,
				.srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstColorBlendFactor = VK_BLEND_FACTOR_ONE,
				.colorBlendOp = VK_BLEND_OP_MAX,
				.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
				.alphaBlendOp = VK_BLEND_OP_MAX,
				.colorWriteMask = VK_COLOR_COMPONENT_G_BIT
			});

			m_sparks.pipeline = this->createPassPipeline(ClassId, "VC_Sparks", vertexModule, fragmentModule, layout, renderPass, width, height, drawState);
		});

		return true;
	}

	IndirectPostProcessEffect::Readiness
	VolumetricMedia::Variant::readiness () const noexcept
	{
		/* NOTE: The job first: until it is over, the pipeline is its own. */
		if ( !job.finished() )
		{
			return Readiness::Preparing;
		}

		return pipeline != nullptr ? Readiness::Ready : Readiness::Failed;
	}

	IndirectPostProcessEffect::Readiness
	VolumetricMedia::NoiseTexture::readiness () const noexcept
	{
		if ( !job.finished() )
		{
			return Readiness::Preparing;
		}

		return view != nullptr ? Readiness::Ready : Readiness::Failed;
	}

	void
	VolumetricMedia::NoiseTexture::destroy () noexcept
	{
		job.reset();

		if ( view != nullptr )
		{
			view->destroyFromHardware();
			view.reset();
		}

		if ( image != nullptr )
		{
			image->destroyFromHardware();
			image.reset();
		}
	}

	IndirectPostProcessEffect::Readiness
	VolumetricMedia::updateReadiness () noexcept
	{
		if ( m_cloudsReadiness == Readiness::Preparing )
		{
			m_cloudsReadiness = together({m_detailNoise.readiness(), m_withCascades.readiness(), m_withoutCascades.readiness()});
		}

		if ( m_parameters.drawCombustion && m_combustionReadiness == Readiness::Preparing )
		{
			m_combustionReadiness = together({
				m_flameNoise.readiness(),
				m_reducedWithCascades.readiness(),
				m_reducedWithoutCascades.readiness(),
				m_combustionWithCascades.readiness(),
				m_combustionWithoutCascades.readiness(),
				m_sparks.readiness(),
				m_smokeLight.readiness()
			});

			if ( m_combustionReadiness == Readiness::Ready )
			{
				const auto elapsed = std::chrono::duration_cast< std::chrono::milliseconds >(std::chrono::steady_clock::now() - m_preparedSince);

				TraceInfo{TracerTag} << "What draws the flames and the explosions is ready, " << elapsed.count() << " ms after it was asked for.";
			}
			else if ( m_combustionReadiness == Readiness::Failed )
			{
				TraceError{TracerTag} << "What draws the flames and the explosions could not be built: they are not drawn !";
			}
		}

		return m_cloudsReadiness;
	}

	bool
	VolumetricMedia::createPairPass (const IntermediateRenderTarget & first, const IntermediateRenderTarget & second, const std::string & name, std::shared_ptr< RenderPass > & newRenderPass, std::shared_ptr< Framebuffer > & newFramebuffer) const noexcept
	{
		auto renderPass = std::make_shared< RenderPass >(this->renderer().device());
		renderPass->setIdentifier(ClassId, name, "RenderPass");

		RenderSubPass subPass;

		uint32_t attachmentIndex = 0;

		for ( const auto * target : {&first, &second} )
		{
			renderPass->addAttachmentDescription(VkAttachmentDescription{
				.flags = 0,
				.format = target->format(),
				.samples = VK_SAMPLE_COUNT_1_BIT,
				.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.storeOp = VK_ATTACHMENT_STORE_OP_STORE,
				.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
				.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
				.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
				.finalLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL
			});

			subPass.addColorAttachment(attachmentIndex++, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		}

		renderPass->addSubPass(subPass);

		/* ⚠️ NOT by-region, either way: the next effect samples the colour non-locally, the light
		 * shafts gather the transmittance at half resolution and the flare probes it around the sun
		 * (IntermediateRenderTarget::createRenderPass() holds the full reasoning). */
		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = VK_SUBPASS_EXTERNAL,
			.dstSubpass = 0,
			.srcStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.srcAccessMask = VK_ACCESS_SHADER_READ_BIT,
			.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dependencyFlags = 0
		});

		renderPass->addSubPassDependency(VkSubpassDependency{
			.srcSubpass = 0,
			.dstSubpass = VK_SUBPASS_EXTERNAL,
			.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
			.dstStageMask = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
			.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
			.dstAccessMask = VK_ACCESS_SHADER_READ_BIT,
			.dependencyFlags = 0
		});

		if ( !renderPass->createOnHardware() )
		{
			TraceError{TracerTag} << "Failed to create the '" << name << "' render pass !";

			return false;
		}

		auto framebuffer = std::make_shared< Framebuffer >(renderPass, VkExtent2D{first.width(), first.height()});
		framebuffer->setIdentifier(ClassId, name, "Framebuffer");
		framebuffer->addAttachment(first.imageView()->handle());
		framebuffer->addAttachment(second.imageView()->handle());

		if ( !framebuffer->createOnHardware() )
		{
			TraceError{TracerTag} << "Failed to create the '" << name << "' framebuffer !";

			return false;
		}

		newRenderPass = std::move(renderPass);
		newFramebuffer = std::move(framebuffer);

		return true;
	}

	void
	VolumetricMedia::uploadNoise (NoiseTexture & noise, const char * name, VkFormat format, const PixelFactory::VolumeView & volume) noexcept
	{
		auto & renderer = this->renderer();

		const auto size = static_cast< uint32_t >(volume.size.width);
		const auto mipLevels = static_cast< uint32_t >(std::bit_width(size));

		auto image = std::make_shared< Image >(
			renderer.device(),
			VK_IMAGE_TYPE_3D,
			format,
			VkExtent3D{size, size, size},
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
			0,
			mipLevels
		);
		image->setIdentifier(ClassId, name, "Image");
		image->setMemoryFamily(Vulkan::MemoryFamily::EffectTarget, ClassId);

		if ( !image->createFromVolume(renderer.transferManager(), volume) )
		{
			TraceError{TracerTag} << "Unable to create the '" << name << "' texture !";

			return;
		}

		auto view = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_3D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = mipLevels,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		);
		view->setIdentifier(ClassId, name, "ImageView");

		if ( !view->createOnHardware() )
		{
			TraceError{TracerTag} << "Unable to create the view of the '" << name << "' texture !";

			return;
		}

		noise.image = std::move(image);
		noise.view = std::move(view);
	}

	void
	VolumetricMedia::buildDetailNoise () noexcept
	{
		/* The billowy cellular noise of the shell erosion, TILEABLE (WorleyNoise wraps its lattice),
		 * baked once per effect: 32³ voxels holding three octaves over DetailNoiseCells cells. */
		constexpr auto Size = DetailNoiseSize;
		constexpr auto Octaves = 3U;

		const Algorithms::WorleyNoise< float > noise{0xC10D5EEDU, DetailNoiseCells};

		std::vector< uint8_t > voxels(static_cast< size_t >(Size) * Size * Size);

		const auto cellsPerVoxel = static_cast< float >(DetailNoiseCells) / static_cast< float >(Size);

		for ( uint32_t z = 0; z < Size; ++z )
		{
			for ( uint32_t y = 0; y < Size; ++y )
			{
				for ( uint32_t x = 0; x < Size; ++x )
				{
					const auto value = noise.generateBillows(
						(static_cast< float >(x) + 0.5F) * cellsPerVoxel,
						(static_cast< float >(y) + 0.5F) * cellsPerVoxel,
						(static_cast< float >(z) + 0.5F) * cellsPerVoxel,
						Octaves
					);

					voxels[((static_cast< size_t >(z) * Size + y) * Size) + x] = static_cast< uint8_t >(std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
				}
			}
		}

		this->uploadNoise(m_detailNoise, "DetailNoise", VK_FORMAT_R8_UNORM, {.voxels = voxels, .size = {.width = Size, .height = Size, .depth = Size}});
	}

	void
	VolumetricMedia::buildFlameNoise () noexcept
	{
		constexpr auto Size = FlameField::NoiseSize;

		this->uploadNoise(m_flameNoise, "FlameNoise", VK_FORMAT_R8G8_UNORM, {.voxels = FlameField::noiseVoxels(), .size = {.width = Size, .height = Size, .depth = Size}, .channels = FlameField::NoiseChannels});
	}

	bool
	VolumetricMedia::createRamps () noexcept
	{
		using Base::PixelFactory::EmissionRamp;

		constexpr uint32_t Channels{4};

		auto & renderer = this->renderer();

		/* Every row is there from the start: a row no volume names is never read. */
		std::vector< uint16_t > halves;
		halves.reserve(EmissionRamp::TexelCount * Channels * MaxRampRows);

		const auto append = [&halves] (const EmissionRamp & ramp) {
			for ( const auto & texel : ramp.texels() )
			{
				halves.emplace_back(floatToHalf(texel.colour[X]));
				halves.emplace_back(floatToHalf(texel.colour[Y]));
				halves.emplace_back(floatToHalf(texel.colour[Z]));
				halves.emplace_back(floatToHalf(texel.logLuminance));
			}
		};

		append(EmissionRamp{});

		for ( const auto & ramp : m_ramps )
		{
			append(ramp->ramp());
		}

		halves.resize(EmissionRamp::TexelCount * Channels * MaxRampRows, 0);

		constexpr auto Width = static_cast< uint32_t >(EmissionRamp::TexelCount);

		auto image = std::make_shared< Image >(
			renderer.device(),
			VK_IMAGE_TYPE_2D,
			VK_FORMAT_R16G16B16A16_SFLOAT,
			VkExtent3D{Width, MaxRampRows, 1},
			VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT
		);
		image->setIdentifier(ClassId, "EmissionRamps", "Image");
		image->setMemoryFamily(Vulkan::MemoryFamily::EffectTarget, ClassId);

		std::vector< uint8_t > bytes(halves.size() * sizeof(uint16_t));
		std::memcpy(bytes.data(), halves.data(), bytes.size());

		const std::array< Image::MipLevelData, 1 > level{{{.data = bytes.data(), .size = static_cast< uint32_t >(bytes.size()), .width = Width, .height = MaxRampRows}}};

		if ( !image->createFromMipChain(renderer.transferManager(), level) )
		{
			TraceError{TracerTag} << "Unable to create the texture of the emission ramps !";

			return false;
		}

		auto view = std::make_shared< ImageView >(
			image,
			VK_IMAGE_VIEW_TYPE_2D,
			VkImageSubresourceRange{
				.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
				.baseMipLevel = 0,
				.levelCount = 1,
				.baseArrayLayer = 0,
				.layerCount = 1
			}
		);
		view->setIdentifier(ClassId, "EmissionRamps", "ImageView");

		if ( !view->createOnHardware() )
		{
			TraceError{TracerTag} << "Unable to create the view of the emission ramps !";

			return false;
		}

		/* A frame in flight may read the one before. */
		renderer.deferredDestructor().retireObject(std::move(m_rampView));
		renderer.deferredDestructor().retireObject(std::move(m_rampImage));

		m_rampImage = std::move(image);
		m_rampView = std::move(view);
		m_rampsChanged = false;

		if ( m_rampSampler == nullptr )
		{
			m_rampSampler = renderer.getSampler("EmissionRamps", [] (Settings & /*settings*/, VkSamplerCreateInfo & createInfo) {
				createInfo.magFilter = VK_FILTER_LINEAR;
				createInfo.minFilter = VK_FILTER_LINEAR;
				createInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
				createInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
				createInfo.mipLodBias = 0.0F;
				createInfo.anisotropyEnable = VK_FALSE;
				createInfo.maxAnisotropy = 1.0F;
				createInfo.compareEnable = VK_FALSE;
				createInfo.minLod = 0.0F;
				createInfo.maxLod = 0.0F;
			});
		}

		return m_rampSampler != nullptr;
	}

	uint32_t
	VolumetricMedia::rampRow (const std::shared_ptr< EmissionRampResource > & ramp) noexcept
	{
		if ( ramp == nullptr )
		{
			return 0;
		}

		auto * const known = std::ranges::find(m_ramps, ramp);

		if ( known != m_ramps.end() )
		{
			return static_cast< uint32_t >(std::distance(m_ramps.begin(), known)) + 1U;
		}

		if ( m_ramps.full() )
		{
			if ( !m_tooManyRampsReported )
			{
				m_tooManyRampsReported = true;

				TraceWarning{TracerTag} << "More than " << MaxCombustions << " emission ramps were used in this scene: '" << ramp->name() << "' and the next ones burn as the black body.";
			}

			return 0;
		}

		m_ramps.emplace_back(ramp);
		m_rampsChanged = true;

		return static_cast< uint32_t >(m_ramps.size());
	}

	void
	VolumetricMedia::destroyTargets () noexcept
	{
		m_reflectedFramebuffer.reset();
		m_reflectedRenderPass.reset();
		m_reflectionTarget.destroy();
		m_reflectedConeTarget.destroy();
		m_reflectedLightTarget.destroy();

		m_reducedFramebuffer.reset();
		m_reducedRenderPass.reset();
		m_reducedRangeTarget.destroy();
		m_reducedLightTarget.destroy();
		m_isReducedWritten = false;

		m_framebuffer.reset();
		m_targetsRenderPass.reset();
		m_transmittanceTarget.destroy();
		m_outputTarget.destroy();
	}

	void
	VolumetricMedia::destroy () noexcept
	{
		const std::array variants{&m_withCascades, &m_withoutCascades, &m_combustionWithCascades, &m_combustionWithoutCascades, &m_reducedWithCascades, &m_reducedWithoutCascades, &m_reflectedWithCascades, &m_reflectedWithoutCascades, &m_reflectionFinish, &m_sparks};

		/* The jobs first, all asked to stop before the first wait: they write what is destroyed below. */
		m_detailNoise.job.requestStop();
		m_flameNoise.job.requestStop();
		m_smokeLight.requestStop();
		m_smokeShadow.requestStop();
		m_blastFilms.requestStop();

		for ( auto * variant : variants )
		{
			variant->job.requestStop();
		}

		for ( auto * variant : variants )
		{
			variant->job.reset();
			variant->perFrame.clear();
			variant->pipeline.reset();
			variant->layout.reset();
		}

		m_reflectionLastSets.clear();

		m_detailNoise.destroy();
		m_flameNoise.destroy();
		m_smokeLight.destroy();
		m_smokeShadow.destroy();
		m_blastFilms.destroy();
		m_blastLevels.clear();

		m_cloudsReadiness = Readiness::Preparing;
		m_combustionReadiness = Readiness::Preparing;
		m_preparedFrame = {};

		m_frameUBOs.clear();
		m_cascadeUBOs.clear();

		if ( m_rampView != nullptr )
		{
			m_rampView->destroyFromHardware();
			m_rampView.reset();
		}

		if ( m_rampImage != nullptr )
		{
			m_rampImage->destroyFromHardware();
			m_rampImage.reset();
		}

		m_ramps.clear();

		/* NOTE: The samplers belong to the renderer's shared cache — only release our references. */
		m_noiseSampler.reset();
		m_rampSampler.reset();

		this->destroyTargets();
	}

	VolumetricMedia::Census
	VolumetricMedia::gatherClouds (const Scenes::MediumVolumeSet & clouds, uint32_t readStateIndex, std::chrono::nanoseconds time, const Selection & selection, std::span< MediumVolumeBlock, MaxClouds > blocks) noexcept
	{
		Census census;

		const auto seconds = std::chrono::duration< float >(time).count();

		NearestVolumes< MaxClouds > nearest;

		clouds.forEach([&] (const Scenes::Component::AbstractMediumVolume & volume) {
			const auto * cloud = volume.as< Scenes::Component::CloudVolume >();

			if ( cloud == nullptr )
			{
				return;
			}

			const auto shapeIndex = cloud->shapeBindlessIndex();
			const auto shape = cloud->shape();

			/* Still growing on the thread pool, or failed: not drawn this frame. */
			if ( shapeIndex == Scenes::Component::CloudVolume::NoShapeIndex )
			{
				++census.withoutShapeSlot;

				return;
			}

			if ( shape == nullptr || !shape->isCreated() )
			{
				++census.shapeNotOnGPU;

				return;
			}

			const auto & state = cloud->renderState(readStateIndex);
			const auto & frame = cloud->parentEntity().getWorldCoordinatesStateForRendering(readStateIndex);
			const auto worldHalfExtents = worldHalfExtentsOf(*cloud, frame);

			if ( isDegenerate(worldHalfExtents) )
			{
				++census.degenerateBox;

				return;
			}

			++census.ready;

			const auto slot = nearest.take(frame.position() - selection.viewPosition, worldHalfExtents, selection.relativeFrustum);

			if ( !slot.has_value() )
			{
				return;
			}

			const auto proportions = shape->proportions();

			auto & gpuCloud = blocks[*slot];

			/* ⚠️⚠️ THE "KEEP THE LOOK" RULE (owner decision, 2026-09-24): the extinction follows the
			 * CURRENT world height, so the vertical optical depth stays opticalThickness whatever the
			 * scale. A fixed extinction in 1/m would turn a shrunk cumulus into mist. */
			writeBox(gpuCloud, frame, worldHalfExtents, state.look.opticalThickness / (2.0F * worldHalfExtents[Y]));
			gpuCloud.shape = {proportions[X], proportions[Y], proportions[Z], static_cast< float >(shapeIndex)};

			/* The boiling offset is a PRODUCT of the frame time, never an accumulation, wrapped on the
			 * noise period so the float keeps its precision for hours. */
			const auto boilingOffset = std::fmod(seconds * state.look.boilingSpeed / static_cast< float >(DetailNoiseCells), 1.0F);

			const auto metresPerUnit = std::min({
				worldHalfExtents[X] / proportions[X],
				worldHalfExtents[Y] / proportions[Y],
				worldHalfExtents[Z] / proportions[Z]
			});

			gpuCloud.look = {std::clamp(state.look.erosion, 0.0F, 1.0F), state.look.detailFrequency, boilingOffset, metresPerUnit};
			gpuCloud.albedo = {state.look.scatteringAlbedo.red(), state.look.scatteringAlbedo.green(), state.look.scatteringAlbedo.blue(), std::clamp(state.look.skyTint, 0.0F, 1.0F)};
		});

		census.drawn = nearest.count();
		census.overflow = nearest.hasOverflowed();

		return census;
	}

	void
	VolumetricMedia::chooseBlastLevels (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection) noexcept
	{
		if ( m_blastFilms.readiness() != Readiness::Ready )
		{
			return;
		}

		m_blastCandidates.clear();

		volumes.forEach([&] (const Scenes::Component::AbstractMediumVolume & volume) {
			const auto * const blast = volume.as< Scenes::Component::BlastVolume >();

			if ( blast == nullptr )
			{
				return;
			}

			const auto & state = blast->renderState(view.readStateIndex);
			const auto & frame = blast->parentEntity().getWorldCoordinatesStateForRendering(view.readStateIndex);
			const auto body = bodyOf(*blast, state, frame, view.time);

			if ( !body.has_value() )
			{
				return;
			}

			const auto toCentre = body->centre - selection.viewPosition;

			m_blastCandidates.push_back(BlastLevels::Candidate{
				.blast = blast,
				.start = state.start,
				.seed = state.shape.seed,
				.radius = body->radius / (std::max(toCentre.length(), body->radius) * std::max(view.pixelWidth, 1.0e-6F)),
				.isInView = selection.relativeFrustum == nullptr || isInsideViewPyramid(*selection.relativeFrustum, toCentre, body->halfExtents.length()),
				.film = m_blastFilms.ask(filmLookOf(state))
			});
		});

		m_blastLevels.update(m_blastCandidates, m_parameters.combustionVolumeCount, std::chrono::steady_clock::now());
	}

	void
	VolumetricMedia::recordAhead (const CommandBuffer & commandBuffer, const Scenes::MediumVolumeSet & volumes) noexcept
	{
		if ( m_blastFilms.readiness() != Readiness::Ready || m_flameNoise.readiness() != Readiness::Ready )
		{
			return;
		}

		volumes.forEachExpectedBlast([this] (const Scenes::BlastPresetResource & preset) {
			if ( preset.isLoaded() )
			{
				static_cast< void >(m_blastFilms.ask(filmLookOf(Scenes::Component::BlastVolume::previewOf(preset.preset()))));
			}
		});

		const auto * const look = m_blastFilms.upcoming();
		const auto row = look != nullptr ? this->rampRow(look->ramp) : 0U;

		/* Its ramp joined the rows: the texture does not hold it yet. */
		if ( m_rampsChanged && !this->createRamps() )
		{
			return;
		}

		const Vulkan::GPUProfiler::ScopedZone profilingZone{this->renderer().gpuProfiler(), commandBuffer, ClassId, "films"};

		/* NOTE: An image which could not be taken is taken on a next frame. */
		static_cast< void >(m_blastFilms.record(commandBuffer, {
			.noise = {.image = m_flameNoise.image.get(), .view = m_flameNoise.view.get(), .sampler = m_noiseSampler.get()},
			.ramps = {.image = m_rampImage.get(), .view = m_rampView.get(), .sampler = m_rampSampler.get()},
			.rampRow = row
		}));
	}

	void
	VolumetricMedia::writeFilms (const DescriptorSet & descriptorSet, uint32_t firstBinding) const noexcept
	{
		if ( m_blastFilms.isReadable() && m_blastFilms.writeTo(descriptorSet, firstBinding) )
		{
			return;
		}

		/* No film yet, or never: the shader names two textures of three dimensions, and reads nothing in them. */
		for ( uint32_t offset = 0; offset < BlastFilms::SamplerCount; ++offset )
		{
			static_cast< void >(descriptorSet.writeCombinedImageSampler(firstBinding + offset, *m_flameNoise.image, *m_flameNoise.view, *m_noiseSampler));
		}
	}

	VolumetricMedia::CombustionCensus
	VolumetricMedia::gatherCombustion (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection, const CombustionBlocks & blocks) noexcept
	{
		CombustionCensus census;
		NearestVolumes< MaxCombustions > nearest;
		std::array< uint32_t, MaxCombustions > reductions{};

		/* Those out of view a reflected ray may meet, the nearest ones: they come after the others, once these are counted. */
		NearestVolumes< MaxReflectedOnly > nearestHidden;
		std::array< MediumVolumeBlock, MaxReflectedOnly > hiddenVolumes{};
		std::array< BlastBlock, MaxReflectedOnly > hiddenBlasts{};
		std::array< const Scenes::Component::AbstractLightEmitter *, MaxReflectedOnly > hiddenLights{};

		/* Where a kept volume is written. */
		struct Place
		{
			MediumVolumeBlock * volume;
			BlastBlock * blast;
			const Scenes::Component::AbstractLightEmitter ** light;
			uint32_t * reduction;
		};

		uint32_t noReduction = 1;

		const auto placeOf = [&] (const Vector< 3, float > & toCentre, const Vector< 3, float > & halfExtents) -> std::optional< Place > {
			if ( const auto slot = nearest.take(toCentre, halfExtents, selection.relativeFrustum); slot.has_value() )
			{
				return Place{.volume = &blocks.volumes[*slot], .blast = &blocks.blasts[*slot], .light = &blocks.lights[*slot], .reduction = std::next(reductions.data(), static_cast< std::ptrdiff_t >(*slot))};
			}

			/* In view, and too far for the quota: the reflections do not show it either. */
			if ( !view.withReflections || selection.relativeFrustum == nullptr || isInsideViewPyramid(*selection.relativeFrustum, toCentre, halfExtents.length()) )
			{
				return std::nullopt;
			}

			const auto slot = nearestHidden.take(toCentre, halfExtents, nullptr);

			if ( !slot.has_value() )
			{
				return std::nullopt;
			}

			const auto offset = static_cast< std::ptrdiff_t >(*slot);

			return Place{.volume = std::next(hiddenVolumes.data(), offset), .blast = std::next(hiddenBlasts.data(), offset), .light = std::next(hiddenLights.data(), offset), .reduction = &noReduction};
		};

		m_companions.clear();

		this->chooseBlastLevels(volumes, view, selection);

		/* How many pixels the finest thing it shows spans at its back, where it is the thinnest on screen: past what a reduced pixel must
		 * show, it marches fewer rays. */
		const auto standsReduction = [&] (float detail, float farthest) {
			return detail / std::max(view.pixelWidth * farthest, 1.0e-6F) / LeastFoldPixels;
		};

		const auto reductionOf = [&] (float detail, float farthest) {
			return static_cast< uint32_t >(std::clamp(standsReduction(detail, farthest), 1.0F, static_cast< float >(m_parameters.greatestCombustionReduction)));
		};

		/* How far the back of the ball of a written explosion is, and how thick its billows are; nothing for a flame. */
		const auto billowsOf = [&] (const MediumVolumeBlock & volume, const BlastBlock & blast) {
			const Vector< 3, float > centre{volume.centerAndExtinction[X], volume.centerAndExtinction[Y], volume.centerAndExtinction[Z]};
			const auto ball = blast.ball[X] * blast.ball[Z];

			return std::pair{ball * BillowThickness, (centre - selection.viewPosition).length() + ball};
		};

		const auto writeFlame = [&] (const Scenes::Component::FlameVolume & flame) {
			const auto & state = flame.renderState(view.readStateIndex);
			const auto & frame = flame.parentEntity().getWorldCoordinatesStateForRendering(view.readStateIndex);
			const auto worldHalfExtents = worldHalfExtentsOf(flame, frame);

			/* Not measured yet (its first tick), or a look which shows nothing. */
			if ( state.meanLight <= 0.0F || isDegenerate(worldHalfExtents) )
			{
				return;
			}

			++census.readyFlames;

			if ( state.light != nullptr )
			{
				/* In view or not: it lights the smoke of the others. */
				m_companions.emplace_back(state.light, worldHalfExtents[X]);
			}

			const auto place = placeOf(frame.position() - selection.viewPosition, worldHalfExtents);

			if ( !place.has_value() )
			{
				return;
			}

			const auto & look = state.look;
			const auto phases = flame.phasesAt(look, view.time);

			/* LUMENS FIRST: the power is spread over the box, as much as its mean light says. */
			const auto boxVolume = 8.0F * worldHalfExtents[X] * worldHalfExtents[Y] * worldHalfExtents[Z];
			const auto emission = state.luminousPower * view.preExposure / (FullSphere * state.meanLight * boxVolume);

			auto & gpuFlame = *place->volume;

			/* The optical depth is given for one width of the flame, which fills its box less the room of its sway. */
			writeBox(gpuFlame, frame, worldHalfExtents, look.opticalThickness * (0.5F + look.turbulence) / worldHalfExtents[X]);

			gpuFlame.shape = {static_cast< float >(this->rampRow(state.ramp)), look.hollowness, state.contrast, emission};
			gpuFlame.look = {phases.rise, phases.folds, state.heat.coldest, state.heat.hottest};
			gpuFlame.albedo = {look.turbulence, look.tongues, look.folds, look.tearing};

			/* An explosion may have had the slot before it, past the quota. */
			*place->blast = {};
			*place->light = state.light;

			const auto width = 2.0F * worldHalfExtents[X] / (1.0F + (2.0F * look.turbulence));
			const auto distance = (frame.position() - selection.viewPosition).length() + (width * 0.5F);

			*place->reduction = reductionOf(width * FoldThickness, distance);
		};

		const auto writeBlast = [&] (const Scenes::Component::BlastVolume & blast) {
			const auto & state = blast.renderState(view.readStateIndex);
			const auto & frame = blast.parentEntity().getWorldCoordinatesStateForRendering(view.readStateIndex);
			const auto body = bodyOf(blast, state, frame, view.time);

			if ( !body.has_value() )
			{
				return;
			}

			const auto & moment = body->moment;
			const auto radius = body->radius;

			if ( state.light != nullptr )
			{
				m_companions.emplace_back(state.light, 0.5F * moment.radius * radius);
			}

			const auto toCentre = body->centre - selection.viewPosition;
			const auto place = placeOf(toCentre, body->halfExtents);

			if ( !place.has_value() )
			{
				return;
			}

			/* LUMENS FIRST: the power is the one of the fire at its brightest, the flash comes on top. */
			const auto brightest = state.lightCurve->brightest();
			const auto exposedPower = state.luminousPower * view.preExposure * moment.flash;
			const auto extinction = std::get< 3 >(body->volume.centerAndExtinction);
			const auto emission = brightest > 0.0F ? extinction * exposedPower / (FullSphere * radius * radius * brightest) : 0.0F;
			const auto intensity = state.lightCurve->at(body->age) * (exposedPower / FullSphere);

			auto & gpuVolume = *place->volume;
			gpuVolume = body->volume;
			gpuVolume.shape = {static_cast< float >(this->rampRow(state.ramp)), 0.0F, state.contrast, emission};
			gpuVolume.look = {0.0F, 0.0F, state.heat.coldest, state.heat.hottest};
			gpuVolume.albedo = {state.smokeColor.red(), state.smokeColor.green(), state.smokeColor.blue(), 0.0F};

			auto & gpuBlast = *place->blast;
			gpuBlast = body->blast;
			gpuBlast.dustColor = {state.dustColor.red(), state.dustColor.green(), state.dustColor.blue(), 0.0F};
			gpuBlast.light = {intensity[X], intensity[Y], intensity[Z], 0.0F};

			*place->light = state.light;

			const auto ball = moment.radius * radius;

			*place->reduction = reductionOf(ball * BillowThickness, toCentre.length() + ball);

			if ( const auto choice = m_blastLevels.choiceOf(&blast); choice.share > 0.0F )
			{
				writeFilm(gpuVolume, gpuBlast, *body, filmLookOf(state), choice);

				++census.filmed;

				if ( choice.share >= 1.0F )
				{
					*place->reduction = 1;
				}
			}
		};

		volumes.forEach([&] (const Scenes::Component::AbstractMediumVolume & volume) {
			if ( const auto * const flame = volume.as< Scenes::Component::FlameVolume >(); flame != nullptr )
			{
				writeFlame(*flame);
			}
			else if ( const auto * const blast = volume.as< Scenes::Component::BlastVolume >(); blast != nullptr )
			{
				writeBlast(*blast);
			}
		});

		census.drawn = nearest.count();
		census.overflow = nearest.hasOverflowed();

		const auto drawn = std::span{reductions}.first(census.drawn);

		if ( m_parameters.greatestCombustionReduction > 1U )
		{
			std::array< float, MaxCombustions > standing{};
			const auto stands = std::span{standing}.first(drawn.size());

			for ( size_t index = 0; index < drawn.size(); ++index )
			{
				/* A film alone is not marched. */
				if ( const auto & blast = blocks.blasts[index]; blast.film[1] < 1.0F )
				{
					const auto [thickness, farthest] = billowsOf(blocks.volumes[index], blast);

					stands[index] = standsReduction(thickness, farthest);
				}
			}

			shareEveryPixel(drawn, stands);
		}

		/* The reduced ones first. A volume which stands much less reduction than the nearest one is small on screen: it keeps every
		 * pixel for a small cost, rather than holding the reduction of the near one down. */
		if ( const auto greatest = drawn.empty() ? 1U : *std::ranges::max_element(drawn); greatest > 1U )
		{
			census.reduction = greatest;

			for ( size_t index = 0; index < drawn.size(); ++index )
			{
				if ( drawn[index] > 1U && drawn[index] * 2U >= greatest )
				{
					census.reduction = std::min(census.reduction, drawn[index]);

					std::swap(drawn[census.reduced], drawn[index]);
					std::swap(blocks.volumes[census.reduced], blocks.volumes[index]);
					std::swap(blocks.blasts[census.reduced], blocks.blasts[index]);
					std::swap(blocks.lights[census.reduced], blocks.lights[index]);

					++census.reduced;
				}
			}

			/* ⚠️ Two volumes which overlap are ONE medium, as the clouds are: marched apart, they become two sheets with no order between
			 * them, and the one in front changed from one pixel to the next along a hard outline (2026-12-26). What touches a reduced
			 * volume joins it. The volumes left share no stretch of any ray with the reduced ones: their sheets do have an order. */
			for ( size_t joined = 0; joined < census.reduced; ++joined )
			{
				for ( size_t index = census.reduced; index < drawn.size(); ++index )
				{
					/* A film alone is not marched: it finds its order by itself (BlastCardGLSL.hpp). */
					if ( blocks.blasts[index].film[1] >= 1.0F || !boxesMayOverlap(blocks.volumes[joined], blocks.volumes[index]) )
					{
						continue;
					}

					census.reduction = std::min(census.reduction, std::max(drawn[index], 2U));

					std::swap(drawn[census.reduced], drawn[index]);
					std::swap(blocks.volumes[census.reduced], blocks.volumes[index]);
					std::swap(blocks.blasts[census.reduced], blocks.blasts[index]);
					std::swap(blocks.lights[census.reduced], blocks.lights[index]);

					++census.reduced;
				}
			}
		}

		/* ---- The films: the reduced pass draws them all, over its volumes or alone. They find their order by themselves. ----
		 * ⚠️ Never the full pass: their code is as long as the march, and there it tripled the cost of four volumes (2026-12-27). They follow the reduction
		 * the volumes ask for; alone, the least one a film of the view needs, whose texels are as wide as the billows of its volume. */
		auto filmReduction = m_parameters.greatestCombustionReduction;

		for ( size_t index = 0; index < drawn.size(); ++index )
		{
			auto & blast = blocks.blasts[index];

			if ( blast.dustColor[W] <= 0.0F )
			{
				continue;
			}

			const auto & volume = blocks.volumes[index];
			const auto [thickness, farthest] = billowsOf(volume, blast);

			blast.light[W] = filmReachOf(volume, blast);
			filmReduction = std::min(filmReduction, reductionOf(thickness, farthest));
			census.filmReach = std::max(census.filmReach, blast.light[W]);
		}

		if ( census.filmReach > 0.0F && census.reduced == 0 )
		{
			census.reduction = std::max(filmReduction, 2U);
		}

		census.marched = census.drawn;

		for ( uint32_t slot = 0; slot < nearestHidden.count() && census.marched < MaxCombustions; ++slot, ++census.marched )
		{
			const auto offset = static_cast< std::ptrdiff_t >(slot);
			const auto presence = nearestHidden.presence(slot);

			auto & volume = blocks.volumes[census.marched];
			volume = *std::next(hiddenVolumes.begin(), offset);
			/* What it stops, then what it sends. */
			volume.centerAndExtinction[W] *= presence;
			volume.shape[W] *= presence;

			auto & blast = blocks.blasts[census.marched];
			blast = *std::next(hiddenBlasts.begin(), offset);
			blast.ring[W] *= presence;
			blast.dustColor[W] *= presence;

			blocks.lights[census.marched] = *std::next(hiddenLights.begin(), offset);
		}

		return census;
	}

	SmokeShadowSource
	VolumetricMedia::prepareSmokeShadow (const Scenes::MediumVolumeSet & volumes, const FrameView & frameView) noexcept
	{
		SmokeShadowSource source{.density = m_smokeShadow.density(), .boxes = m_smokeShadow.boxes()};

		/* An explosion which is not drawn yet shades nothing. */
		if ( source.density == nullptr || volumes.combustionCount() == 0 || m_combustionReadiness != Readiness::Ready || m_smokeShadow.readiness() != Readiness::Ready )
		{
			return source;
		}

		SmokeShadowGrid::Casters casters;
		/* The nearest ones past the quota, in view or not. */
		NearestVolumes< SmokeShadowGrid::MaxCasters > nearest;
		const auto readStateIndex = frameView.readStateIndex();
		const auto time = this->renderer().animationTime();

		volumes.forEach([&] (const Scenes::Component::AbstractMediumVolume & volume) {
			const auto * const blast = volume.as< Scenes::Component::BlastVolume >();

			if ( blast == nullptr )
			{
				return;
			}

			const auto & state = blast->renderState(readStateIndex);
			const auto & frame = blast->parentEntity().getWorldCoordinatesStateForRendering(readStateIndex);
			const auto body = bodyOf(*blast, state, frame, time);

			if ( !body.has_value() )
			{
				return;
			}

			/* By their centres: side by side, their boxes all hold the eye. */
			const auto slot = nearest.take(body->centre - frameView.position(), {}, nullptr);

			if ( !slot.has_value() )
			{
				return;
			}

			const auto place = static_cast< std::ptrdiff_t >(*slot);
			const auto & light = frame.position();

			*std::next(casters.boxes.begin(), place) = body->volume;
			*std::next(casters.blasts.begin(), place) = body->blast;
			/* Its light stands where the entity does (BlastVolume::build()). */
			*std::next(casters.lights.begin(), place) = {light[X], light[Y], light[Z], state.light != nullptr ? 1.0F : 0.0F};
		});

		const auto count = nearest.count();

		if ( count == 0 )
		{
			return source;
		}

		for ( uint32_t slot = 0; slot < count; ++slot )
		{
			const auto place = static_cast< std::ptrdiff_t >(slot);
			const auto presence = nearest.presence(slot);

			/* What the smoke, then the dust, stop of a light. */
			std::next(casters.boxes.begin(), place)->centerAndExtinction[W] *= presence;
			std::next(casters.blasts.begin(), place)->ring[W] *= presence;
		}

		/* The way back from the view: its rotation transposed, and the eye. */
		const auto & view = frameView.viewMatrix();

		for ( size_t row = 0; row < casters.viewToWorld.size(); ++row )
		{
			const Vector< 3, float > column{view[(row * 4) + X], view[(row * 4) + Y], view[(row * 4) + Z]};

			*std::next(casters.viewToWorld.begin(), static_cast< std::ptrdiff_t >(row)) = {column[X], column[Y], column[Z], -((column[X] * view[M4x4Col3Row0]) + (column[Y] * view[M4x4Col3Row1]) + (column[Z] * view[M4x4Col3Row2]))};
		}

		if ( m_smokeShadow.upload(casters, count, {.image = m_flameNoise.image.get(), .view = m_flameNoise.view.get(), .sampler = m_noiseSampler.get()}) )
		{
			source.casters = (1U << count) - 1U;
		}

		return source;
	}

	void
	VolumetricMedia::recordSmokeShadow (const CommandBuffer & commandBuffer) noexcept
	{
		if ( m_smokeShadow.isPending() )
		{
			const Vulkan::GPUProfiler::ScopedZone profilingZone{this->renderer().gpuProfiler(), commandBuffer, ClassId, "smokeShadow"};

			m_smokeShadow.record(commandBuffer);
		}
	}

	uint32_t
	VolumetricMedia::gatherSparks (const Scenes::MediumVolumeSet & volumes, const CombustionView & view, const Selection & selection) noexcept
	{
		/* The nearest ones past the quota, which is the one of what burns: gatherCombustion() says so. */
		NearestVolumes< MaxCombustions > nearest;

		volumes.forEach([&] (const Scenes::Component::AbstractMediumVolume & volume) {
			const auto * const blast = volume.as< Scenes::Component::BlastVolume >();

			if ( blast == nullptr )
			{
				return;
			}

			const auto & state = blast->renderState(view.readStateIndex);
			const auto & frame = blast->parentEntity().getWorldCoordinatesStateForRendering(view.readStateIndex);
			const auto radius = worldRadiusOf(*blast, frame);

			/* Not started, or no fire to take the light of its sparks from. */
			if ( state.lightCurve == nullptr || radius <= 1.0e-4F || state.lightCurve->brightest() <= 0.0F )
			{
				return;
			}

			const auto age = naturalAgeOf(state, view.time, radius);
			const auto weldingCount = static_cast< uint32_t >(static_cast< float >(SparkField::WeldingCount) * state.sparks);
			const auto emberCount = static_cast< uint32_t >(static_cast< float >(SparkField::EmberCount) * state.embers);
			/* The welding sparks come first: once they are out, the embers alone are drawn. */
			const auto first = age < SparkField::WeldingEnd ? 0U : weldingCount;
			const auto end = age < SparkField::EmberEnd ? weldingCount + emberCount : weldingCount;

			if ( end <= first )
			{
				return;
			}

			/* Against a surface they leave from the charge, next to it; in the air, from the centre of the ball. */
			const auto & shape = state.shape;
			const auto lift = BlastField::CentreHeight + ((SparkField::Lift - BlastField::CentreHeight) * shape.groundContact);
			const auto origin = frame.position() + (shape.normal * ((lift - BlastField::CentreHeight) * radius));
			const auto toOrigin = origin - selection.viewPosition;
			const auto speed = SparkField::speedOf(shape.violence);
			const auto slot = nearest.take(toOrigin, {SparkField::reachOf(age, speed) * radius, 0.0F, 0.0F}, selection.relativeFrustum);

			if ( !slot.has_value() )
			{
				return;
			}

			auto & draw = *std::next(m_sparkDraws.begin(), static_cast< std::ptrdiff_t >(*slot));
			draw.firstSpark = first;
			draw.sparkCount = end - first;
			draw.block.origin = {toOrigin[X], toOrigin[Y], toOrigin[Z], radius};
			draw.block.surface = {shape.normal[X], shape.normal[Y], shape.normal[Z], shape.groundContact > 0.0F ? lift : SparkField::NoPlane};
			draw.block.ground = {0.0F, 1.0F, 0.0F, SparkField::NoPlane};
			draw.block.time = {age, SparkField::Shutter / BlastField::naturalTime(radius), shape.seed, shape.groundContact};
			draw.block.glow = {static_cast< float >(this->rampRow(state.ramp)), state.heat.coldest, state.heat.hottest, state.contrast};
			/* LUMENS FIRST: they take the light of the fire they leave, without its flash. */
			draw.block.light = {state.luminousPower * view.preExposure / (FullSphere * radius * radius * state.lightCurve->brightest()), static_cast< float >(weldingCount), speed, SparkField::thicknessOf(radius)};

			if ( state.ground.has_value() )
			{
				const auto & [point, normal] = *state.ground;

				draw.block.ground = {normal[X], normal[Y], normal[Z], std::max(Vector< 3, float >::dotProduct(normal, origin - point) / radius, 0.0F)};
			}
		});

		return nearest.count();
	}

	float
	VolumetricMedia::nearestSparks () const noexcept
	{
		auto nearest = 0.0F;

		for ( const auto & draw : std::span{m_sparkDraws}.first(m_sparkDrawCount) )
		{
			const auto distance = Vector< 3, float >{draw.block.origin[X], draw.block.origin[Y], draw.block.origin[Z]}.length();

			nearest = nearest > 0.0F ? std::min(nearest, distance) : distance;
		}

		return nearest;
	}

	void
	VolumetricMedia::drawSparks (const CommandBuffer & commandBuffer) const noexcept
	{
		commandBuffer.bind(*m_sparks.pipeline);
		commandBuffer.bind(*m_sparks.perFrame[this->renderer().currentFrameIndex()], *m_sparks.layout, VK_PIPELINE_BIND_POINT_GRAPHICS, 0);

		for ( const auto & draw : std::span{m_sparkDraws}.first(m_sparkDrawCount) )
		{
			vkCmdPushConstants(commandBuffer.handle(), m_sparks.layout->handle(), VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(SparkBlock), &draw.block);

			commandBuffer.draw(4, draw.sparkCount, 0, draw.firstSpark);
		}
	}

	/* ---- Execute ---- */

	bool
	VolumetricMedia::writeCascades (const FrameContext & context, const DescriptorSet & descriptorSet, uint32_t binding) noexcept
	{
		if ( context.lightSet == nullptr )
		{
			return false;
		}

		const auto sun = context.lightSet->publishedMainLight(context.frameView->readStateIndex());

		return sun.light != nullptr && sun.light->shadowMap() != nullptr && sun.light->shadowMap()->writeCombinedImageSampler(descriptorSet, binding);
	}

	void
	VolumetricMedia::reportClouds (const Scenes::MediumVolumeSet & clouds, const Census & census) noexcept
	{
		if ( census.overflow && !m_tooManyCloudsReported )
		{
			m_tooManyCloudsReported = true;

			TraceWarning{TracerTag} << "More than " << MaxClouds << " clouds are in view: the farthest ones are not drawn.";
		}

		/* ⚠️ A scene whose clouds never show says so HERE or nowhere: the pass is silent by
		 * construction (a skipped cloud is the normal state while its shape grows). Traced when the
		 * census changes, never per frame: what is ready, not what is in view, which follows the camera. */
		if ( const std::array< uint32_t, 4 > counts{census.ready, census.withoutShapeSlot, census.shapeNotOnGPU, census.degenerateBox}; clouds.cloudCount() > 0 && counts != m_lastCensus )
		{
			m_lastCensus = counts;

			TraceInfo{TracerTag} <<
				"Clouds ready: " << census.ready << " of " << clouds.cloudCount() << " (" <<
				census.withoutShapeSlot << " without a bindless shape slot yet, " <<
				census.shapeNotOnGPU << " whose shape is not on the GPU, " <<
				census.degenerateBox << " with a degenerate box).";
		}
	}

	bool
	VolumetricMedia::writeSun (const FrameContext & context, FrameBlock & block) const noexcept
	{
		/* A scene without a sun still has lit clouds: the sky lights them. */
		const auto readStateIndex = context.frameView->readStateIndex();
		/* NOTE: The frame's sun (Scenes::LightSet::publishedMainLight()), never the live light. */
		const auto sun = context.lightSet != nullptr ? context.lightSet->publishedMainLight(readStateIndex) : Scenes::LightSet::PublishedMainLight{};
		const auto & mainLight = sun.light;
		const auto stepCount = static_cast< float >(detailCount({.setting = m_parameters.lightStepCount, .leastShare = 0.5F}, context.frameView->perceptualQualityFactor()));

		block.sunDirection = {0.0F, -1.0F, 0.0F, stepCount};

		if ( mainLight == nullptr || !sun.enabled )
		{
			return false;
		}

		const auto direction = sun.direction.normalized();
		const auto & color = sun.chromaticity;
		/* PRE-EXPOSURE (step 6, D8): the sun and the sky enter × E_pre, the scale of the scene colour the
		 * clouds composite over. */
		const auto exposedIlluminance = sun.intensity * context.preExposure;

		block.sunDirection = {direction[X], direction[Y], direction[Z], stepCount};
		block.sunIlluminance = {color[X] * exposedIlluminance, color[Y] * exposedIlluminance, color[Z] * exposedIlluminance, mainLight->shadowBias()};

		const auto & shadowMap = mainLight->shadowMap();

		if ( !mainLight->usesCSM() || shadowMap == nullptr || !shadowMap->isReadyForRendering() )
		{
			return false;
		}

		const auto & cascadedView = static_cast< ViewMatricesCascadedUBO & >(shadowMap->viewMatrices());
		const auto cascadeCount = std::min(mainLight->cascadeCount(), 4U);

		CSMCascadeBlock cascadeBlock;

		for ( uint32_t cascade = 0; cascade < cascadeCount; ++cascade )
		{
			const auto & matrix = cascadedView.cascadeViewProjectionMatrix(readStateIndex, cascade);

			std::copy_n(matrix.data(), 16, std::next(cascadeBlock.matrices.begin(), static_cast< std::ptrdiff_t >(cascade) * 16));

			*std::next(cascadeBlock.splitDistances.begin(), static_cast< std::ptrdiff_t >(cascade)) = cascadedView.splitDistance(readStateIndex, cascade);
		}

		block.ambient[2] = static_cast< float >(cascadeCount);

		return updateUniformBufferData(*m_cascadeUBOs[this->renderer().currentFrameIndex()], &cascadeBlock, sizeof(cascadeBlock));
	}

	const VolumetricMedia::PreparedFrame &
	VolumetricMedia::prepareFrame (const CommandBuffer & commandBuffer, const FrameContext & context, bool withReflections) noexcept
	{
		auto & renderer = this->renderer();

		if ( m_preparedFrame.serial == renderer.renderedFrameSerial() )
		{
			return m_preparedFrame;
		}

		m_preparedFrame = {.serial = renderer.renderedFrameSerial()};

		const auto * clouds = context.clouds;

		if ( clouds == nullptr )
		{
			return m_preparedFrame;
		}

		const auto frameIndex = renderer.currentFrameIndex();

		/* ⚠️ The frame's view everywhere: the view matrices that produced the depth buffer, and — at its
		 * state index — the entity frames the logic PUBLISHED for this frame, never the live logic state. */
		const auto & frameView = *context.frameView;
		const auto & viewMatrix = frameView.viewMatrix();
		const auto & projectionMatrix = frameView.projectionMatrix();
		/* ⚠️⚠️ The INFINITY view: the same rotation, no translation. See the shader's ray setup —
		 * the full view-projection inverted in float made the rays swim by up to 13 px. */
		const auto relativeViewProjection = projectionMatrix * frameView.infinityViewMatrix();
		const auto inverseRelativeViewProjection = relativeViewProjection.inverse();
		const auto & cameraPosition = frameView.position();

		FrameBlock block{};

		std::memcpy(block.inverseRelativeViewProjection.data(), inverseRelativeViewProjection.data(), block.inverseRelativeViewProjection.size() * sizeof(float));

		/* Forward = the negated row 2 of the view matrix (row 2 stores -forward). The steps along the view do not follow the perceptual
		 * quality factor: a longer one jumps over the thin edge of a cloud, whose outline breaks into dots. Those toward the sun do. */
		block.cameraForward = {-viewMatrix(2, 0), -viewMatrix(2, 1), -viewMatrix(2, 2), static_cast< float >(m_parameters.stepCount)};

		/* ---- The clouds, from their PUBLISHED state. ---- */
		/* The pyramid of the very rays the shader builds, relative to the eye like them. */
		Frustum relativeFrustum;
		relativeFrustum.update(relativeViewProjection, ViewDepthConvention);

		const Selection selection{.viewPosition = cameraPosition, .relativeFrustum = &relativeFrustum};
		const std::span volumes{block.volumes};

		const auto census = m_parameters.drawClouds ? gatherClouds(*clouds, frameView.readStateIndex(), renderer.animationTime(), selection, volumes.first< MaxClouds >()) : Census{};
		const auto cloudCount = census.drawn;

		/* ---- What burns, from its PUBLISHED state. ---- */
		auto withCombustion = m_combustionReadiness == Readiness::Ready && clouds->combustionCount() > 0;
		auto withReduction = false;
		auto withFilms = false;
		auto filmReach = 0.0F;

		m_sparkDrawCount = 0;

		if ( withCombustion )
		{
			/* The width of a pixel at one metre: the projection scales the height by the cotangent of the half angle. */
			const auto pixelWidth = 2.0F / std::max(std::abs(projectionMatrix(1, 1)) * static_cast< float >(m_outputTarget.height()), 1.0F);
			const CombustionView view{.readStateIndex = frameView.readStateIndex(), .time = renderer.animationTime(), .preExposure = context.preExposure, .pixelWidth = pixelWidth, .withReflections = withReflections};
			std::array< const Scenes::Component::AbstractLightEmitter *, MaxCombustions > ownLights{};
			const auto combustion = this->gatherCombustion(*clouds, view, selection, {.volumes = volumes.last< MaxCombustions >(), .blasts = std::span{block.blasts}, .lights = std::span{ownLights}});

			m_sparkDrawCount = this->gatherSparks(*clouds, view, selection);

			block.combustion = {static_cast< float >(combustion.drawn), static_cast< float >(m_parameters.combustionStepCount), static_cast< float >(combustion.reduced), static_cast< float >(combustion.reduction)};
			block.view = {pixelWidth, 1.0F / static_cast< float >(m_outputTarget.width()), 1.0F / static_cast< float >(m_outputTarget.height()), static_cast< float >(combustion.marched)};
			m_preparedFrame.marched = combustion.marched;
			withFilms = combustion.filmed > 0;
			filmReach = combustion.filmReach;

			std::memcpy(block.relativeViewProjection.data(), relativeViewProjection.data(), block.relativeViewProjection.size() * sizeof(float));

			if ( combustion.overflow && !m_tooManyCombustionsReported )
			{
				m_tooManyCombustionsReported = true;

				TraceWarning{TracerTag} << "More than " << MaxCombustions << " flames and explosions are in view: the farthest ones are not drawn.";
			}

			if ( combustion.readyFlames != m_lastFlameCount )
			{
				m_lastFlameCount = combustion.readyFlames;

				TraceInfo{TracerTag} << "Flames ready: " << combustion.readyFlames << ".";
			}

			/* A ramp joined the rows: its volume names a row the texture does not hold yet. Without it, the frame has its clouds alone. */
			withCombustion = !m_rampsChanged || this->createRamps();

			/* ⚠️ Once the volumes stand in their final order: the lamps and the grids of an explosion are found by its index. */
			const auto lit = m_smokeLight.gatherLamps(
				{
					.boxes = volumes.subspan(MaxClouds, combustion.marched),
					.blasts = std::span{block.blasts}.first(combustion.marched),
					.ownLights = std::span{ownLights}.first(combustion.marched)
				},
				m_companions,
				{.lightSet = context.lightSet, .readStateIndex = view.readStateIndex, .preExposure = context.preExposure, .viewPosition = cameraPosition}
			);

			withCombustion = withCombustion && lit;
			withReduction = withCombustion && (combustion.reduced > 0 || combustion.filmReach > 0.0F);
		}

		/* The air in front of the media belongs to the fog: when it runs, it lays them. */
		const auto isApart = m_layerConsumer != nullptr && m_layerConsumer->laysMedia(context);

		block.layer = {isApart ? 1.0F : 0.0F, this->nearestSparks(), withFilms ? 1.0F : 0.0F, filmReach};

		this->reportClouds(*clouds, census);

		/* ⚠️ NO early-out on zero clouds drawn (their shapes still growing): the pass runs anyway and
		 * writes a transmittance of 1. Paired consumers (the light shafts, the lens flare) read that
		 * target on every frame the scene holds clouds; skipped here, they would read an image
		 * nobody wrote. */
		block.cameraPosition = {cameraPosition[X], cameraPosition[Y], cameraPosition[Z], static_cast< float >(cloudCount)};

		const auto withCascades = this->writeSun(context, block);

		block.ambient[0] = context.skyLuminance * context.preExposure;
		block.ambient[1] = std::clamp(m_parameters.groundAlbedo, 0.0F, 1.0F);
		/* The frame's IBL group, as the bits of a uint (the shader reads floatBitsToUint()). */
		block.ambient[3] = std::bit_cast< float >(BindlessTextureManager::iblSlotBase(frameIndex));

		if ( !updateUniformBufferData(*m_frameUBOs[frameIndex], &block, sizeof(block)) )
		{
			return m_preparedFrame;
		}

		m_preparedFrame.isWritten = true;
		m_preparedFrame.withCascades = withCascades;
		m_preparedFrame.isApart = isApart;

		/* ---- The light inside the smoke of the explosions. ---- */
		if ( withCombustion )
		{
			const Vulkan::GPUProfiler::ScopedZone profilingZone{renderer.gpuProfiler(), commandBuffer, ClassId, "smoke"};

			withCombustion = m_smokeLight.record(commandBuffer, {
				.frame = m_frameUBOs[frameIndex].get(),
				.noise = {.image = m_flameNoise.image.get(), .view = m_flameNoise.view.get(), .sampler = m_noiseSampler.get()},
				.ramps = {.image = m_rampImage.get(), .view = m_rampView.get(), .sampler = m_rampSampler.get()},
				.stepCount = detailCount({.setting = SmokeLampStepCount, .leastShare = 0.5F}, frameView.perceptualQualityFactor())
			});
			withReduction = withReduction && withCombustion;
		}

		m_preparedFrame.withCombustion = withCombustion;
		m_preparedFrame.withReduction = withReduction;

		return m_preparedFrame;
	}

	const TextureInterface *
	VolumetricMedia::recordReflectedMedia (const CommandBuffer & commandBuffer, const ReflectedRays & rays, const FrameContext & context) noexcept
	{
		if ( rays.hits == nullptr || context.depth == nullptr || context.normals == nullptr || context.albedo == nullptr || context.frameView == nullptr )
		{
			return nullptr;
		}

		if ( m_reflectedFramebuffer == nullptr || m_combustionReadiness != Readiness::Ready || together({m_reflectedWithCascades.readiness(), m_reflectedWithoutCascades.readiness(), m_reflectionFinish.readiness()}) != Readiness::Ready )
		{
			return nullptr;
		}

		const auto & frame = this->prepareFrame(commandBuffer, context, true);

		if ( !frame.isWritten || !frame.withCombustion || frame.marched == 0 )
		{
			return nullptr;
		}

		auto & renderer = this->renderer();
		const auto frameIndex = renderer.currentFrameIndex();
		const auto samplers = reflectedSamplerCount(frame.withCascades);
		auto & variant = frame.withCascades ? m_reflectedWithCascades : m_reflectedWithoutCascades;
		auto & descriptorSet = *variant.perFrame[frameIndex];

		static_cast< void >(descriptorSet.writeCombinedImageSampler(0, *context.depth));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(1, *m_flameNoise.image, *m_flameNoise.view, *m_noiseSampler));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(2, *m_rampImage, *m_rampView, *m_rampSampler));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(3, *context.normals));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(4, *rays.hits));

		if ( frame.withCascades )
		{
			if ( !writeCascades(context, descriptorSet, 5) )
			{
				return nullptr;
			}

			static_cast< void >(descriptorSet.writeUniformBufferObject(samplers + 1U, *m_cascadeUBOs[frameIndex]));
		}

		static_cast< void >(descriptorSet.writeUniformBufferObject(samplers, *m_frameUBOs[frameIndex]));
		this->writeFilms(descriptorSet, filmBinding(samplers));
		static_cast< void >(m_smokeLight.writeTo(descriptorSet, samplers - SmokeSamplerCount, smokeLampBinding(samplers, frame.withCascades)));

		const auto viewToWorld = context.frameView->viewMatrix().inverse();
		const auto & projection = context.frameView->projectionMatrix();

		ReflectedRaysBlock block{
			.viewToWorldX = {viewToWorld(0, 0), viewToWorld(1, 0), viewToWorld(2, 0), rays.farDistance},
			.viewToWorldY = {viewToWorld(0, 1), viewToWorld(1, 1), viewToWorld(2, 1), static_cast< float >(rays.distanceChannel)},
			.viewToWorldZ = {viewToWorld(0, 2), viewToWorld(1, 2), viewToWorld(2, 2), std::abs(projection(1, 1)) * 0.5F * static_cast< float >(m_reflectedLightTarget.height())},
			.lobe = {rays.fadeStart, rays.fadeEnd, static_cast< float >(m_outputTarget.height()) / static_cast< float >(std::max(m_reflectedLightTarget.height(), 1U)), 0.0F}
		};

		const std::array< const IntermediateRenderTarget *, 2 > targets{&m_reflectedLightTarget, &m_reflectedConeTarget};

		const Vulkan::GPUProfiler::ScopedZone profilingZone{renderer.gpuProfiler(), commandBuffer, ClassId, "reflected"};

		IndirectPostProcessEffect::recordFullscreenPass(commandBuffer, *m_reflectedFramebuffer, targets, *variant.pipeline, *variant.layout, descriptorSet, &block, sizeof(block), renderer.bindlessTextureManager().descriptorSet());

		/* ---- The blur of the surfaces in two passes, the last one with their weight: back into the target of the march, no other one is held. ---- */
		const auto finish = [&] (DescriptorSet & finishSet, bool isLast) {
			const auto & source = isLast ? m_reflectionTarget : m_reflectedLightTarget;
			const auto & destination = isLast ? m_reflectedLightTarget : m_reflectionTarget;

			block.lobe[3] = isLast ? 1.0F : 0.0F;

			static_cast< void >(finishSet.writeCombinedImageSampler(0, *context.depth));
			static_cast< void >(finishSet.writeCombinedImageSampler(1, *context.normals));
			static_cast< void >(finishSet.writeCombinedImageSampler(2, *context.albedo));
			static_cast< void >(finishSet.writeCombinedImageSampler(3, source));
			static_cast< void >(finishSet.writeCombinedImageSampler(4, m_reflectedConeTarget));
			static_cast< void >(finishSet.writeUniformBufferObject(ReflectionFinishSamplerCount, *m_frameUBOs[frameIndex]));

			IndirectPostProcessEffect::recordFullscreenPass(commandBuffer, destination, *m_reflectionFinish.pipeline, *m_reflectionFinish.layout, finishSet, &block, sizeof(block));
		};

		finish(*m_reflectionFinish.perFrame[frameIndex], false);
		finish(*m_reflectionLastSets[frameIndex], true);

		return &m_reflectedLightTarget;
	}

	const TextureInterface &
	VolumetricMedia::execute (const CommandBuffer & commandBuffer, const TextureInterface & inputColor, const FrameContext & context) noexcept
	{
		if ( context.clouds == nullptr || context.clouds->empty() || context.depth == nullptr )
		{
			return inputColor;
		}

		/* The reflections asked for it already when they show what burns. */
		const auto & frame = this->prepareFrame(commandBuffer, context, false);

		if ( !frame.isWritten )
		{
			return inputColor;
		}

		auto & renderer = this->renderer();
		const auto frameIndex = renderer.currentFrameIndex();
		const auto withCascades = frame.withCascades;
		const auto withCombustion = frame.withCombustion;
		const auto withReduction = frame.withReduction;

		/* ---- The flames whose folds span many pixels, at a reduced resolution. ----
		 * Once at least: the pass of the clouds binds its images even on a frame which reads nothing in them. */
		if ( withReduction || (withCombustion && !m_isReducedWritten) )
		{
			auto & reduced = withCascades ? m_reducedWithCascades : m_reducedWithoutCascades;
			auto & reducedSet = *reduced.perFrame[frameIndex];

			static_cast< void >(reducedSet.writeCombinedImageSampler(0, *context.depth));
			static_cast< void >(reducedSet.writeCombinedImageSampler(1, *m_flameNoise.image, *m_flameNoise.view, *m_noiseSampler));
			static_cast< void >(reducedSet.writeCombinedImageSampler(2, *m_rampImage, *m_rampView, *m_rampSampler));

			if ( withCascades )
			{
				if ( !writeCascades(context, reducedSet, 3) )
				{
					return inputColor;
				}

				static_cast< void >(reducedSet.writeUniformBufferObject(reducedSamplerCount(true) + 1U, *m_cascadeUBOs[frameIndex]));
			}

			static_cast< void >(reducedSet.writeUniformBufferObject(reducedSamplerCount(withCascades), *m_frameUBOs[frameIndex]));
			this->writeFilms(reducedSet, filmBinding(reducedSamplerCount(withCascades)));
			static_cast< void >(m_smokeLight.writeTo(reducedSet, reducedSamplerCount(withCascades) - SmokeSamplerCount, smokeLampBinding(reducedSamplerCount(withCascades), withCascades)));

			const std::array< const IntermediateRenderTarget *, 2 > reducedTargets{&m_reducedLightTarget, &m_reducedRangeTarget};

			const Vulkan::GPUProfiler::ScopedZone profilingZone{renderer.gpuProfiler(), commandBuffer, ClassId, "reduced"};

			IndirectPostProcessEffect::recordFullscreenPass(commandBuffer, *m_reducedFramebuffer, reducedTargets, *reduced.pipeline, *reduced.layout, reducedSet, nullptr, 0, renderer.bindlessTextureManager().descriptorSet());

			m_isReducedWritten = true;
		}

		/* ---- Bind and record. ---- */
		auto & cloudVariant = withCascades ? m_withCascades : m_withoutCascades;
		auto & combustionVariant = withCascades ? m_combustionWithCascades : m_combustionWithoutCascades;
		auto & variant = withCombustion ? combustionVariant : cloudVariant;
		auto & descriptorSet = *variant.perFrame[frameIndex];

		static_cast< void >(descriptorSet.writeCombinedImageSampler(0, inputColor));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(1, *context.depth));
		static_cast< void >(descriptorSet.writeCombinedImageSampler(2, *m_detailNoise.image, *m_detailNoise.view, *m_noiseSampler));

		uint32_t binding = 3;

		if ( withCascades )
		{
			if ( !writeCascades(context, descriptorSet, 3) )
			{
				return inputColor;
			}

			binding = 4;
		}

		if ( withCombustion )
		{
			static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, *m_flameNoise.image, *m_flameNoise.view, *m_noiseSampler));
			static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, *m_rampImage, *m_rampView, *m_rampSampler));
			static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, m_reducedLightTarget));
			static_cast< void >(descriptorSet.writeCombinedImageSampler(binding++, m_reducedRangeTarget));
			static_cast< void >(m_smokeLight.writeTo(descriptorSet, binding, smokeLampBinding(samplerCount(withCascades, true), withCascades)));

			binding += SmokeSamplerCount;
		}

		static_cast< void >(descriptorSet.writeUniformBufferObject(binding++, *m_frameUBOs[frameIndex]));

		if ( withCascades )
		{
			static_cast< void >(descriptorSet.writeUniformBufferObject(binding, *m_cascadeUBOs[frameIndex]));
		}

		if ( withCombustion && m_sparkDrawCount > 0 )
		{
			auto & sparksSet = *m_sparks.perFrame[frameIndex];

			static_cast< void >(sparksSet.writeCombinedImageSampler(0, *context.depth));
			static_cast< void >(sparksSet.writeCombinedImageSampler(1, *m_flameNoise.image, *m_flameNoise.view, *m_noiseSampler));
			static_cast< void >(sparksSet.writeCombinedImageSampler(2, *m_rampImage, *m_rampView, *m_rampSampler));
			static_cast< void >(sparksSet.writeUniformBufferObject(3, *m_frameUBOs[frameIndex]));
		}

		/* The sparks over the media, in the same pass: each one knows what the smoke in front of it lets through. */
		const auto drawOver = withCombustion && m_sparkDrawCount > 0 ? std::function< void () >{[this, &commandBuffer] { this->drawSparks(commandBuffer); }} : std::function< void () >{};

		const std::array< const IntermediateRenderTarget *, 2 > targets{&m_outputTarget, &m_transmittanceTarget};

		const Vulkan::GPUProfiler::ScopedZone profilingZone{renderer.gpuProfiler(), commandBuffer, ClassId, "full"};

		IndirectPostProcessEffect::recordFullscreenPass(
			commandBuffer,
			*m_framebuffer,
			targets,
			*variant.pipeline,
			*variant.layout,
			descriptorSet,
			nullptr,
			0,
			renderer.bindlessTextureManager().descriptorSet(),
			drawOver
		);

		if ( frame.isApart )
		{
			m_layerConsumer->setMediaLayer({.light = &m_outputTarget, .transmittance = &m_transmittanceTarget});

			return inputColor;
		}

		return m_outputTarget;
	}
}

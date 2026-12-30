/*
 * src/Scenes/Loaders/LoaderOptions.hpp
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
#include <functional>
#include <string>
#include <unordered_set>

/* Forward declarations. */
namespace EmEn::Scenes::Loaders
{
	struct MeshDescriptor;
}

namespace EmEn::Scenes::Loaders
{
	/**
	 * @brief Options that affect resource loading (shared by all loaders).
	 * @note flattenHierarchy is NOT here — it only affects scene building,
	 * not resource loading, and belongs in Scenes::SceneDataConsumer.
	 */
	struct EMEN_API LoaderOptions
	{
		std::unordered_set< std::string > excludedNodeNames;
		/**
		 * @brief Materials (by their name in the file) loaded as a binary CUTOUT (glTF alphaMode MASK) whatever their
		 * authored alpha mode, at their authored alphaCutoff (0.5 when the file gives none).
		 * @note For an asset that exported a COVERAGE mask (leaves, grilles: the alpha is a shape, not a transparency)
		 * as BLEND: translucent, such a material sorts per object, writes no depth and stays out of the G-buffer and of
		 * the deferred light resolve. The owner's call per asset — Sponza's cypress `LeafSpring` (2026-10-04).
		 * Honoured by the glTF loader.
		 */
		std::unordered_set< std::string > cutoutMaterialNames;
		/**
		 * @brief Materials (by their name in the file) loaded WITHOUT their emission (no emissive texture, no emissive
		 * colour), whatever the file says.
		 * @note For an asset whose emission is decoration, not light: a map whose "black" is a few levels above 0 emits
		 * them at the loader's photometric anchor (glTF: 2000 nits per unit), invisible by day, a coloured glow at
		 * night once the exposure opens. The owner's call per asset — Khronos' CarConcept, whose rims, mirrors and
		 * hardware emit its logo map (a near-black (4, 2, 4) background): magenta at night (2026-10-28).
		 * Honoured by the glTF loader.
		 */
		std::unordered_set< std::string > nonEmissiveMaterialNames;
		/**
		 * @brief Materials (by their name in the file) created for THIS load only, under perLoadKey, instead of being
		 * shared by every load of the file.
		 * @note For a material the caller DRIVES at runtime per object (a vehicle's brake light: its emissive strength):
		 * a loader creates every resource under a key derived from the file, so two loads of one file get the SAME
		 * material and a change on one object shows on every other. A material named here is created under that key
		 * followed by `@<perLoadKey>`, and so is every mesh resource that uses one (a mesh resource holds its
		 * materials); the geometry, the textures and every other material stay shared. The caller keeps its handles
		 * from onMeshLoaded (MeshDescriptor::materials: read their identity there, configure them once loaded).
		 * @note Ignored, with a warning, while perLoadKey is empty. Like every resource, these leave their stores once
		 * nothing uses them any more (Resources::Manager::unloadUnusedResources()).
		 * Honoured by the glTF loader.
		 */
		std::unordered_set< std::string > perLoadMaterialNames;
		/**
		 * @brief The clips (by the name the CLIP carries) that are played in a loop: each one is made to end where it starts, what separates its last key
		 * from its first one being spread over the whole clip (Base::Animation::closeLoop()).
		 * @note For a clip whose file does not close its loop: the character jumps at every turn. The rest clip of a Mixamo set ended
		 * 6 degrees away from its start (2026-12-30). Unity's import has it, clip by clip: Loop Pose.
		 * @note Never name a clip that goes somewhere on purpose, a turn or a travel that is wanted: it would come back to its start.
		 * One that ends over 45 degrees away is left as it is, with a warning. A name no clip carries is ignored.
		 * @note A clip is a shared resource: the options of the load that created it hold for every later one.
		 * Honoured by the glTF loader and by the FBX one, load() and loadAnimationClipsOnly().
		 */
		std::unordered_set< std::string > loopingClipNames;
		/** @brief The key of this load's own materials (perLoadMaterialNames): unique per object, e.g. its node's name. */
		std::string perLoadKey;
		/**
		 * @brief Optional per-mesh hook invoked right after a mesh's renderable, geometry
		 * and materials have been registered. Lets the caller patch the DESCRIPTOR in place
		 * (override geometry, swap a renderable, keep a handle).
		 * Called once per loaded mesh, in load order, before nodes are wired.
		 * @warning ⚠️ The materials, the geometry and the renderable of the descriptor are STILL BEING CREATED: the
		 * loaders create them through Resources::Container::getOrCreateResource(), which returns the resource at once
		 * and runs its creation function as a pool task. Read their identity here, never configure them — a setter
		 * called from this hook races the creation function, and a material refuses most of them once created. What a
		 * material needs at its creation is a declarative option of this structure (environmentReflectionIntensity,
		 * forceDoubleSided, cutoutMaterialNames, nonEmissiveMaterialNames), applied by the creation function itself.
		 */
		std::function< void (MeshDescriptor &) > onMeshLoaded;
		/**
		 * @brief The triangle count from which a mesh gets a level-of-detail chain (generateLevelsOfDetail).
		 */
		uint32_t levelOfDetailMinimumTriangles{20000};
		/**
		 * @brief Resolves references, payloads, inherits and variants in addition to sublayers.
		 *
		 * @note USD-only. Sublayer composition alone yields a stage's own geometry; anything
		 * pulled in by a REFERENCE — a PointInstancer's prototypes, typically — needs this.
		 *
		 * ⚠️ It is off by default because the cost is unbounded: on the whole Intel Jungle Ruins
		 * stage it was measured at 24 minutes and 15 GB resident, still growing linearly when it
		 * was killed. Enable it per ELEMENT, never on a full stage, until deferred loading exists.
		 */
		bool resolveReferences{false};
		/**
		 * @brief Builds a chain of simplified levels (Base::VertexFactory::simplifyShape, meshoptimizer) for every mesh of
		 * at least levelOfDetailMinimumTriangles, drawn as a MultiLayerMeshResource the view selects from by distance.
		 *
		 * @note USD only for now (owner, 2026-10-04: the engine's own techniques for a loaded scene's vegetation). Off by
		 * default: it costs load time, and an asset that carries its own levels does not need it. Up to 3 levels, each
		 * about a quarter of the previous one; foliage the quadric pass cannot reduce falls back to the "sloppy" one.
		 */
		bool generateLevelsOfDetail{false};
		bool skipSkinning{false};

		/**
		 * @brief Forces every material part of the loaded model to render
		 * double-sided (back-face culling disabled, CullingMode::None),
		 * regardless of what the asset declares. OR-ed with the per-material
		 * asset flag (glTF doubleSided / FBX ufbx double_sided feature).
		 *
		 * Use for assets whose format/exporter cannot carry a double-sided
		 * flag the loader can read - e.g. Mixamo FBX rigs, which ship plain
		 * FbxSurfacePhong materials; ufbx only surfaces double_sided for
		 * glTF-style materials, so these models always import single-sided
		 * and thin shells (inner armor, cloth) show see-through holes.
		 *
		 * @note Two-sided lighting is already handled engine-side (back-face
		 * shading normals are flipped), so enabling this yields correctly lit
		 * back-faces, not inward-lit ones.
		 */
		bool forceDoubleSided{false};
		/**
		 * @brief Strips the translation track of every root joint from animation
		 * clips produced by `loadAnimationClipsOnly`. Rotation and scale tracks
		 * are kept intact, and non-root joints are not touched.
		 *
		 * Mixamo (and many other DCC) per-action FBX clips bake forward
		 * locomotion into the root bone — the model physically translates
		 * meters during the clip. When the actor's displacement is also driven
		 * by gameplay code (physics force, navmesh, etc.), the two motions
		 * stack and the model snaps backward at every loop boundary. Enabling
		 * this flag turns Mixamo locomotion clips into "in-place" clips at
		 * load time without re-exporting from the DCC.
		 *
		 * @note Has no effect on `load()` (full-pipeline import) — only on
		 * `loadAnimationClipsOnly()`. Tracked TODO: a future "root-motion
		 * mode" will instead extract the root delta and feed it to the actor
		 * as actual displacement (foot-planting, no sliding) — see
		 * `dependencies/emeraude-engine/docs/` and the engine TODO list.
		 */
		bool stripRootMotion{false};
		/**
		 * @brief Uniform scale applied at load time, coherently across the
		 * full skinned-mesh pipeline: vertex positions, joint local
		 * translations, inverse bind matrix translation columns, and
		 * animation translation keyframes (both in `load()` embedded clips
		 * and `loadAnimationClipsOnly()` external clips). Rotations and
		 * scales of joint TRS, plus the per-vertex influence weights, are
		 * never touched.
		 *
		 * The scale must be passed identically to BOTH the rig load and
		 * every subsequent `loadAnimationClipsOnly()` call against that rig
		 * — otherwise animation keyframes would describe translations in a
		 * different unit than the scaled bind pose, and joints would snap
		 * to wrong positions at every keyframe (visual: the rig would
		 * collapse on the first animated frame).
		 *
		 * Default `1.0F` is a no-op. Set `< 1.0` to shrink, `> 1.0` to
		 * enlarge. Also propagates to the bounding box of the produced
		 * renderables, so collision shapes derived from the bbox reflect
		 * the scaled size automatically.
		 */
		float uniformScale{1.0F};
		/**
		 * @brief Intensity of the environment (image-based) specular reflection given to every
		 * material the loader produces. `0.0F` disables it entirely.
		 *
		 * ⚠️ Default `0.0F` — OFF, opt-in per asset (owner decision, Aug 2026). The environment
		 * cubemap is UNOCCLUDED and its sample is scaled to the sky's ABSOLUTE luminance
		 * (`LightGenerator::reflectionIntensity()` × environmentLuminance): any smooth dielectric
		 * or metal INDOORS mirrors the outdoor sky/vegetation at full photometric brightness even
		 * in shade — measured on Sponza (glass roughness 0, metal doors metalness 0.88): glowing
		 * green panels in a dark corridor. Until reflections are occluded (local probes /
		 * specular occlusion — separate work), only scenes whose materials actually SEE the
		 * environment should enable this (e.g. an object showcase like DamagedHelmet passes 1.0F).
		 *
		 * When enabled it feeds TWO channels at once:
		 * 1. the IBL specular sampled from the scene's environment cubemap;
		 * 2. the REFLECTIVITY published to the material-properties G-buffer, which SSR and RTR read.
		 *    See `LightGenerator::materialPropertiesExpression()`: declaring a reflection promotes
		 *    the material from priority 3 (`metalness * (1 - roughness)`, which collapses to ~0 on a
		 *    rough surface) to priority 2 (`max(iblIntensity * (1 - roughness), metalness)`, where
		 *    metal keeps a high reflectivity whatever its roughness). A rough metal asset with the
		 *    option off therefore gets NEITHER image-based specular NOR screen-space/ray-traced
		 *    reflections — that trade-off is the price of the missing occlusion, not a bug.
		 *
		 * @note Applied by the material's CREATION FUNCTION (a pool task), before the material is created: a material
		 * takes no reflection component afterwards, and nothing else may write a material being created (never a
		 * setter called from onMeshLoaded). Honoured by the glTF loader and, since 2026-11-15, by the FBX loader.
		 */
		float environmentReflectionIntensity{0.0F};
	};
}

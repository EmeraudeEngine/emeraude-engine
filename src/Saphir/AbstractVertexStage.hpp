/*
 * src/Saphir/AbstractVertexStage.hpp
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

/* STL inclusions. */
#include <cstdint>
#include <iosfwd>
#include <iterator> // IWYU pragma: keep (std::pair: IWYU adds then removes it across the TUs, libstdc++ mapping)
#include <set>
#include <string>
#include <utility>
#include <vector>

/* Local inclusions for inheritances. */
#include "AbstractShader.hpp"

/* Local inclusions for usages. */
#include "Declaration/InputAttribute.hpp"
#include "Declaration/OutputBlock.hpp"
#include "Declaration/StageOutput.hpp"
#include "Saphir/Declaration/Function.hpp"

/* Forward declarations. */
namespace EmEn::Graphics
{
	enum class VertexAttributeType : std::uint8_t;
}

namespace EmEn::Saphir::Generator
{
	class Abstract;
}

namespace EmEn::Saphir
{
	/**
	 * @brief Defines the scope of a synthesized variable.
	 * @version 0.9.54
	 */
	enum class VariableScope : uint8_t
	{
		/** @brief The variable is only used in the current shader. */
		Local,
		/** @brief The variable is only an output for the next stage. */
		ToNextStage,
		/** @brief The variable is used in the shader and an output for the next stage. */
		Both
	};

	/**
	 * @brief The PER-VERTEX stage feeding the rasterizer: what the vertex shader and the mesh shader share.
	 * @note It holds the whole synthesis machinery — requestSynthesizeInstruction() and the ~20 synthetic
	 * variables (positions in every space, tangent frames, texture coordinates, velocity clip positions),
	 * the model-matrix sources and the displacement chain (skinning, wind, heightfield). The material, light
	 * and shadow generators address THIS type, never a concrete stage, so they serve both pipelines
	 * (owner decision, 2026-09-22). A concrete stage decides only how its per-vertex values reach the next
	 * stage.
	 * @note Generates GLSL for the single, per-fragment Cook-Torrance lighting model; there is
	 * no shader-quality tier here — the render-distance-driven "high quality" decision lives in
	 * Generator::Abstract (HighQualityEnabled) and only affects the fragment shader.
	 * @extends EmEn::Saphir::AbstractShader The base class of every shader type.
	 * @version 0.9.54
	 */
	class AbstractVertexStage : public AbstractShader
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"VertexStage"};

			/** @brief Extends declaration from base class. */
			using AbstractShader::declare;

			/**
			 * @brief Declares a vertex attribute to be used in a vertex shader.
			 * @note Re-declaring an already-present attribute is a silent no-op: the
			 * name, location and GLSL type are all derived from the VertexAttributeType,
			 * so a duplicate is byte-identical and harmless. Composable shader generators
			 * (the synthesize and TBN helpers) declare the attributes they consume independently
			 * and rely on this de-duplication.
			 * @param declaration A reference to a shader input attribute.
			 * @return bool
			 */
			bool declare (const Declaration::InputAttribute & declaration) noexcept;

			/**
			 * @brief Declares a stage output variable to be used in the shader.
			 * @note Unlike declare(const Declaration::InputAttribute &), re-declaring a stage
			 * output with an already-used name is NOT a silent no-op: it logs a warning and
			 * keeps the first declaration, since two different names can legitimately collide
			 * only through a caller mistake.
			 * @param declaration A reference to a ShaderStageOutput.
			 * @return bool
			 */
			bool declare (const Declaration::StageOutput & declaration) noexcept;

			/**
			 * @brief Declares an output block to be used in the shader.
			 * @note A re-declaration sharing the same instance name is NOT a silent no-op: it
			 * logs a warning and keeps the first declaration.
			 * @param declaration A reference to an OutputBlock.
			 * @return bool
			 */
			bool declare (const Declaration::OutputBlock & declaration) noexcept;

			/**
			 * @brief Returns the list of input attribute declarations.
			 * @return const std::vector< Declaration::InputAttribute > &
			 */
			[[nodiscard]]
			const std::vector< Declaration::InputAttribute > &
			inputAttributes () const noexcept
			{
				return m_inputAttributes;
			}

			/**
			 * @brief Returns the list of stage output declarations.
			 * @return const std::vector< Declaration::StageOutput > &
			 */
			[[nodiscard]]
			const std::vector< Declaration::StageOutput > &
			stageOutputs () const noexcept
			{
				return m_stageOutputs;
			}

			/**
			 * @brief Returns the list of output block declarations.
			 * @return const std::vector< Declaration::OutputBlock > &
			 */
			[[nodiscard]]
			const std::vector< Declaration::OutputBlock > &
			outputBlocks () const noexcept
			{
				return m_outputBlocks;
			}

			/**
			 * @brief Requests to synthesize an instruction in the vertex shader.
			 * @warning This function is recursive for the variable "PositionTextureSpace".
			 * @param variableName The variable name to synthesize. This should be a key from Keys::ShaderVariables namespace.
			 * @param scope Set the variable scope in the vertex shader. Default VariableScope::ToNextStage.
			 * @return bool
			 */
			bool requestSynthesizeInstruction (const char * variableName, VariableScope scope = VariableScope::ToNextStage) noexcept;

			/**
			 * @brief Returns a list of requested vertex attributes in the shader.
			 * @return const std::set< Graphics::VertexAttributeType > &
			 */
			[[nodiscard]]
			const std::set< Graphics::VertexAttributeType > &
			vertexAttributes () const noexcept
			{
				return m_vertexAttributes;
			}

			/**
			 * @brief Sets the vertex shader uses instancing.
			 */
			void
			enableInstancing () noexcept
			{
				m_instancingEnabled = true;
			}

			/**
			 * @brief Returns whether the vertex shader is using instancing.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInstancingEnabled () const noexcept
			{
				return m_instancingEnabled;
			}

			/**
			 * @brief Enables the need of advanced matrices (for lighting or reflection).
			 */
			void
			enableAdvancedMatrices () noexcept
			{
				m_advancedMatricesEnabled = true;
			}

			/**
			 * @brief Returns whether the advances matrices are enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isAdvancedMatricesEnabled () const noexcept
			{
				return m_advancedMatricesEnabled;
			}

			/**
			 * @brief Enables bill boarding render.
			 */
			void
			enableBillBoarding () noexcept
			{
				m_billBoardingEnabled = true;
			}

			/**
			 * @brief Returns whether the vertex shader is rendering bill boards.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBillBoardingEnabled () const noexcept
			{
				return m_billBoardingEnabled;
			}

			/**
			 * @brief Makes the bill boards UPRIGHT: they turn toward the camera around the world's vertical only
			 * (Renderable::Abstract::isUprightSprite()). Meaningful with enableBillBoarding().
			 */
			void
			enableUprightBillBoarding () noexcept
			{
				m_uprightBillBoardingEnabled = true;
			}

			/**
			 * @brief Returns whether the bill boards are upright.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUprightBillBoardingEnabled () const noexcept
			{
				return m_uprightBillBoardingEnabled;
			}

			/**
			 * @brief Enables cubemap rendering mode (multiview with gl_ViewIndex).
			 */
			void
			enableCubemapMode () noexcept
			{
				m_cubemapModeEnabled = true;
			}

			/**
			 * @brief Returns whether the vertex shader is in cubemap rendering mode.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCubemapModeEnabled () const noexcept
			{
				return m_cubemapModeEnabled;
			}

			/**
			 * @brief Enables CSM (Cascaded Shadow Map) rendering mode.
			 * @note CSM mode selects the cascade view-projection matrix with the cascade index pushed by its pass (one single-view pass per cascade).
			 */
			void
			enableCSMMode () noexcept
			{
				m_csmModeEnabled = true;
			}

			/**
			 * @brief Returns whether the vertex shader is in CSM rendering mode.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isCSMModeEnabled () const noexcept
			{
				return m_csmModeEnabled;
			}

			/**
			 * @brief Makes a classic 2D depth pass read its view-projection matrix in the view's uniform block, the model
			 * matrix being pushed alone: the form of a cubemap and of a cascaded shadow map.
			 * @note For a depth-only program whose fragment stage needs a world-space position or vector (the cutout of a
			 * material written in a file that requires "WorldPosition" or "WorldNormal"): the classic form pushes the
			 * model-view-projection matrix already multiplied, which holds no model matrix. The view's block must be
			 * declared, and its set bound (Generator::ShadowCasting does both).
			 * @pre A unique instance on the pushed-matrix path: never instanced, never on the instance-transforms SSBO,
			 * never a cubemap nor a cascaded shadow map, never the infinity view (the block holds the regular view).
			 */
			void
			enableViewProjectionFromViewBlock () noexcept
			{
				m_viewProjectionFromViewBlockEnabled = true;
			}

			/**
			 * @brief Returns whether the view-projection matrix is read in the 2D view block.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isViewProjectionFromViewBlockEnabled () const noexcept
			{
				return m_viewProjectionFromViewBlockEnabled;
			}

			/**
			 * @brief Enables the InstanceTransforms SSBO as the model matrix source.
			 * @note The model matrix is read from the scene InstanceTransforms SSBO entry
			 * indexed by gl_InstanceIndex (== the firstInstance draw parameter — this path
			 * always draws with instanceCount = 1, so no shaderDrawParameters feature is
			 * required, contrary to gl_BaseInstance).
			 */
			void
			enableInstanceTransforms () noexcept
			{
				m_instanceTransformsEnabled = true;
			}

			/**
			 * @brief Returns whether the InstanceTransforms SSBO is the model matrix source.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInstanceTransformsEnabled () const noexcept
			{
				return m_instanceTransformsEnabled;
			}

			/**
			 * @brief Enables the infinity-view mode: the velocity outputs read the previous
			 * INFINITY view-projection from the InstanceTransforms header.
			 * @note The infinity view drops the camera translation. Mixing it with the regular
			 * previous view-projection yields a velocity wrong by that translation, which does
			 * NOT cancel on a static camera (it is a structural, not a temporal, mismatch).
			 */
			void
			enableInfinityView () noexcept
			{
				m_infinityViewEnabled = true;
			}

			/**
			 * @brief Returns whether the infinity-view mode is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInfinityViewEnabled () const noexcept
			{
				return m_infinityViewEnabled;
			}

			/**
			 * @brief Returns whether the matrix push constant block carries the TAA sub-pixel
			 * projection jitter, i.e. whether gl_Position must be offset by it in this shader.
			 * @note MUST mirror Generator::Abstract::declareMatrixPushConstantBlock(): the
			 * ProjectionJitter member exists in the instanced and InstanceTransforms blocks only.
			 * Cubemap/CSM targets are excluded because no jitter is pushed for them (the frame index is; their
			 * view-projection comes from the view UBO, indexed by gl_ViewIndex or the pushed cascade index), and the
			 * push-constant-only fallbacks are excluded because they keep the jitter baked in
			 * their CPU-computed matrices — none of them outputs a velocity.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isProjectionJitterPushed () const noexcept
			{
				if ( m_cubemapModeEnabled || m_csmModeEnabled || m_viewProjectionFromViewBlockEnabled )
				{
					return false;
				}

				return m_instancingEnabled || m_instanceTransformsEnabled;
			}

			/**
			 * @brief Enables the instanced motion history mode: the per-instance VBO carries
			 * the previous model matrix (+4 vec4 attribute slots after the normal matrix).
			 * @note Affects the vertex buffer format stride even when the shader does not
			 * consume the attribute (jumped over).
			 */
			void
			enableInstanceMotionHistory () noexcept
			{
				m_instanceMotionHistoryEnabled = true;
			}

			/**
			 * @brief Returns whether the instanced motion history mode is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInstanceMotionHistoryEnabled () const noexcept
			{
				return m_instanceMotionHistoryEnabled;
			}

			/**
			 * @brief Returns the GLSL expression holding the object-space vertex position.
			 * @note ⚠️ Every consumer goes through here rather than spelling out the ternary itself.
			 * There were NINE copies of "m_skinningEnabled ? skinnedPosition : position" before the
			 * wind was added; a displacement stage is learnt once now, not nine times.
			 * @return const char *
			 */
			[[nodiscard]]
			const char * vertexPositionExpression () const noexcept;

			/**
			 * @brief Gives the GLSL expression of this stage's model-view-projection matrix, whatever path builds it
			 * (the pushed matrix, or the local one prepared for instancing, the instance-transforms SSBO, the
			 * advanced matrices, a cubemap or the cascades).
			 * @note ⚠️ The ONE place that chooses it: synthesizeVertexPositionInScreenSpace() and a generator that
			 * projects more than the vertex (TBNSpaceRendering, its tangent frame) both go through here. The TBN view
			 * spelled its own and broke when the view-projection matrix left the view block for the push constants.
			 * @param expression A reference to the string receiving the expression.
			 * @return bool False when the local matrix cannot be prepared (its declarations report why).
			 */
			[[nodiscard]]
			bool modelViewProjectionMatrixExpression (std::string & expression) noexcept;

			/**
			 * @brief Returns the GLSL expression holding the object-space vertex position of the
			 * PREVIOUS frame, for the motion-vector pass.
			 * @return const char *
			 */
			[[nodiscard]]
			const char * previousVertexPositionExpression () const noexcept;

			/**
			 * @brief Enables the vegetation wind displacement in the vertex stage.
			 * @note The displacement chain is skinning -> wind -> every consumer. It reads the four
			 * vertex colour channels the tree skinner fills (R trunk bend, G branch bend, B flutter
			 * phase, A baked occlusion) and the per-frame wind state in the instance-transforms SSBO
			 * header.
			 * @warning ⚠️ It needs the instance transforms: without them the SSBO holding the wind
			 * state is not even declared, and the request is ignored.
			 */
			void
			enableVegetationWind () noexcept
			{
				m_vegetationWindEnabled = true;
			}

			/**
			 * @brief Returns whether the vegetation wind displacement is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVegetationWindEnabled () const noexcept
			{
				return m_vegetationWindEnabled;
			}

			/** @brief The GLSL function a material's displacement is: the stage calls it, the material's supplied code defines it. */
			static constexpr auto DisplaceFunction{"emDisplace"};

			/**
			 * @brief Enables the displacement of the vertex by its material: the last link of the chain, skinning -> wind ->
			 * material -> every consumer (the scene, the shadow maps, the previous position of the motion vectors).
			 * @note The stage calls, at the top of main() and in OBJECT space:
			 * @code
			 * void emDisplace (in vec3 position, in vec3 normal, in vec2 uv, in vec4 vertexColor, in mat4 modelMatrix,
			 *                  in float time, out vec3 displacedPosition, out vec3 displacedNormal);
			 * @endcode
			 * once with the current position, model matrix and time, and once more with the previous ones when the motion
			 * vectors are written. The tangent and the binormal follow the normal it gives (Gram-Schmidt); a null normal keeps
			 * the one of the geometry.
			 * @pre The supplied code of the stage (setSuppliedCode()) defines DisplaceFunction with that signature.
			 * @pre The geometry has normals; with @p readsTextureCoordinates, primary texture coordinates; with
			 * @p readsVertexColor, vertex colors.
			 * @pre @p time and @p previousTime name what the stage declares (the view's block), or are empty.
			 * @warning A heightfield, an imposter, a beam, a path and a billboard have a position of their own: the generation
			 * of the stage fails for them.
			 * @param time The GLSL expression of the time, in seconds. Empty: 0.
			 * @param previousTime The GLSL expression of the time of the previous frame. Empty: 0.
			 * @param readsTextureCoordinates Whether 'uv' is the primary texture coordinates (else zero).
			 * @param readsVertexColor Whether 'vertexColor' is the vertex color (else white).
			 */
			void
			enableMaterialDisplacement (std::string time, std::string previousTime, bool readsTextureCoordinates, bool readsVertexColor) noexcept
			{
				m_displacementTime = std::move(time);
				m_previousDisplacementTime = std::move(previousTime);
				m_displacementReadsTextureCoordinates = readsTextureCoordinates;
				m_displacementReadsVertexColor = readsVertexColor;
				m_materialDisplacementEnabled = true;
			}

			/**
			 * @brief Returns whether the material displaces the vertex.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isMaterialDisplacementEnabled () const noexcept
			{
				return m_materialDisplacementEnabled;
			}

			/**
			 * @brief Enables the leaf FLUTTER on top of the wind: this stage draws the renderable's foliage layer.
			 * @note The flutter is weighted by the card's V (1 at the petiole, 0 at the tip: TreeSkinner's leaf cards), so
			 * it never pulls a petiole off its twig; its phase comes from the position. Only meaningful with the wind.
			 */
			void
			enableVegetationFlutter () noexcept
			{
				m_vegetationFlutterEnabled = true;
			}

			/**
			 * @brief Returns whether the leaf flutter is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVegetationFlutterEnabled () const noexcept
			{
				return m_vegetationFlutterEnabled;
			}

			/**
			 * @brief Enables the HEIGHTFIELD surface: the vertex is a point of a shared flat patch, placed
			 * by the per-node push constants and displaced by the height clipmap
			 * (Graphics::Geometry::HeightfieldSurface).
			 * @note The patch buffer holds positions only: the normal, the tangent frame and the primary
			 * texture coordinates are SYNTHESIZED here and every consumer reads them through
			 * vertexFrameExpression() — no normal, tangent, binormal or UV attribute is declared. The
			 * geomorph of Strugar's CDLOD collapses the odd vertices of a node onto the next level's
			 * lattice over the last part of its range, and the height blends from the node's clip level
			 * to the next one with the SAME factor, so a fully morphed vertex reads what the coarser
			 * neighbour reads.
			 * @warning ⚠️ The patch's object space IS the world (a heightfield answers ground levels in
			 * world coordinates): the node origin and the camera are pushed in world coordinates.
			 */
			void
			enableHeightfieldSurface () noexcept
			{
				m_heightfieldSurfaceEnabled = true;
			}

			/**
			 * @brief Turns the geometry into an octahedral IMPOSTER billboard: a quad whose vertices, in [-1, 1]² on
			 * x and y, are placed in object space facing the eye, around the object's bounding sphere.
			 * @note The billboard is built in OBJECT space — the eye brought back through the inverse model matrix —
			 * so the standard matrices, the velocity and the tangent frame downstream all apply unchanged; the
			 * position and the frame are read through vertexPositionExpression()/vertexFrameExpression() like the
			 * heightfield's. The stage also picks the three atlas views around the direction to the eye (the
			 * hemi-octahedral lattice, Saphir `ImposterGLSL.hpp`) and outputs, for the fragment: their flat cells and
			 * weights, the fragment's atlas coordinates in each of them, the billboard frame and its relief axis (ShaderVariable::
			 * Imposter*). The frame is imposterCellFrame() of the direction to the eye: the view the atlas holds. The relief axis
			 * is one radius toward the eye, in world space: the atlas says how many the object stands in front of the card.
			 * @note In a shadow pass the eye is the LIGHT (viewpointExpression()): the card faces it and shows the views the
			 * atlas holds from there, so the shadow has the outline of the object seen by the light.
			 * @pre The view's uniform block is declared in this stage.
			 * @note Exclusive with skinning, the vegetation wind and a heightfield surface.
			 * @param boundsExpression A GLSL vec4 expression: the bounding sphere (centre.xyz, radius), object space.
			 * @param gridExpression A GLSL vec4 expression whose x is the number of views per side.
			 * @param shadowPass For a shadow pass, which writes the depth of the relief from one view drawn at random: outputs how far
			 * the card stands in front of the plane of each view (ShaderVariable::ImposterViewTilts) and, but in a cubemap whose
			 * depth is a distance, what one radius of relief adds to the clip-space z and w (ShaderVariable::ImposterReliefDepth).
			 * Default false.
			 */
			void
			enableImposterBillboarding (std::string boundsExpression, std::string gridExpression, bool shadowPass = false) noexcept
			{
				m_imposterBoundsExpression = std::move(boundsExpression);
				m_imposterGridExpression = std::move(gridExpression);
				m_imposterBillboardEnabled = true;
				m_imposterShadowPassEnabled = shadowPass;
			}

			/**
			 * @brief Draws the card of the imposter with the depth of the front of its bounding sphere, where it stands on the screen.
			 * @note For a fragment stage which writes the depth of what the card shows (FragmentShader::enableFartherDepth()): it is
			 * never nearer than the front of the sphere, whatever the relief. Only the depth moves: the positions the
			 * shaders read, the motion and the outline on the screen are the card's.
			 */
			void
			enableImposterFrontDepth () noexcept
			{
				m_imposterFrontDepthEnabled = true;
			}

			/**
			 * @brief Returns whether the imposter billboard is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isImposterBillboardingEnabled () const noexcept
			{
				return m_imposterBillboardEnabled;
			}

			/**
			 * @brief Turns the stage into a BEAM RIBBON (a laser, an electric arc), built by VERTEX PULLING: each vertex
			 * reads the beam's stations from the path SSBO (no vertex attribute), is placed on the curve — displaced by the
			 * arc noise along the station's frame — then across it, facing the eye (Saphir `BeamGLSL.hpp`).
			 * @note The previous position rebuilds the ribbon from the PREVIOUS stations, the previous model matrix and the
			 * previous scene time, so a moving or re-striking beam reports its real velocity. The clock is the scene time
			 * pair of the instance-transforms header (`windTimes.xy`).
			 * @note Must be switched on BEFORE the velocity synthesis (Material::Interface::prepareVertexStage()).
			 * Exclusive with skinning, the vegetation wind, a heightfield surface, the imposter billboard and the path
			 * ribbon; the instance-transforms SSBO path only (never instanced, cubemap nor CSM).
			 * @param shapeExpression A GLSL vec4 expression: (half width, arc amplitude, arc frequency, octaves).
			 * @param motionExpression A GLSL vec4 expression: (seed, re-strike rate in Hz, drift, unused).
			 */
			void
			enableBeamRibbon (std::string shapeExpression, std::string motionExpression) noexcept
			{
				m_beamShapeExpression = std::move(shapeExpression);
				m_beamMotionExpression = std::move(motionExpression);
				m_beamRibbonEnabled = true;
			}

			/**
			 * @brief Returns whether the beam ribbon is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isBeamRibbonEnabled () const noexcept
			{
				return m_beamRibbonEnabled;
			}

			/**
			 * @brief Builds every vertex of a PATH ribbon by vertex pulling (Saphir PathGLSL): no vertex attribute, the
			 * points read from the scene's path SSBO through the instance slot's directory entry.
			 * @note Must be switched on BEFORE the velocity synthesis (Material::Interface::prepareVertexStage()).
			 * Needs the instance-transforms SSBO path (the directory is indexed by the instance slot): a program without
			 * it (instanced, cubemap, CSM) refuses the ribbon. Exclusive with every other vertex source.
			 * @param styleExpression A GLSL vec4 expression: (half width, 1 if in pixels, 1 if round, miter limit).
			 * @param placementExpression A GLSL vec4 expression: (depth offset toward the eye in world units, the up vector
			 * of a flat ribbon in the entity's space — zero = facing the eye).
			 */
			void
			enablePathRibbon (std::string styleExpression, std::string placementExpression) noexcept
			{
				m_pathStyleExpression = std::move(styleExpression);
				m_pathPlacementExpression = std::move(placementExpression);
				m_pathRibbonEnabled = true;
			}

			/**
			 * @brief Returns whether the path ribbon is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPathRibbonEnabled () const noexcept
			{
				return m_pathRibbonEnabled;
			}

			/**
			 * @brief Returns whether the heightfield surface is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isHeightfieldSurfaceEnabled () const noexcept
			{
				return m_heightfieldSurfaceEnabled;
			}

			/**
			 * @brief Turns the heightfield surface into an OCEAN (Geometry::OceanSurface): the same CDLOD patch, node push
			 * constants and geomorph as a terrain, on an infinite plane, displaced by the FFT cascades
			 * (Graphics::OceanWaves) instead of lifted from a clipmap. The same hfPosition / hfNormal / hfTangent /
			 * hfBinormal / hfTextureCoordinates, the same per-pixel frame — fed with the UNDISPLACED lattice XZ, which is
			 * what the cascades are indexed by.
			 * @note Implies enableHeightfieldSurface().
			 */
			void
			enableOceanSurface () noexcept
			{
				m_heightfieldSurfaceEnabled = true;
				m_oceanSurfaceEnabled = true;
			}

			/**
			 * @brief Returns whether the heightfield surface is an ocean.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isOceanSurfaceEnabled () const noexcept
			{
				return m_oceanSurfaceEnabled;
			}

			/**
			 * @brief Declares that the stage stands on a heightfield it does not BUILD: a mesh-shading detail
			 * surface over a terrain (engine item mesh-shading-surface-on-heightfield). The stage's own source
			 * places the vertices and defines `hfPosition`; the CDLOD vertex program (node, geomorph) is NOT
			 * emitted, and the stage takes no heightfield push constant.
			 * @note Exclusive with enableHeightfieldSurface(). With enableHeightfieldPixelFrame(), the per-pixel
			 * frame outputs are written from the stage's `hfPosition`.
			 */
			void
			enableHeightfieldBase () noexcept
			{
				m_heightfieldBaseEnabled = true;
			}

			/**
			 * @brief Returns whether the stage stands on a heightfield it does not build.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isHeightfieldBaseEnabled () const noexcept
			{
				return m_heightfieldBaseEnabled;
			}

			/**
			 * @brief Returns whether the stage hands the fragment stage a heightfield per-pixel frame.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			providesHeightfieldPixelFrame () const noexcept
			{
				return m_heightfieldPixelFrameEnabled && (m_heightfieldSurfaceEnabled || m_heightfieldBaseEnabled);
			}

			/**
			 * @brief Hands the fragment stage what it needs to rebuild the surface frame PER PIXEL: the
			 * world XZ, and the flat rotations the vertex stage applies to a surface vector (object to
			 * world, and the normal matrix, object to view).
			 * @note Only with enableHeightfieldSurface() or enableHeightfieldBase(). The fragment side is
			 * FragmentShader::enableHeightfieldPixelFrame().
			 */
			void
			enableHeightfieldPixelFrame () noexcept
			{
				m_heightfieldPixelFrameEnabled = true;
			}

			/**
			 * @brief Returns the GLSL expression holding the object-space tangent, binormal or normal of the vertex.
			 * @note ⚠️ The ONE place those expressions are spelled: skinned vectors, synthesized heightfield
			 * vectors or the raw attributes. There were seven copies of the skinning ternary before the
			 * heightfield was added.
			 * @param vectorType Tangent, Binormal or Normal.
			 * @return const char * Null for any other attribute.
			 */
			[[nodiscard]]
			const char * vertexFrameExpression (Graphics::VertexAttributeType vectorType) const noexcept;

			/**
			 * @brief Enables skeletal skinning in this vertex shader.
			 */
			void
			enableSkinning () noexcept
			{
				m_skinningEnabled = true;
			}

			/**
			 * @brief Returns whether skeletal skinning is enabled.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isSkinningEnabled () const noexcept
			{
				return m_skinningEnabled;
			}

		protected:

			/**
			 * @brief Constructs a per-vertex stage.
			 * @param name The name of the shader for identification [std::move].
			 * @param GLSLVersion A reference to a string [std::move].
			 * @param GLSLProfile A reference to a string [std::move].
			 */
			AbstractVertexStage (std::string name, std::string GLSLVersion, std::string GLSLProfile) noexcept
				: AbstractShader{std::move(name), std::move(GLSLVersion), std::move(GLSLProfile)}
			{

			}

			/**
			 * @brief Generates everything the stages share: the synthesized instructions and the displacement
			 * chain (heightfield, skinning, wind) into the main() instruction strings. It does NOT declare the
			 * vertex inputs nor the outputs: that is the concrete stage's part (plain `in`/`out` for a vertex shader,
			 * per-vertex arrays for a mesh shader).
			 * @param generator A reference to the generator.
			 * @param topInstructions The top instructions of main().
			 * @param outputInstructions The output instructions of main().
			 * @return bool
			 */
			[[nodiscard]]
			bool generatePerVertexCode (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept;

			/**
			 * @brief Names the variable the clip-space position is written to.
			 * @note `gl_Position` for a vertex shader (the default); a mesh shader writes a local it copies into
			 * `gl_MeshVerticesEXT[i].gl_Position`, since a built-in of that name does not exist there.
			 * @param variable A static string.
			 */
			void
			setPositionOutput (const char * variable) noexcept
			{
				m_positionOutput = variable;
			}

			/**
			 * @brief Names the GLSL expression that indexes the InstanceTransforms SSBO.
			 * @note `gl_InstanceIndex` for a vertex shader (the default, == firstInstance); a mesh shader has no
			 * instance index and supplies its own (a push constant).
			 * @param expression A static string.
			 */
			void
			setInstanceIndexExpression (const char * expression) noexcept
			{
				m_instanceIndexExpression = expression;
			}

		private:

			/**
			 * @brief Returns the GLSL block displacing the vertex by the wind, prefixed to main().
			 * @param baseExpression The expression the displacement starts from.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string generateVegetationWindCode (const char * baseExpression) const noexcept;

			/**
			 * @brief Returns the GLSL block displacing the vertex by its material, put after the skinning and the wind.
			 * @pre m_vertexAttributes is complete (generateMainUniqueInstructions() ran), the normal declared.
			 * @param modelMatrix The expression of the model matrix, usable at the top of main().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string generateMaterialDisplacementCode (const std::string & modelMatrix) const noexcept;

			/**
			 * @brief Returns the GLSL block placing and displacing a heightfield vertex, prefixed to main().
			 * @return std::string
			 */
			[[nodiscard]]
			std::string generateHeightfieldSurfaceCode () const noexcept;

			/**
			 * @brief Returns the view-projection matrix of a pass which draws in one view only: the camera's, the light's or the
			 * cascade's, as a GLSL mat4 expression.
			 * @pre The view's uniform block is declared in this stage, and the pass does not draw in a cubemap.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string viewProjectionExpression () const noexcept;

			/**
			 * @brief Returns the point the view looks from, as a GLSL vec4 in world space: the eye with w = 1, or, with w = 0, the
			 * unnormalized direction TOWARD the viewer when the view is orthographic (a directional light, a cascade).
			 * @note What faces the viewer takes it from here, so that it faces the LIGHT in a shadow pass.
			 * @pre The view's uniform block is declared in this stage.
			 * @return std::string
			 */
			[[nodiscard]]
			std::string viewpointExpression () const noexcept;

			/**
			 * @brief Registers the imposter billboard block as a unique preparation, AFTER the model matrix it reads,
			 * and declares its stage outputs (enableImposterBillboarding()).
			 * @param generator A reference to the shader generator.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareImposterBillboard (Generator::Abstract & generator) noexcept;

			/**
			 * @brief Registers the beam ribbon block as a unique preparation, AFTER the model matrix it reads, and
			 * declares its stage outputs (enableBeamRibbon()).
			 * @param generator A reference to the shader generator.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareBeamRibbon (Generator::Abstract & generator) noexcept;

			/**
			 * @brief Registers the path ribbon block as a unique preparation, AFTER the model matrix it reads, declares the
			 * path SSBO blocks, the functions and the stage outputs (enablePathRibbon()).
			 * @param generator A reference to the shader generator.
			 * @return bool
			 */
			[[nodiscard]]
			bool preparePathRibbon (Generator::Abstract & generator) noexcept;

			/**
			 * @brief Declares the position attribute a position synthesis reads — except for a pulled-vertex source (the path
			 * ribbon), which has none.
			 * @return bool
			 */
			[[nodiscard]]
			bool declarePositionAttribute () noexcept;

			/**
			 * @brief Declares a tangent-frame attribute — unless the heightfield synthesizes it.
			 * @note Records that the heightfield must emit its frame (it is otherwise skipped, the shadow
			 * pass needs positions only).
			 * @param vectorType Tangent, Binormal or Normal.
			 * @return bool
			 */
			[[nodiscard]]
			bool declareFrameAttribute (Graphics::VertexAttributeType vectorType) noexcept;

			/**
			 * @brief Resolves the GLSL expression of the model matrix that takes a vector to world space.
			 * @param expression Receives the expression.
			 * @return bool
			 */
			[[nodiscard]]
			bool resolveWorldModelMatrix (std::string & expression) noexcept;

			/**
			 * @brief Declares and writes the per-pixel frame outputs of enableHeightfieldPixelFrame().
			 * @param generator A reference to the generator (output locations).
			 * @param outputInstructions The output instructions of main().
			 * @return bool
			 */
			[[nodiscard]]
			bool declareHeightfieldPixelFrameOutputs (Generator::Abstract & generator, std::string & outputInstructions) noexcept;

		protected:

			/** @copydoc EmEn::Saphir::AbstractShader::onGetDeclarationStats() */
			void onGetDeclarationStats (std::stringstream & output) const noexcept override;

		private:

			/**
			 * @brief Returns whether a variable preparation has already been asked.
			 * @todo Check whether the pointer-identity comparison used here (looping and
			 * comparing with std::strcmp) could safely be replaced by the commented-out
			 * std::ranges::any_of version left in the implementation.
			 * @param preparation The name of the variable.
			 * @return bool
			 */
			[[nodiscard]]
			bool preparationAlreadyDone (const char * preparation) const noexcept;

			/**
			 * @brief Creates a local variable for sprite model matrix with VBO.
			 * @todo Find a way to get the camera world position directly instead of inverting
			 * the view matrix (the View UBO is not constantly updated for now).
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareSpriteModelMatrix () noexcept;

			/**
			 * @brief Creates a local variable for the model matrix read from the InstanceTransforms SSBO.
			 * @note Indexed by gl_InstanceIndex (instanceCount is always 1 on this path).
			 * Never fails: it only appends GLSL (once).
			 */
			void prepareInstanceModelMatrix () noexcept;

		public:

			/**
			 * @brief Synthesizes the current/previous clip-space position outputs for the velocity pass.
			 * @note The previous view-projection matrix comes from the InstanceTransforms SSBO header;
			 * the previous model matrix comes from the SSBO entry (non-instanced), from the
			 * PreviousModelMatrix attribute (instanced with motion history) or falls back to the
			 * current model matrix (instanced without history, billboards — camera-only velocity;
			 * skinned meshes use the CURRENT pose until double skinning exists).
			 * Requires the InstanceTransforms SSBO GLSL block to be declared.
			 * @param generator A reference to the shader generator (output locations).
			 * @param emitted Set to true when the outputs were emitted, false when unavailable.
			 * @return bool False on a declaration error only.
			 */
			[[nodiscard]]
			bool synthesizeVelocityClipPositions (Generator::Abstract & generator, bool & emitted) noexcept;

		private:

			/**
			 * @brief Creates a local variable for modelView matrix with VBO.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareModelViewMatrix () noexcept;

			/**
			 * @brief Creates a local variable for normal matrix with VBO.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareNormalMatrix () noexcept;

			/**
			 * @brief Creates a local variable for modelViewProjection matrix with VBO.
			 * @return bool
			 */
			[[nodiscard]]
			bool prepareModelViewProjectionMatrix () noexcept;

			/**
			 * @brief Synthesizes the vertex position in world space in the vertex shader.
			 * @note gl_Position = gl_modelMatrix * gl_Vertex;
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @param asGLStandardPosition Synthesize as gl_Position for specific shaders.
			 * @return bool
			 */
			bool synthesizeVertexPositionInWorldSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope, bool asGLStandardPosition = false) noexcept;

			/**
			 * @brief Synthesizes the model matrix SCALE as a flat vec3 output.
			 * @note glTF authors some quantities in MESH space — KHR_materials_volume's
			 * thicknessFactor above all — while the shading that consumes them works in world
			 * space. This carries the per-axis scale of whichever model matrix the current path
			 * uses (instancing attribute, instance-transforms SSBO or the push constant), so
			 * a fragment shader can convert without knowing which path produced the vertex.
			 * @warning Flat-interpolated: it is a per-draw/per-instance constant, never per-vertex.
			 * @param generator A reference to the shader generator.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @return bool
			 */
			bool synthesizeModelScale (Generator::Abstract & generator, std::string & outputInstructions) noexcept;

			/**
			 * @brief Synthesizes the REST position of the vertex in model space: the raw position attribute, before
			 * skinning, vegetation wind and any other displacement.
			 * @note The anchor of the hashed alpha test (StandardResource::generateAlphaCutoutCode()). A stochastic
			 * threshold must stay glued to the SURFACE, or its pattern crawls over a leaf the wind is swaying: the
			 * world position moves under the leaf, the rest position does not. Wyman & McGuire hash object-space
			 * coordinates for the same reason (I3D 2017, § 5).
			 * @param generator A reference to the shader generator.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @return bool
			 */
			bool synthesizeRestPositionInModelSpace (Generator::Abstract & generator, std::string & outputInstructions) noexcept;

			/**
			 * @brief Synthesizes the vertex position in view space in the vertex shader.
			 * @note gl_Position = gl_modelViewMatrix * gl_Vertex;
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeVertexPositionInViewSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the vertex position in screen space in the vertex shader.
			 * @note gl_Position = gl_modelViewProjectionMatrix * gl_Vertex;
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @return bool
			 */
			bool synthesizeVertexPositionInScreenSpace (std::string & outputInstructions) noexcept;

			/**
			 * @brief Synthesizes the vertex position in texture space in the vertex shader.
			 * @note gl_Position = gl_modelViewProjectionMatrix * gl_Vertex;
			 * @warning FIXME: The implementation duplicates the "local scope" and "next stage /
			 * top scope" code paths instead of sharing them; rework to avoid this duplication.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeVertexPositionInTextureSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the vertex color in the vertex shader.
			 * @note This will not generate a local variable.
			 * @param generator A reference to the shader generator.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @return bool
			 */
			bool synthesizeVertexColor (Generator::Abstract & generator, std::string & outputInstructions) noexcept;

			/**
			 * @brief Synthesizes the vertex texture coordinates in the vertex shader.
			 * @note This will not generate a local variable.
			 * @param generator A reference to the shader generator.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param TCVariableName The name of the texture coordinates variable.
			 * @return bool
			 */
			bool synthesizeVertexTextureCoordinates (Generator::Abstract & generator, std::string & outputInstructions, const char * TCVariableName) noexcept;

			/**
			 * @brief Synthesizes the vertex tangent, bi-normal or normal vector in world space in the vertex shader.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param vectorType The vector type to generate.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeVertexVectorInWorldSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, Graphics::VertexAttributeType vectorType, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the vertex tangent, bi-normal or normal vector in view space variable in the vertex shader.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param vectorType The vector type to generate.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeVertexVectorInViewSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, Graphics::VertexAttributeType vectorType, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the tangent/binormal/normal matrix in world space, as a mat3
			 * stage output for use by the fragment shader.
			 * @note Declares the Tangent, Binormal and Normal input attributes and builds each
			 * world-space basis vector by transforming the (possibly skinned) attribute with the
			 * model matrix, then packs them column-wise into the output matrix.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeWorldTBNMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the tangent/binormal/normal matrix in view space, as a mat3
			 * stage output for use by the fragment shader.
			 * @note Declares the Tangent, Binormal and Normal input attributes and builds each
			 * view-space basis vector with the normal matrix (see prepareNormalMatrix()), then
			 * packs them row-wise (transposed) into the output matrix.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeViewTBNMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes the matrix to transform tangent-space normals to world space.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @param scope Set the variable scope in the vertex shader.
			 * @return bool
			 */
			bool synthesizeTangentToWorldMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept;

			/**
			 * @brief Synthesizes instructions before generating the final source code.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions Every instruction that should be on the top of the main() function.
			 * @param outputInstructions Every instruction that should be at the end of the main() function.
			 * @return bool
			 */
			bool synthesizeRequestInstructions (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept;

			/**
			 * @brief Generates final unique instructions.
			 * @param generator A reference to the shader generator.
			 * @param topInstructions A reference to the top instructions string.
			 * @param outputInstructions  A reference to the output instructions string.
			 * @return bool
			 */
			[[nodiscard]]
			bool generateMainUniqueInstructions (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept;

			/**
			 * @brief Checks whether a synthetic variable is allowed.
			 * @param variableName A pointer to a C-string for the variable name.
			 * @return bool
			 */
			[[nodiscard]]
			static bool isSyntheticVariableAllowed (const char * variableName) noexcept;

			/**
			 * @brief Builds the "computeYAxis" GLSL helper function that derives an upward
			 * (Y axis) vector orthonormal to a given backward vector, handling the degenerate
			 * cases where backward is aligned with the world Y axis.
			 * @note Pure code-text builder; declared as a Declaration::Function to be added via
			 * declare(). Used exclusively by prepareSpriteModelMatrix() to orient billboards.
			 * @return Declaration::Function
			 */
			[[nodiscard]]
			static Declaration::Function generateComputeUpwardVectorFunction () noexcept;

			/**
			 * @brief Builds the "getBillBoardModelMatrix" GLSL helper function that assembles a
			 * camera-facing model matrix from a camera position, a model position and a model
			 * scaling, using computeYAxis() for the up vector.
			 * @note Pure code-text builder; declared as a Declaration::Function to be added via
			 * declare(). Used exclusively by prepareSpriteModelMatrix().
			 * @todo Try to make the generated scaling matrix work with uniform scaling
			 * (1.0 / UScale) instead of the current per-axis scaling.
			 * @return Declaration::Function
			 */
			[[nodiscard]]
			static Declaration::Function generateGetBillBoardModelMatrixFunction () noexcept;

			/**
			 * @brief Builds the "getUprightBillBoardModelMatrix" GLSL helper: the same model matrix, turned toward the
			 * camera around the world's vertical only (the GPU twin of CartesianFrame::getUprightSpriteModelMatrix()).
			 * @note Used exclusively by prepareSpriteModelMatrix(), for an upright sprite.
			 * @return Declaration::Function
			 */
			[[nodiscard]]
			static Declaration::Function generateGetUprightBillBoardModelMatrixFunction () noexcept;

			/** @brief Deduplicated {variable name, generated GLSL declaration line} pairs, e.g. the normal matrix for VBO; emitted once at the top of main() regardless of how many synthesis paths needed them. */
			std::vector< std::pair< const char *, std::string > > m_uniquePreparations;
			/** @brief Pending {variable name, scope} synthesis requests queued by requestSynthesizeInstruction(), consumed by synthesizeRequestInstructions(). */
			std::vector< std::pair< const char *, VariableScope > > m_requests;
			std::vector< Declaration::InputAttribute > m_inputAttributes;
			std::vector< Declaration::StageOutput > m_stageOutputs;
			std::vector< Declaration::OutputBlock > m_outputBlocks;
			std::set< Graphics::VertexAttributeType > m_vertexAttributes;
			std::string m_imposterBoundsExpression;
			std::string m_imposterGridExpression;
			std::string m_beamShapeExpression;
			std::string m_beamMotionExpression;
			std::string m_pathStyleExpression;
			std::string m_pathPlacementExpression;
			const char * m_positionOutput{"gl_Position"};
			const char * m_instanceIndexExpression{"gl_InstanceIndex"};
			/* The material's displacement (enableMaterialDisplacement()). */
			std::string m_displacementTime;
			std::string m_previousDisplacementTime;
			/** @brief The previous model matrix the velocity synthesis resolved: usable at the top of main() unless a billboard. */
			std::string m_previousModelMatrixExpression;
			bool m_instancingEnabled{false};
			bool m_advancedMatricesEnabled{false};
			bool m_billBoardingEnabled{false};
			bool m_uprightBillBoardingEnabled{false};
			bool m_cubemapModeEnabled{false};
			bool m_csmModeEnabled{false};
			bool m_viewProjectionFromViewBlockEnabled{false};
			bool m_skinningEnabled{false};
			bool m_vegetationWindEnabled{false};
			bool m_vegetationFlutterEnabled{false};
			bool m_heightfieldSurfaceEnabled{false};
			bool m_heightfieldBaseEnabled{false};
			bool m_oceanSurfaceEnabled{false};
			bool m_imposterBillboardEnabled{false};
			bool m_imposterShadowPassEnabled{false};
			bool m_imposterFrontDepthEnabled{false};
			bool m_beamRibbonEnabled{false};
			/** @brief Whether the velocity outputs need the previous beam ribbon position (set by the velocity synthesis). */
			bool m_previousBeamRequired{false};
			bool m_pathRibbonEnabled{false};
			/** @brief Whether the velocity outputs need the previous path ribbon position (set by the velocity synthesis). */
			bool m_previousPathRequired{false};
			bool m_heightfieldPixelFrameEnabled{false};
			bool m_heightfieldFrameRequested{false};
			bool m_heightfieldTextureCoordinatesRequested{false};
			bool m_previousWindRequired{false};
			bool m_materialDisplacementEnabled{false};
			bool m_displacementReadsTextureCoordinates{false};
			bool m_displacementReadsVertexColor{false};
			/** @brief Whether the velocity outputs need the vertex displaced as at the previous frame (set by the velocity synthesis). */
			bool m_previousDisplacementRequired{false};
			bool m_previousOceanRequired{false};
			bool m_instanceTransformsEnabled{false};
			bool m_infinityViewEnabled{false};
			bool m_instanceMotionHistoryEnabled{false};
			/** @brief Whether the velocity outputs need the previous skinned position (double skinning). */
			bool m_previousSkinningRequired{false};
	};
}

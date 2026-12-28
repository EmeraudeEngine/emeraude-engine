/*
 * src/Saphir/AbstractVertexStage.cpp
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

#include "AbstractVertexStage.hpp"

/* STL inclusions. */
#include <algorithm>
#include <array>
#include <cstring>
#include <ranges>
#include <set>
#include <sstream>
#include <string>
#include <vector>

/* Local inclusions. */
#include "BeamGLSL.hpp"
#include "BlobTrait.hpp"
#include "Code.hpp"
#include "Declaration/InputAttribute.hpp"
#include "Declaration/OutputBlock.hpp"
#include "Declaration/StageOutput.hpp"
#include "Generator/Abstract.hpp"
#include "Graphics/Geometry/HeightfieldSurface.hpp"
#include "Graphics/Geometry/Interface.hpp"
#include "Graphics/Geometry/OceanSurface.hpp"
#include "Graphics/Types.hpp"
#include "ImposterGLSL.hpp"
#include "Keys.hpp"
#include "PathGLSL.hpp"
#include "Tracer.hpp"
#include "Types.hpp"

namespace EmEn::Saphir
{
	using namespace Base;
	using namespace Saphir::Declaration;
	using namespace Saphir::Keys;
	using namespace Graphics;

	Function
	AbstractVertexStage::generateComputeUpwardVectorFunction () noexcept
	{
		std::stringstream functionCode;

		/* The GPU twin of Base::Math::CartesianFrame::computeYAxis() — keep them identical.
		 * ⚠️ Near the vertical (the camera above or below the sprite) cross(+Y, backward) shrinks to nothing and
		 * normalize() returns noise or NaN: the sprite vanished there. The former guards could not catch it — two EXACT
		 * equalities (backward is never exactly ±Y in float) and a test that was always false (abs(x) < 0.0). A band of
		 * 1e-4 on |backward.y| (about 0.8 degrees off the axis) takes the pole's own frame instead. 2026-10-07. */
		functionCode <<
			"\t" "if ( abs(backward.y) > 1.0 - 1.0e-4 )" "\n"
			"\t" "{" "\n"
			"\t\t" "return backward.y > 0.0 ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 0.0, -1.0);" "\n"
			"\t" "}" "\n\n"

			// In general, the frame's Y column is the world up axis, made orthonormal through the right vector.
			"\t" "const vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), backward));" "\n\n"

			"\t" "return cross(backward, right);" "\n";

		Function function{"computeYAxis", GLSL::FloatVector3};
		function.addInParameter(GLSL::FloatVector3, "backward");
		function.addInstruction(functionCode.str());

		return function;
	}

	Function
	AbstractVertexStage::generateGetBillBoardModelMatrixFunction () noexcept
	{
		std::stringstream functionCode;

		functionCode <<
			"\t" "const vec3 backward = normalize(cameraPosition - modelPosition);" "\n"
			"\t" "const vec3 downward = computeYAxis(backward);" "\n"
			"\t" "const vec3 right = cross(downward, backward);" "\n"
			"\t" "const mat4 scalingMatrix = mat4(" "\n"
			"\t\t" "vec4(modelScaling.x, 0.0, 0.0, 0.0), " "\n"
			"\t\t" "vec4(0.0, modelScaling.y, 0.0, 0.0), " "\n"
			"\t\t" "vec4(0.0, 0.0, modelScaling.z, 0.0), " "\n"
			"\t\t" "vec4(0.0, 0.0, 0.0, 1.0)" "\n" // TODO: Try to make it work with uniform scaling 1.0/UScale
			"\t" ");" "\n\n"

			"\t" "return mat4(vec4(right, 0.0), vec4(downward.xyz, 0.0), vec4(backward, 0.0), vec4(modelPosition, 1.0)) * scalingMatrix;" "\n";

		Function function{"getBillBoardModelMatrix", GLSL::Matrix4};
		function.addInParameter(GLSL::ConstFloatVector3, "cameraPosition");
		function.addInParameter(GLSL::ConstFloatVector3, "modelPosition");
		function.addInParameter(GLSL::ConstFloatVector3, "modelScaling");
		function.addInstruction(functionCode.str());

		return function;
	}

	Function
	AbstractVertexStage::generateGetUprightBillBoardModelMatrixFunction () noexcept
	{
		std::stringstream functionCode;

		/* Turned around +Y only; straight above or below (no horizontal offset) it faces +Z. */
		functionCode <<
			"\t" "vec3 toCamera = cameraPosition - modelPosition;" "\n"
			"\t" "toCamera.y = 0.0;" "\n"
			"\t" "const vec3 backward = dot(toCamera, toCamera) > 1.0e-12 ? normalize(toCamera) : vec3(0.0, 0.0, 1.0);" "\n"
			"\t" "const vec3 upward = vec3(0.0, 1.0, 0.0);" "\n"
			"\t" "const vec3 right = cross(upward, backward);" "\n"
			"\t" "const mat4 scalingMatrix = mat4(" "\n"
			"\t\t" "vec4(modelScaling.x, 0.0, 0.0, 0.0), " "\n"
			"\t\t" "vec4(0.0, modelScaling.y, 0.0, 0.0), " "\n"
			"\t\t" "vec4(0.0, 0.0, modelScaling.z, 0.0), " "\n"
			"\t\t" "vec4(0.0, 0.0, 0.0, 1.0)" "\n"
			"\t" ");" "\n\n"

			"\t" "return mat4(vec4(right, 0.0), vec4(upward, 0.0), vec4(backward, 0.0), vec4(modelPosition, 1.0)) * scalingMatrix;" "\n";

		Function function{"getUprightBillBoardModelMatrix", GLSL::Matrix4};
		function.addInParameter(GLSL::ConstFloatVector3, "cameraPosition");
		function.addInParameter(GLSL::ConstFloatVector3, "modelPosition");
		function.addInParameter(GLSL::ConstFloatVector3, "modelScaling");
		function.addInstruction(functionCode.str());

		return function;
	}

	bool
	AbstractVertexStage::declare (const InputAttribute & declaration) noexcept
	{
		if ( !declaration.isValid() )
		{
			Tracer::error(ClassId, "The input attribute is invalid for code generation !");

			return false;
		}

		if ( !this->isInstancingEnabled() && declaration.isModelMatricesVBOAttribute() )
		{
			TraceError{ClassId} << "This is invalid to add a matrix attribute with non instancing vertex shader !";

			return false;
		}

		/* An instanced sprite carries a position and a scaling, never a matrix: its model matrix is computed in the shader
		 * (prepareSpriteModelMatrix()). Accepted here, the attribute only failed later, at the creation of the pipeline. */
		if ( this->isBillBoardingEnabled() && declaration.isModelMatrixAttribute() )
		{
			TraceError{ClassId} << "The instance buffer of a sprite holds no matrix: '" << declaration.name() << "' cannot be read !";

			return false;
		}

		/* Silent de-duplication: the attribute name/location/type are all derived
		 * from the VertexAttributeType, so a re-declaration is byte-identical and
		 * safely ignored. Composable generators declare what they consume without
		 * coordinating and rely on this — no warning, no cost beyond the lookup. */
		if ( std::ranges::any_of(m_inputAttributes, [&declaration] (const auto & existing) {return existing.name() == declaration.name();}) )
		{
			return true;
		}

		m_inputAttributes.emplace_back(declaration);

		m_vertexAttributes.emplace(static_cast< VertexAttributeType >(declaration.location()));

		return true;
	}

	bool
	AbstractVertexStage::declare (const StageOutput & declaration) noexcept
	{
		if ( !declaration.isValid() )
		{
			Tracer::error(ClassId, "The stage output is invalid for code generation !");

			return false;
		}

		if ( std::ranges::any_of(m_stageOutputs, [&declaration] (const auto & existing) {return existing.name() == declaration.name();}) )
		{
			TraceWarning{ClassId} << "A stage output declaration named '" << declaration.name() << "' already exists !";

			return true;
		}

		m_stageOutputs.emplace_back(declaration);

		return true;
	}

	bool
	AbstractVertexStage::declare (const OutputBlock & declaration) noexcept
	{
		if ( !declaration.isValid() )
		{
			Tracer::error(ClassId, "The output block is invalid for code generation !");

			return false;
		}

		if ( std::ranges::any_of(m_outputBlocks, [&declaration] (const auto & existing) {return existing.instanceName() == declaration.instanceName();}) )
		{
			TraceWarning{ClassId} << "An output block declaration named '" << declaration.name() << "' already exists !";

			return true;
		}

		m_outputBlocks.emplace_back(declaration);

		return true;
	}

	bool
	AbstractVertexStage::preparationAlreadyDone (const char * preparation) const noexcept
	{
		return std::ranges::any_of(std::ranges::views::keys(m_uniquePreparations), [preparation] (const char * variableType) {
			return std::strcmp(variableType, preparation) == 0;
		});
	}

	bool
	AbstractVertexStage::prepareSpriteModelMatrix () noexcept
	{
		if ( this->preparationAlreadyDone(ShaderVariable::SpriteModelMatrix) )
		{
			return true;
		}

		if ( !this->isBillBoardingEnabled() )
		{
			Tracer::error(ClassId, "The billBoarding is not enabled !");

			return false;
		}

		std::stringstream code;

		if ( !this->declare(InputAttribute{VertexAttributeType::ModelPosition}) )
		{
			return false;
		}

		if ( !this->declare(InputAttribute{VertexAttributeType::ModelScaling}) )
		{
			return false;
		}

		if ( this->isUprightBillBoardingEnabled() )
		{
			this->declare(AbstractVertexStage::generateGetUprightBillBoardModelMatrixFunction());
		}
		else
		{
			this->declare(AbstractVertexStage::generateComputeUpwardVectorFunction());
			this->declare(AbstractVertexStage::generateGetBillBoardModelMatrixFunction());
		}

		/* NOTE: In cubemap mode, the view matrix comes from the UBO indexed by gl_ViewIndex,
		 * not from the push constant. */
		const auto viewMatrixSource = this->isCubemapModeEnabled() ?
			ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) :
			MatrixPC(PushConstant::Component::ViewMatrix);

		/* TODO: Find a way to get the camera world position directly (View UBO is not constantly updated for now) */
		code <<
			"\t" "const mat4 InvView = inverse(" << viewMatrixSource << ");" "\n"
			"\t" "const mat4 " << ShaderVariable::SpriteModelMatrix << " = " << (this->isUprightBillBoardingEnabled() ? "getUprightBillBoardModelMatrix" : "getBillBoardModelMatrix") << "(InvView[3].xyz, " << Attribute::ModelPosition << ", " << Attribute::ModelScaling << ");" "\n\n";

		m_uniquePreparations.emplace_back(ShaderVariable::SpriteModelMatrix, code.str());

		return true;
	}

	void
	AbstractVertexStage::prepareInstanceModelMatrix () noexcept
	{
		if ( this->preparationAlreadyDone(ShaderVariable::InstanceModelMatrix) )
		{
			return;
		}

		std::stringstream code;

		/* NOTE: The InstanceTransforms SSBO interleaves {model, previousModel} matrices
		 * (stride 2). The slot is encoded in the firstInstance draw parameter: with
		 * instanceCount always 1 on this path, gl_InstanceIndex == firstInstance — no
		 * shaderDrawParameters feature required (contrary to gl_BaseInstance). */
		code << "\t" "const mat4 " << ShaderVariable::InstanceModelMatrix << " = ubInstanceTransforms.instanceMatrices[" << m_instanceIndexExpression << " * 2];" "\n\n";

		m_uniquePreparations.emplace_back(ShaderVariable::InstanceModelMatrix, code.str());
	}

	bool
	AbstractVertexStage::synthesizeVelocityClipPositions (Generator::Abstract & generator, bool & emitted) noexcept
	{
		emitted = false;

		/* NOTE: Cubemap/CSM targets never carry a velocity attachment. The fragment shader writes a zero velocity
		 * instead. */
		if ( this->isCubemapModeEnabled() || this->isCSMModeEnabled() )
		{
			return true;
		}

		/* Previous model matrix source — resolved FIRST: the push-constant fallback path
		 * has no source and must bail out before any declaration/preparation happens. */
		std::string previousModelMatrix;

		if ( this->isInstancingEnabled() )
		{
			if ( this->isBillBoardingEnabled() )
			{
				/* NOTE: Billboards face the CURRENT camera — the previous sprite matrix is
				 * unknown, fall back to the current one (camera-only velocity, assumed limit). */
				if ( !this->prepareSpriteModelMatrix() )
				{
					return false;
				}

				previousModelMatrix = ShaderVariable::SpriteModelMatrix;
			}
			else if ( this->isInstanceMotionHistoryEnabled() )
			{
				if ( !this->declare(InputAttribute{VertexAttributeType::PreviousModelMatrixR0}) )
				{
					return false;
				}

				previousModelMatrix = Attribute::PreviousModelMatrix;
			}
			else
			{
				/* NOTE: Instanced without motion history: static instances, the current
				 * model matrix IS the previous one (camera-only velocity for movers). */
				if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
				{
					return false;
				}

				previousModelMatrix = Attribute::ModelMatrix;
			}
		}
		else if ( this->isInstanceTransformsEnabled() )
		{
			/* Non-instanced: the previous model matrix lives in the SSBO entry (odd index). */
			previousModelMatrix = "ubInstanceTransforms.instanceMatrices[" + std::string{m_instanceIndexExpression} + " * 2 + 1]";
		}
		else
		{
			/* NOTE: Push-constant fallback path (instance transforms unavailable):
			 * no previous matrix source. */
			return true;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::ClipPositionCurrent, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::ClipPositionPrevious, GLSL::Smooth}) )
		{
			return false;
		}

		/* Current clip position: the same MVP as gl_Position (recomputed to stay
		 * independent from the output instruction ordering). */
		if ( !this->prepareModelViewProjectionMatrix() )
		{
			return false;
		}

		/* Double skinning: the previous clip position uses the PREVIOUS pose (the skinning
		 * SSBO interleaves {current, previous} bone matrices) — limb motion produces real
		 * velocity, not just the transform delta. */
		const auto * const posExpr = this->vertexPositionExpression();
		const auto * const prevPosExpr = this->previousVertexPositionExpression();

		if ( m_skinningEnabled )
		{
			m_previousSkinningRequired = true;
		}

		/* NOTE: The wind needs its previous displacement for the SAME reason skinning needs its
		 * previous pose: without it a swaying vertex reports zero velocity and smears under TAA. */
		if ( m_vegetationWindEnabled )
		{
			m_previousWindRequired = true;
		}

		/* And a material that moves its vertices with the time: displaced again, as at the previous frame. */
		if ( m_materialDisplacementEnabled )
		{
			m_previousDisplacementRequired = true;
			m_previousModelMatrixExpression = previousModelMatrix;
		}

		/* An ocean moves too: its previous position is the lattice point displaced by the PREVIOUS frame's cascades
		 * (Graphics::OceanWaves keeps them). Reported as the current one, the waves and their whitecaps smeared into
		 * streaks under TAA. */
		if ( m_oceanSurfaceEnabled )
		{
			m_previousOceanRequired = true;
		}

		/* A beam moves with its endpoints and its arc: the ribbon re-evaluated at the previous frame. */
		if ( m_beamRibbonEnabled )
		{
			m_previousBeamRequired = true;
		}

		/* A path moves with its points and its entity: the ribbon rebuilt from the previous points and model. */
		if ( m_pathRibbonEnabled )
		{
			m_previousPathRequired = true;
		}

		Code{*this, Location::Output} << ShaderVariable::ClipPositionCurrent << " = " << ShaderVariable::ModelViewProjectionMatrix << " * vec4(" << posExpr << ", 1.0);";
		/* The INFINITY view drops the camera translation: an object rendered with it (the sky
		 * background) must have its previous clip position built from the previous INFINITY
		 * view-projection. Mixing the two is a STRUCTURAL mismatch — it does not cancel on a
		 * static camera, and produced a smooth NDC-position-like velocity gradient of up to
		 * ~0.3 NDC over the whole sky (measured 2026-07-25 with a boolean velocity probe). */
		const auto * previousViewProjection = m_infinityViewEnabled ?
			"ubInstanceTransforms.previousViewProjectionInfinity" :
			"ubInstanceTransforms.previousViewProjection";

		Code{*this, Location::Output} << ShaderVariable::ClipPositionPrevious << " = " << previousViewProjection << " * " << previousModelMatrix << " * vec4(" << prevPosExpr << ", 1.0);";

		/* NOTE: Both clip positions are jitter-free BY CONSTRUCTION — no matrix ever carries
		 * the TAA sub-pixel jitter (neither the view UBO projection, nor the pushed view
		 * projection, nor the SSBO header). The jitter is a per-draw push constant applied to
		 * gl_Position alone (synthesizeVertexPositionInScreenSpace), so nothing has to be
		 * subtracted back here. Do NOT reintroduce a jitter term: the previous version
		 * subtracted a jitter read per-frame from the SSBO while the raster used the jitter
		 * baked in the SINGLE-buffered view UBO, and that mismatch produced a constant
		 * ~1-2 px bogus velocity on a static camera. */

		emitted = true;

		return true;
	}

	bool
	AbstractVertexStage::prepareModelViewMatrix () noexcept
	{
		if ( this->preparationAlreadyDone(ShaderVariable::ModelViewMatrix) )
		{
			return true;
		}

		std::stringstream code;

		/* NOTE: In cubemap mode, the view matrix comes from the UBO indexed by gl_ViewIndex,
		 * not from the push constant. */
		if ( this->isCubemapModeEnabled() )
		{
			if ( this->isInstancingEnabled() )
			{
				if ( this->isBillBoardingEnabled() )
				{
					if ( !this->prepareSpriteModelMatrix() )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = "
						<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
						<< ShaderVariable::SpriteModelMatrix << ";" "\n";
				}
				else
				{
					if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = "
						<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
						<< Attribute::ModelMatrix << ";" "\n";
				}
			}
			else
			{
				code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = "
					<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
					<< MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
			}
		}
		else if ( this->isInstancingEnabled() )
		{
			if ( this->isBillBoardingEnabled() )
			{
				if ( !this->prepareSpriteModelMatrix() )
				{
					return false;
				}

				code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << ShaderVariable::SpriteModelMatrix << ";" "\n";
			}
			else
			{
				if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
				{
					return false;
				}

				code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << Attribute::ModelMatrix << ";" "\n";
			}
		}
		else if ( this->isInstanceTransformsEnabled() )
		{
			/* NOTE: Advanced path on the InstanceTransforms SSBO: the view matrix is
			 * pushed, the model matrix comes from the per-instance entry. */
			this->prepareInstanceModelMatrix();

			code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << ShaderVariable::InstanceModelMatrix << ";" "\n";
		}
		else
		{
			/* NOTE: For unique sprite (this->isBillBoardingEnabled()), the model matrix is already oriented to the camera. */
			code << "\t" "const mat4 " << ShaderVariable::ModelViewMatrix << " = " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
		}

		m_uniquePreparations.emplace_back(ShaderVariable::ModelViewMatrix, code.str());

		return true;
	}

	bool
	AbstractVertexStage::prepareNormalMatrix () noexcept
	{
		if ( this->preparationAlreadyDone(ShaderVariable::NormalMatrix) )
		{
			return true;
		}

		std::stringstream code{};

		if ( !this->prepareModelViewMatrix() )
		{
			return false;
		}

		code << "\t" "const mat3 " << ShaderVariable::NormalMatrix << " = transpose(mat3(inverse(" << ShaderVariable::ModelViewMatrix << ")));" "\n";

		m_uniquePreparations.emplace_back(ShaderVariable::NormalMatrix, code.str());

		return true;
	}

	bool
	AbstractVertexStage::prepareModelViewProjectionMatrix () noexcept
	{
		if ( this->preparationAlreadyDone(ShaderVariable::ModelViewProjectionMatrix) )
		{
			return true;
		}

		std::stringstream code;

		/* NOTE: CSM (Cascaded Shadow Map) mode selects the cascade view-projection matrix from the UBO
		 * with the cascade index pushed by the pass — one single-view pass per cascade, each with its own
		 * caster list (it used gl_ViewIndex under a multiview pass that drew every caster into every cascade).
		 * The CSM UBO has mat4[4] cascadeViewProjectionMatrices at offset 0. */
		if ( this->isCSMModeEnabled() )
		{
			const auto cascadeMatrix = std::string{Keys::UniformBlock::View} + "." + Keys::UniformBlock::Component::CascadeViewProjectionMatrices + "[" + MatrixPC(PushConstant::Component::CascadeIndex) + "]";

			if ( this->isInstancingEnabled() )
			{
				if ( this->isBillBoardingEnabled() )
				{
					if ( !this->prepareSpriteModelMatrix() )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
						<< cascadeMatrix << " * "
						<< ShaderVariable::SpriteModelMatrix << ";" "\n";
				}
				else
				{
					if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
						<< cascadeMatrix << " * "
						<< Attribute::ModelMatrix << ";" "\n";
				}
			}
			else
			{
				code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
					<< cascadeMatrix << " * "
					<< MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
			}
		}
		/* NOTE: Cubemap mode uses multiview rendering with gl_ViewIndex to select the correct view matrix from UBO.
		 * The projection matrix is shared (not per-face), so we use ViewUB(..., false) for projection
		 * but ViewUB(..., true) for the view matrix to get instance[gl_ViewIndex].viewMatrix. */
		else if ( this->isCubemapModeEnabled() )
		{
			if ( this->isInstancingEnabled() )
			{
				if ( this->isBillBoardingEnabled() )
				{
					if ( !this->prepareSpriteModelMatrix() )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
						<< ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * "
						<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
						<< ShaderVariable::SpriteModelMatrix << ";" "\n";
				}
				else
				{
					if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
					{
						return false;
					}

					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
						<< ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * "
						<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
						<< Attribute::ModelMatrix << ";" "\n";
				}
			}
			else
			{
				code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
					<< ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * "
					<< ViewUB(Keys::UniformBlock::Component::ViewMatrix, true) << " * "
					<< MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
			}
		}
		/* NOTE: A classic 2D depth pass that pushes its model matrix alone (enableViewProjectionFromViewBlock()): the
		 * view's unjittered projection × view is the last member of the 2D view block. */
		else if ( this->isViewProjectionFromViewBlockEnabled() )
		{
			code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = "
				<< ViewUB(Keys::UniformBlock::Component::ViewProjectionMatrix, false) << " * "
				<< MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
		}
		else if ( this->isInstancingEnabled() )
		{
			if ( this->isBillBoardingEnabled() )
			{
				if ( !this->prepareSpriteModelMatrix() )
				{
					return false;
				}

				/* NOTE: VP is recomposed from the view UBO projection × the pushed view
				 * matrix — pushing V + VP + frameIndex was 132 B, above the 128 B Vulkan
				 * minimum guarantee for maxPushConstantsSize. */
				code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << ShaderVariable::SpriteModelMatrix << ";" "\n";
			}
			else
			{
				if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
				{
					return false;
				}

				if ( this->isAdvancedMatricesEnabled() )
				{
					/* NOTE: Advanced instanced pushes V only (see the billboard note). */
					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << Attribute::ModelMatrix << ";" "\n";
				}
				else
				{
					code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << MatrixPC(PushConstant::Component::ViewProjectionMatrix) << " * " << Attribute::ModelMatrix << ";" "\n";
				}
			}
		}
		else if ( this->isInstanceTransformsEnabled() && !this->isAdvancedMatricesEnabled() )
		{
			/* NOTE: Classic path on the InstanceTransforms SSBO: the view-projection matrix
			 * is pushed, the model matrix comes from the per-instance entry. */
			this->prepareInstanceModelMatrix();

			code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << MatrixPC(PushConstant::Component::ViewProjectionMatrix) << " * " << ShaderVariable::InstanceModelMatrix << ";" "\n";
		}
		else if ( this->isInstanceTransformsEnabled() )
		{
			/* NOTE: Advanced path on the InstanceTransforms SSBO: the projection comes
			 * from the view UBO, the view matrix is pushed, the model matrix comes from
			 * the per-instance entry. */
			this->prepareInstanceModelMatrix();

			code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << ShaderVariable::InstanceModelMatrix << ";" "\n";
		}
		else
		{
			/* NOTE: For unique sprite (this->isBillBoardingEnabled()), the model matrix is already oriented to the camera. */
			code << "\t" "const mat4 " << ShaderVariable::ModelViewProjectionMatrix << " = " << ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << " * " << MatrixPC(PushConstant::Component::ViewMatrix) << " * " << MatrixPC(PushConstant::Component::ModelMatrix) << ";" "\n";
		}

		m_uniquePreparations.emplace_back(ShaderVariable::ModelViewProjectionMatrix, code.str());

		return true;
	}

	bool
	AbstractVertexStage::declarePositionAttribute () noexcept
	{
		/* ⚠️ A pulled-vertex source (the path and beam ribbons) has NO position attribute: its position is built from the
		 * path SSBO (preparePathRibbon(), prepareBeamRibbon()). Declared anyway, the attribute went into the vertex format and the pipeline declared
		 * binding 0 — reading whatever buffer the previous draw had bound, and VUID-vkCmdDraw-None-04007 whenever none
		 * was (the macOS peer, 2026-09-29: until the ground's first draw of the frame). */
		if ( m_pathRibbonEnabled || m_beamRibbonEnabled )
		{
			return true;
		}

		return this->declare(InputAttribute{VertexAttributeType::Position});
	}

	bool
	AbstractVertexStage::synthesizeVertexPositionInWorldSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope, bool asGLStandardPosition) noexcept
	{
		if ( !this->declarePositionAttribute() )
		{
			return false;
		}

		std::stringstream code{};

		code << '\t';

		if ( asGLStandardPosition )
		{
			/* NOTE: gl_Position receives a WORLD-space position here (a later stage is expected to
			 * project it). Reachable only through ShaderVariable::GLPositionWorldSpace, which NO
			 * generator requests today — verified 2026-07-25. Should it ever be used for a real
			 * render pass, the TAA sub-pixel jitter would have to be applied by whichever stage
			 * produces the clip position (see isProjectionJitterPushed()). */
			code << m_positionOutput << " = ";
		}
		else
		{
			if ( scope == VariableScope::Local )
			{
				code << "const vec4 ";
			}
			else if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PositionWorldSpace, GLSL::Smooth}) )
			{
				return false;
			}

			code << ShaderVariable::PositionWorldSpace << " = ";
		}

		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		code << modelMatrix << " * vec4(" << this->vertexPositionExpression() << ", 1.0);" "\n";

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(code.str());
		}
		else
		{
			outputInstructions.append(code.str());
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeModelScale (Generator::Abstract & generator, std::string & outputInstructions) noexcept
	{
		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, ShaderVariable::ModelScale, GLSL::Flat}) )
		{
			return false;
		}

		std::string matrixExpression{};

		if ( !this->resolveWorldModelMatrix(matrixExpression) )
		{
			return false;
		}

		std::stringstream code{};

		code << '\t' << ShaderVariable::ModelScale << " = vec3("
			"length(" << matrixExpression << "[0].xyz), "
			"length(" << matrixExpression << "[1].xyz), "
			"length(" << matrixExpression << "[2].xyz));" "\n";

		outputInstructions.append(code.str());

		return true;
	}

	bool
	AbstractVertexStage::synthesizeRestPositionInModelSpace (Generator::Abstract & generator, std::string & outputInstructions) noexcept
	{
		if ( !this->declarePositionAttribute() )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, ShaderVariable::RestPositionModelSpace, GLSL::Smooth}) )
		{
			return false;
		}

		std::stringstream code{};

		/* A path or beam ribbon has no position attribute: its rest position is the pulled one. */
		const char * restPosition = Attribute::Position;

		if ( m_pathRibbonEnabled )
		{
			restPosition = "pathPosition";
		}
		else if ( m_beamRibbonEnabled )
		{
			restPosition = "beamPosition";
		}

		code << '\t' << ShaderVariable::RestPositionModelSpace << " = " << restPosition << ";" "\n";

		outputInstructions.append(code.str());

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexPositionInViewSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept
	{
		if ( !this->declarePositionAttribute() )
		{
			return false;
		}

		std::stringstream code{};

		code << '\t';

		if ( scope == VariableScope::Local )
		{
			code << "const vec4 ";
		}
		else if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PositionViewSpace, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->prepareModelViewMatrix() )
		{
			return false;
		}

		const auto * const posExpr = this->vertexPositionExpression();

		code << ShaderVariable::PositionViewSpace << " = " << ShaderVariable::ModelViewMatrix << " * vec4(" << posExpr << ", 1.0);" "\n";

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(code.str());
		}
		else
		{
			outputInstructions.append(code.str());
		}

		return true;
	}

	bool
	AbstractVertexStage::modelViewProjectionMatrixExpression (std::string & expression) noexcept
	{
		/* NOTE: When rendering to a cubemap or CSM, we MUST always prepare the ModelViewProjectionMatrix
		 * because the push constant contains only the Model matrix, and Projection/View come from the UBO
		 * indexed by gl_ViewIndex. Without this, the shader would try to read a non-existent MVP from push constants. */
		if ( this->isInstancingEnabled() || this->isAdvancedMatricesEnabled() || this->isCubemapModeEnabled() || this->isCSMModeEnabled() || this->isInstanceTransformsEnabled() || this->isViewProjectionFromViewBlockEnabled() )
		{
			if ( !this->prepareModelViewProjectionMatrix() )
			{
				return false;
			}

			expression = ShaderVariable::ModelViewProjectionMatrix;
		}
		else
		{
			expression = MatrixPC(PushConstant::Component::ModelViewProjectionMatrix);
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexPositionInScreenSpace (std::string & outputInstructions) noexcept
	{
		if ( !this->declarePositionAttribute() )
		{
			return false;
		}

		std::string MVPMatrix;

		if ( !this->modelViewProjectionMatrixExpression(MVPMatrix) )
		{
			return false;
		}

		const auto * const posExpr = this->vertexPositionExpression();

		outputInstructions += "\t" + std::string{m_positionOutput} + " = ";
		outputInstructions += MVPMatrix;
		outputInstructions += " * vec4(";
		outputInstructions += posExpr;
		outputInstructions += ", 1.0);" "\n";

		/* ⚠️ Infinity view (the sky background, its ONLY user): the clip depth is pinned to the
		 * far plane, so the sky can never be clipped away by a short far distance. The depth of a
		 * view is reversed (Graphics::DepthConvention), its far plane is 0. It is the standard
		 * skybox depth trick (`gl_Position = clipPosition.xyww` in the Khronos glTF Sample
		 * Viewer's skybox.vert, whose depth is conventional).
		 *
		 * WHY, and it is not a micro-optimisation: the sky is a 512 m cuboid centred on the
		 * camera, so its faces sit 256 m away and its corners 443 m. ANY scene whose camera far
		 * distance fell under that lost its sky ENTIRELY — silently, with no error, no warning and
		 * no broken-renderable trace. Measured on the +ModelViewer, whose far is derived from the
		 * model size (`max(100, radius * 20)`): every asset under ~22 m of radius rendered against
		 * a bit-exact (0,0,0) void, which also made every reflective, transmissive and clearcoat
		 * material unjudgeable. Pinning the depth removes the whole class of bug and makes the
		 * geometric size of the sky irrelevant.
		 *
		 * Safe by construction: the background is the only renderable carrying the infinity view
		 * (Scene::registerSceneVisualComponents), and it is drawn with the depth test AND the depth
		 * write disabled, so pinning its depth can neither fail a comparison nor pollute the
		 * depth buffer. The velocity clip positions are synthesized independently of gl_Position
		 * (synthesizeVelocityClipPositions), so the motion vectors are untouched. */
		if ( this->isInfinityViewEnabled() )
		{
			outputInstructions += "\t" + std::string{m_positionOutput} + ".z = 0.0;" "\n";
		}

		/* The card of an imposter, at the depth of the front of its sphere (enableImposterFrontDepth()). The screen interpolates a
		 * depth linearly in the reciprocal of the distance of the card, and the distance of the front in it is concave: between the
		 * corners the depth interpolated is never farther than the front's. An eye inside the sphere: the near plane, whose depth is
		 * 1 (the depth of a view is reversed). */
		if ( m_imposterBillboardEnabled && m_imposterFrontDepthEnabled )
		{
			const std::string position{m_positionOutput};

			outputInstructions += (std::stringstream{} <<
				"\t" "const vec2 imposterFrontClip = " << position << ".zw + (" << this->viewProjectionExpression() << " * vec4(" << ShaderVariable::ImposterReliefAxis << ", 0.0)).zw;" "\n"
				"\t" << position << ".z = imposterFrontClip.y > 1.0e-4 ? min(" << position << ".w * imposterFrontClip.x / imposterFrontClip.y, " << position << ".w) : " << position << ".w;" "\n"
			).str();
		}

		/* TAA sub-pixel jitter: applied HERE and nowhere else. Offsetting the clip position by
		 * jitter * W is exactly an NDC translation after the perspective division. Keeping it
		 * out of every matrix is what makes the velocity outputs jitter-free and, above all,
		 * keeps the frame-varying value out of the SINGLE-buffered view UBO (a push constant is
		 * recorded per draw, hence per-frame AND per-render-target by construction: only the
		 * main view sets a jitter, shadow maps / RTT / cubemaps push zero). */
		if ( this->isProjectionJitterPushed() )
		{
			outputInstructions += "\t" + std::string{m_positionOutput} + ".xy += ";
			outputInstructions += MatrixPC(PushConstant::Component::ProjectionJitter);
			outputInstructions += " * " + std::string{m_positionOutput} + ".w;" "\n";
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexPositionInTextureSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept
	{
		topInstructions.append((std::stringstream{} <<
			"\t" "const float positionTextureX = dot(-" << ShaderVariable::PositionViewSpace << ".xyz, " << ShaderVariable::TangentViewSpace << ");" "\n" <<
			"\t" "const float positionTextureY = dot(-" << ShaderVariable::PositionViewSpace << ".xyz, " << ShaderVariable::BinormalViewSpace << ");" "\n" <<
			"\t" "const float positionTextureZ = dot(-" << ShaderVariable::PositionViewSpace << ".xyz, " << ShaderVariable::NormalViewSpace << ");" "\n\n"
		).str());

		/* FIXME: Rework this to avoid code duplication. */
		if ( scope == VariableScope::Local )
		{
			topInstructions.append((std::stringstream{} << "	const vec4 " << ShaderVariable::PositionTextureSpace << " = vec4(positionTextureX, positionTextureY, positionTextureZ, 1.0);" "\n").str());
		}
		else
		{
			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PositionTextureSpace, GLSL::Smooth}) )
			{
				return false;
			}

			const auto subCode = (std::stringstream{} << '\t' << ShaderVariable::PositionTextureSpace << " = vec4(positionTextureX, positionTextureY, positionTextureZ, 1.0);" "\n").str();

			if ( scope != VariableScope::ToNextStage )
			{
				topInstructions.append(subCode);
			}
			else
			{
				outputInstructions.append(subCode);
			}
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexColor (Generator::Abstract & generator, std::string & outputInstructions) noexcept
	{
		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PrimaryVertexColor, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->declare(InputAttribute{VertexAttributeType::VertexColor}) )
		{
			return false;
		}

		outputInstructions += '\t';
		outputInstructions += ShaderVariable::PrimaryVertexColor;
		outputInstructions += " = ";
		outputInstructions += Attribute::Color;
		outputInstructions += ";\n";

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexTextureCoordinates (Generator::Abstract & generator, std::string & outputInstructions, const char * TCVariableName) noexcept
	{
		if ( std::strcmp(TCVariableName, ShaderVariable::Primary2DTextureCoordinates) == 0 )
		{
			/* A heightfield has no UV attribute: its coordinates are the world XZ, scaled. */
			if ( m_heightfieldSurfaceEnabled )
			{
				m_heightfieldTextureCoordinatesRequested = true;
			}
			else if ( !this->declare(InputAttribute{VertexAttributeType::Primary2DTextureCoordinates}) )
			{
				return false;
			}

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, TCVariableName, GLSL::Smooth}) )
			{
				return false;
			}

			outputInstructions.append((std::stringstream{} <<
				'\t' << TCVariableName << " = " << (m_heightfieldSurfaceEnabled ? "hfTextureCoordinates" : Attribute::Primary2DTextureCoordinates) << ";" "\n"
			).str());
		}
		else if ( std::strcmp(TCVariableName, ShaderVariable::Primary3DTextureCoordinates) == 0 )
		{
			/* ⚠️ ONE RULE, HERE, for every pass and every material (owner, 2026-12-24). A geometry that carries 3D
			 * primary coordinates passes them through. Any other surface of a renderable gets (UV, frame index): the
			 * layer of a flipbook's texture array, the member every matrix push-constant block ends its matrices with
			 * (Generator::Abstract::declareMatrixPushConstantBlock()) and every instance writes in every pass. A static
			 * material pushes 0: a volume texture on such a surface reads its first slice.
			 * Until then this branch declared the 3D ATTRIBUTE whatever the geometry, and the colour pass alone built
			 * the pair beside it: on a 2D-UV geometry the depth-only pass of an animated cutout had no program ("The
			 * vertex shader '…' needs 3D primary texture coordinates attributes version, but the geometry '…' do not provide these.", then "Unable to generate
			 * the shadow-casting program: the instance casts no shadow in this render target.").
			 * A synthesized surface (a heightfield, an ocean) has no UV attribute and still gives UVs: the stage's own,
			 * never the vertex buffer's (the FFT ocean's animated normal map lost sv3DTexCoord0 that way, 2026-09-28).
			 * A generator without a renderable (an overlay, a gizmo) has no geometry to ask:
			 * it keeps the attribute, and the vertex buffer format refuses it when its flags lack it. */
			const auto * geometry = generator.getGeometryInterface();
			const bool builtFromFrameIndex = m_heightfieldSurfaceEnabled || (geometry != nullptr && !geometry->primaryTextureCoordinates3DEnabled());

			if ( builtFromFrameIndex )
			{
				if ( m_heightfieldSurfaceEnabled )
				{
					m_heightfieldTextureCoordinatesRequested = true;
				}
				else if ( !this->declare(InputAttribute{VertexAttributeType::Primary2DTextureCoordinates}) )
				{
					return false;
				}
			}
			else if ( !this->declare(InputAttribute{VertexAttributeType::Primary3DTextureCoordinates}) )
			{
				return false;
			}

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, TCVariableName, GLSL::Smooth}) )
			{
				return false;
			}

			if ( builtFromFrameIndex )
			{
				outputInstructions.append((std::stringstream{} <<
					'\t' << TCVariableName << " = vec3(" << (m_heightfieldSurfaceEnabled ? "hfTextureCoordinates" : Attribute::Primary2DTextureCoordinates) << ", " << MatrixPC(PushConstant::Component::FrameIndex) << ");" "\n"
				).str());
			}
			else
			{
				outputInstructions.append((std::stringstream{} <<
					'\t' << TCVariableName << " = " << Attribute::Primary3DTextureCoordinates << ";" "\n"
				).str());
			}
		}
		else if ( std::strcmp(TCVariableName, ShaderVariable::Secondary2DTextureCoordinates) == 0 )
		{
			if ( !this->declare(InputAttribute{VertexAttributeType::Secondary2DTextureCoordinates}) )
			{
				return false;
			}

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, TCVariableName, GLSL::Smooth}) )
			{
				return false;
			}

			outputInstructions.append((std::stringstream{} <<
				'\t' << TCVariableName << " = " << Attribute::Secondary2DTextureCoordinates << ";" "\n"
			).str());
		}
		else if ( std::strcmp(TCVariableName, ShaderVariable::Secondary3DTextureCoordinates) == 0 )
		{
			if ( !this->declare(InputAttribute{VertexAttributeType::Secondary3DTextureCoordinates}) )
			{
				return false;
			}

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, TCVariableName, GLSL::Smooth}) )
			{
				return false;
			}

			outputInstructions.append((std::stringstream{} <<
				'\t' << TCVariableName << " = " << Attribute::Secondary3DTextureCoordinates << ";" "\n"
			).str());
		}
		else
		{
			TraceError{ClassId} << "Texture coordinates variable '" << TCVariableName << "' is not handled !";

			return false;
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexVectorInWorldSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VertexAttributeType vectorType, VariableScope scope) noexcept
	{
		const char * attributeName = nullptr;
		const char * vectorName = nullptr;

		switch ( vectorType )
		{
			case VertexAttributeType::Tangent :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Tangent);
				vectorName = ShaderVariable::TangentWorldSpace;
				break;

			case VertexAttributeType::Binormal :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Binormal);
				vectorName = ShaderVariable::BinormalWorldSpace;
				break;

			case VertexAttributeType::Normal :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Normal);
				vectorName = ShaderVariable::NormalWorldSpace;
				break;

			/* NOTE: Ignorable "Unreachable code" warning. */
			default :
				Tracer::error(ClassId, "The synthetic vertex vector in world space can only be the tangent, the bi-normal or the normal !");

				return false;
		}

		if ( !this->declareFrameAttribute(vectorType) )
		{
			return false;
		}

		std::stringstream code{};

		code << '\t';

		if ( scope == VariableScope::Local )
		{
			code << "const vec3 ";
		}
		else if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, vectorName, GLSL::Smooth}) )
		{
			return false;
		}

		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		/* NOTE: w=0.0 because normals are direction vectors, not points.
		 * Using w=1.0 would incorrectly apply the model matrix translation to the normal. */
		code << vectorName << " = (" << modelMatrix << " * vec4(" << attributeName << ", 0.0)).xyz;" "\n";

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(code.str());
		}
		else
		{
			outputInstructions.append(code.str());
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeVertexVectorInViewSpace (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VertexAttributeType vectorType, VariableScope scope) noexcept
	{
		const char * attributeName = nullptr;
		const char * vectorName = nullptr;

		switch ( vectorType )
		{
			case VertexAttributeType::Tangent :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Tangent);
				vectorName = ShaderVariable::TangentViewSpace;
				break;

			case VertexAttributeType::Binormal :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Binormal);
				vectorName = ShaderVariable::BinormalViewSpace;
				break;

			case VertexAttributeType::Normal :
				attributeName = this->vertexFrameExpression(VertexAttributeType::Normal);
				vectorName = ShaderVariable::NormalViewSpace;
				break;

			/* NOTE: Ignorable "Unreachable code" warning. */
			default :
				Tracer::error(ClassId, "The synthetic vertex vector in view space can only be the tangent, the bi-normal or the normal !");

				return false;
		}

		if ( !this->declareFrameAttribute(vectorType) )
		{
			return false;
		}

		std::stringstream code{};

		code << '\t';

		if ( scope == VariableScope::Local )
		{
			code << "const vec3 ";
		}
		else if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, vectorName, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->prepareNormalMatrix() )
		{
			return false;
		}

		code << vectorName << " = normalize(" << ShaderVariable::NormalMatrix << " * " << attributeName << ");" "\n";

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(code.str());
		}
		else
		{
			outputInstructions.append(code.str());
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeWorldTBNMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept
	{
		if ( !this->declareFrameAttribute(VertexAttributeType::Tangent) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Binormal) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Normal) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(3), GLSL::Matrix3, ShaderVariable::WorldTBNMatrix, GLSL::Smooth}) )
		{
			return false;
		}

		/* NOTE: The one resolution of the world model matrix, shared with the world-space vectors. */
		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		const auto * const tanExpr = this->vertexFrameExpression(VertexAttributeType::Tangent);
		const auto * const binExpr = this->vertexFrameExpression(VertexAttributeType::Binormal);
		const auto * const norExpr = this->vertexFrameExpression(VertexAttributeType::Normal);

		topInstructions.append((std::stringstream{} <<
			"	const vec3 worldT = normalize((" << modelMatrix << " * vec4(" << tanExpr << ", 0.0)).xyz);" "\n"
			"	const vec3 worldB = normalize((" << modelMatrix << " * vec4(" << binExpr << ", 0.0)).xyz);" "\n"
			"	const vec3 worldN = normalize((" << modelMatrix << " * vec4(" << norExpr << ", 0.0)).xyz);" "\n"
		).str());

		const auto matrixCode = (std::stringstream{} <<
			'\t' << ShaderVariable::WorldTBNMatrix << " = mat3(worldT, worldB, worldN);" "\n"
		).str();

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(matrixCode);
		}
		else
		{
			outputInstructions.append(matrixCode);
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeViewTBNMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept
	{
		if ( !this->declareFrameAttribute(VertexAttributeType::Tangent) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Binormal) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Normal) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(3), GLSL::Matrix3, ShaderVariable::ViewTBNMatrix, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->prepareNormalMatrix() )
		{
			return false;
		}

		{
			const auto * const tanExpr = this->vertexFrameExpression(VertexAttributeType::Tangent);
			const auto * const binExpr = this->vertexFrameExpression(VertexAttributeType::Binormal);
			const auto * const norExpr = this->vertexFrameExpression(VertexAttributeType::Normal);

			topInstructions.append((std::stringstream{} <<
				"	const vec3 viewT = normalize(" << ShaderVariable::NormalMatrix << " * " << tanExpr << ");" "\n"
				"	const vec3 viewB = normalize(" << ShaderVariable::NormalMatrix << " * " << binExpr << ");" "\n"
				"	const vec3 viewN = normalize(" << ShaderVariable::NormalMatrix << " * " << norExpr << ");" "\n"
			).str());
		}

		const auto matrixCode = (std::stringstream{} << '\t' << ShaderVariable::ViewTBNMatrix << " = transpose(mat3(viewT, viewB, viewN));" "\n").str();

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(matrixCode);
		}
		else
		{
			outputInstructions.append(matrixCode);
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeTangentToWorldMatrix (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions, VariableScope scope) noexcept
	{
		if ( !this->declareFrameAttribute(VertexAttributeType::Tangent) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Binormal) )
		{
			return false;
		}

		if ( !this->declareFrameAttribute(VertexAttributeType::Normal) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(3), GLSL::Matrix3, ShaderVariable::TangentToWorldMatrix, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->prepareNormalMatrix() )
		{
			return false;
		}

		const auto * const tanExpr = this->vertexFrameExpression(VertexAttributeType::Tangent);
		const auto * const binExpr = this->vertexFrameExpression(VertexAttributeType::Binormal);
		const auto * const norExpr = this->vertexFrameExpression(VertexAttributeType::Normal);

		const auto matrixCode = (std::stringstream{} <<
			'\t' << ShaderVariable::TangentToWorldMatrix << " = " << ShaderVariable::NormalMatrix << " * mat3(" << tanExpr << ", " << binExpr << ", " << norExpr << ");" "\n"
		).str();

		if ( scope != VariableScope::ToNextStage )
		{
			topInstructions.append(matrixCode);
		}
		else
		{
			outputInstructions.append(matrixCode);
		}

		return true;
	}

	bool
	AbstractVertexStage::synthesizeRequestInstructions (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept
	{
		for ( const auto & [variableType, variableScope] : m_requests )
		{
			if ( std::strcmp(variableType, ShaderVariable::PositionScreenSpace) == 0 )
			{
				if ( !this->synthesizeVertexPositionInScreenSpace(outputInstructions) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::PositionWorldSpace) == 0 )
			{
				if ( !this->synthesizeVertexPositionInWorldSpace(generator, topInstructions, outputInstructions, variableScope, false) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::GLPositionWorldSpace) == 0 )
			{
				if ( !this->synthesizeVertexPositionInWorldSpace(generator, topInstructions, outputInstructions, variableScope, true) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::RestPositionModelSpace) == 0 )
			{
				if ( !this->synthesizeRestPositionInModelSpace(generator, outputInstructions) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::ModelScale) == 0 )
			{
				if ( !this->synthesizeModelScale(generator, outputInstructions) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::PositionViewSpace) == 0 )
			{
				if ( !this->synthesizeVertexPositionInViewSpace(generator, topInstructions, outputInstructions, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::PositionTextureSpace) == 0 )
			{
				if ( !this->synthesizeVertexPositionInTextureSpace(generator, topInstructions, outputInstructions, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::PrimaryVertexColor) == 0 )
			{
				if ( !this->synthesizeVertexColor(generator, outputInstructions) )
				{
					return false;
				}

				continue;
			}

			/* Texture coordinates flavors. */
			{
				constexpr std::array< const char *, 4 > textureCoordinates{
					ShaderVariable::Primary2DTextureCoordinates,
					ShaderVariable::Primary3DTextureCoordinates,
					ShaderVariable::Secondary2DTextureCoordinates,
					ShaderVariable::Secondary3DTextureCoordinates
				};

				bool found = false;

				for ( const auto & shaderVariable : textureCoordinates )
				{
					if ( std::strcmp(variableType, shaderVariable) != 0 )
					{
						continue;
					}

					if ( !this->synthesizeVertexTextureCoordinates(generator, outputInstructions, shaderVariable) )
					{
						return false;
					}

					found = true;
				}

				if ( found )
				{
					continue;
				}
			}

			if ( std::strcmp(variableType, ShaderVariable::TangentWorldSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInWorldSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Tangent, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::TangentViewSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInViewSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Tangent, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::BinormalWorldSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInWorldSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Binormal, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::BinormalViewSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInViewSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Binormal, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::NormalWorldSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInWorldSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Normal, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::NormalViewSpace) == 0 )
			{
				if ( !this->synthesizeVertexVectorInViewSpace(generator, topInstructions, outputInstructions, VertexAttributeType::Normal, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::WorldTBNMatrix) == 0 )
			{
				if ( !this->synthesizeWorldTBNMatrix(generator, topInstructions, outputInstructions, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::ViewTBNMatrix) == 0 )
			{
				if ( !this->synthesizeViewTBNMatrix(generator, topInstructions, outputInstructions, variableScope) )
				{
					return false;
				}

				continue;
			}

			if ( std::strcmp(variableType, ShaderVariable::TangentToWorldMatrix) == 0 )
			{
				if ( !this->synthesizeTangentToWorldMatrix(generator, topInstructions, outputInstructions, variableScope) )
				{
					return false;
				}

				continue;
			}
		}

		return true;
	}

	const char *
	AbstractVertexStage::vertexFrameExpression (VertexAttributeType vectorType) const noexcept
	{
		/* A beam is an unlit emissive ribbon: its frame is declared by prepareBeamRibbon(). */
		/* A path is an unlit ribbon facing the eye, like the beam: its frame is declared by preparePathRibbon(). */
		if ( m_pathRibbonEnabled )
		{
			switch ( vectorType )
			{
				case VertexAttributeType::Tangent :
					return "pathTangent";

				case VertexAttributeType::Binormal :
					return "pathBinormal";

				case VertexAttributeType::Normal :
					return "pathNormal";

				default :
					return nullptr;
			}
		}

		if ( m_beamRibbonEnabled )
		{
			switch ( vectorType )
			{
				case VertexAttributeType::Tangent :
					return "beamTangent";

				case VertexAttributeType::Binormal :
					return "beamBinormal";

				case VertexAttributeType::Normal :
					return "beamNormal";

				default :
					return nullptr;
			}
		}

		/* The frame follows the normal the material's displacement gives (generateMaterialDisplacementCode()). */
		if ( m_materialDisplacementEnabled )
		{
			switch ( vectorType )
			{
				case VertexAttributeType::Tangent :
					return "displacedTangent";

				case VertexAttributeType::Binormal :
					return "displacedBinormal";

				case VertexAttributeType::Normal :
					return "displacedNormal";

				default :
					return nullptr;
			}
		}

		switch ( vectorType )
		{
			case VertexAttributeType::Tangent :
				if ( m_imposterBillboardEnabled )
				{
					return "imposterTangent";
				}

				if ( m_heightfieldSurfaceEnabled )
				{
					return "hfTangent";
				}

				return m_skinningEnabled ? "skinnedTangent" : Attribute::Tangent;

			case VertexAttributeType::Binormal :
				if ( m_imposterBillboardEnabled )
				{
					return "imposterBinormal";
				}

				if ( m_heightfieldSurfaceEnabled )
				{
					return "hfBinormal";
				}

				return m_skinningEnabled ? "skinnedBinormal" : Attribute::Binormal;

			case VertexAttributeType::Normal :
				if ( m_imposterBillboardEnabled )
				{
					return "imposterNormal";
				}

				if ( m_heightfieldSurfaceEnabled )
				{
					return "hfNormal";
				}

				return m_skinningEnabled ? "skinnedNormal" : Attribute::Normal;

			default :
				return nullptr;
		}
	}

	bool
	AbstractVertexStage::declareFrameAttribute (VertexAttributeType vectorType) noexcept
	{
		/* The billboard and the beam ribbon synthesize their frame (prepareImposterBillboard(), prepareBeamRibbon()). */
		if ( m_imposterBillboardEnabled || m_beamRibbonEnabled || m_pathRibbonEnabled )
		{
			return true;
		}

		if ( m_heightfieldSurfaceEnabled )
		{
			m_heightfieldFrameRequested = true;

			return true;
		}

		return this->declare(InputAttribute{vectorType});
	}

	bool
	AbstractVertexStage::resolveWorldModelMatrix (std::string & expression) noexcept
	{
		/* An instanced sprite computes its matrix from its position and its scaling. The one of a unique sprite is turned to the
		 * camera by the CPU, and arrives as any other one. */
		if ( this->isInstancingEnabled() && this->isBillBoardingEnabled() )
		{
			if ( !this->prepareSpriteModelMatrix() )
			{
				return false;
			}

			expression = ShaderVariable::SpriteModelMatrix;
		}
		else if ( this->isInstancingEnabled() )
		{
			if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
			{
				return false;
			}

			expression = Attribute::ModelMatrix;
		}
		else if ( this->isInstanceTransformsEnabled() && !this->isCubemapModeEnabled() && !this->isCSMModeEnabled() )
		{
			this->prepareInstanceModelMatrix();

			expression = ShaderVariable::InstanceModelMatrix;
		}
		else
		{
			expression = MatrixPC(PushConstant::Component::ModelMatrix);
		}

		return true;
	}

	std::string
	AbstractVertexStage::generateHeightfieldSurfaceCode () const noexcept
	{
		using namespace Graphics::Geometry;

		/* An ocean (Geometry::OceanSurface): the CDLOD patch on an infinite plane — placed in its node, geomorphed
		 * toward the next level exactly as a terrain's (Strugar, JGT 2009, § 3.3) — then displaced by the FFT cascades,
		 * read at the UNDISPLACED lattice point (Tessendorf's choppy waves move the vertex sideways), each cascade faded
		 * where the vertex spacing cannot hold it. */
		if ( m_oceanSurfaceEnabled )
		{
			const std::string node{MatrixPC(PushConstant::Component::HeightfieldNode)};
			const std::string camera{MatrixPC(PushConstant::Component::HeightfieldCamera)};
			const std::string lattice{OceanSurface::LatticePositionVariable};
			std::string code =
				"\t" "/* Ocean surface: CDLOD patch on the sea plane, displaced by the FFT cascades. */" "\n"
				"\t" "const vec4 hfNode = " + node + ";" "\n"
				"\t" "const vec3 hfEye = " + camera + ".xyz;" "\n"
				"\t" "const float hfStep = hfNode.z / ocSurface.grid.w;" "\n"
				"\t" "const int hfLOD = int(hfNode.w);" "\n"
				"\t" "const vec2 hfGrid = " + std::string{Attribute::Position} + ".xz;" "\n"
				"\t" "const vec2 hfFlat = hfNode.xy + (hfGrid * hfStep);" "\n"
				"\t" "const vec4 hfRange = ocSurface.levelsOfDetail[hfLOD];" "\n"
				"\t" "const float hfMorph = clamp((distance(hfEye, vec3(hfFlat.x, ocSurface.level.x, hfFlat.y)) - hfRange.x) * hfRange.y, 0.0, 1.0);" "\n"
				"\t" "const vec2 " + lattice + " = hfNode.xy + ((hfGrid - (mod(hfGrid, 2.0) * hfMorph)) * hfStep);" "\n"
				"\t" "const float ocSpacing = hfStep * (1.0 + hfMorph);" "\n"
				"\t" "const vec3 ocDisplacementHere = ocDisplacementAt(" + lattice + ", ocSpacing);" "\n"
				"\t" "const vec3 hfPosition = vec3(" + lattice + ".x + ocDisplacementHere.x, ocSurface.level.x + ocDisplacementHere.y, " + lattice + ".y + ocDisplacementHere.z);" "\n";

			/* The velocity's previous position: the same lattice point, the previous frame's waves. The geomorph is the
			 * current one — as the terrain's, the camera-driven slide is left out of the velocity. */
			if ( m_previousOceanRequired )
			{
				const std::string previous{OceanSurface::PreviousPositionVariable};

				code +=
					"\t" "const vec3 ocDisplacementBefore = ocPreviousDisplacementAt(" + lattice + ", ocSpacing);" "\n"
					"\t" "const vec3 " + previous + " = vec3(" + lattice + ".x + ocDisplacementBefore.x, ocSurface.level.x + ocDisplacementBefore.y, " + lattice + ".y + ocDisplacementBefore.z);" "\n";
			}

			if ( m_heightfieldFrameRequested )
			{
				code +=
					"\t" "const vec3 hfNormal = ocNormalAt(" + lattice + ", ocSpacing);" "\n"
					"\t" "const vec3 hfTangent = normalize(vec3(hfNormal.y, -hfNormal.x, 0.0));" "\n"
					"\t" "const vec3 hfBinormal = cross(hfNormal, hfTangent);" "\n";
			}

			if ( m_heightfieldTextureCoordinatesRequested )
			{
				code += "\t" "const vec2 hfTextureCoordinates = (" + lattice + " * ocSurface.textureCoordinates.xy) + ocSurface.textureCoordinates.zw;" "\n";
			}

			code += "\n";

			return code;
		}

		const std::string surface{HeightfieldSurface::UniformBlockInstance};
		const std::string node{MatrixPC(PushConstant::Component::HeightfieldNode)};
		const std::string camera{MatrixPC(PushConstant::Component::HeightfieldCamera)};

		/* Strugar's CDLOD vertex program (JGT 2009, § 3.3), on a clipmap instead of one heightmap:
		 * - the patch point g (integers 0..G) is placed in the node: flat = origin + g · step;
		 * - the morph factor grows from 0 to 1 over the last part of the node's range, measured from
		 *   the camera the levels were SELECTED for (pushed per pass) to the unmorphed vertex;
		 * - the odd coordinates slide by one cell toward the even ones, so at 1 the patch IS the next
		 *   level's patch (degenerate triangles fill the rest);
		 * - the height blends from the node's clip level to the next one with the same factor: a fully
		 *   morphed vertex reads exactly what the coarser neighbour reads, and no seam is left to stitch. */
		std::string code =
			"\t" "/* Heightfield surface: CDLOD patch on the height clipmap. */" "\n"
			"\t" "const vec4 hfNode = " + node + ";" "\n"
			"\t" "const vec3 hfEye = " + camera + ".xyz;" "\n"
			"\t" "const float hfStep = hfNode.z / " + surface + ".grid.w;" "\n"
			"\t" "const int hfLastLevel = int(" + surface + ".grid.z) - 1;" "\n"
			"\t" "const int hfLOD = int(hfNode.w);" "\n"
			"\t" "const int hfFineLevel = min(hfLOD, hfLastLevel);" "\n"
			"\t" "const int hfCoarseLevel = min(hfLOD + 1, hfLastLevel);" "\n"
			"\t" "const vec2 hfGrid = " + std::string{Attribute::Position} + ".xz;" "\n"
			"\t" "const vec2 hfFlat = hfNode.xy + (hfGrid * hfStep);" "\n"
			"\t" "const vec4 hfRange = " + surface + ".levelsOfDetail[hfLOD];" "\n"
			"\t" "const float hfMorph = clamp((distance(hfEye, vec3(hfFlat.x, hfHeight(hfFlat, hfFineLevel), hfFlat.y)) - hfRange.x) * hfRange.y, 0.0, 1.0);" "\n"
			"\t" "const vec2 hfMorphed = hfNode.xy + ((hfGrid - (mod(hfGrid, 2.0) * hfMorph)) * hfStep);" "\n"
			"\t" "const vec3 hfPosition = vec3(hfMorphed.x, mix(hfHeight(hfMorphed, hfFineLevel), hfHeight(hfMorphed, hfCoarseLevel), hfMorph), hfMorphed.y);" "\n";

		/* The frame is a function of the normal (Khronos convention, like the grid it replaces:
		 * T = dP/du along +X, B = N x T). The shadow pass asks for none of it. */
		if ( m_heightfieldFrameRequested )
		{
			code +=
				"\t" "const vec3 hfNormal = normalize(mix(hfNormalAt(hfMorphed, hfFineLevel), hfNormalAt(hfMorphed, hfCoarseLevel), hfMorph));" "\n"
				"\t" "const vec3 hfTangent = normalize(vec3(hfNormal.y, -hfNormal.x, 0.0));" "\n"
				"\t" "const vec3 hfBinormal = cross(hfNormal, hfTangent);" "\n";
		}

		if ( m_heightfieldTextureCoordinatesRequested )
		{
			code += "\t" "const vec2 hfTextureCoordinates = (hfMorphed * " + surface + ".textureCoordinates.xy) + " + surface + ".textureCoordinates.zw;" "\n";
		}

		code += "\n";

		return code;
	}

	bool
	AbstractVertexStage::declareHeightfieldPixelFrameOutputs (Generator::Abstract & generator, std::string & outputInstructions) noexcept
	{
		using namespace Graphics::Geometry;

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, HeightfieldSurface::PixelPositionVarying, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(3), GLSL::Matrix3, HeightfieldSurface::PixelToWorldVarying, GLSL::Flat}) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(3), GLSL::Matrix3, HeightfieldSurface::PixelToViewVarying, GLSL::Flat}) )
		{
			return false;
		}

		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) || !this->prepareNormalMatrix() )
		{
			return false;
		}

		/* The same two rotations the vertex stage applies to a surface vector
		 * (synthesizeVertexVectorInWorldSpace() / synthesizeVertexVectorInViewSpace()), handed flat so
		 * the fragment stage applies them to the vector of ITS pixel. */
		outputInstructions.append((std::stringstream{} <<
			/* An ocean's frame is a function of the UNDISPLACED lattice point: the choppy waves move the vertex sideways. */
			'\t' << HeightfieldSurface::PixelPositionVarying << " = " << (m_oceanSurfaceEnabled ? Graphics::Geometry::OceanSurface::LatticePositionVariable : "hfPosition.xz") << ";" "\n" <<
			'\t' << HeightfieldSurface::PixelToWorldVarying << " = mat3(" << modelMatrix << ");" "\n" <<
			'\t' << HeightfieldSurface::PixelToViewVarying << " = " << ShaderVariable::NormalMatrix << ";" "\n"
		).str());

		return true;
	}

	const char *
	AbstractVertexStage::vertexPositionExpression () const noexcept
	{
		/* A beam ribbon: the strip point placed on the beam, across it, facing the eye (BeamGLSL). */
		if ( m_beamRibbonEnabled )
		{
			return "beamPosition";
		}

		/* A path ribbon: the vertex pulled from the path's points, placed across its segment (PathGLSL). */
		if ( m_pathRibbonEnabled )
		{
			return "pathPosition";
		}

		/* An imposter billboard: the quad corner placed in object space, facing the eye. */
		if ( m_imposterBillboardEnabled )
		{
			return "imposterPosition";
		}

		/* A heightfield is its own displacement stage: the patch point placed and lifted. */
		if ( m_heightfieldSurfaceEnabled )
		{
			return "hfPosition";
		}

		/* The chain is skinning -> wind -> material -> consumers: each link displaces what the previous
		 * one produced, never the raw attribute. */
		if ( m_materialDisplacementEnabled )
		{
			return "displacedPosition";
		}

		if ( m_vegetationWindEnabled )
		{
			return "windPosition";
		}

		if ( m_skinningEnabled )
		{
			return "skinnedPosition";
		}

		return Attribute::Position;
	}

	const char *
	AbstractVertexStage::previousVertexPositionExpression () const noexcept
	{
		/* An ocean: the lattice point displaced by the previous frame's cascades (generateHeightfieldSurfaceCode()).
		 * The ground does not move: a vertex's previous position is its current one. The geomorph does
		 * slide a vertex as the camera moves, by a fraction of a cell over the morph range — a motion
		 * the velocity buffer deliberately ignores rather than tracking the previous camera. */
		if ( m_oceanSurfaceEnabled )
		{
			return Graphics::Geometry::OceanSurface::PreviousPositionVariable;
		}

		if ( m_heightfieldSurfaceEnabled )
		{
			return "hfPosition";
		}

		/* The billboard turns with the eye, not with time: the velocity keeps the object's own motion only. */
		if ( m_imposterBillboardEnabled )
		{
			return "imposterPosition";
		}

		/* A beam moves with its endpoints AND with time (the arc): the ribbon re-evaluated with the previous model
		 * matrix and the previous scene time (prepareBeamRibbon()). It faces the CURRENT eye, like the billboard. */
		if ( m_beamRibbonEnabled )
		{
			return "previousBeamPosition";
		}

		/* A path: rebuilt from the points staged at the previous frame and the previous model matrix. */
		if ( m_pathRibbonEnabled )
		{
			return "previousPathPosition";
		}

		if ( m_materialDisplacementEnabled )
		{
			return "previousDisplacedPosition";
		}

		if ( m_vegetationWindEnabled )
		{
			return "previousWindPosition";
		}

		if ( m_skinningEnabled )
		{
			return "previousSkinnedPosition";
		}

		return Attribute::Position;
	}

	std::string
	AbstractVertexStage::viewProjectionExpression () const noexcept
	{
		if ( this->isCSMModeEnabled() )
		{
			return std::string{Keys::UniformBlock::View} + "." + Keys::UniformBlock::Component::CascadeViewProjectionMatrices + "[" + MatrixPC(PushConstant::Component::CascadeIndex) + "]";
		}

		return ViewUB(Keys::UniformBlock::Component::ViewProjectionMatrix, false);
	}

	std::string
	AbstractVertexStage::viewpointExpression () const noexcept
	{
		auto eye = "vec4(" + ViewUB(Keys::UniformBlock::Component::PositionWorldSpace, false) + ".xyz, 1.0)";

		/* A cubemap looks from one point, whatever the face. */
		if ( this->isCubemapModeEnabled() )
		{
			return eye;
		}

		/* An orthographic view has no eye: it looks along one direction, the one its depth varies along (the third row of the
		 * view-projection matrix). A conventional depth grows away from the viewer, a reversed one toward it. */
		const auto viewProjection = this->viewProjectionExpression();
		const auto depthDirection = "vec4(" + viewProjection + "[0][2], " + viewProjection + "[1][2], " + viewProjection + "[2][2], 0.0)";

		/* A cascade is always orthographic and conventional, and the position its view block holds is the one of the light's entity. */
		if ( this->isCSMModeEnabled() )
		{
			return "-" + depthDirection;
		}

		/* A 2D view is a camera, a spot light (perspective: the last term of the projection is 0) or a directional light (1). */
		const auto projection = ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false);

		/* The projection itself says which way its depth goes: its third diagonal term is negative when it is conventional. */
		return projection + "[3][3] == 0.0 ? " + eye + " : sign(" + projection + "[2][2]) * " + depthDirection;
	}

	bool
	AbstractVertexStage::prepareImposterBillboard (Generator::Abstract & generator) noexcept
	{
		if ( this->preparationAlreadyDone("imposterPosition") )
		{
			return true;
		}

		if ( m_skinningEnabled || m_vegetationWindEnabled || m_heightfieldSurfaceEnabled )
		{
			Tracer::error(ClassId, "An imposter billboard cannot be skinned, blown by the wind or a heightfield !");

			return false;
		}

		if ( !this->declare(InputAttribute{VertexAttributeType::Position}) )
		{
			return false;
		}

		/* Registers the model matrix's own preparation (instance-transforms SSBO) BEFORE this one. */
		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		const std::array< std::pair< const char *, const char * >, 11 > outputs{{
			{ShaderVariable::ImposterAtlasCoordinates0, GLSL::FloatVector2},
			{ShaderVariable::ImposterAtlasCoordinates1, GLSL::FloatVector2},
			{ShaderVariable::ImposterAtlasCoordinates2, GLSL::FloatVector2},
			{ShaderVariable::ImposterWeights, GLSL::FloatVector3},
			{ShaderVariable::ImposterCell0, GLSL::FloatVector2},
			{ShaderVariable::ImposterCell1, GLSL::FloatVector2},
			{ShaderVariable::ImposterCell2, GLSL::FloatVector2},
			{ShaderVariable::ImposterFrameRight, GLSL::FloatVector3},
			{ShaderVariable::ImposterFrameUp, GLSL::FloatVector3},
			{ShaderVariable::ImposterFrameBack, GLSL::FloatVector3},
			{ShaderVariable::ImposterReliefAxis, GLSL::FloatVector3}
		}};

		for ( size_t index = 0; index < outputs.size(); ++index )
		{
			/* The atlas coordinates interpolate over the quad; everything else is one value per instance. */
			const auto * interpolation = index < 3 ? GLSL::Smooth : GLSL::Flat;

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), outputs[index].second, outputs[index].first, interpolation}) )
			{
				return false;
			}
		}

		if ( m_imposterShadowPassEnabled )
		{
			if ( !this->isCubemapModeEnabled() && !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, ShaderVariable::ImposterReliefDepth, GLSL::Flat}) )
			{
				return false;
			}

			if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector3, ShaderVariable::ImposterViewTilts, GLSL::Smooth}) )
			{
				return false;
			}
		}

		if ( !ImposterGLSL::declareFunctions(*this) )
		{
			return false;
		}

		const std::string position{Attribute::Position};

		std::stringstream code;

		code <<
			"\t" "/* Octahedral imposter billboard, in object space. */" "\n"
			"\t" "const mat4 imposterModel = " << modelMatrix << ";" "\n"
			"\t" "const vec4 imposterViewpoint = " << this->viewpointExpression() << ";" "\n"
			"\t" "const vec4 imposterBounds = " << m_imposterBoundsExpression << ";" "\n"
			"\t" "const float imposterGridSize = " << m_imposterGridExpression << ".x;" "\n"
			"\t" "const vec3 imposterToEye = (inverse(imposterModel) * imposterViewpoint).xyz - (imposterBounds.xyz * imposterViewpoint.w);" "\n"
			"\t" "const mat3 imposterBillboard = imposterCellFrame(dot(imposterToEye, imposterToEye) > 0.0 ? imposterToEye : vec3(0.0, 0.0, 1.0));" "\n"
			"\t" "const vec3 imposterPosition = imposterBounds.xyz + (imposterBillboard[0] * " << position << ".x + imposterBillboard[1] * " << position << ".y) * imposterBounds.w;" "\n"
			"\t" "const vec3 imposterTangent = imposterBillboard[0];" "\n"
			"\t" "const vec3 imposterBinormal = imposterBillboard[1];" "\n"
			"\t" "const vec3 imposterNormal = imposterBillboard[2];" "\n"
			"\t" "/* The three views around the direction to the eye: octahedralLatticeBlend(), transcribed. */" "\n"
			"\t" "const vec2 imposterExact = clamp(imposterHemiEncode(imposterToEye), 0.0, 1.0) * (imposterGridSize - 1.0);" "\n"
			"\t" "const vec2 imposterBase = min(floor(imposterExact), vec2(imposterGridSize - 2.0));" "\n"
			"\t" "const vec2 imposterFraction = imposterExact - imposterBase;" "\n"
			"\t" "const bool imposterLower = imposterFraction.x + imposterFraction.y <= 1.0;" "\n"
			"\t" << ShaderVariable::ImposterCell0 << " = imposterLower ? imposterBase : imposterBase + vec2(1.0, 1.0);" "\n"
			"\t" << ShaderVariable::ImposterCell1 << " = imposterLower ? imposterBase + vec2(1.0, 0.0) : imposterBase + vec2(0.0, 1.0);" "\n"
			"\t" << ShaderVariable::ImposterCell2 << " = imposterLower ? imposterBase + vec2(0.0, 1.0) : imposterBase + vec2(1.0, 0.0);" "\n"
			"\t" << ShaderVariable::ImposterWeights << " = imposterLower ?" "\n"
			"\t\t" "vec3(1.0 - imposterFraction.x - imposterFraction.y, imposterFraction.x, imposterFraction.y) :" "\n"
			"\t\t" "vec3(imposterFraction.x + imposterFraction.y - 1.0, 1.0 - imposterFraction.x, 1.0 - imposterFraction.y);" "\n"
			"\t" << ShaderVariable::ImposterFrameRight << " = imposterBillboard[0];" "\n"
			"\t" << ShaderVariable::ImposterFrameUp << " = imposterBillboard[1];" "\n"
			"\t" << ShaderVariable::ImposterFrameBack << " = imposterBillboard[2];" "\n"
			"\t" << ShaderVariable::ImposterReliefAxis << " = (imposterModel * vec4(imposterBillboard[2] * imposterBounds.w, 0.0)).xyz;" "\n"
			"\t" "const vec3 imposterOffset = imposterPosition - imposterBounds.xyz;" "\n"
			"\t" << ShaderVariable::ImposterAtlasCoordinates0 << " = imposterAtlasCoordinates(" << ShaderVariable::ImposterCell0 << ", imposterOffset, imposterBounds.w, imposterGridSize);" "\n"
			"\t" << ShaderVariable::ImposterAtlasCoordinates1 << " = imposterAtlasCoordinates(" << ShaderVariable::ImposterCell1 << ", imposterOffset, imposterBounds.w, imposterGridSize);" "\n"
			"\t" << ShaderVariable::ImposterAtlasCoordinates2 << " = imposterAtlasCoordinates(" << ShaderVariable::ImposterCell2 << ", imposterOffset, imposterBounds.w, imposterGridSize);" "\n\n";

		if ( m_imposterShadowPassEnabled )
		{
			code << "\t" << ShaderVariable::ImposterViewTilts << " = vec3("
				"dot(imposterOffset, imposterCellDirection(" << ShaderVariable::ImposterCell0 << ", imposterGridSize)), "
				"dot(imposterOffset, imposterCellDirection(" << ShaderVariable::ImposterCell1 << ", imposterGridSize)), "
				"dot(imposterOffset, imposterCellDirection(" << ShaderVariable::ImposterCell2 << ", imposterGridSize))) / imposterBounds.w;" "\n\n";

			if ( !this->isCubemapModeEnabled() )
			{
				code << "\t" << ShaderVariable::ImposterReliefDepth << " = (" << this->viewProjectionExpression() << " * vec4(" << ShaderVariable::ImposterReliefAxis << ", 0.0)).zw;" "\n\n";
			}
		}

		m_uniquePreparations.emplace_back("imposterPosition", code.str());

		return true;
	}

	bool
	AbstractVertexStage::prepareBeamRibbon (Generator::Abstract & generator) noexcept
	{
		if ( this->preparationAlreadyDone("beamPosition") )
		{
			return true;
		}

		if ( m_skinningEnabled || m_vegetationWindEnabled || m_heightfieldSurfaceEnabled || m_imposterBillboardEnabled || m_pathRibbonEnabled )
		{
			Tracer::error(ClassId, "A beam ribbon cannot be skinned, blown by the wind, a heightfield, an imposter or a path !");

			return false;
		}

		/* The directory is indexed by the instance slot: the instance-transforms SSBO path only (like the path ribbon). */
		if ( this->isInstancingEnabled() || !this->isInstanceTransformsEnabled() || this->isCubemapModeEnabled() || this->isCSMModeEnabled() )
		{
			Tracer::error(ClassId, "A beam ribbon is drawn through a unique instance on the instance-transforms SSBO path only (never instanced, cubemap nor CSM) !");

			return false;
		}

		/* Registers the model matrix's own preparation (instance-transforms SSBO) BEFORE this one. No vertex attribute:
		 * every vertex is pulled from the beam's stations by gl_VertexIndex. */
		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		if ( !generator.declarePathBlocks(*this) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector2, ShaderVariable::BeamCoordinates, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::Float, ShaderVariable::BeamCoverage, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !BeamGLSL::declareFunctions(*this) )
		{
			return false;
		}

		/* One pixel at a distance of 1 (perspective) or anywhere (orthographic): 2 / (viewport height · P[1][1]). */
		const auto projection = ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false);
		const std::string pixel{"vec2(2.0 / max(" + ViewUB(Keys::UniformBlock::Component::ViewProperties, false) + ".y * abs(" + projection + "[1][1]), 1.0e-6), " + projection + "[2][3] != 0.0 ? 1.0 : 0.0)"};
		const std::string span{"ubPathDirectory.pathSpans[" + std::string{m_instanceIndexExpression} + "]"};

		std::stringstream code;

		/* The scene clock rides in the instance-transforms header (x this frame, y the previous one), beside the wind's. */
		code <<
			"\t" "/* Beam ribbon, pulled from the beam's stations, built in world space and brought back to the entity's space (Saphir BeamGLSL). */" "\n"
			"\t" "const mat4 beamModel = " << modelMatrix << ";" "\n"
			"\t" "const uvec4 beamSpan = " << span << ";" "\n"
			"\t" "const vec3 beamEye = " << ViewUB(Keys::UniformBlock::Component::PositionWorldSpace, false) << ".xyz;" "\n"
			"\t" "const vec2 beamPixel = " << pixel << ";" "\n"
			"\t" "const vec4 beamShapeParameters = " << m_beamShapeExpression << ";" "\n"
			"\t" "const vec4 beamMotionParameters = " << m_beamMotionExpression << ";" "\n"
			"\t" "vec2 beamCoordinates;" "\n"
			"\t" "const vec4 beamCurrentCorner = beamCorner(beamModel, beamSpan, gl_VertexIndex, ubInstanceTransforms.windTimes.x, beamShapeParameters, beamMotionParameters, beamEye, beamPixel, false, beamCoordinates);" "\n"
			"\t" "const vec3 beamPosition = beamCurrentCorner.xyz;" "\n"
			"\t" "const vec3 beamTangent = vec3(1.0, 0.0, 0.0);" "\n"
			"\t" "const vec3 beamBinormal = vec3(0.0, 1.0, 0.0);" "\n"
			"\t" "const vec3 beamNormal = vec3(0.0, 0.0, 1.0);" "\n"
			"\t" << ShaderVariable::BeamCoordinates << " = beamCoordinates;" "\n"
			"\t" << ShaderVariable::BeamCoverage << " = beamCurrentCorner.w;" "\n";

		/* The velocity pass: the same ribbon from the PREVIOUS stations (the render-side history), the previous model
		 * matrix (the instance-transforms entry, odd slot) and the previous scene time. It faces the CURRENT eye. */
		if ( m_previousBeamRequired )
		{
			const auto previousModelMatrix = "ubInstanceTransforms.instanceMatrices[" + std::string{m_instanceIndexExpression} + " * 2 + 1]";

			code <<
				"\t" "vec2 previousBeamCoordinates;" "\n"
				"\t" "const vec3 previousBeamPosition = beamCorner(" << previousModelMatrix << ", beamSpan, gl_VertexIndex, ubInstanceTransforms.windTimes.y, beamShapeParameters, beamMotionParameters, beamEye, beamPixel, true, previousBeamCoordinates).xyz;" "\n";
		}

		code << "\n";

		m_uniquePreparations.emplace_back("beamPosition", code.str());

		return true;
	}

	bool
	AbstractVertexStage::preparePathRibbon (Generator::Abstract & generator) noexcept
	{
		if ( this->preparationAlreadyDone("pathPosition") )
		{
			return true;
		}

		if ( m_skinningEnabled || m_vegetationWindEnabled || m_heightfieldSurfaceEnabled || m_imposterBillboardEnabled || m_beamRibbonEnabled )
		{
			Tracer::error(ClassId, "A path ribbon cannot be skinned, blown by the wind, a heightfield, an imposter or a beam !");

			return false;
		}

		/* The directory is indexed by the instance slot: the instance-transforms SSBO path only. */
		if ( this->isInstancingEnabled() || !this->isInstanceTransformsEnabled() || this->isCubemapModeEnabled() || this->isCSMModeEnabled() )
		{
			Tracer::error(ClassId, "A path ribbon is drawn through a unique instance on the instance-transforms SSBO path only (never instanced, cubemap nor CSM) !");

			return false;
		}

		/* Registers the model matrix's own preparation (instance-transforms SSBO) BEFORE this one. No vertex attribute:
		 * every vertex is pulled from the path SSBO by gl_VertexIndex. */
		std::string modelMatrix;

		if ( !this->resolveWorldModelMatrix(modelMatrix) )
		{
			return false;
		}

		if ( !generator.declarePathBlocks(*this) )
		{
			return false;
		}

		if ( !this->declare(StageOutput{generator.getNextShaderVariableLocation(), GLSL::FloatVector4, ShaderVariable::PathCoordinates, GLSL::Smooth}) )
		{
			return false;
		}

		if ( !PathGLSL::declareFunctions(*this) )
		{
			return false;
		}

		/* The pixel mode projects the points: the view, the projection (unjittered: the TAA jitter is a push constant
		 * applied to gl_Position) and the viewport in pixels. ⚠️ The view block has NO view matrix: the advanced path pushes
		 * V, the classic one pushes VP only — V = P⁻¹ · VP there (the block's projection is the one VP was built with). */
		const auto projectionMatrix = ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false);
		const std::string viewMatrix = this->isAdvancedMatricesEnabled() ?
			std::string{MatrixPC(PushConstant::Component::ViewMatrix)} :
			"(inverse(" + projectionMatrix + ") * " + MatrixPC(PushConstant::Component::ViewProjectionMatrix) + ")";
		const std::string span{"ubPathDirectory.pathSpans[" + std::string{m_instanceIndexExpression} + "]"};

		std::stringstream code;

		code <<
			"\t" "/* Path ribbon, pulled from the path SSBO, built in world space and brought back to the object space (Saphir PathGLSL). */" "\n"
			"\t" "const mat4 pathModel = " << modelMatrix << ";" "\n"
			"\t" "const uvec4 pathSpan = " << span << ";" "\n"
			"\t" "const vec3 pathEye = " << ViewUB(Keys::UniformBlock::Component::PositionWorldSpace, false) << ".xyz;" "\n"
			"\t" "const mat4 pathView = " << viewMatrix << ";" "\n"
			"\t" "const mat4 pathProjection = " << ViewUB(Keys::UniformBlock::Component::ProjectionMatrix, false) << ";" "\n"
			"\t" "const vec2 pathViewport = " << ViewUB(Keys::UniformBlock::Component::ViewProperties, false) << ".xy;" "\n"
			"\t" "const vec4 pathStyle = " << m_pathStyleExpression << ";" "\n"
			"\t" "const vec4 pathPlacement = " << m_pathPlacementExpression << ";" "\n"
			"\t" "vec4 pathCoordinates;" "\n"
			"\t" "const vec3 pathPosition = pathCorner(pathModel, pathSpan, gl_VertexIndex, false, pathStyle, pathPlacement, pathEye, pathView, pathProjection, pathViewport, pathCoordinates);" "\n"
			"\t" "const vec3 pathTangent = vec3(1.0, 0.0, 0.0);" "\n"
			"\t" "const vec3 pathBinormal = vec3(0.0, 1.0, 0.0);" "\n"
			"\t" "const vec3 pathNormal = vec3(0.0, 0.0, 1.0);" "\n"
			"\t" << ShaderVariable::PathCoordinates << " = pathCoordinates;" "\n";

		/* The velocity pass: the same ribbon from the PREVIOUS points (the render-side history staged beside the current
		 * ones) and the previous model matrix (the instance-transforms entry, odd slot). It faces the CURRENT eye. */
		if ( m_previousPathRequired )
		{
			const auto previousModelMatrix = "ubInstanceTransforms.instanceMatrices[" + std::string{m_instanceIndexExpression} + " * 2 + 1]";

			code <<
				"\t" "vec4 previousPathCoordinates;" "\n"
				"\t" "const vec3 previousPathPosition = pathCorner(" << previousModelMatrix << ", pathSpan, gl_VertexIndex, true, pathStyle, pathPlacement, pathEye, pathView, pathProjection, pathViewport, previousPathCoordinates);" "\n";
		}

		code << "\n";

		m_uniquePreparations.emplace_back("pathPosition", code.str());

		return true;
	}

	std::string
	AbstractVertexStage::generateVegetationWindCode (const char * baseExpression) const noexcept
	{
		const std::string base{baseExpression};
		const std::string color{Attribute::Color};

		/* The wind state rides in the instance-transforms SSBO header, beside the previous
		 * view-projection: per-frame state, and its PREVIOUS value sits where the motion-vector
		 * pass already reads its own.
		 * ⚠️ CONTINUITY is the contract (owner, 2026-09-23: the wind tore the trees apart): every term is a
		 * continuous function over the tree, so two vertices at a junction move together. R and G are
		 * continuous along the skeleton (TreeSkinner), B is shared by a whole limb, the spatial phase is a
		 * smooth function of the position, and the flutter is 0 at every petiole (card V = 1). */
		std::string code =
			"\t" "/* Vegetation wind. R trunk bend, G branch bend (cumulative from the trunk), B limb phase. */" "\n"
			"\t" "vec3 windDirection = ubInstanceTransforms.windDirectionStrength.xyz;" "\n"
			"\t" "float windAmplitude = ubInstanceTransforms.windDirectionStrength.w * (1.0 + ubInstanceTransforms.windTimes.z);" "\n"
			"\t" "float windSpatial = dot(" + base + ".xz, vec2(0.27, 0.19));" "\n"
			"\t" "float windLimbPhase = " + color + ".b * 6.2831853;" "\n";

		if ( m_vegetationFlutterEnabled )
		{
			code +=
				"\t" "float windFlutterWeight = 1.0 - " + std::string{Attribute::Primary2DTextureCoordinates} + ".y;" "\n"
				"\t" "float windFlutterPhase = dot(" + base + ", vec3(5.1, 3.7, 4.3));" "\n";
		}

		const auto offsetCode = [&color, this] (const std::string & target, const std::string & timeExpression) {
			std::string offset =
				"\t" "{" "\n"
				"\t\t" "float windTime = " + timeExpression + ";" "\n"
				"\t\t" "float trunkWave = sin(windTime * 0.9 + windSpatial);" "\n"
				"\t\t" "float branchWave = sin(windTime * 2.7 + windSpatial + windLimbPhase);" "\n"
				"\t\t" + target + " += windDirection * (" + color + ".r * trunkWave + " + color + ".g * branchWave * 0.45) * windAmplitude;" "\n";

			if ( m_vegetationFlutterEnabled )
			{
				offset += "\t\t" + target + ".y += windFlutterWeight * sin(windTime * 9.0 + windFlutterPhase) * windAmplitude * 0.08;" "\n";
			}

			return offset + "\t" "}" "\n";
		};

		/* Two scales, not one sine: the trunk carries everything slowly, the branch beats faster
		 * over it, the leaf faster still. A single global sine reads as a breathing blob. */
		code += "\t" "vec3 windPosition = " + base + ";" "\n";
		code += offsetCode("windPosition", "ubInstanceTransforms.windTimes.x");

		if ( m_previousWindRequired )
		{
			code += "\t" "vec3 previousWindPosition = " + base + ";" "\n";
			code += offsetCode("previousWindPosition", "ubInstanceTransforms.windTimes.y");
		}

		code += "\n";

		return code;
	}

	std::string
	AbstractVertexStage::generateMaterialDisplacementCode (const std::string & modelMatrix) const noexcept
	{
		/* What the previous links of the chain produced. */
		const auto chained = [this] (const char * wind, const char * skinned) -> std::string {
			if ( m_vegetationWindEnabled )
			{
				return wind;
			}

			return m_skinningEnabled ? skinned : Attribute::Position;
		};

		const auto position = chained("windPosition", "skinnedPosition");
		const auto previousPosition = chained("previousWindPosition", "previousSkinnedPosition");
		const std::string normal{m_skinningEnabled ? "skinnedNormal" : Attribute::Normal};
		const std::string tangent{m_skinningEnabled ? "skinnedTangent" : Attribute::Tangent};
		const std::string binormal{m_skinningEnabled ? "skinnedBinormal" : Attribute::Binormal};
		const std::string textureCoordinates{m_displacementReadsTextureCoordinates ? std::string{Attribute::Primary2DTextureCoordinates} + ".xy" : "vec2(0.0)"};
		const std::string color{m_displacementReadsVertexColor ? Attribute::Color : "vec4(1.0)"};
		const std::string function{DisplaceFunction};

		/* The previous pose has its own normal: a vertex pushed along it reports the turn of the bone. */
		const std::string previousNormal{m_skinningEnabled ? "previousSkinnedNormal" : Attribute::Normal};

		const auto call = [&function, &textureCoordinates, &color] (const std::string & from, const std::string & along, const std::string & matrix, const std::string & time, const char * toPosition, const char * toNormal) {
			return function + '(' + from + ", " + along + ", " + textureCoordinates + ", " + color + ", " + matrix + ", " + (time.empty() ? "0.0" : time) + ", " + toPosition + ", " + toNormal + ");" "\n";
		};

		/* NOTE: A null normal (the material wrote nothing usable) keeps the one of the geometry. */
		std::string code =
			"\t" "/* The displacement of the material. */" "\n"
			"\t" "vec3 displacedPosition;" "\n"
			"\t" "vec3 displacedNormal;" "\n"
			"\t" + call(position, normal, modelMatrix, m_displacementTime, "displacedPosition", "displacedNormal") +
			"\t" "displacedNormal = dot(displacedNormal, displacedNormal) > 1.0e-12 ? normalize(displacedNormal) : " + normal + ";" "\n";

		const bool hasTangent = m_vertexAttributes.contains(Graphics::VertexAttributeType::Tangent);

		/* The frame stays orthogonal to the new normal (Gram-Schmidt), and keeps its handedness. */
		if ( hasTangent )
		{
			code +=
				"\t" "vec3 displacedTangent = " + tangent + " - displacedNormal * dot(displacedNormal, " + tangent + ");" "\n"
				"\t" "displacedTangent = dot(displacedTangent, displacedTangent) > 1.0e-12 ? normalize(displacedTangent) : " + tangent + ";" "\n";
		}

		if ( m_vertexAttributes.contains(Graphics::VertexAttributeType::Binormal) )
		{
			if ( hasTangent )
			{
				code += "\t" "vec3 displacedBinormal = cross(displacedNormal, displacedTangent) * (dot(cross(" + normal + ", " + tangent + "), " + binormal + ") < 0.0 ? -1.0 : 1.0);" "\n";
			}
			else
			{
				code +=
					"\t" "vec3 displacedBinormal = " + binormal + " - displacedNormal * dot(displacedNormal, " + binormal + ");" "\n"
					"\t" "displacedBinormal = dot(displacedBinormal, displacedBinormal) > 1.0e-12 ? normalize(displacedBinormal) : " + binormal + ";" "\n";
			}
		}

		if ( m_previousDisplacementRequired )
		{
			code +=
				"\t" "vec3 previousDisplacedPosition;" "\n"
				"\t" "{" "\n"
				"\t\t" "vec3 previousDisplacedNormal;" "\n"
				"\t\t" + call(previousPosition, previousNormal, m_previousModelMatrixExpression.empty() ? modelMatrix : m_previousModelMatrixExpression, m_previousDisplacementTime, "previousDisplacedPosition", "previousDisplacedNormal") +
				"\t" "}" "\n";
		}

		code += "\n";

		return code;
	}

	bool
	AbstractVertexStage::generateMainUniqueInstructions (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept
	{
		std::string tempTopInstructions{};

		if ( !this->synthesizeRequestInstructions(generator, tempTopInstructions, outputInstructions) )
		{
			return false;
		}

		if ( !m_uniquePreparations.empty() )
		{
			for ( const auto & instruction : std::ranges::views::values(m_uniquePreparations) )
			{
				topInstructions += instruction;
			}

			topInstructions += '\n';
		}

		topInstructions += tempTopInstructions;

		return true;
	}

	bool
	AbstractVertexStage::isSyntheticVariableAllowed (const char * variableName) noexcept
	{
		constexpr std::array< const char *, 21 > variables{
			ShaderVariable::PositionScreenSpace,
			ShaderVariable::PositionWorldSpace,
			ShaderVariable::GLPositionWorldSpace,
			ShaderVariable::PositionViewSpace,
			ShaderVariable::PositionTextureSpace,
			ShaderVariable::PrimaryVertexColor,
			ShaderVariable::Primary2DTextureCoordinates,
			ShaderVariable::Primary3DTextureCoordinates,
			ShaderVariable::Secondary2DTextureCoordinates,
			ShaderVariable::Secondary3DTextureCoordinates,
			ShaderVariable::TangentWorldSpace,
			ShaderVariable::TangentViewSpace,
			ShaderVariable::BinormalWorldSpace,
			ShaderVariable::BinormalViewSpace,
			ShaderVariable::NormalWorldSpace,
			ShaderVariable::NormalViewSpace,
			ShaderVariable::ModelScale,
			ShaderVariable::RestPositionModelSpace,
			ShaderVariable::WorldTBNMatrix,
			ShaderVariable::ViewTBNMatrix,
			ShaderVariable::TangentToWorldMatrix
		};

		return std::ranges::any_of(variables, [variableName] (const auto & name) {
			return std::strcmp(name, variableName) == 0;
		});
	}

	bool
	AbstractVertexStage::requestSynthesizeInstruction (const char * variableName, VariableScope scope) noexcept
	{
		if ( !AbstractVertexStage::isSyntheticVariableAllowed(variableName) )
		{
			TraceError{ClassId} << "Unable to synthesize '" << variableName << "' variable for " << to_string(this->type()) << " '" << this->name() << "' !";

			return false;
		}

		auto requestFound = false;

		for ( auto & [requestName, requestScope] : m_requests )
		{
			if ( std::strcmp(requestName, variableName) == 0  )
			{
				/* NOTE: The variable is present, but needs to override the scope. */
				if ( requestScope != scope )
				{
					requestScope = VariableScope::Both;
				}

				requestFound = true;
			}
		}

		if ( !requestFound )
		{
			/* NOTE: Prerequisite for special shader variables.
			 * NOTE²: Ignorable Clang-Tidy warning for "Function XXX is within a recursive call chain". */
			if ( std::strcmp(variableName, ShaderVariable::PositionTextureSpace) == 0 )
			{
				if ( !this->requestSynthesizeInstruction(ShaderVariable::PositionViewSpace, VariableScope::Local) )
				{
					return false;
				}

				if ( !this->requestSynthesizeInstruction(ShaderVariable::TangentViewSpace, VariableScope::Local) )
				{
					return false;
				}

				if ( !this->requestSynthesizeInstruction(ShaderVariable::BinormalViewSpace, VariableScope::Local) )
				{
					return false;
				}

				if ( !this->requestSynthesizeInstruction(ShaderVariable::NormalViewSpace, VariableScope::Local) )
				{
					return false;
				}
			}

			m_requests.emplace_back(variableName, scope);
		}

		return true;
	}

	bool
	AbstractVertexStage::generatePerVertexCode (Generator::Abstract & generator, std::string & topInstructions, std::string & outputInstructions) noexcept
	{
		/* ⚠️ BEFORE the unique instructions: these outputs prepare the normal matrix and the model
		 * matrix, and generateMainUniqueInstructions() is what emits every preparation — asked after
		 * it, they would name variables nothing declares. */
		if ( this->providesHeightfieldPixelFrame() && !this->declareHeightfieldPixelFrameOutputs(generator, outputInstructions) )
		{
			return false;
		}

		/* ⚠️ BEFORE the unique instructions too: the billboard is itself a preparation, registered right after
		 * the model matrix it reads, so it is emitted after it and before every synthesis that reads its position. */
		if ( m_imposterBillboardEnabled && !this->prepareImposterBillboard(generator) )
		{
			return false;
		}

		/* The beam ribbon too, for the same reason. */
		if ( m_beamRibbonEnabled && !this->prepareBeamRibbon(generator) )
		{
			return false;
		}

		/* And the path ribbon. */
		if ( m_pathRibbonEnabled && !this->preparePathRibbon(generator) )
		{
			return false;
		}

		/* NOTE: This will add some declarations and populate m_vertexAttributes. */
		if ( !this->generateMainUniqueInstructions(generator, topInstructions, outputInstructions) )
		{
			return false;
		}

		/* Heightfield surface: the patch point is placed and displaced at the top of main(), before any
		 * synthesis reads hfPosition or its frame. It is its own displacement stage: a heightfield is
		 * never skinned nor blown by the wind. */
		if ( m_heightfieldSurfaceEnabled )
		{
			if ( m_skinningEnabled || m_vegetationWindEnabled )
			{
				Tracer::error(ClassId, "A heightfield surface cannot be skinned or displaced by the wind !");

				return false;
			}

			if ( !this->declare(InputAttribute{VertexAttributeType::Position}) )
			{
				return false;
			}

			topInstructions.insert(0, this->generateHeightfieldSurfaceCode());
		}

		/* The material's displacement reads the position, the normal, and maybe the texture coordinates and the colour
		 * of the vertex; a consumer that never asked for them would leave them undeclared.
		 * ⚠️ BEFORE the skinning code: it writes 'skinnedNormal' only for a declared normal, which the displacement of a
		 * skinned mesh reads in a shadow map, where nothing else asks for it. */
		if ( m_materialDisplacementEnabled )
		{
			if ( m_heightfieldSurfaceEnabled || m_imposterBillboardEnabled || m_beamRibbonEnabled || m_pathRibbonEnabled || this->isBillBoardingEnabled() )
			{
				Tracer::error(ClassId, "A heightfield, an imposter, a beam, a path or a billboard cannot be displaced by its material !");

				return false;
			}

			if ( !this->declare(InputAttribute{VertexAttributeType::Position}) || !this->declare(InputAttribute{VertexAttributeType::Normal}) )
			{
				return false;
			}

			if ( m_displacementReadsTextureCoordinates && !this->declare(InputAttribute{VertexAttributeType::Primary2DTextureCoordinates}) )
			{
				return false;
			}

			if ( m_displacementReadsVertexColor && !this->declare(InputAttribute{VertexAttributeType::VertexColor}) )
			{
				return false;
			}
		}

		/* Skeletal skinning: compute skinned position/normal/tangent/binormal at the top of main().
		 * This runs AFTER generateMainUniqueInstructions so m_vertexAttributes is fully populated.
		 * The code is PREPENDED to topInstructions so it executes before any synthesis code. */
		size_t displacementPrefixLength = 0;

		if ( m_skinningEnabled )
		{
			const bool hasNormal = m_vertexAttributes.contains(Graphics::VertexAttributeType::Normal);
			const bool hasTangent = m_vertexAttributes.contains(Graphics::VertexAttributeType::Tangent);
			const bool hasBinormal = m_vertexAttributes.contains(Graphics::VertexAttributeType::Binormal);
			const bool needsSkinMatrix3 = hasNormal || hasTangent || hasBinormal;

			/* NOTE: The skinning SSBO interleaves {current, previous} bone matrices
			 * (stride 2) — see RenderableInstance::Abstract::updateSkinningMatrices().
			 * @pre Every influence is >= 0: the four matrices are read whatever their weight, so a negative index
			 * reads before the matrices (VUID-vkCmdDrawIndexed-storageBuffers-06936). The vertex buffer names
			 * matrix 0 in an unused slot, with a zero weight (base Shape::writeInfluenceToVertexBuffer()): no
			 * guard per vertex here. */
			std::string skinCode =
				"\t" "/* Skeletal skinning. */" "\n"
				"\t" "ivec4 boneIdx = ivec4(" + std::string{Keys::Attribute::BoneInfluence} + ") * 2;" "\n"
				"\t" "mat4 skinMatrix = " + std::string{Keys::Attribute::BoneWeight} + ".x * ubSkinningMatrices.bones[boneIdx.x]" "\n"
				"\t" "			   + " + std::string{Keys::Attribute::BoneWeight} + ".y * ubSkinningMatrices.bones[boneIdx.y]" "\n"
				"\t" "			   + " + std::string{Keys::Attribute::BoneWeight} + ".z * ubSkinningMatrices.bones[boneIdx.z]" "\n"
				"\t" "			   + " + std::string{Keys::Attribute::BoneWeight} + ".w * ubSkinningMatrices.bones[boneIdx.w];" "\n"
				"\t" "vec3 skinnedPosition = (skinMatrix * vec4(" + std::string{Keys::Attribute::Position} + ", 1.0)).xyz;" "\n";

			/* Double skinning (velocity): blend the PREVIOUS pose matrices (odd slots). */
			if ( m_previousSkinningRequired )
			{
				skinCode +=
					"\t" "mat4 prevSkinMatrix = " + std::string{Keys::Attribute::BoneWeight} + ".x * ubSkinningMatrices.bones[boneIdx.x + 1]" "\n"
					"\t" "				   + " + std::string{Keys::Attribute::BoneWeight} + ".y * ubSkinningMatrices.bones[boneIdx.y + 1]" "\n"
					"\t" "				   + " + std::string{Keys::Attribute::BoneWeight} + ".z * ubSkinningMatrices.bones[boneIdx.z + 1]" "\n"
					"\t" "				   + " + std::string{Keys::Attribute::BoneWeight} + ".w * ubSkinningMatrices.bones[boneIdx.w + 1];" "\n"
					"\t" "vec3 previousSkinnedPosition = (prevSkinMatrix * vec4(" + std::string{Keys::Attribute::Position} + ", 1.0)).xyz;" "\n";
			}

			if ( needsSkinMatrix3 )
			{
				skinCode += "\t" "mat3 skinMatrix3 = mat3(skinMatrix);" "\n";
			}

			if ( hasNormal )
			{
				skinCode += "\t" "vec3 skinnedNormal = normalize(skinMatrix3 * " + std::string{Keys::Attribute::Normal} + ");" "\n";

				if ( m_previousSkinningRequired && m_previousDisplacementRequired )
				{
					skinCode += "\t" "vec3 previousSkinnedNormal = normalize(mat3(prevSkinMatrix) * " + std::string{Keys::Attribute::Normal} + ");" "\n";
				}
			}

			if ( hasTangent )
			{
				skinCode += "\t" "vec3 skinnedTangent = normalize(skinMatrix3 * " + std::string{Keys::Attribute::Tangent} + ");" "\n";
			}

			if ( hasBinormal )
			{
				skinCode += "\t" "vec3 skinnedBinormal = normalize(skinMatrix3 * " + std::string{Keys::Attribute::Binormal} + ");" "\n";
			}

			skinCode += "\n";

			/* Prepend: skinning must execute before any other topInstructions. */
			topInstructions.insert(0, skinCode);

			displacementPrefixLength = skinCode.size();
		}

		/* The wind goes AFTER the skinning prefix and before everything else: it displaces the
		 * skinned position, never the raw attribute. Inserting it at 0 would run it first and
		 * read a variable that does not exist yet. */
		if ( m_vegetationWindEnabled )
		{
			/* The four channels are what the wind reads; a consumer that never asked for the colour
			 * would otherwise leave the attribute undeclared and the shader would not compile. */
			if ( !this->declare(InputAttribute{VertexAttributeType::VertexColor}) )
			{
				return false;
			}

			/* The flutter weight is the leaf card's V. */
			if ( m_vegetationFlutterEnabled && !this->declare(InputAttribute{VertexAttributeType::Primary2DTextureCoordinates}) )
			{
				return false;
			}

			const auto * base = m_skinningEnabled ? "skinnedPosition" : Attribute::Position;

			const auto windCode = this->generateVegetationWindCode(base);

			topInstructions.insert(displacementPrefixLength, windCode);

			displacementPrefixLength += windCode.size();
		}

		/* The material's displacement goes AFTER the wind, for the same reason. */
		if ( m_materialDisplacementEnabled )
		{
			/* NOTE: The expression itself, never the variable resolveWorldModelMatrix() prepares: that one is declared
			 * further down in main(). */
			std::string modelMatrix;

			if ( this->isInstancingEnabled() )
			{
				if ( !this->declare(InputAttribute{VertexAttributeType::ModelMatrixR0}) )
				{
					return false;
				}

				modelMatrix = Attribute::ModelMatrix;
			}
			else if ( this->isInstanceTransformsEnabled() && !this->isCubemapModeEnabled() && !this->isCSMModeEnabled() )
			{
				modelMatrix = "ubInstanceTransforms.instanceMatrices[" + std::string{m_instanceIndexExpression} + " * 2]";
			}
			else
			{
				modelMatrix = MatrixPC(PushConstant::Component::ModelMatrix);
			}

			topInstructions.insert(displacementPrefixLength, this->generateMaterialDisplacementCode(modelMatrix));
		}

		return true;
	}

	void
	AbstractVertexStage::onGetDeclarationStats (std::stringstream & output) const noexcept
	{
		output <<
		 	"Vertex shader input declarations : " "\n"
			" - Input attribute : " << m_inputAttributes.size() << "\n"

			"Vertex shader output declarations : " "\n"
			" - Output block : " <<  m_outputBlocks.size() << "\n"
			" - Stage input : " << m_stageOutputs.size() << "\n";
	}
}

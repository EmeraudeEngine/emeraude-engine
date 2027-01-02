/*
 * src/Saphir/Keys.hpp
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
#include <sstream>
#include <string>

namespace EmEn::Saphir
{
	using Key = const char *;

	/** @brief Shaders common grammar. */
	namespace Keys
	{
		/** @brief GLSL standard variables naming. */
		namespace GLSL
		{
			namespace Define
			{
				constexpr auto Version{"#version"};
				constexpr auto Extension{"#extension"};
				constexpr auto Line{"#line"};
			}

			namespace Profile
			{
				constexpr auto Core{"core"};
				constexpr auto Compatibility{"compatibility"};
				constexpr auto EmbeddedSystem{"es"};
			}

			namespace Extension
			{
				constexpr auto All{"all"};
				constexpr auto Enable{"enable"};
				constexpr auto Require{"require"};
				constexpr auto Warn{"warn"};
				constexpr auto Disable{"disable"};

				/* Extension names. */
				constexpr auto NonUniformQualifier{"GL_EXT_nonuniform_qualifier"};
			}

			namespace Macro
			{
				constexpr auto File{"__FILE__"};
				constexpr auto Line{"__LINE__"};
				constexpr auto Version{"__VERSION__"};
				constexpr auto GLCoreProfile{"GL_core_profile"};
				constexpr auto GLCompatibilityProfile{"GL_compatibility_profile"};
			}

			namespace Primitive
			{
				constexpr auto Points{"points"};
				constexpr auto Lines{"lines"};
				constexpr auto LineAdjacency{"lines_adjacency"};
				constexpr auto LineStrip{"line_strip"};
				constexpr auto Triangles{"triangles"};
				constexpr auto TrianglesAdjacency{"triangles_adjacency"};
				constexpr auto TriangleStrip{"triangle_strip"};
			}

			/* Flow controls */
			constexpr auto Break{"break"};
			constexpr auto Continue{"continue"};
			constexpr auto Do{"do"};
			constexpr auto For{"for"};
			constexpr auto While{"while"};
			constexpr auto Switch{"switch"};
			constexpr auto Case{"case"};
			constexpr auto Default{"default"};
			constexpr auto If{"if"};
			constexpr auto Else{"else"};
			constexpr auto Discard{"discard"};
			constexpr auto Return{"return"};

			/* Qualifiers */
			constexpr auto Const{"const"};
			constexpr auto Uniform{"uniform"};
			constexpr auto In{"in"};
			constexpr auto Out{"out"};
			constexpr auto InOut{"inout"};
			constexpr auto Buffer{"buffer"};
			constexpr auto Shared{"shared"};
			constexpr auto Packed{"packed"};
			constexpr auto Std140{"std140"};
			constexpr auto Std430{"std430"};
			constexpr auto Attribute{"attribute"};
			constexpr auto Varying{"varying"};
			constexpr auto Coherent{"coherent"};
			constexpr auto Volatile{"volatile"};
			constexpr auto Restrict{"restrict"};
			constexpr auto ReadOnly{"readonly"};
			constexpr auto WriteOnly{"writeonly"};
			constexpr auto Layout{"layout"};
			constexpr auto Centroid{"centroid"};
			constexpr auto Flat{"flat"};
			constexpr auto Smooth{"smooth"};
			constexpr auto NoPerspective{"noperspective"};
			constexpr auto Patch{"patch"};
			constexpr auto Sample{"sample"};
			constexpr auto Invariant{"invariant"};
			constexpr auto Precise{"precise"};
			constexpr auto Subroutine{"subroutine"};
			constexpr auto Struct{"struct"};

			/* Layout parameters */
			constexpr auto Set{"set"};
			constexpr auto Binding{"binding"};
			constexpr auto Location{"location"};
			constexpr auto ColumnMajor{"column_major"};
			constexpr auto RowMajor{"row_major"};
			constexpr auto Align{"align"};
			constexpr auto Offset{"offset"};
			constexpr auto MaxVertices{"max_vertices"};
			constexpr auto PushConstant{"push_constant"};
			constexpr auto ConstantId{"constant_id"};

			/* Precisions */
			constexpr auto Precision{"precision"};
			constexpr auto Low{"lowp"};
			constexpr auto Medium{"mediump"};
			constexpr auto High{"highp"};

			/* Literal types */
			constexpr auto Void{"void"};
			constexpr auto Float{"float"};
			constexpr auto Double{"double"};
			constexpr auto UnsignedInteger{"uint"};
			constexpr auto Integer{"int"};
			constexpr auto AtomicUnsignedInteger{"atomic_uint"};
			constexpr auto Boolean{"bool"};
			constexpr auto True{"true"};
			constexpr auto False{"false"};

			/* Const literal types */
			constexpr auto ConstFloat{"const float"};
			constexpr auto ConstDouble{"const double"};
			constexpr auto ConstUnsignedInteger{"const uint"};
			constexpr auto ConstInteger{"const int"};

			/* Vector (Float) types */
			constexpr auto FloatVector2{"vec2"};
			constexpr auto FloatVector3{"vec3"};
			constexpr auto FloatVector4{"vec4"};
			/* Vector (Double) types */
			constexpr auto DoubleVector2{"dvec2"};
			constexpr auto DoubleVector3{"dvec3"};
			constexpr auto DoubleVector4{"dvec4"};
			/* Vector (Unsigned integer) types */
			constexpr auto UIntVector2{"uvec2"};
			constexpr auto UIntVector3{"uvec3"};
			constexpr auto UIntVector4{"uvec4"};
			/* Vector (Signed integer) types */
			constexpr auto SIntVector2{"ivec2"};
			constexpr auto SIntVector3{"ivec3"};
			constexpr auto SIntVector4{"ivec4"};
			/* Vector (Boolean) types */
			constexpr auto BooleanVector2{"bvec2"};
			constexpr auto BooleanVector3{"bvec3"};
			constexpr auto BooleanVector4{"bvec4"};

			/* Const vector (Float) types */
			constexpr auto ConstFloatVector2{"const vec2"};
			constexpr auto ConstFloatVector3{"const vec3"};
			constexpr auto ConstFloatVector4{"const vec4"};
			/* Const vector (Double) types */
			constexpr auto ConstDoubleVector2{"const dvec2"};
			constexpr auto ConstDoubleVector3{"const dvec3"};
			constexpr auto ConstDoubleVector4{"const dvec4"};
			/* Const vector (Unsigned integer) types */
			constexpr auto ConstUIntVector2{"const uvec2"};
			constexpr auto ConstUIntVector3{"const uvec3"};
			constexpr auto ConstUIntVector4{"const uvec4"};
			/* Const vector (Signed integer) types */
			constexpr auto ConstSIntVector2{"const ivec2"};
			constexpr auto ConstSIntVector3{"const ivec3"};
			constexpr auto ConstSIntVector4{"const ivec4"};
			/* Const vector (Boolean) types */
			constexpr auto ConstBooleanVector2{"const bvec2"};
			constexpr auto ConstBooleanVector3{"const bvec3"};
			constexpr auto ConstBooleanVector4{"const bvec4"};

			/* Matrix (Float) types */
			constexpr auto Matrix2{"mat2"};
			constexpr auto Matrix3{"mat3"};
			constexpr auto Matrix4{"mat4"};
			constexpr auto Matrix2x2{"mat2x2"};
			constexpr auto Matrix2x3{"mat2x3"};
			constexpr auto Matrix2x4{"mat2x4"};
			constexpr auto Matrix3x3{"mat3x3"};
			constexpr auto Matrix3x2{"mat3x2"};
			constexpr auto Matrix3x4{"mat3x4"};
			constexpr auto Matrix4x2{"mat4x2"};
			constexpr auto Matrix4x3{"mat4x3"};
			constexpr auto Matrix4x4{"mat4x4"};
			/* Matrix (Double) types */
			constexpr auto DoubleMatrix2{"dmat2"};
			constexpr auto DoubleMatrix3{"dmat3"};
			constexpr auto DoubleMatrix4{"dmat4"};
			constexpr auto DoubleMatrix2x2{"dmat2x2"};
			constexpr auto DoubleMatrix2x3{"dmat2x3"};
			constexpr auto DoubleMatrix2x4{"dmat2x4"};
			constexpr auto DoubleMatrix3x3{"dmat3x3"};
			constexpr auto DoubleMatrix3x2{"dmat3x2"};
			constexpr auto DoubleMatrix3x4{"dmat3x4"};
			constexpr auto DoubleMatrix4x2{"dmat4x2"};
			constexpr auto DoubleMatrix4x3{"dmat4x3"};
			constexpr auto DoubleMatrix4x4{"dmat4x4"};

			/* Const matrix (Float) types */
			constexpr auto ConstMatrix2{"const mat2"};
			constexpr auto ConstMatrix3{"const mat3"};
			constexpr auto ConstMatrix4{"const mat4"};
			constexpr auto ConstMatrix2x2{"const mat2x2"};
			constexpr auto ConstMatrix2x3{"const mat2x3"};
			constexpr auto ConstMatrix2x4{"const mat2x4"};
			constexpr auto ConstMatrix3x3{"const mat3x3"};
			constexpr auto ConstMatrix3x2{"const mat3x2"};
			constexpr auto ConstMatrix3x4{"const mat3x4"};
			constexpr auto ConstMatrix4x2{"const mat4x2"};
			constexpr auto ConstMatrix4x3{"const mat4x3"};
			constexpr auto ConstMatrix4x4{"const mat4x4"};
			/* Const matrix (Double) types */
			constexpr auto ConstDoubleMatrix2{"const dmat2"};
			constexpr auto ConstDoubleMatrix3{"const dmat3"};
			constexpr auto ConstDoubleMatrix4{"const dmat4"};
			constexpr auto ConstDoubleMatrix2x2{"const dmat2x2"};
			constexpr auto ConstDoubleMatrix2x3{"const dmat2x3"};
			constexpr auto ConstDoubleMatrix2x4{"const dmat2x4"};
			constexpr auto ConstDoubleMatrix3x3{"const dmat3x3"};
			constexpr auto ConstDoubleMatrix3x2{"const dmat3x2"};
			constexpr auto ConstDoubleMatrix3x4{"const dmat3x4"};
			constexpr auto ConstDoubleMatrix4x2{"const dmat4x2"};
			constexpr auto ConstDoubleMatrix4x3{"const dmat4x3"};
			constexpr auto ConstDoubleMatrix4x4{"const dmat4x4"};

			/* Sampler (Float) types */
			constexpr auto Sampler1D{"sampler1D"};
			constexpr auto Sampler1DArray{"sampler1DArray"};
			constexpr auto Sampler2D{"sampler2D"};
			constexpr auto Sampler2DArray{"sampler2DArray"};
			constexpr auto Sampler2DMS{"sampler2DMS"};
			constexpr auto Sampler2DMSArray{"sampler2DMSArray"};
			constexpr auto Sampler3D{"sampler3D"};
			constexpr auto SamplerCube{"samplerCube"};
			constexpr auto SamplerCubeArray{"samplerCubeArray"};
			constexpr auto SamplerBuffer{"samplerBuffer"};
			/* Sampler (Unsigned integer) types */
			constexpr auto UIntSamplerBuffer{"usamplerBuffer"};
			constexpr auto UIntSamplerCubeArray{"usamplerCubeArray"};
			constexpr auto UIntSamplerCube{"usamplerCube"};
			constexpr auto UIntSampler3D{"usampler3D"};
			constexpr auto UIntSampler2DMSArray{"usampler2DMSArray"};
			constexpr auto UIntSampler2DMS{"usampler2DMS"};
			constexpr auto UIntSampler2DRectangle{"usampler2DRect"};
			constexpr auto UIntSampler2D{"usampler2D"};
			constexpr auto UIntSampler2DArray{"usampler2DArray"};
			constexpr auto UIntSampler1D{"usampler1D"};
			constexpr auto UIntSampler1DArray{"usampler1DArray"};
			/* Sampler (Signed integer) types */
			constexpr auto SIntSamplerBuffer{"isamplerBuffer"};
			constexpr auto SIntSamplerCubeArray{"isamplerCubeArray"};
			constexpr auto SIntSamplerCube{"isamplerCube"};
			constexpr auto SIntSampler3D{"isampler3D"};
			constexpr auto SIntSampler2DMSArray{"isampler2DMSArray"};
			constexpr auto SIntSampler2DMS{"isampler2DMS"};
			constexpr auto SIntSampler2DRectangle{"isampler2DRect"};
			constexpr auto SIntSampler2D{"isampler2D"};
			constexpr auto SIntSampler2DArray{"isampler2DArray"};
			constexpr auto SIntSampler1D{"isampler1D"};
			constexpr auto SIntSampler1DArray{"isampler1DArray"};

			/* Shadow sampler (Float only) types */
			constexpr auto Sampler1DShadow{"sampler1DShadow"};
			constexpr auto Sampler1DArrayShadow{"sampler1DArrayShadow"};
			constexpr auto Sampler2DShadow{"sampler2DShadow"};
			constexpr auto Sampler2DArrayShadow{"sampler2DArrayShadow"};
			constexpr auto Sampler2DRectangle{"sampler2DRect"};
			constexpr auto Sampler2DRectangleShadow{"sampler2DRectShadow"};
			constexpr auto SamplerCubeShadow{"samplerCubeShadow"};
			constexpr auto SamplerCubeArrayShadow{"samplerCubeArrayShadow"};

			/* Image (Float) types */
			constexpr auto Image1D{"image1D"};
			constexpr auto Image1DArray{"image1DArray"};
			constexpr auto Image2D{"image2D"};
			constexpr auto Image2DArray{"image2DArray"};
			constexpr auto Image2DRectangle{"image2DRect"};
			constexpr auto Image2DMS{"image2DMS"};
			constexpr auto Image2DMSArray{"image2DMSArray"};
			constexpr auto Image3D{"image3D"};
			constexpr auto ImageCube{"imageCube"};
			constexpr auto ImageCubeArray{"imageCubeArray"};
			constexpr auto ImageBuffer{"imageBuffer"};
			/* Image (Unsigned integer) types */
			constexpr auto UIntImage1D{"uimage1D"};
			constexpr auto UIntImage1DArray{"uimage1DArray"};
			constexpr auto UIntImage2D{"uimage2D"};
			constexpr auto UIntImage2DArray{"uimage2DArray"};
			constexpr auto UIntImage2DRectangle{"uimage2DRect"};
			constexpr auto UIntImage2DMS{"uimage2DMS"};
			constexpr auto UIntImage2DMSArray{"uimage2DMSArray"};
			constexpr auto UIntImage3D{"uimage3D"};
			constexpr auto UIntImageCube{"uimageCube"};
			constexpr auto UIntImageCubeArray{"uimageCubeArray"};
			constexpr auto UIntImageBuffer{"uimageBuffer"};
			/* Image (Signed integer) types */
			constexpr auto SIntImage1D{"iimage1D"};
			constexpr auto SIntImage1DArray{"iimage1DArray"};
			constexpr auto SIntImage2D{"iimage2D"};
			constexpr auto SIntImage2DArray{"iimage2DArray"};
			constexpr auto SIntImage2DRectangle{"iimage2DRect"};
			constexpr auto SIntImage2DMS{"iimage2DMS"};
			constexpr auto SIntImage2DMSArray{"iimage2DMSArray"};
			constexpr auto SIntImage3D{"iimage3D"};
			constexpr auto SIntImageCube{"iimageCube"};
			constexpr auto SIntImageCubeArray{"iimageCubeArray"};
			constexpr auto SIntImageBuffer{"iimageBuffer"};

			/* === Vulkan only ==== */

			/* Texture (Float) types */
			constexpr auto Texture1D{"texture1D"};
			constexpr auto Texture2D{"texture2D"};
			constexpr auto Texture3D{"texture3D"};
			constexpr auto TextureCube{"textureCube"};
			constexpr auto Texture2DRectangle{"texture2DRect"};
			constexpr auto Texture1DArray{"texture1DArray"};
			constexpr auto Texture2DArray{"texture2DArray"};
			constexpr auto TextureCubeArray{"textureCubeArray"};
			constexpr auto TextureBuffer{"textureBuffer"};
			constexpr auto Texture2DMS{"texture2DMS"};
			constexpr auto Texture2DMSArray{"texture2DMSArray"};
			/* Texture (Unsigned integer) types */
			constexpr auto UIntTexture1D{"utexture1D"};
			constexpr auto UIntTexture2D{"utexture2D"};
			constexpr auto UIntTexture3D{"utexture3D"};
			constexpr auto UIntTextureCube{"utextureCube"};
			constexpr auto UIntTexture2DRectangle{"utexture2DRect"};
			constexpr auto UIntTexture1DArray{"utexture1DArray"};
			constexpr auto UIntTexture2DArray{"utexture2DArray"};
			constexpr auto UIntTextureCubeArray{"utextureCubeArray"};
			constexpr auto UIntTextureBuffer{"utextureBuffer"};
			constexpr auto UIntTexture2DMS{"utexture2DMS"};
			constexpr auto UIntTexture2DMSArray{"utexture2DMSArray"};
			/* Texture (Signed integer) types */
			constexpr auto SIntTexture1D{"itexture1D"};
			constexpr auto SIntTexture2D{"itexture2D"};
			constexpr auto SIntTexture3D{"itexture3D"};
			constexpr auto SIntTextureCube{"itextureCube"};
			constexpr auto SIntTexture2DRectangle{"itexture2DRect"};
			constexpr auto SIntTexture1DArray{"itexture1DArray"};
			constexpr auto SIntTexture2DArray{"itexture2DArray"};
			constexpr auto SIntTextureCubeArray{"itextureCubeArray"};
			constexpr auto SIntTextureBuffer{"itextureBuffer"};
			constexpr auto SIntTexture2DMS{"itexture2DMS"};
			constexpr auto SIntTexture2DMSArray{"itexture2DMSArray"};

			/* Additional sampler types */
			constexpr auto Sampler{"sampler"};
			constexpr auto SamplerShadow{"samplerShadow"};

			/* Subpass (Float) types */
			constexpr auto SubpassInput{"subpassInput"};
			constexpr auto SubpassInputMS{"subpassInputMS"};
			/* Subpass (Unsigned integer) types */
			constexpr auto UIntSubpassInput{"usubpassInput"};
			constexpr auto UIntSubpassInputMS{"usubpassInputMS"};
			/* Subpass (Signed integer) types */
			constexpr auto SIntSubpassInput{"isubpassInput"};
			constexpr auto SIntSubpassInputMS{"isubpassInputMS"};

			/** @brief GLSL reserved keywords — present for completeness; the
			 *  language reserves these names and shader code must not use them. */
			namespace Reserved
			{
				constexpr auto Common{"common"};
				constexpr auto Partition{"partition"};
				constexpr auto Active{"active"};
				constexpr auto ASM{"asm"};
				constexpr auto Class{"class"};
				constexpr auto Union{"union"};
				constexpr auto Enum{"enum"};
				constexpr auto Typedef{"typedef"};
				constexpr auto Template{"template"};
				constexpr auto This{"this"};
				constexpr auto Resource{"resource"};
				constexpr auto Goto{"goto"};
				constexpr auto Inline{"inline"};
				constexpr auto NoInline{"noinline"};
				constexpr auto Public{"public"};
				constexpr auto Static{"static"};
				constexpr auto Extern{"extern"};
				constexpr auto External{"external"};
				constexpr auto Interface{"interface"};
				constexpr auto Long{"long"};
				constexpr auto Short{"short"};
				constexpr auto Half{"half"};
				constexpr auto Fixed{"fixed"};
				constexpr auto Unsigned{"unsigned"};
				constexpr auto Superp{"superp"};
				constexpr auto Input{"input"};
				constexpr auto Output{"output"};
				constexpr auto HalfVector2{"hvec2"};
				constexpr auto HalfVector3{"hvec3"};
				constexpr auto HalfVector4{"hvec4"};
				constexpr auto FloatVector2{"fvec2"};
				constexpr auto FloatVector3{"fvec3"};
				constexpr auto FloatVector4{"fvec4"};
				constexpr auto Filter{"filter"};
				constexpr auto SizeOf{"sizeof"};
				constexpr auto Cast{"cast"};
				constexpr auto Namespace{"namespace"};
				constexpr auto Using{"using"};
				constexpr auto Sampler3DRectangle{"sampler3DRect"};
			}

			namespace Qualifier
			{
				constexpr auto Uniform{"uniform"};
				constexpr auto In{"in"};
				constexpr auto ConstIn{"const in"};
				constexpr auto Out{"out"};
				constexpr auto InOut{"inout"};
				constexpr auto Layout{"layout"};
				constexpr auto Const{"const"};
				constexpr auto Precision{"precision"};
				constexpr auto Location{"location"};
				constexpr auto Buffer{"buffer"};
				constexpr auto ColumnMajor{"column_major"};
				constexpr auto RowMajor{"row_major"};
				constexpr auto Set{"set"};
				constexpr auto Binding{"binding"};
				constexpr auto Align{"align"};
				constexpr auto Offset{"offset"};
				constexpr auto Struct{"struct"};
				constexpr auto MaxVertices{"max_vertices"};
				constexpr auto PushConstant{"push_constant"};
				constexpr auto ConstantId{"constant_id"};

				namespace Interpolation
				{
					constexpr auto Flat{"flat"};
					constexpr auto Smooth{"smooth"};
					constexpr auto NoPerspective{"noperspective"};
					constexpr auto Centroid{"centroid"};
				}

				namespace Memory
				{
					constexpr auto Coherent{"coherent"};
					constexpr auto Volatile{"volatile"};
					constexpr auto Restrict{"restrict"};
					constexpr auto ReadOny{"readonly"};
					constexpr auto WriteOnly{"writeonly"};
					constexpr auto Shared{"shared"};
					constexpr auto Packed{"packed"};
					constexpr auto Std140{"std140"};
					constexpr auto Std430{"std430"};
				}
			}

			namespace Vertex
			{
				/*
					in int gl_VertexID;
					in int gl_InstanceID;
					in int gl_DrawID; // Requires GLSL 4.60 or ARB_shader_draw_parameters
					in int gl_BaseVertex; // Requires GLSL 4.60 or ARB_shader_draw_parameters
					in int gl_BaseInstance; // Requires GLSL 4.60 or ARB_shader_draw_parameters
				*/
				namespace In
				{
					constexpr auto VertexID{"gl_VertexID"};
					constexpr auto InstanceID{"gl_InstanceID"};
					constexpr auto DrawID{"gl_DrawID"}; // Requires GLSL 4.60 or ARB_shader_draw_parameters
					constexpr auto BaseVertex{"gl_BaseVertex"}; // Requires GLSL 4.60 or ARB_shader_draw_parameters
					constexpr auto BaseInstance{"gl_BaseInstance"}; // Requires GLSL 4.60 or ARB_shader_draw_parameters
					constexpr auto ViewIndex{"gl_ViewIndex"}; // Requires VK_KHR_multiview (This is not a Core GLSL feature)
				}
				/*
					out gl_PerVertex
					{
					  vec4 gl_Position;
					  float gl_PointSize;
					  float gl_ClipDistance[];
					};
				*/
				namespace Out
				{
					constexpr auto Position{"gl_Position"};
					constexpr auto PointSize{"gl_PointSize"};
					constexpr auto ClipDistance{"gl_ClipDistance"};
				}
			}

			namespace Tesselation
			{
				namespace In
				{

				}

				namespace Out
				{

				}
			}

			namespace Geometry
			{
				/*
					in gl_PerVertex
					{
					  vec4 gl_Position;
					  float gl_PointSize;
					  float gl_ClipDistance[];
					} gl_in[];

					in int gl_PrimitiveIDIn;
					in int gl_InvocationID; // Requires GLSL 4.0 or ARB_gpu_shader5
				*/
				namespace In
				{
					constexpr auto In{"gl_in"};
					constexpr auto Position{"gl_Position"};
					constexpr auto PointSize{"gl_PointSize"};
					constexpr auto ClipDistance{"gl_ClipDistance"};
					constexpr auto IndexedPosition{"gl_in[index].gl_Position"};
					constexpr auto IndexedPointSize{"gl_in[index].gl_PointSize"};
					constexpr auto IndexedClipDistance{"gl_in[index].gl_ClipDistance"};
					constexpr auto PrimitiveIDIn{"gl_PrimitiveIDIn"};
					constexpr auto InvocationID{"gl_InvocationID"};
				}
				/*
					out gl_PerVertex
					{
					  vec4 gl_Position;
					  float gl_PointSize;
					  float gl_ClipDistance[];
					};
					out int gl_PrimitiveID;
					out int gl_Layer;
					out int gl_ViewportIndex; // Requires GL 4.1 or ARB_viewport_array.
				*/
				namespace Out
				{
					constexpr auto Position{"gl_Position"};
					constexpr auto PointSize{"gl_PointSize"};
					constexpr auto ClipDistance{"gl_ClipDistance"};
					constexpr auto PrimitiveID{"gl_PrimitiveID"};
					constexpr auto Layer{"gl_Layer"};
					constexpr auto ViewportIndex{"gl_ViewportIndex"};
				}

				namespace Function
				{
					constexpr auto EmitStreamVertex{"EmitStreamVertex"};
					constexpr auto EndStreamPrimitive{"EndStreamPrimitive"};
					constexpr auto EmitVertex{"EmitVertex"};
					constexpr auto EndPrimitive{"EndPrimitive"};
				}
			}

			namespace Fragment
			{
				/*
					in vec4 gl_FragCoord;
					in bool gl_FrontFacing;
					in vec2 gl_PointCoord;
					in int gl_SampleID;
					in vec2 gl_SamplePosition;
					in int gl_SampleMaskIn[];
					in float gl_ClipDistance[];
					in int gl_PrimitiveID;
					in int gl_Layer;
					in int gl_ViewportIndex;
				*/
				namespace In
				{
					constexpr auto FragCoord{"gl_FragCoord"};
					constexpr auto FrontFacing{"gl_FrontFacing"};
					constexpr auto PointCoord{"gl_PointCoord"};
					constexpr auto SampleID{"gl_SampleID"};
					constexpr auto SamplePosition{"gl_SamplePosition"};
					constexpr auto SampleMaskIn{"gl_SampleMaskIn"}; // []
					constexpr auto ClipDistance{"gl_ClipDistance"}; // []
					constexpr auto PrimitiveID{"gl_PrimitiveID"};
					constexpr auto Layer{"gl_Layer"};
					constexpr auto ViewportIndex{"gl_ViewportIndex"};
				}
				/*
					out float gl_FragDepth;
					out int gl_SampleMask[];
				*/
				namespace Out
				{
					constexpr auto FragDepth{"gl_FragDepth"};
					constexpr auto SampleMask{"gl_SampleMask"};
					constexpr auto FragColor{"gl_FragColor"};
				}
			}

			namespace Functions
			{
				constexpr auto Length{"length"};
				constexpr auto NonUniformEXT{"nonuniformEXT"};
			}
		}

		/** @brief Bindless textures naming convention. */
		namespace Bindless
		{
			constexpr auto Textures1D{"uBindlessTextures1D"};
			constexpr auto Textures2D{"uBindlessTextures2D"};
			constexpr auto Textures3D{"uBindlessTextures3D"};
			constexpr auto TexturesCube{"uBindlessTexturesCube"};
			constexpr auto TexturesCubeArray{"uBindlessTexturesCubeArray"};
		}

		/** @brief Specialization constants naming convention. */
		namespace SpecializationConstant
		{
			/** @brief Specialization constant name for shadow mapping. */
			constexpr auto UseShadow{"scUseShadow"};
			/** @brief Specialization constant ID for shadow mapping (constant_id = 0). */
			constexpr uint32_t UseShadowId{0};
		}

		/** Vertex attributes naming convention. */

		/**
		 * @brief The name of fixed vertex attributes in Saphir.
		 * @note See EmEn::Graphics::VertexAttributeType for predefined vertex attribute in geometry.
		 * Use EmEn::Saphir::getVertexAttributeVariableName() to convert a attribute type to one of these variables.
		 */
		namespace Attribute
		{
			constexpr auto Position{"vaVertex"};
			constexpr auto Tangent{"vaTangent"};
			constexpr auto Binormal{"vaBinormal"};
			constexpr auto Normal{"vaNormal"};
			constexpr auto Color{"vaColor"};
			constexpr auto Primary2DTextureCoordinates{"va2DTexCoord0"};
			constexpr auto Primary3DTextureCoordinates{"va3DTexCoord0"};
			constexpr auto Secondary2DTextureCoordinates{"va2DTexCoord1"};
			constexpr auto Secondary3DTextureCoordinates{"va3DTexCoord1"};
			constexpr auto ModelMatrix{"vaModelMatrix"};
			constexpr auto NormalModelMatrix{"vaNormalModelMatrix"};
			constexpr auto PreviousModelMatrix{"vaPreviousModelMatrix"};
			constexpr auto ModelPosition{"vaModelPosition"};
			constexpr auto ModelScaling{"vaModelScaling"};
			constexpr auto BoneInfluence{"vaBoneInfluence"};
			constexpr auto BoneWeight{"vaBoneWeight"};
		}

		/** @brief Structures naming convention. */
		namespace Struct
		{
			constexpr auto CubemapFace{"CubemapFace"};
		}

		/** @brief Uniforms naming convention. */
		namespace Uniform
		{
			/* Generic */
			constexpr auto PrimarySampler{"uPrimarySampler"};
			constexpr auto SecondarySampler{"uSecondarySampler"};
			/* Material specific (Phong) */
			constexpr auto AmbientSampler{"uAmbientSampler"};
			constexpr auto DiffuseSampler{"uDiffuseSampler"};
			constexpr auto SpecularSampler{"uSpecularSampler"};
			constexpr auto AutoIlluminationSampler{"uAutoIlluminationSampler"};
			constexpr auto NormalSampler{"uNormalSampler"};
			constexpr auto ReflectionSampler{"uReflectionSampler"};
			constexpr auto RefractionSampler{"uRefractionSampler"};
			constexpr auto OpacitySampler{"uOpacitySampler"};
			/* Material specific (PBR) */
			constexpr auto AlbedoSampler{"uAlbedoSampler"};
			constexpr auto RoughnessSampler{"uRoughnessSampler"};
			constexpr auto MetalnessSampler{"uMetalnessSampler"};
			constexpr auto AmbientOcclusionSampler{"uAmbientOcclusionSampler"};
			constexpr auto ReflectivityMapSampler{"uReflectivityMapSampler"};
			/* KHR_materials_specular declares TWO textures: the scalar factor in the A channel of
			 * `specularTexture` (uSpecularSampler, shared with the legacy Phong specular map) and
			 * the F0 tint in the RGB of `specularColorTexture` (this one). */
			constexpr auto SpecularColorSampler{"uSpecularColorSampler"};
			constexpr auto ClearCoatSampler{"uClearCoatSampler"};
			constexpr auto ClearCoatRoughnessSampler{"uClearCoatRoughnessSampler"};
			constexpr auto ClearCoatNormalSampler{"uClearCoatNormalSampler"};
			/* Material specific (PBR SSS) */
			constexpr auto SubsurfaceSampler{"uSubsurfaceSampler"};
			constexpr auto SubsurfaceThicknessSampler{"uSubsurfaceThicknessSampler"};
			/* Material specific (PBR Sheen) */
			constexpr auto SheenSampler{"uSheenSampler"};
			constexpr auto SheenRoughnessSampler{"uSheenRoughnessSampler"};
			/* Material specific (PBR Anisotropy) */
			constexpr auto AnisotropySampler{"uAnisotropySampler"};
			/* Material specific (PBR Transmission) */
			constexpr auto TransmissionSampler{"uTransmissionSampler"};
			/* Material specific (PBR Iridescence) */
			constexpr auto IridescenceSampler{"uIridescenceSampler"};
			constexpr auto IridescenceThicknessSampler{"uIridescenceThicknessSampler"};
			constexpr auto VolumeThicknessSampler{"uVolumeThicknessSampler"};
			/* Material specific (Height/Parallax) */
			constexpr auto HeightSampler{"uHeightSampler"};
			/* Lighting specific */
			constexpr auto ShadowMapSampler{"uShadowMapSampler"};
			constexpr auto ShadowMapArraySampler{"uShadowMapArraySampler"};
			constexpr auto ColorProjectionSampler{"uColorProjectionSampler"};
		}

		/** @brief Uniforms block variables naming convention. */
		namespace UniformBlock
		{
			constexpr auto View{"ubView"};
			constexpr auto Material{"ubMaterial"};
			constexpr auto Light{"ubLight"};
			constexpr auto Effects{"ubEffects"};

			namespace Type
			{
				constexpr auto View{"View"};
				constexpr auto CubemapView{"CubemapView"};
				constexpr auto CSMView{"CSMView"};
				constexpr auto BasicMaterial{"BasicMaterial"};
				constexpr auto StandardMaterial{"StandardMaterial"};
				constexpr auto PBRMaterial{"PBRMaterial"};
				constexpr auto BeamMaterial{"BeamMaterial"};
				constexpr auto Effects{"Effects"};
				constexpr auto PathMaterial{"PathMaterial"};
				constexpr auto ShaderMaterial{"ShaderMaterial"};
				constexpr auto SkyAtmosphereMaterial{"SkyAtmosphereMaterial"};
				constexpr auto DirectionalLight{"DirectionalLight"};
				constexpr auto PointLight{"PointLight"};
				constexpr auto SpotLight{"SpotLight"};
				constexpr auto LineLight{"LineLight"};
			}

			namespace Component
			{
				/* Generic */
				constexpr auto Instance{"instance"};
				constexpr auto Amount{"amount"};
				constexpr auto Scale{"scale"};
				/* CSM specific */
				constexpr auto CascadeViewProjectionMatrices{"cascadeViewProjectionMatrices"};
				constexpr auto CascadeSplitDistances{"cascadeSplitDistances"};
				constexpr auto CascadeCount{"cascadeCount"};
				constexpr auto CascadeProperties{"cascadeProperties"};
				constexpr auto ShadowBias{"shadowBias"};
				/* View specific */
				constexpr auto ProjectionMatrix{"projectionMatrix"};
				constexpr auto ViewMatrix{"viewMatrix"};
				constexpr auto PositionWorldSpace{"positionWorldSpace"};
				constexpr auto Velocity{"velocity"};
				constexpr auto ViewProperties{"viewProperties"};
				constexpr auto AmbientLightColor{"ambientLightColor"};
				constexpr auto AmbientLightIntensity{"ambientLightIntensity"};
				constexpr auto EnvironmentLuminance{"environmentLuminance"};
				constexpr auto IBLDiffuseWeight{"iblDiffuseWeight"};
				/* The pre-exposure of the view (scene colour = nits × preExposure), ViewMatricesInterface::setPreExposure(). */
				constexpr auto PreExposure{"preExposure"};
				/* The frame's first bindless IBL slot (BindlessTextureManager::iblSlotBase()): every reader of the environment,
				 * irradiance and prefiltered cubemaps indexes texturesCube[iblSlotBase + <slot>]. */
				constexpr auto IBLSlotBase{"iblSlotBase"};
				/* The time of what a shader animates, in seconds, folded on one hour (Graphics::Renderer::shaderTime()): the
				 * same value in every view of a frame, the shadow maps included. */
				constexpr auto AnimationTime{"animationTime"};
				/* The one the previous frame was drawn with: a vertex moved by the time builds its previous position from it
				 * (the motion vectors of a material's displace()). */
				constexpr auto PreviousAnimationTime{"previousAnimationTime"};
				/* The perceptual quality factor of the image (Graphics::PerceptualQualityFactor), from 1, the picture rests, to 0, it moves too fast for
				 * its details to be seen: the same value in every view of a frame. 1 in a view that outlives the image (a probe). */
				constexpr auto PerceptualQualityFactor{"perceptualQualityFactor"};
				/* Where the shadow of the smoke is read (Graphics::SmokeShadow): x = one bit per explosion, 0 when none casts any, y and z = the bindless
				 * 3D slots of its two textures. */
				constexpr auto SmokeShadow{"smokeShadow"};
				/* Where a sprite reads the air in front of it (Graphics::AirGridAccess): x = the bindless 3D slot of the grid plus one, 0 when there is
				 * none, y = how far it goes, the bits of a float. */
				constexpr auto AirGrid{"airGrid"};
				/* The sea of the scene, as the surface of a material reads it (Graphics::ViewSea): x = its level at rest, the world Y in metres,
				 * y = 1 with a sea, 0 without. The same value in every view of a frame, the shadow maps included. */
				constexpr auto SeaLevel{"seaLevel"};
				/* The waves of that sea, as the surface of a material reads them (Graphics::ViewSea::waveWords()), five vec4: [0] the bindless
				 * 2D slot of each cascade's displacement, the bits of a float (xyz), and the bound of the surface's reach in metres (w);
				 * [1] the tile side of each cascade in metres (xyz) and the slot of the shelter map (w); [2] the shelter map's rectangle;
				 * [3] what a sheltered water keeps of each cascade (xyz) and the side of the finest cell of its mesh in metres (w); [4] the root-mean-square height of each cascade's waves in the
				 * open sea, in metres (xyz). A slot of 0xFFFFFFFF and heights of 0: a sea at rest, or none. */
				constexpr auto SeaWaves{"seaWaves"};
				/* Material specific (Phong) */
				constexpr auto AmbientColor{"ambientColor"};
				constexpr auto DiffuseColor{"diffuseColor"};
				constexpr auto SpecularColor{"specularColor"};
				constexpr auto Shininess{"shininess"};
				constexpr auto AutoIlluminationColor{"autoIlluminationColor"};
				constexpr auto AutoIlluminationAmount{"autoIlluminationAmount"};
				constexpr auto EmissiveStrength{"emissiveStrength"};
				constexpr auto Opacity{"opacity"};
				constexpr auto AlphaThreshold{"alphaThreshold"};
				constexpr auto NormalScale{"normalScale"};
				constexpr auto ReflectionAmount{"reflectionAmount"};
				constexpr auto RefractionAmount{"refractionAmount"};
				/** @brief Per-material atmospheric response, packed into the material-properties
				 * G-buffer A channel (high nibble = fog, low nibble = depth of field). 1.0 = fully
				 * affected (the default), 0.0 = immune — HUD overlays, in-world icons and decals
				 * that must stay crisp. */
				constexpr auto FogResponse{"fogResponse"};
				constexpr auto DoFMask{"dofMask"};
				constexpr auto RefractionIOR{"refractionIOR"};
				/* Per-component UV transform (KHR_texture_transform): vec4 = (scale.xy, offset.xy),
				 * neutral (1,1,0,0). Applied UNCONDITIONALLY at the sampling sites. */
				/* KHR_texture_transform, indexed table (2026-09-14). One entry per DISTINCT
				 * transform a material declares, not one per component type: measured over 1347
				 * materials, 31 of the 38 that declare any use a SINGLE transform and none uses
				 * more than three. Slot 0 is always the identity, so a component that declares
				 * nothing indexes it and comes out unchanged. */
				constexpr auto UVWTransform{"uvwTransform"};
				constexpr auto UVWRotation{"uvwRotation"};
				/* One float per ComponentType, packed four to a vec4: which table entry that
				 * component reads. A VALUE, never a GLSL literal — the program cache keys on the
				 * descriptor layout and the flag bits, so two materials with the same layout share
				 * a program and a baked index would serve one material's transform to the other. */
				constexpr auto UVWIndex{"uvwIndex"};
				/* KHR_texture_transform's ROTATION half, kept in its own vec4 as (cos, sin, 0, 0).
				 * The trig is done ONCE on the CPU: a per-fragment sin/cos for a value that is
				 * constant per material would be pure waste. Neutral is (1, 0, 0, 0). */
				constexpr auto DiffuseUVWTransform{"diffuseUVWTransform"};
				constexpr auto OpacityUVWTransform{"opacityUVWTransform"};
				/* The values of the merged effects of a pass, four to a vec4. */
				constexpr auto EffectValues{"values"};
				/* Material specific (PBR) */
				constexpr auto AlbedoColor{"albedoColor"};
				constexpr auto Roughness{"roughness"};
				constexpr auto Metalness{"metalness"};
				constexpr auto F0{"f0"};
				constexpr auto IBLIntensity{"iblIntensity"};
				constexpr auto AOIntensity{"aoIntensity"};
				constexpr auto ClearCoatFactor{"clearCoatFactor"};
				constexpr auto ClearCoatRoughness{"clearCoatRoughness"};
				constexpr auto ClearCoatNormalScale{"clearCoatNormalScale"};
				/* Material specific (PBR SSS) */
				constexpr auto SubsurfaceIntensity{"subsurfaceIntensity"};
				constexpr auto SubsurfaceRadius{"subsurfaceRadius"};
				constexpr auto SubsurfaceColor{"subsurfaceColor"};
				/* Material Sheen specific */
				constexpr auto SheenColor{"sheenColor"};
				constexpr auto SheenRoughness{"sheenRoughness"};
				/* Material Anisotropy specific */
				constexpr auto Anisotropy{"anisotropy"};
				constexpr auto AnisotropyRotation{"anisotropyRotation"};
				/* Material Transmission specific */
				constexpr auto TransmissionFactor{"transmissionFactor"};
				constexpr auto AttenuationColor{"attenuationColor"};
				constexpr auto AttenuationDistance{"attenuationDistance"};
				constexpr auto ThicknessFactor{"thicknessFactor"};
				constexpr auto HeightScale{"heightScale"};
				/** @brief POM vec4: (max layer count, fade start, fade end, unused). Values, so every
				 * material sharing a program keeps its own ray march. */
				constexpr auto ParallaxParameters{"parallaxParameters"};
				/** @brief Mesh-shading surface: the geometry-to-parallax handover band (start, end, unused, unused). */
				constexpr auto ParallaxHandover{"parallaxHandover"};
				/** @brief Shore foam: (colour.rgb linear, coverage 0-1). */
				constexpr auto ShoreFoamColor{"shoreFoamColor"};
				/** @brief Shore foam: (band width in metres of water, pattern cells per metre, foam roughness, unused). */
				constexpr auto ShoreFoamParameters{"shoreFoamParameters"};
				/** @brief Light face: (1 = the visible face of light sources, unused, unused, unused). */
				constexpr auto LightFaceParameters{"lightFaceParameters"};
				/** @brief AO response: (post-process ambient occlusion response 0-1, unused, unused, unused). */
				constexpr auto AOResponseParameters{"aoResponseParameters"};
				/** @brief Volume reflectance: (the diffuse reflectance of the volume behind the surface, per channel; unused). */
				constexpr auto VolumeReflectance{"volumeReflectance"};
				/** @brief Octahedral imposter: the object's bounding sphere (centre.xyz, radius), object space. */
				constexpr auto ImposterBounds{"imposterBounds"};
				/** @brief Octahedral imposter: (views per side, 1 / views per side, relief at the bake's near plane, at its far plane), the relief in radii. */
				constexpr auto ImposterGrid{"imposterGrid"};
				/** @brief Beam (Material::BeamResource): (radiance.rgb = linear colour × luminance in nits, core exponent). */
				constexpr auto BeamRadiance{"beamRadiance"};
				/** @brief Beam: (half width, arc amplitude, arc frequency in noise cycles along the beam, octaves), entity units. */
				constexpr auto BeamShape{"beamShape"};
				/** @brief Beam: (seed, re-strike rate in Hz — 0 = never, drift in noise cycles per second, unused). */
				constexpr auto BeamMotion{"beamMotion"};
				/** @brief Path (Material::PathResource): (radiance.rgb = linear colour × luminance in nits, unused). */
				constexpr auto PathRadiance{"pathRadiance"};
				/** @brief Path: (half width — entity units or pixels —, 1 if in pixels, 1 if round joins and caps, miter limit). */
				constexpr auto PathStyle{"pathStyle"};
				/** @brief Path: (depth offset — world units every corner moves toward the eye, 0 = none —, the up vector of a flat ribbon in the entity's space — zero = facing the eye). */
				constexpr auto PathPlacement{"pathPlacement"};
				/** @brief Sky atmosphere (Material::SkyAtmosphereResource): (tint.rgb, intensity) applied to the whole sky. */
				constexpr auto SkyGrading{"skyGrading"};
				/** @brief Sky atmosphere: (saturation, star disc on = 1, limb darkening coefficient u, unused). */
				constexpr auto SkyStar{"skyStar"};
				/** @brief Sky atmosphere: per moon, 1 / the mean luminance of its surface texture (0 = no surface). */
				constexpr auto SkyMoonSurfaces{"skyMoonSurfaces"};
				/** @brief Sky atmosphere: the textured planet (x: 1 / the sphere mean luminance of its surface, 0 = none; y: its
				 * index in the frame's planets). */
				constexpr auto SkyPlanetSurface{"skyPlanetSurface"};
				/* Material Iridescence specific */
				constexpr auto IridescenceFactor{"iridescenceFactor"};
				constexpr auto IridescenceIOR{"iridescenceIOR"};
				constexpr auto IridescenceThicknessMin{"iridescenceThicknessMin"};
				constexpr auto IridescenceThicknessMax{"iridescenceThicknessMax"};
				/* Material Dispersion specific */
				constexpr auto Dispersion{"dispersion"};
				/* Material Specular specific (KHR_materials_specular) */
				constexpr auto SpecularFactor{"specularFactor"};
				constexpr auto SpecularColorFactor{"specularColorFactor"};
				/* Light specific */
				constexpr auto Color{"color"};
				//constexpr auto PositionWorldSpace{"positionWorldSpace"}; // Shared with View
				constexpr auto DirectionWorldSpace{"directionWorldSpace"};
				constexpr auto Intensity{"intensity"};
				constexpr auto Radius{"radius"};
				constexpr auto InnerCosAngle{"innerCosAngle"};
				constexpr auto OuterCosAngle{"outerCosAngle"};
				/** @brief Line light: the radius of its emitting tube, in metres (Scenes::Component::LineLight). */
				constexpr auto TubeRadius{"tubeRadius"};
				/** @brief Line light: the number of points of its polyline (a float, 2 to LineLight::MaxPoints). */
				constexpr auto PointCount{"pointCount"};
				/** @brief Line light: its polyline, world space (xyz; w unused). */
				constexpr auto Points{"points"};
				constexpr auto PCFRadius{"pcfRadius"};
				constexpr auto ViewProjectionMatrix{"viewProjectionMatrix"};
				constexpr auto ColorProjectionIndex{"colorProjectionIndex"};
				constexpr auto ColorProjectionFrameIndex{"colorProjectionFrameIndex"};
				constexpr auto ColorProjectionBoost{"colorProjectionBoost"};
				/* The volumetric clouds' shadow on a directional light (Sep 2026): world -> (u, v, depth
				 * along the light) of the scene's Beer shadow map, and its bindless 2D slot. */
				constexpr auto CloudShadowMatrix{"cloudShadowMatrix"};
				constexpr auto CloudShadowIndex{"cloudShadowIndex"};
				/* How a sea lets a directional light reach what lies under its level (Nov 2026, engine item
				 * underwater-caustics-and-depth-light): seven vec4 at the END of both directional blocks, the mirror of
				 * Scenes::SeaLight.
				 * seaWater = (the attenuation per metre of path in the water, per channel; the sea level in metres),
				 * seaCascades = (the tile side of each wave cascade in metres; the caustics' strength, 0 = none),
				 * seaShelter = the shelter map's rectangle (first corner X, Z, 1 / side X, 1 / side Z),
				 * seaShares = (what a sheltered water keeps of each cascade; the softening per metre of depth),
				 * seaTextures = the bindless 2D slots of the three curvature cascades and of the shelter map (bit patterns),
				 * seaTuning = (the depth the caustics fade over in metres; 1 when a sea is carried, else 0; how far a temporal pass gives up its
				 * history; the side of the finest cell of the sea's mesh in metres),
				 * seaSurface = (the bindless 2D slots of the three displacement cascades, bit patterns; the bound of the
				 * surface's reach above and below the level, in metres). */
				constexpr auto SeaWater{"seaWater"};
				constexpr auto SeaCascades{"seaCascades"};
				constexpr auto SeaShelter{"seaShelter"};
				constexpr auto SeaShares{"seaShares"};
				constexpr auto SeaTextures{"seaTextures"};
				constexpr auto SeaTuning{"seaTuning"};
				constexpr auto SeaSurface{"seaSurface"};
			}
		}

		/** @brief Push constant variables naming convention. */
		namespace PushConstant
		{
			constexpr auto Matrices{"pcMatrices"};
			constexpr auto Overlay{"pcOverlay"};
			constexpr auto PostProcessing{"pcPostProcessing"};

			namespace Type
			{
				constexpr auto Matrices{"Matrices"};
				constexpr auto Overlay{"Overlay"};
				constexpr auto PostProcessing{"PostProcessing"};
			}

			namespace Component
			{
				/* NOTE : Regular 3D rendering. */
				constexpr auto ViewMatrix{"viewMatrix"};
				constexpr auto ModelMatrix{"modelMatrix"};
				constexpr auto ViewProjectionMatrix{"viewProjectionMatrix"};
				constexpr auto ModelViewProjectionMatrix{"modelViewProjectionMatrix"};
				/* NOTE : TAA sub-pixel projection jitter (NDC offset applied to gl_Position).
				 * Pushed per-draw so it is per-frame AND per-render-target by construction:
				 * only the main view jitters, shadow maps/RTT/cubemaps push zero. */
				constexpr auto ProjectionJitter{"projectionJitter"};
				/* NOTE : Specific (overlay, ...) rendering. */
				constexpr auto TransformationMatrix{"transformationMatrix"};
				/* NOTE : Animated texture frame index. */
				constexpr auto FrameIndex{"frameIndex"};
				/* NOTE : Cascaded shadow map, per PASS: the cascade the pass renders (uint). Each cascade is
				 * its own single-view pass with its own caster list, so the cascade matrix is selected by
				 * this value instead of gl_ViewIndex (a multiview pass drew every caster into every cascade). */
				constexpr auto CascadeIndex{"cascadeIndex"};
				/* NOTE : Heightfield surface (CDLOD), pushed per quadtree node: xy = node origin (world
				 * XZ, minimum corner), z = node size (m), w = level of detail. See
				 * Graphics::Geometry::HeightfieldSurface. */
				constexpr auto HeightfieldNode{"heightfieldNode"};
				/* NOTE : Heightfield surface: the camera the levels of detail were selected for (xyz,
				 * world), per PASS — a reflection probe selects from its own point of view, a shadow map
				 * from the main camera's. */
				constexpr auto HeightfieldCamera{"heightfieldCamera"};
				/* NOTE : Mesh-shading surface (Graphics::Geometry::MeshShadingSurface), per draw: xy = origin of the
				 * first tile (object XZ), z = tile size (m), w = texture repeats per metre. */
				constexpr auto MeshSurfaceGrid{"meshSurfaceGrid"};
				/* NOTE : Mesh-shading surface: xyz = the camera the tiles are subdivided for (object space), w = the
				 * InstanceTransforms slot as raw uint bits (a mesh workgroup has no gl_InstanceIndex). */
				constexpr auto MeshSurfaceView{"meshSurfaceView"};
				/* NOTE : Mesh-shading surface: x = the distance (m) up to which a terrain's relief is all geometry, y = the
				 * one where none is left (0 = none), z = side of a quad per metre of distance, w = unused. */
				constexpr auto MeshSurfaceRelief{"meshSurfaceRelief"};
				/* NOTE : Post-processing. */
				constexpr auto FrameSize{"frameSize"};
				constexpr auto Time{"time"};
			}
		}

		/** @brief Interstage variables naming convention. */
		namespace ShaderVariable
		{
			constexpr auto PositionWorldSpace{"svPositionWorldSpace"};
			constexpr auto GLPositionWorldSpace{"gl_Position@WorldSpace"}; /* NOTE: Must never appear in real code. */
			constexpr auto PositionViewSpace{"svPositionViewSpace"};
			constexpr auto PositionTextureSpace{"svPositionTextureSpace"};
			constexpr auto PositionScreenSpace{"gl_Position"};
			constexpr auto PrimaryVertexColor{"svPrimaryVertexColor"};
			constexpr auto SecondaryVertexColor{"svSecondaryVertexColor"};
			constexpr auto Primary2DTextureCoordinates{"sv2DTexCoord0"};
			constexpr auto Primary3DTextureCoordinates{"sv3DTexCoord0"};
			constexpr auto Secondary2DTextureCoordinates{"sv2DTexCoord1"};
			constexpr auto Secondary3DTextureCoordinates{"sv3DTexCoord1"};
			constexpr auto ReflectionTextureCoordinates{"svReflectionTexCoord"};
			constexpr auto RefractionTextureCoordinates{"svRefractionTexCoord"};
			constexpr auto TangentWorldSpace{"svTangentWorldSpace"};
			constexpr auto TangentViewSpace{"svTangentViewSpace"};
			constexpr auto BinormalWorldSpace{"svBinormalWorldSpace"};
			constexpr auto BinormalViewSpace{"svBinormalViewSpace"};
			constexpr auto NormalWorldSpace{"svNormalWorldSpace"};
			constexpr auto NormalViewSpace{"svNormalViewSpace"};
			/* The TBN debug view's tangent frame, projected (TBNSpaceRendering: directions, w = 0 before projection). */
			constexpr auto TangentClipSpace{"svTangentClipSpace"};
			constexpr auto BinormalClipSpace{"svBinormalClipSpace"};
			constexpr auto NormalClipSpace{"svNormalClipSpace"};
			constexpr auto ModelScale{"svModelScale"};
			constexpr auto RestPositionModelSpace{"svRestPositionModelSpace"};
			/* Octahedral imposter billboard (AbstractVertexStage::enableImposterBillboarding()): the three atlas
			 * coordinates of the fragment, their blend weights, the three cells, and the billboard's own frame
			 * (three vec3, not a mat3: a mat3 varying takes three locations). */
			constexpr auto ImposterAtlasCoordinates0{"svImposterUV0"};
			constexpr auto ImposterAtlasCoordinates1{"svImposterUV1"};
			constexpr auto ImposterAtlasCoordinates2{"svImposterUV2"};
			constexpr auto ImposterWeights{"svImposterWeights"};
			constexpr auto ImposterCell0{"svImposterCell0"};
			constexpr auto ImposterCell1{"svImposterCell1"};
			constexpr auto ImposterCell2{"svImposterCell2"};
			constexpr auto ImposterFrameRight{"svImposterRight"};
			constexpr auto ImposterFrameUp{"svImposterUp"};
			constexpr auto ImposterFrameBack{"svImposterBack"};
			/* The relief of an imposter: one radius of its bounding sphere from the card toward the eye (world space), and, in a
			 * shadow pass, what it adds to the clip-space z and w, and how far the card stands in front of the plane of each of the
			 * three views, in radii. */
			constexpr auto ImposterReliefAxis{"svImposterReliefAxis"};
			constexpr auto ImposterReliefDepth{"svImposterReliefDepth"};
			constexpr auto ImposterViewTilts{"svImposterViewTilts"};
			/* Beam ribbon (AbstractVertexStage::enableBeamRibbon()): (t along the beam, side across it in [-1, 1]),
			 * and the coverage of a beam thinner than a pixel (its drawn width is clamped, its light scaled down). */
			constexpr auto BeamCoordinates{"svBeamCoordinates"};
			constexpr auto BeamCoverage{"svBeamCoverage"};
			/* Path ribbon (AbstractVertexStage::enablePathRibbon()): (along the segment from its start, across it from
			 * the centre line, the segment length, the half width), world units — the round joins and caps' distance. */
			constexpr auto PathCoordinates{"svPathCoordinates"};
			constexpr auto SpriteModelMatrix{"svSpriteModelMatrix"};
			constexpr auto InstanceModelMatrix{"svInstanceModelMatrix"};
			constexpr auto ModelViewMatrix{"svModelViewMatrix"};
			constexpr auto NormalMatrix{"svNormalMatrix"};
			constexpr auto ModelViewProjectionMatrix{"svModelViewProjectionMatrix"};
			constexpr auto WorldTBNMatrix{"svWorldTBNMatrix"};
			constexpr auto ViewTBNMatrix{"svViewTBNMatrix"};
			constexpr auto TangentToWorldMatrix{"svTangentToWorld"};
			constexpr auto ParallaxTextureCoordinates{"pomTexCoords"};
			constexpr auto OutputFragment{"svOutputFragment"};
			constexpr auto OutputNormal{"svOutputNormal"};
			constexpr auto OutputMaterialProperties{"svOutputMaterialProperties"};
			constexpr auto OutputAlbedo{"svOutputAlbedo"};
			constexpr auto OutputVelocity{"svOutputVelocity"};
			/* The reactive mask output (location 5, after the velocity): written only by a material that declares one
			 * (Material::Interface::reactiveMaskExpression()). */
			constexpr auto OutputReactive{"svOutputReactive"};
			/* The light of the blended sprites apart (location 6, after the reactive mask): what floats before the surfaces adds its own, a
			 * blended surface hides the one behind it (Generator::SceneRendering::SpriteLightRole). */
			constexpr auto OutputSpriteLight{"svOutputSpriteLight"};
			constexpr auto ClipPositionCurrent{"svClipPositionCurrent"};
			constexpr auto ClipPositionPrevious{"svClipPositionPrevious"};
			constexpr auto FragCoord{"svFragCoord"};
			constexpr auto Light{"svLight"};
			constexpr auto PositionLightSpace{"PositionLightSpace"};
		}

		/** @brief Shader block variables naming convention. */
		namespace ShaderBlock::Component
		{
			constexpr auto AttenuationFactor{"AttenuationFactor"};
			constexpr auto SpotFactor{"SpotFactor"};
			constexpr auto DirectionWorldSpace{"directionWorldSpace"};
			constexpr auto DirectionViewSpace{"directionViewSpace"};
			constexpr auto DirectionTextureSpace{"directionTextureSpace"};
			constexpr auto ViewDirectionTextureSpace{"viewDirectionTextureSpace"};
			constexpr auto PositionLightSpace{"positionLightSpace"};
		}
	}

	/**
	* @brief Returns a variable from the current matrix push constant.
	* @param componentName The push constant component name. See Keys::PushConstant::Component.
	* @return std::string
	*/
	[[nodiscard]]
	inline
	std::string
	MatrixPC (const char * componentName) noexcept
	{
		std::stringstream output;

		output << Keys::PushConstant::Matrices << '.' << componentName;

		return output.str();
	}

	/**
	* @brief Returns a variable from the current overlay push constant.
	* @param componentName The push constant component name. See Keys::PushConstant::Component.
	* @return std::string
	*/
	[[nodiscard]]
	inline
	std::string
	OverlayPC (const char * componentName) noexcept
	{
		std::stringstream output;

		output << Keys::PushConstant::Overlay << '.' << componentName;

		return output.str();
	}

	/**
	* @brief Returns a variable from the current post-processing push constant.
	* @param componentName The push constant component name. See Keys::PushConstant::Component.
	* @return std::string
	*/
	[[nodiscard]]
	inline
	std::string
	PostProcessingPC (const char * componentName) noexcept
	{
		std::stringstream output;

		output << Keys::PushConstant::PostProcessing << '.' << componentName;

		return output.str();
	}

	/**
	 * @brief Returns the bindless index of one of the frame's IBL cubemaps for a raster shader: the frame's group, read
	 * from the view block (iblSlotBase), plus the slot. Every raster reader of the environment, irradiance or prefiltered
	 * cubemap indexes texturesCube[] with it, never with the bare slot (graphics doc 13-12 § 43: one group per frame in
	 * flight). The shader must declare the view block (Generator::Abstract::declareViewUniformBlock()).
	 * @param slot Graphics::BindlessTextureManager::EnvironmentCubemapSlot, IrradianceCubemapSlot or PrefilteredCubemapSlot.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	ViewIBLCubeIndex (uint32_t slot) noexcept
	{
		std::stringstream output;

		output << '(' << Keys::UniformBlock::View << '.' << Keys::UniformBlock::Component::IBLSlotBase << " + " << slot << "u)";

		return output.str();
	}

	/**
	 * @brief Returns the full variable name from a view uniform block.
	 * @param componentName The uniform block component name. See Keys::UniformBlock::Component.
	 * @param isCubemap Tells if the uniform buffer is structure for a cubemap.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	ViewUB (const char * componentName, bool isCubemap) noexcept
	{
		std::stringstream output;

		if ( isCubemap )
		{
			output << Keys::UniformBlock::View << ".instance[" << Keys::GLSL::Vertex::In::ViewIndex << ']' << '.' << componentName;
		}
		else
		{
			output << Keys::UniformBlock::View << '.' << componentName;
		}

		return output.str();
	}

	/**
	 * @brief Returns the full variable name from a material uniform block.
	 * @param componentName The uniform block component name. See Keys::UniformBlock::Component.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	MaterialUB (const char * componentName) noexcept
	{
		std::stringstream output;

		output << Keys::UniformBlock::Material << '.' << componentName;

		return output.str();
	}

	/**
	 * @brief Returns a variable from the current light uniform block.
	 * @param componentName The uniform block component name. See Keys::UniformBlock::Component.
	 * @return std::string
	 */
	[[nodiscard]]
	inline
	std::string
	LightUB (const char * componentName) noexcept
	{
		std::stringstream output;

		output << Keys::UniformBlock::Light << '.' << componentName;

		return output.str();
	}
}

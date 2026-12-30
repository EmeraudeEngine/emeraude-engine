/*
 * src/Scenes/Component/VisualConsoleAdapters.cpp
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

#include "ConsoleAdapter.hpp"

/* STL inclusions. */
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

/* Third-party inclusions. */
#include "json/json.h"

/* Local inclusions. */
#include "Animation/AnimationClip.hpp"
#include "Animation/ClipCrossFader.hpp"
#include "Animation/FootPlacer.hpp"
#include "Animation/GaitAnalysis.hpp"
#include "Animation/GaitBlend.hpp"
#include "Animation/GazeTurner.hpp"
#include "Animation/HandPlacer.hpp"
#include "Animation/LayeredClipPlayer.hpp"
#include "Animation/LimbReach.hpp"
#include "Animation/SkeletonRig.hpp"
#include "Animations/GaitBlendMaker.hpp"
#include "Animations/PlaybackWrap.hpp"
#include "Animations/SkeletalAnimator.hpp"
#include "Console/ControllableTrait.hpp"
#include "Console/Parameter.hpp"
#include "Console/Types.hpp"
#include "FastJSON.hpp"
#include "Graphics/Renderable/Abstract.hpp"
#include "Graphics/Renderable/SkeletalDataTrait.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Math/Base.hpp"
#include "Math/CartesianFrame.hpp"
#include "Math/Vector.hpp"
#include "MultipleVisuals.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Abstract.hpp"
#include "StaticVector.hpp"
#include "String.hpp"
#include "Visual.hpp"

/* Forward declarations. */
namespace EmEn::Scenes
{
	class Manager;
}

namespace EmEn::Scenes::Component
{
	using namespace Base;

	namespace
	{
		/**
		 * @brief Returns the state both visual types share, as a JSON object.
		 * @param visual The visual component.
		 * @param type The component type.
		 * @return Json::Value
		 */
		[[nodiscard]]
		Json::Value
		visualState (const Abstract & visual, const char * type) noexcept
		{
			Json::Value state{Json::objectValue};
			state["name"] = visual.name();
			state["entity"] = visual.parentEntity().name();
			state["type"] = type;

			const auto instance = visual.getRenderableInstance();

			if ( instance == nullptr )
			{
				return state;
			}

			if ( const auto * renderable = instance->renderable(); renderable != nullptr )
			{
				state["renderable"] = renderable->name();
				state["levelOfDetailCount"] = renderable->levelOfDetailCount();
			}

			/* Decided when the instance is built (shader generation, ray-tracing lists): reported, not settable. */
			state["lighting"] = instance->isLightingEnabled();
			state["shadowCasting"] = instance->isShadowCastingEnabled();
			state["shadowReceiving"] = instance->isShadowReceivingEnabled();
			state["rayTracing"] = !instance->isRayTracingDisabled();
			state["bakeOnly"] = instance->isBakeOnly();

			state["drawNearDistance"] = static_cast< double >(instance->drawNearDistance());
			state["drawFarDistance"] = static_cast< double >(instance->drawFarDistance());
			state["shadowCastingDistance"] = static_cast< double >(instance->shadowCastingDistance());
			state["shadowLevelOfDetailBias"] = instance->shadowLevelOfDetailBias();
			state["shadowOnlyLevelOfDetailCount"] = instance->shadowOnlyLevelOfDetailCount();

			const auto layerBias = instance->layerLevelOfDetailBias();
			state["coarserLayer"]["layerIndex"] = layerBias.layerIndex;
			state["coarserLayer"]["levels"] = layerBias.levels;

			return state;
		}

		/**
		 * @brief Returns the full state of a visual as JSON.
		 * @param visual The visual.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const Visual & visual) noexcept
		{
			return FastJSON::stringify(visualState(visual, Visual::ClassId));
		}

		/**
		 * @brief Returns the full state of a multiple visuals component as JSON.
		 * @param visuals The multiple visuals component.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		stateOf (const MultipleVisuals & visuals) noexcept
		{
			auto state = visualState(visuals, MultipleVisuals::ClassId);
			state["instanceCount"] = static_cast< Json::UInt64 >(visuals.localCoordinates().size());

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Returns a velocity in the frame of a character as JSON.
		 * @param velocity The velocity.
		 * @return Json::Value Its 'forward' and its 'left' parts, in m/s.
		 */
		[[nodiscard]]
		Json::Value
		gaitVelocityOf (const Math::Vector< 3, float > & velocity) noexcept
		{
			Json::Value described{Json::objectValue};
			described["forward"] = static_cast< double >(velocity[Math::Z]);
			described["left"] = static_cast< double >(velocity[Math::X]);

			return described;
		}

		/**
		 * @brief Returns the clips being mixed by a cross-fader as JSON, from the oldest to the newest.
		 * @param crossFader The cross-fader.
		 * @return Json::Value An array.
		 */
		[[nodiscard]]
		Json::Value
		layersOf (const Base::Animation::ClipCrossFader< float > & crossFader) noexcept
		{
			Json::Value layers{Json::arrayValue};

			for ( size_t index = 0; index < crossFader.layers().size(); ++index )
			{
				const auto & playing = crossFader.layers()[index];

				Json::Value layer{Json::objectValue};
				layer["weight"] = static_cast< double >(crossFader.weight(index));

				if ( playing.blend != nullptr )
				{
					layer["gaitBlend"] = playing.blend->name();
					layer["legVelocity"] = gaitVelocityOf(playing.gait.velocity);
					layer["stride"] = static_cast< double >(playing.gait.stride);
					layer["shares"] = Json::Value{Json::objectValue};

					for ( const auto & part : playing.blend->parts(playing.gait) )
					{
						layer["shares"][part.clip->name()] = static_cast< double >(part.weight);
					}
				}
				else
				{
					layer["clip"] = playing.clip->name();
					layer["time"] = static_cast< double >(playing.time);
					layer["duration"] = static_cast< double >(playing.clip->duration());
					layer["wrap"] = playbackWrapName(playing.wrap);
				}

				layer["speed"] = static_cast< double >(playing.speed);
				layer["fadeElapsed"] = static_cast< double >(playing.fadeElapsed);
				layer["fadeDuration"] = static_cast< double >(playing.fadeDuration);
				layer["ended"] = playing.ended;
				layer["followsNextPhase"] = playing.followsAbove;

				layers.append(std::move(layer));
			}

			return layers;
		}

		/**
		 * @brief Returns the gait blends of an animator as JSON: the speed and the direction of each gait, and when its feet land.
		 * @param animator The skeletal animator.
		 * @return Json::Value An array.
		 */
		[[nodiscard]]
		Json::Value
		gaitBlendsOf (const Animations::SkeletalAnimator & animator) noexcept
		{
			Json::Value blends{Json::arrayValue};

			for ( const auto & blend : animator.gaitBlends() )
			{
				Json::Value described{Json::objectValue};
				described["name"] = blend->name();
				described["rest"] = blend->rest().name();
				described["directional"] = blend->isDirectional();
				described["keepsFeet"] = blend->hasLegs();
				described["gaits"] = Json::Value{Json::arrayValue};

				for ( size_t pace = 0; pace < blend->paces().size(); ++pace )
				{
					for ( const auto & gait : blend->paces()[pace] )
					{
						Json::Value one{Json::objectValue};
						one["clip"] = gait.clip->name();
						one["pace"] = static_cast< Json::UInt64 >(pace);
						one["speed"] = static_cast< double >(gait.velocity.length());
						one["degreesToTheLeft"] = static_cast< double >(Math::Degree(Math::arcTangent2(gait.velocity[Math::X], gait.velocity[Math::Z])));
						one["leftContact"] = static_cast< double >(gait.leftContact);
						one["rightContact"] = static_cast< double >(gait.rightContact);

						described["gaits"].append(std::move(one));
					}
				}

				blends.append(std::move(described));
			}

			return blends;
		}

		/**
		 * @brief Describes how the feet of a character are put on the ground.
		 * @param animator The skeletal animator.
		 * @return Json::Value Null when nothing describes its skeleton.
		 */
		[[nodiscard]]
		Json::Value
		feetOf (const Animations::SkeletalAnimator & animator) noexcept
		{
			if ( !animator.hasSkeletonRig() )
			{
				return {};
			}

			const auto & placer = animator.footPlacer();

			Json::Value held{Json::arrayValue};

			for ( size_t index = 0; index < animator.legCount(); ++index )
			{
				held.append(placer.isHeld(index));
			}

			Json::Value feet{Json::objectValue};
			feet["applied"] = static_cast< double >(placer.weight());
			feet["bodyShift"] = static_cast< double >(placer.bodyShift());
			feet["held"] = std::move(held);

			return feet;
		}

		/**
		 * @brief Describes where the head of a character is turned.
		 * @param animator The skeletal animator.
		 * @return Json::Value Null when its skeleton has no joint that turns to look at something.
		 */
		[[nodiscard]]
		Json::Value
		gazeOf (const Animations::SkeletalAnimator & animator) noexcept
		{
			if ( !animator.hasGaze() )
			{
				return {};
			}

			const auto & turner = animator.gazeTurner();

			Json::Value gaze{Json::objectValue};
			gaze["applied"] = static_cast< double >(turner.weight());
			gaze["watching"] = turner.isWatching();
			gaze["degreesToTheLeft"] = static_cast< double >(Math::Degree(turner.correction().turn));
			gaze["degreesUp"] = static_cast< double >(Math::Degree(turner.correction().tilt));

			return gaze;
		}

		/**
		 * @brief Describes what the hands of a character hold.
		 * @param animator The skeletal animator.
		 * @return Json::Value Null when nothing describes its arms.
		 */
		[[nodiscard]]
		Json::Value
		handsOf (const Animations::SkeletalAnimator & animator) noexcept
		{
			const auto arms = animator.arms();

			if ( arms.empty() )
			{
				return {};
			}

			const auto & placer = animator.handPlacer();

			Json::Value hands{Json::arrayValue};

			for ( size_t index = 0; index < arms.size(); ++index )
			{
				Json::Value hand{Json::objectValue};
				hand["side"] = arms[index].side == Animations::BodySide::Left ? "left" : "right";
				hand["applied"] = static_cast< double >(placer.weight(index));
				hand["holding"] = placer.isHolding(index);
				hand["millimetresAway"] = static_cast< double >(placer.gap(index) * 1000.0F);

				hands.append(std::move(hand));
			}

			return hands;
		}

		/**
		 * @brief Returns the state of the skeletal animation of a visual as JSON: its clips, and the ones being mixed.
		 * @param visual The visual.
		 * @param animator The skeletal animator of that visual.
		 * @return std::string
		 */
		[[nodiscard]]
		std::string
		animationStateOf (const Visual & visual, const Animations::SkeletalAnimator & animator) noexcept
		{
			const auto & crossFader = animator.player().body();

			Json::Value state{Json::objectValue};
			state["name"] = visual.name();
			state["entity"] = visual.parentEntity().name();
			state["type"] = Visual::ClassId;
			state["playing"] = animator.isPlaying();
			state["paused"] = animator.isPaused();
			state["fading"] = animator.isFading();
			state["activeClip"] = animator.activeClipName();
			state["speed"] = static_cast< double >(crossFader.speed());

			Json::Value clips{Json::arrayValue};

			for ( const auto & clipName : animator.clipNames() )
			{
				clips.append(clipName);
			}

			state["clips"] = std::move(clips);

			state["gaitBlends"] = gaitBlendsOf(animator);
			state["gaitVelocity"] = gaitVelocityOf(crossFader.gaitVelocity());
			state["layers"] = layersOf(crossFader);

			Json::Value overlays{Json::arrayValue};

			for ( size_t index = 0; index < Animations::SkeletalAnimator::MaxOverlays; ++index )
			{
				if ( const auto * overlayClips = animator.player().overlayClips(index); overlayClips != nullptr )
				{
					Json::Value overlay{Json::objectValue};
					overlay["overlay"] = static_cast< Json::UInt64 >(index);
					overlay["mode"] = animator.player().overlayMode(index) == Animations::OverlayMode::Add ? "Add" : "Replace";
					overlay["weight"] = static_cast< double >(animator.player().overlayWeight(index));
					overlay["playing"] = animator.isOverlayPlaying(index);
					overlay["layers"] = layersOf(*overlayClips);

					overlays.append(std::move(overlay));
				}
			}

			state["overlays"] = std::move(overlays);
			state["feet"] = feetOf(animator);
			state["gaze"] = gazeOf(animator);
			state["hands"] = handsOf(animator);

			return FastJSON::stringify(state);
		}

		/**
		 * @brief Reads the clips of a pace.
		 * @param clipNames Their names, separated by commas.
		 * @return std::vector< Animations::GaitSource >
		 */
		[[nodiscard]]
		std::vector< Animations::GaitSource >
		parsePace (const std::string & clipNames) noexcept
		{
			std::vector< Animations::GaitSource > pace;

			for ( auto & clipName : String::explode(clipNames, ',', false) )
			{
				pace.push_back({.clipName = String::trim(clipName), .cycle = {}});
			}

			return pace;
		}

		/**
		 * @brief Reads the three joints of a leg.
		 * @param jointNames The thigh, the shin and the foot, separated by commas.
		 * @return std::optional< Animations::LimbNames > Nothing when they are not three.
		 */
		[[nodiscard]]
		std::optional< Animations::LimbNames >
		parseLeg (const std::string & jointNames) noexcept
		{
			const auto names = String::explode(jointNames, ',', false);

			if ( names.size() != 3 )
			{
				return std::nullopt;
			}

			return Animations::LimbNames{.upper = String::trim(names[0]), .middle = String::trim(names[1]), .end = String::trim(names[2])};
		}

		/**
		 * @brief Makes a gait blend from the skeleton and the clips of a visual.
		 * @param visual The visual.
		 * @param sources What to make it from.
		 * @return std::shared_ptr< const Animations::GaitBlend > nullptr when it cannot be made (the log says why).
		 */
		[[nodiscard]]
		std::shared_ptr< const Animations::GaitBlend >
		makeGaitBlendOf (const Visual & visual, const Animations::GaitBlendSources & sources) noexcept
		{
			const auto instance = visual.getRenderableInstance();
			const auto * renderable = instance != nullptr ? instance->renderable() : nullptr;
			const auto * skeletalData = renderable != nullptr ? renderable->skeletalData() : nullptr;

			if ( skeletalData == nullptr || skeletalData->skeletonResource() == nullptr )
			{
				return nullptr;
			}

			return Animations::makeGaitBlend(sources, *skeletalData->skeletonResource(), skeletalData->animationClips());
		}

		/**
		 * @brief The answer of a setter: the confirmation, then the component's NEW state as JSON.
		 * @tparam component_t The component type.
		 * @param component The component, after the change.
		 * @param message The confirmation.
		 * @return Console::CommandResult
		 */
		template< typename component_t >
		[[nodiscard]]
		Console::CommandResult
		changed (const component_t & component, std::string message) noexcept
		{
			return changedState(std::move(message), stateOf(component));
		}

		/**
		 * @brief The console adapter of a drawn component: its state, and the instance settings that stay reversible.
		 * @note Lighting, shadow casting/receiving and ray tracing are decided when the instance is BUILT (shader
		 * generation, ray-tracing lists) and are reported only: a console switch could not undo them.
		 * @tparam visual_t Visual or MultipleVisuals.
		 */
		template< typename visual_t >
		class VisualConsoleAdapter final : public ConsoleAdapter< visual_t >
		{
			public:

				explicit
				VisualConsoleAdapter (const Manager & sceneManager) noexcept
					: ConsoleAdapter< visual_t >{sceneManager}
				{

				}

			private:

				/**
				 * @brief Runs an action on the renderable instance of a visual, refusing a visual that has none.
				 * @param entityName The entity name.
				 * @param componentName The component name.
				 * @param action A callable taking `visual_t &` and `Graphics::RenderableInstance::Abstract &`.
				 * @return Console::CommandResult
				 */
				template< typename action_t >
				[[nodiscard]]
				Console::CommandResult
				withInstance (const std::string & entityName, const std::string & componentName, action_t && action) const noexcept
				{
					return this->act(entityName, componentName, [&action] (visual_t & visual) {
						const auto instance = visual.getRenderableInstance();

						if ( instance == nullptr )
						{
							return Console::CommandResult::error("Visual '" + visual.name() + "' has no renderable instance.");
						}

						return std::forward< action_t >(action)(visual, *instance);
					});
				}

				void
				onRegisterToConsole () noexcept override
				{
					const std::string type{visual_t::ClassId};
					const Console::Parameter entity{entityParameter("the visual")};
					const Console::Parameter component{componentParameter(type)};

					this->bindCommand("getState", "Returns the state of a " + type + " as JSON: its renderable and level-of-detail count, the build-time switches (lighting, shadow casting and receiving, ray tracing), and the draw and shadow distances (metres).",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->act(entityName, componentName, [] (visual_t & visual) {
								return Console::CommandResult::json(stateOf(visual));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setDrawDistance", "Restricts where a " + type + " is drawn to a range of distances from the camera (the mesh/imposter switch). The ray-tracing lists honour the far limit too.",
						{
							entity,
							component,
							{"near", "The distance under which it is not drawn, in metres, 0 or more."},
							{"far", "The distance beyond which it is not drawn, in metres; 0 for no far limit, else more than near."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float nearDistance, float farDistance) {
							if ( !std::isfinite(nearDistance) || !std::isfinite(farDistance) || nearDistance < 0.0F || farDistance < 0.0F || ( farDistance > 0.0F && farDistance <= nearDistance ) )
							{
								return Console::CommandResult::error("The range must satisfy 0 <= near < far, or far = 0 for no far limit (metres).");
							}

							return this->withInstance(entityName, componentName, [nearDistance, farDistance] (visual_t & visual, Graphics::RenderableInstance::Abstract & instance) {
								/* NOTE: never name these near/far — windef.h defines both as macros. */
								instance.setDrawDistanceRange(nearDistance, farDistance);
								visual.parentEntity().requestLogics();

								return changed(visual, "Visual '" + visual.name() + "' draw range set.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setShadowDistance", "Limits the shadow of a " + type + " to a distance from the viewer: beyond it, it is left out of every shadow map.",
						{
							entity,
							component,
							{"distance", "The distance, in metres; 0 for no limit."}
						},
						[this] (const std::string & entityName, const std::string & componentName, float distance) {
							if ( !std::isfinite(distance) || distance < 0.0F )
							{
								return Console::CommandResult::error("The shadow distance must be a finite number of metres, 0 or more.");
							}

							return this->withInstance(entityName, componentName, [distance] (visual_t & visual, Graphics::RenderableInstance::Abstract & instance) {
								instance.setShadowCastingDistance(distance);
								visual.parentEntity().requestLogics();

								return changed(visual, "Visual '" + visual.name() + "' shadow distance set to " + std::to_string(distance) + " m.");
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("setShadowLODBias", "Draws the shadow of a " + type + " this many levels of detail coarser than the level the shadow pass selects (fewer caster triangles).",
						{
							entity,
							component,
							{"bias", "The number of extra levels, 0 (the selected level) up to the renderable's level-of-detail count minus 1 (getState)."}
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t bias) {
							if ( bias < 0 )
							{
								return Console::CommandResult::error("The shadow level-of-detail bias must be 0 or more.");
							}

							return this->withInstance(entityName, componentName, [bias] (visual_t & visual, Graphics::RenderableInstance::Abstract & instance) {
								/* ⚠️ The shadow pass clamps the level to the coarsest one: a bias past it would be accepted and change nothing. */
								if ( const auto * renderable = instance.renderable(); renderable != nullptr && static_cast< uint32_t >(bias) >= renderable->levelOfDetailCount() )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' has " + std::to_string(renderable->levelOfDetailCount()) + " level(s) of detail: the bias can be at most " + std::to_string(renderable->levelOfDetailCount() - 1U) + ".");
								}

								instance.setShadowLevelOfDetailBias(static_cast< uint32_t >(bias));

								return changed(visual, "Visual '" + visual.name() + "' shadow level-of-detail bias set to " + std::to_string(bias) + ".");
							});
						}, Console::CommandHint::Idempotent);

					/* NOTE: Only a Visual can own a skeletal animator. */
					if constexpr ( std::is_same_v< visual_t, Visual > )
					{
						this->registerAnimationCommands(entity, component);
					}
				}

				/**
				 * @brief Runs an action on the skeletal animator of a visual, refusing a visual that has none.
				 * @param entityName The entity name.
				 * @param componentName The component name.
				 * @param action A callable taking `Visual &` and `Animations::SkeletalAnimator &`.
				 * @return Console::CommandResult
				 */
				template< typename action_t >
				[[nodiscard]]
				Console::CommandResult
				withAnimator (const std::string & entityName, const std::string & componentName, action_t && action) const noexcept
				requires (std::is_same_v< visual_t, Visual >)
				{
					return this->act(entityName, componentName, [&action] (Visual & visual) {
						auto * animator = visual.skeletalAnimator();

						if ( animator == nullptr )
						{
							return Console::CommandResult::error("Visual '" + visual.name() + "' has no skeletal animation (not a skinned mesh, or not loaded yet).");
						}

						return std::forward< action_t >(action)(visual, *animator);
					});
				}

				/**
				 * @brief Registers the commands of the skeletal animation.
				 * @param entity The `entity` parameter.
				 * @param component The `component` parameter.
				 */
				void
				registerAnimationCommands (const Console::Parameter & entity, const Console::Parameter & component) noexcept
				requires (std::is_same_v< visual_t, Visual >)
				{
					this->bindCommand("getAnimationState", "Returns the skeletal animation of a Visual as JSON: its clips and its gait blends (makeGaitBlend), the active one, whether it plays, the velocity of the body the blends follow (gaitVelocity, m/s, forward and to the left), in 'layers' the clips the whole body mixes, from the oldest to the newest, with their time, weight and fade (seconds), in 'overlays' the same for each part of the body given to an overlay, and in 'feet' how the feet are put on the ground: how much of it is 'applied' (0 to 1), how far the body was moved ('bodyShift', metres, upward) and which feet are 'held' (one per leg, in the order of the skeleton file), in 'gaze' how its head is turned to what it looks at, and in 'hands', one per arm, how much of a grip is 'applied' (0 to 1), whether the hand is 'holding' it (false out of reach) and how far its palm is from it ('millimetresAway'); each one null when no file describes these joints.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->withAnimator(entityName, componentName, [] (const Visual & visual, const Animations::SkeletalAnimator & animator) {
								return Console::CommandResult::json(animationStateOf(visual, animator));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("playClip", "Plays a skeletal clip on a Visual from its start, over a fade. A character split into several meshes has one Visual per mesh, each with its own animation; the logic of an actor may replace the clip at its next decision.",
						{
							entity,
							component,
							{"clip", "The clip name (getAnimationState lists them)."},
							Console::Parameter{"wrap", "What the clip does at its end.", "Loop"}.amongChoices({
								{.value = "Once", .label = "Holds the last frame."},
								{.value = "Loop", .label = "Starts again."},
								{.value = "PingPong", .label = "Goes back and forth."}
							}),
							Console::Parameter{"fade", "How long the clip takes to replace what is playing, in seconds, 0 or more; 0 is a cut.", 0.0F}.atLeast(0.0F)
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & clip, const std::string & wrap, float fade) {
							const auto parsedWrap = parsePlaybackWrap(wrap);

							if ( !parsedWrap.has_value() )
							{
								return Console::CommandResult::error("Unknown wrap mode '" + wrap + "': Once, Loop or PingPong.");
							}

							if ( !std::isfinite(fade) || fade < 0.0F )
							{
								return Console::CommandResult::error("The fade must be a finite number of seconds, 0 or more.");
							}

							return this->withAnimator(entityName, componentName, [&clip, &parsedWrap, fade] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								if ( !animator.play(clip, *parsedWrap, fade) )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' has no clip named '" + clip + "' (getAnimationState lists them).");
								}

								return changedState("Visual '" + visual.name() + "' plays '" + clip + "' over a fade of " + std::to_string(fade) + " s.", animationStateOf(visual, animator));
							});
						});

					this->registerGaitCommands(entity, component);
					this->registerOverlayCommands(entity, component);
				}

				/**
				 * @brief Registers the commands of the gait blends: the rest, the walks and the runs mixed by the velocity of the body.
				 * @param entity The parameter that names the entity.
				 * @param component The parameter that names the visual.
				 */
				void
				registerGaitCommands (const Console::Parameter & entity, const Console::Parameter & component) noexcept
				{
					this->bindCommand("makeGaitBlend", "Makes a gait blend for one Visual: its clips at rest, walking and running, mixed by the velocity of the body. When the feet land, how fast and which way each clip goes are found by looking at the two joints it stands on; the answer gives them.",
						{
							entity,
							component,
							{"blend", "The name to play it by (playGaitBlend). It replaces the blend of the same name."},
							{"rest", "The clip at rest (getAnimationState lists them)."},
							{"walks", "The walk clip, made in place. Or one per direction, three or more all around, separated by commas."},
							{"runs", "The run clip, made in place. Or one per direction, as many or not as the walks, separated by commas."},
							{"leftFoot", "The joint of the left foot (listJoints)."},
							{"rightFoot", "The joint of the right foot."},
							Console::Parameter{"leftLeg", "The joints of the left leg, whose foot is put back in place after a mix: its thigh, its shin and its foot, separated by commas. Empty: the clips are mixed joint by joint.", ""},
							Console::Parameter{"rightLeg", "The joints of the right leg. Both legs, or none.", ""},
							Console::Parameter{"metresPerUnit", "How long a unit of the model is, in metres, as the character is drawn.", 1.0F}.atLeast(0.0001F)
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & name, const std::string & rest, const std::string & walks, const std::string & runs, const std::string & leftFoot, const std::string & rightFoot, const std::string & leftLeg, const std::string & rightLeg, float metresPerUnit) {
							Animations::GaitBlendSources sources{
								.name = name,
								.restClipName = rest,
								.paces = {parsePace(walks), parsePace(runs)},
								.feet = {.left = leftFoot, .right = rightFoot},
								.legs = {},
								.metresPerUnit = metresPerUnit
							};

							if ( !leftLeg.empty() || !rightLeg.empty() )
							{
								const auto left = parseLeg(leftLeg);
								const auto right = parseLeg(rightLeg);

								if ( !left.has_value() || !right.has_value() )
								{
									return Console::CommandResult::error("A leg is three joints separated by commas: the thigh, the shin and the foot. Both legs, or none.");
								}

								sources.legs = Animations::LegJoints{.left = *left, .right = *right};
							}

							return this->withAnimator(entityName, componentName, [&sources] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								const auto blend = makeGaitBlendOf(visual, sources);

								if ( blend == nullptr )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' cannot have the gait blend '" + sources.name + "': an unknown clip or joint, a clip that does not walk, or directions that do not go all around (the log says which).");
								}

								animator.addGaitBlend(blend);

								return changedState("Visual '" + visual.name() + "' has the gait blend '" + sources.name + "'.", animationStateOf(visual, animator));
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("playGaitBlend", "Plays a gait blend on a Visual, over a fade: it loops and follows the velocity of the body (setGaitVelocity). The logic of an actor may replace it at its next decision.",
						{
							entity,
							component,
							{"blend", "The name of the blend (getAnimationState lists them)."},
							Console::Parameter{"fade", "How long it takes to replace what is playing, in seconds, 0 or more; 0 is a cut.", 0.0F}.atLeast(0.0F)
						},
						[this] (const std::string & entityName, const std::string & componentName, const std::string & name, float fade) {
							if ( !std::isfinite(fade) || fade < 0.0F )
							{
								return Console::CommandResult::error("The fade must be a finite number of seconds, 0 or more.");
							}

							return this->withAnimator(entityName, componentName, [&name, fade] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								if ( !animator.playGaitBlend(name, fade) )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' has no gait blend named '" + name + "' (getAnimationState lists them).");
								}

								return changedState("Visual '" + visual.name() + "' plays the gait blend '" + name + "' over a fade of " + std::to_string(fade) + " s.", animationStateOf(visual, animator));
							});
						});

					this->bindCommand("setGaitVelocity", "Says how fast and which way the body of a Visual goes, which its gait blends follow: 0 is at rest. An actor that walks says it itself every logic cycle.",
						{
							entity,
							component,
							{"forward", "The speed the way the character faces, in m/s; negative is backward."},
							Console::Parameter{"left", "The speed to its left, in m/s; negative is to its right.", 0.0F}
						},
						[this] (const std::string & entityName, const std::string & componentName, float forward, float left) {
							if ( !std::isfinite(forward) || !std::isfinite(left) )
							{
								return Console::CommandResult::error("The velocity must be made of finite numbers of m/s.");
							}

							return this->withAnimator(entityName, componentName, [forward, left] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								animator.setGaitVelocity({left, 0.0F, forward});

								return changedState("The body of the visual '" + visual.name() + "' goes forward at " + std::to_string(forward) + " m/s and to its left at " + std::to_string(left) + " m/s.", animationStateOf(visual, animator));
							});
						}, Console::CommandHint::Idempotent);
				}

				/**
				 * @brief Registers the commands of the overlays: the clips that drive a part of the body.
				 * @param entity The `entity` parameter.
				 * @param component The `component` parameter.
				 */
				void
				registerOverlayCommands (const Console::Parameter & entity, const Console::Parameter & component) noexcept
				requires (std::is_same_v< visual_t, Visual >)
				{
					const auto overlay = Console::Parameter{"overlay", "The number of the overlay, from 0; one covers those before it."}.atLeast(0).atMost(static_cast< int32_t >(Animations::SkeletalAnimator::MaxOverlays) - 1);

					this->bindCommand("listJoints", "Lists the joints of the skeleton of a Visual as JSON, the parents before their children: the names setOverlay takes.",
						{entity, component},
						[this] (const std::string & entityName, const std::string & componentName) {
							return this->withAnimator(entityName, componentName, [] (const Visual & /*visual*/, const Animations::SkeletalAnimator & animator) {
								Json::Value joints{Json::arrayValue};

								for ( const auto & jointName : animator.jointNames() )
								{
									joints.append(jointName);
								}

								return Console::CommandResult::json(FastJSON::stringify(joints));
							});
						}, Console::CommandHint::ReadOnly);

					this->bindCommand("setOverlay", "Gives a part of the body of a Visual to an overlay: a joint and everything under it. playOverlay then plays a clip there while the rest of the body goes on. What the overlay was playing is dropped.",
						{
							entity,
							component,
							overlay,
							{"joint", "The joint the part starts at (listJoints)."},
							Console::Parameter{"transition", "Over how many joints down the branch the overlay takes over; 1 is a sharp border.", 1}.atLeast(1),
							Console::Parameter{"rotation", "What the rotations of its clips are relative to.", "Model"}.amongChoices({
								{.value = "Model", .label = "The character: a blow lands where it was animated."},
								{.value = "Parent", .label = "The joint under it: the part leans and turns with the hips."}
							}),
							Console::Parameter{"mode", "What its clips do of what the joints were doing. An overlay that adds goes after those that replace.", "Replace"}.amongChoices({
								{.value = "Replace", .label = "They replace it."},
								{.value = "Add", .label = "They are added to it: a blow shakes a torso that goes on walking."}
							})
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t index, const std::string & joint, int32_t transition, const std::string & rotation, const std::string & mode) {
							return this->withAnimator(entityName, componentName, [index, &joint, transition, &rotation, &mode] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								if ( index < 0 || transition < 1 || !animator.setOverlay(static_cast< size_t >(index), joint, static_cast< size_t >(transition), rotation == "Parent" ? Animations::OverlayRotation::Parent : Animations::OverlayRotation::Model, mode == "Add" ? Animations::OverlayMode::Add : Animations::OverlayMode::Replace) )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' cannot give '" + joint + "' to the overlay " + std::to_string(index) + ": no such joint (listJoints) or overlay.");
								}

								return changedState("Overlay " + std::to_string(index) + " of the visual '" + visual.name() + "' drives '" + joint + "' and everything under it.", animationStateOf(visual, animator));
							});
						}, Console::CommandHint::Idempotent);

					this->bindCommand("playOverlay", "Plays a skeletal clip on a part of the body of a Visual (setOverlay), over a fade, while the rest goes on. A Once clip gives the joints back by itself, its return ending with the clip.",
						{
							entity,
							component,
							overlay,
							{"clip", "The clip name (getAnimationState lists them)."},
							Console::Parameter{"wrap", "What the clip does at its end.", "Once"}.amongChoices({
								{.value = "Once", .label = "Gives the joints back."},
								{.value = "Loop", .label = "Starts again, until releaseOverlay."},
								{.value = "PingPong", .label = "Goes back and forth, until releaseOverlay."}
							}),
							Console::Parameter{"fade", "How long the clip takes to replace what the joints were doing, in seconds, 0 or more; 0 is a cut.", 0.1F}.atLeast(0.0F),
							Console::Parameter{"return", "How long the return of a Once clip takes, in seconds, 0 or more.", 0.2F}.atLeast(0.0F),
							Console::Parameter{"amount", "How much of the clip is seen, over 0 and up to 1.", 1.0F}.atLeast(0.0F).atMost(1.0F),
							{"reference", "For an overlay that adds, the clip whose pose the clip is a difference from; empty, the clip itself.", ""},
							{"referenceTime", "For an overlay that adds, the time of that pose, in seconds.", 0.0F}
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t index, const std::string & clip, const std::string & wrap, float fade, float returnSeconds, float amount, const std::string & reference, float referenceTime) {
							const auto parsedWrap = parsePlaybackWrap(wrap);

							if ( !parsedWrap.has_value() )
							{
								return Console::CommandResult::error("Unknown wrap mode '" + wrap + "': Once, Loop or PingPong.");
							}

							if ( !std::isfinite(fade) || fade < 0.0F || !std::isfinite(returnSeconds) || returnSeconds < 0.0F )
							{
								return Console::CommandResult::error("The fade and the return must be finite numbers of seconds, 0 or more.");
							}

							if ( !std::isfinite(amount) || amount <= 0.0F || amount > 1.0F || !std::isfinite(referenceTime) )
							{
								return Console::CommandResult::error("The amount must be over 0 and up to 1, and the time of the reference a finite number of seconds.");
							}

							const Animations::OverlayOptions options{.fadeSeconds = fade, .returnSeconds = returnSeconds, .amount = amount, .reference = {.clipName = reference, .time = referenceTime}};

							return this->withAnimator(entityName, componentName, [index, &clip, &parsedWrap, &options] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								if ( index < 0 || !animator.playOverlay(static_cast< size_t >(index), clip, *parsedWrap, options) )
								{
									return Console::CommandResult::error("Visual '" + visual.name() + "' has no clip named '" + clip + (options.reference.clipName.empty() ? "'" : "' or '" + options.reference.clipName + "'") + " (getAnimationState lists them), or its overlay " + std::to_string(index) + " has no joints (setOverlay).");
								}

								return changedState("Visual '" + visual.name() + "' plays '" + clip + "' on its overlay " + std::to_string(index) + ".", animationStateOf(visual, animator));
							});
						});

					this->bindCommand("releaseOverlay", "Makes an overlay of a Visual give its joints back to the rest of the body, over a fade.",
						{
							entity,
							component,
							overlay,
							Console::Parameter{"fade", "How long it takes, in seconds, 0 or more; 0 is a cut.", 0.2F}.atLeast(0.0F)
						},
						[this] (const std::string & entityName, const std::string & componentName, int32_t index, float fade) {
							return this->withAnimator(entityName, componentName, [index, fade] (const Visual & visual, Animations::SkeletalAnimator & animator) {
								if ( index < 0 || !animator.releaseOverlay(static_cast< size_t >(index), fade) )
								{
									return Console::CommandResult::error("The overlay must be 0 to " + std::to_string(Animations::SkeletalAnimator::MaxOverlays - 1) + ", and the fade a finite number of seconds, 0 or more.");
								}

								return changedState("Overlay " + std::to_string(index) + " of the visual '" + visual.name() + "' gives its joints back.", animationStateOf(visual, animator));
							});
						});
				}
		};
	}

	void
	appendVisualConsoleAdapters (const Manager & sceneManager, std::vector< std::unique_ptr< Console::ControllableTrait > > & adapters) noexcept
	{
		adapters.emplace_back(std::make_unique< VisualConsoleAdapter< Visual > >(sceneManager));
		adapters.emplace_back(std::make_unique< VisualConsoleAdapter< MultipleVisuals > >(sceneManager));
	}
}

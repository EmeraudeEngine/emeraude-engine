/*
 * src/Overlay/UIScreen.hpp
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
#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

/* Local inclusions for inheritances. */
#include "NameableTrait.hpp"

/* Local inclusions for usages. */
#include "FramebufferProperties.hpp"
#include "Graphics/Renderer.hpp"
#include "Mutex.hpp"
#include "Surface.hpp"
#include "Tracer.hpp"

namespace EmEn::Graphics::Geometry
{
	class IndexedVertexResource;
}
namespace EmEn::Vulkan
{
	class PipelineLayout;
}
namespace EmEn::Overlay
{
	/**
	 * @brief Defines an overlaying screen object.
	 * @details There are no physical properties. This is just a group of surfaces and dispatch input event to it.
	 * @exception EmEn::Base::NameableTrait A UI screen has a name.
	 */
	class EMEN_LEAN_API UIScreen final : public Base::NameableTrait
	{
		public:

			/** @brief Class identifier. */
			static constexpr auto ClassId{"UIScreen"};

			/**
			 * @brief Constructs a default UI screen.
			 * @param name A string [std::move].
			 * @param framebufferProperties A reference to an array [width, height].
			 * @param graphicsRenderer A reference to the graphics renderer.
			 * @param enableKeyboardListener Enables the keyboard listener at creation.
			 * @param enablePointerListener Enables the pointer listener at creation.
			 * @param ownerThread The thread allowed to create, destroy and reorder the surfaces: the overlay's main
			 * thread, the one that applies the window resizes (Overlay::Manager passes its own).
			 */
			UIScreen (std::string name, const FramebufferProperties & framebufferProperties, Graphics::Renderer & graphicsRenderer, bool enableKeyboardListener, bool enablePointerListener, std::thread::id ownerThread) noexcept
				: NameableTrait{std::move(name)},
				m_graphicsRenderer{graphicsRenderer},
				m_framebufferProperties{framebufferProperties},
				m_ownerThread{ownerThread},
				m_isListeningKeyboard{enableKeyboardListener},
				m_isListeningPointer{enablePointerListener}
			{

			}

			/**
			 * @brief Returns whether the UI screen has surfaces declared.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			empty () const noexcept
			{
				/* NOTE: Read by the render thread (Overlay::Manager::render()) while the main thread adds surfaces (a data
				 * race found by the overlay stress, 2026-10-13). */
				const Base::MutexLock lock{m_surfacesMutex};

				return m_surfaces.empty();
			}

			/**
			 * @brief Sets the alpha is premultiplied for this screen.
			 * @param state The state.
			 */
			void
			setPremultipliedAlpha (bool state) noexcept
			{
				m_premultipliedAlpha = state;
			}

			/**
			 * @brief Returns whether the alpha is premultiplied for this screen.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			premultipliedAlpha () const noexcept
			{
				return m_premultipliedAlpha;
			}

			/**
			 * @brief Sets the source format to BGRA for this screen.
			 * @note By default, the source format is RGBA. CEF provides BGRA pixels.
			 * @param state The state. True for BGRA, false for RGBA.
			 */
			void
			useBGRAFormat (bool state) noexcept
			{
				m_useBGRAFormat = state;
			}

			/**
			 * @brief Returns whether the source format is BGRA for this screen.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isUsingBGRAFormat () const noexcept
			{
				return m_useBGRAFormat;
			}

			/**
			 * @brief Sets the UI screen visibility.
			 * @param state The state
			 */
			void
			setVisibility (bool state) noexcept
			{
				m_isVisible = state;

				/* NOTE: Showing/hiding a whole screen changes the composited image: request a redraw. */
				if ( m_redrawRequester )
				{
					m_redrawRequester();
				}
			}

			/**
			 * @brief Installs the callback invoked whenever this screen (or one of its surfaces)
			 * changes in a way that affects the rendered image.
			 * @details Set by the Overlay::Manager; propagated to every surface created afterwards.
			 * Wakes the rendering thread when the engine draws on demand (Core::RenderingMode::OnDemand, or a pause).
			 * @param requester A callable invoked on every visual mutation, or an empty function to detach.
			 */
			void
			setRedrawRequester (std::function< void () > requester) noexcept
			{
				m_redrawRequester = std::move(requester);
			}

			/**
			 * @brief Returns whether the UI screen is visible.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isVisible () const noexcept
			{
				return m_isVisible;
			}

			/**
			 * @brief Enables the listening of keyboard events.
			 * @param state The state.
			 */
			void
			enableKeyboardListening (bool state) noexcept
			{
				m_isListeningKeyboard = state;
			}

			/**
			 * @brief Returns whether the keyboard is listened.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isListeningKeyboard () const noexcept
			{
				return m_isListeningKeyboard;
			}

			/**
			 * @brief Enables the listening of pointer events.
			 * @param state The state.
			 */
			void
			enablePointerListening (bool state) noexcept
			{
				m_isListeningPointer = state;
			}

			/**
			 * @brief Returns whether the pointer is listened.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isListeningPointer () const noexcept
			{
				return m_isListeningPointer;
			}

			/**
			 * @brief Creates a specialized surface.
			 * @tparam surface_t The type of surface.
			 * @tparam ctor_args The type of surface constructor optional arguments.
			 * @param name A reference to a string.
			 * @param args Additional arguments to pass to a specific surface constructor. Default none.
			 * @return std::shared_ptr< surface_t >
			 */
			template< typename surface_t, typename... ctor_args >
			std::shared_ptr< surface_t >
			createSurface (const std::string & name, ctor_args... args) noexcept requires (std::is_base_of_v< Surface, surface_t >)
			{
				if ( !this->isOwnerThread("createSurface") )
				{
					return nullptr;
				}

				/* NOTE: Declared before the lock: the surface's arrival requests its redraw once the lock is released. */
				DeferredRedraw redraw{*this};

				const Base::MutexLock lock{m_surfacesMutex};

				if ( !m_framebufferProperties.isValid() )
				{
					TraceError{ClassId} << "The screen size are not initialized !";

					return nullptr;
				}

					const auto existingIt = std::ranges::find_if(m_surfaces, [&name] (const auto & s) {
					return s->name() == name;
				});

				if ( existingIt != m_surfaces.end() )
				{
					TraceError{ClassId} << "The UI screen '" << this->name() << "' contains already a surface named '" << name << "' !";

					return nullptr;
				}

				auto surface = std::make_shared< surface_t >(m_framebufferProperties, name, std::forward< ctor_args >(args)...);

				if ( !surface->createOnHardware(m_graphicsRenderer) )
				{
					TraceError{ClassId} <<
						"Unable to create the surface '" << name << "' on the GPU !" "\n"
						"Framebuffer : " << m_framebufferProperties;

					return nullptr;
				}

				/* NOTE: Propagate the redraw requester so any later visual mutation of this surface
				 * (content, geometry, visibility) wakes the on-demand rendering thread. */
				surface->setRedrawRequester(m_redrawRequester);

				/* NOTE: New surfaces always join the top of the stack. The application can
				 * call sendToBack(), moveBelow(), etc. immediately after creation to position
				 * the surface elsewhere in the pile. */
				m_surfaces.emplace_back(surface);
				surface->setStackIndex(m_surfaces.size() - 1);

				redraw.arm();

				return surface;
			}

			/**
			 * @brief Processes pending updates for all surfaces in this screen.
			 * @details This method iterates through all surfaces and processes their pending updates:
			 * - If forceInvalidate is true (window resize), all surfaces are invalidated first
			 * - Each surface then recreates it's back buffer if needed and uploads content to GPU
			 * @param forceInvalidate When true, forces all surfaces to invalidate and recalculate
			 * their pixel dimensions (used during window resize). When false, only processes
			 * surfaces that have pending local changes.
			 * @return bool
			 */
			[[nodiscard]]
			bool processSurfaceUpdates (bool forceInvalidate) noexcept;

			/**
			 * @brief Render this screen. The manager does tests for visibility.
			 * @param renderTarget A reference to a render target smart pointer.
			 * @param commandBuffer A reference to a command buffer.
			 * @param pipelineLayout A reference to the overlay manager pipeline layout.
			 * @param surfaceGeometry A reference to geometry.
			 */
			void render (const std::shared_ptr< Graphics::RenderTarget::Abstract > & renderTarget, const Vulkan::CommandBuffer & commandBuffer, const Vulkan::PipelineLayout & pipelineLayout, const Graphics::Geometry::IndexedVertexResource & surfaceGeometry) const noexcept;

			/**
			 * @brief Destroys a surface by its name.
			 * @param name A reference to a string.
			 * @return bool
			 */
			bool destroySurface (const std::string & name) noexcept;

			/**
			 * @brief Deletes all surfaces.
			 */
			void clearSurfaces () noexcept;

			/* ============================================================================
			 *   Stack ordering — natural pile-of-sheets API
			 * ============================================================================
			 * The screen's surfaces form a stack where index 0 is the bottom (drawn first,
			 * behind everything) and index N-1 is the top (drawn last, visible above all).
			 * Input dispatch iterates the stack in reverse, so the topmost surface receives
			 * events first — matching the visual order without surprise.
			 *
			 * The internal Z-depth of each surface is recomputed automatically after every
			 * stack mutation; applications never deal with raw depth values.
			 *
			 * All methods return false when the named surface (or reference) is not found.
			 * ========================================================================= */

			/**
			 * @brief Moves a named surface to the top of the stack (above every other).
			 * @param name The name of the surface to bring forward.
			 * @return bool
			 */
			bool bringToFront (const std::string & name) noexcept;

			/**
			 * @brief Moves a named surface to the bottom of the stack (below every other).
			 * @param name The name of the surface to send back.
			 * @return bool
			 */
			bool sendToBack (const std::string & name) noexcept;

			/**
			 * @brief Moves a named surface up by one position in the stack.
			 * @note No-op if the surface is already at the top.
			 * @param name The name of the surface to raise by one step.
			 * @return bool
			 */
			bool bringForward (const std::string & name) noexcept;

			/**
			 * @brief Moves a named surface down by one position in the stack.
			 * @note No-op if the surface is already at the bottom.
			 * @param name The name of the surface to lower by one step.
			 * @return bool
			 */
			bool sendBackward (const std::string & name) noexcept;

			/**
			 * @brief Moves a named surface to sit immediately above a reference surface.
			 * @param name The name of the surface to move.
			 * @param reference The name of the reference surface (must be different from `name`).
			 * @return bool
			 */
			bool moveAbove (const std::string & name, const std::string & reference) noexcept;

			/**
			 * @brief Moves a named surface to sit immediately below a reference surface.
			 * @param name The name of the surface to move.
			 * @param reference The name of the reference surface (must be different from `name`).
			 * @return bool
			 */
			bool moveBelow (const std::string & name, const std::string & reference) noexcept;

			/**
			 * @brief Returns the index of a named surface in the stack.
			 * @param name The name of the surface.
			 * @return std::optional< size_t > The index (0 = bottom, stack size − 1 = top), or std::nullopt if not found.
			 */
			[[nodiscard]]
			std::optional< size_t > indexOf (const std::string & name) const noexcept;

			/**
			 * @brief Returns the names of all surfaces in stack order, bottom to top.
			 * @return std::vector< std::string >
			 */
			[[nodiscard]]
			std::vector< std::string > stackOrder () const noexcept;

			/**
			 * @brief Returns a copy of the screen surfaces in stack order (bottom to top).
			 * @details Index 0 = bottom (drawn first), index N-1 = top (drawn last).
			 * @note A COPY taken under the surface mutex: the stack is mutated from the main thread (creation,
			 * destruction, bring / send) while the render thread reads it. A reference handed out unlocked raced.
			 * @return std::vector< std::shared_ptr< Surface > >
			 */
			[[nodiscard]]
			std::vector< std::shared_ptr< Surface > >
			surfaces () const noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				return m_surfaces;
			}

			/**
			 * @brief Returns a pointer to a named surface or nullptr.
			 * @param name The name of the surface.
			 * @return std::shared_ptr< const Surface >
			 */
			[[nodiscard]]
			std::shared_ptr< const Surface > getSurface (const std::string & name) const noexcept;

			/**
			 * @brief Returns a pointer to a named surface or nullptr.
			 * @param name The name of the surface.
			 * @return std::shared_ptr< Surface >
			 */
			[[nodiscard]]
			std::shared_ptr< Surface > getSurface (const std::string & name) noexcept;

			/**
			 * @brief Sets an exclusive surface to receive inputs.
			 * @param name A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool setInputExclusiveSurface (const std::string & name) noexcept;

			/**
			 * @brief Disables a previous input exclusive surface.
			 */
			void
			disableInputExclusiveSurface () noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				m_inputExclusiveSurface.reset();
			}

			/**
			 * @brief Returns whether an input exclusive surface has been set.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isInputExclusiveSurfaceEnabled () const noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				return !m_inputExclusiveSurface.expired();
			}

			/**
			 * @brief Returns the surface set as input exclusive.
			 * @warning This can be nullptr if the surface was destroyed or never set.
			 * @return std::shared_ptr< Surface >
			 */
			[[nodiscard]]
			std::shared_ptr< Surface >
			inputExclusiveSurface () const noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				return m_inputExclusiveSurface.lock();
			}

			/**
			 * @brief Sets a surface that also receives every pointer-move event, in addition to the normal routing.
			 * @details This is a "tee" (fan-out) on the pointer-move stream: the designated surface receives every
			 * move regardless of the cursor position, the alpha test, or which surface currently holds the implicit
			 * pointer capture. It does NOT consume the event nor alter the normal routing — the primary surface still
			 * receives the move and may block it as usual. Typical use: let a background surface react live to the
			 * cursor while a control (e.g. a slider) on another, stacked surface holds the pointer capture during a
			 * drag.
			 * @note The move is delivered directly via Surface::onPointerMove (no enter/leave bookkeeping), mirroring
			 * the capture path. Delivery is skipped when the tap surface is the very one already handling the move
			 * (no double delivery).
			 * @note Scoping is the caller's responsibility: set it when the gesture begins, clear it when it ends.
			 * This is distinct from m_pointerCaptureSurface (internal) and from m_inputExclusiveSurface (consumes input).
			 * @param name A reference to a string.
			 * @return bool
			 */
			[[nodiscard]]
			bool setPointerMoveTapSurface (const std::string & name) noexcept;

			/**
			 * @brief Disables a previous pointer-move tap surface.
			 */
			void
			disablePointerMoveTapSurface () noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				m_pointerMoveTapSurface.reset();
			}

			/**
			 * @brief Returns whether a pointer-move tap surface has been set.
			 * @return bool
			 */
			[[nodiscard]]
			bool
			isPointerMoveTapSurfaceEnabled () const noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				return !m_pointerMoveTapSurface.expired();
			}

			/**
			 * @brief Returns the surface set as pointer-move tap.
			 * @warning This can be nullptr if the surface was destroyed or never set.
			 * @return std::shared_ptr< Surface >
			 */
			[[nodiscard]]
			std::shared_ptr< Surface >
			pointerMoveTapSurface () const noexcept
			{
				const Base::MutexLock lock{m_surfacesMutex};

				return m_pointerMoveTapSurface.lock();
			}

			/**
			 * @brief Transfers the key press event to surfaces.
			 * @param key The keyboard universal key code. Example, QWERTY keyboard 'A' key gives the ASCII code '65' on all platforms.
			 * @param scancode The OS dependent scancode.
			 * @param modifiers The modifier keys mask.
			 * @param repeat Repeat state.
			 * @return bool
			 */
			bool onKeyPress (int32_t key, int32_t scancode, int32_t modifiers, bool repeat) const noexcept;

			/**
			 * @brief Transfers the key release event to surfaces.
			 * @param key The keyboard universal key code. Example, QWERTY keyboard 'A' key gives the ASCII code '65' on all platforms.
			 * @param scancode The OS dependent scancode..
			 * @param modifiers The modifier keys mask.
			 * @return bool
			 */
			bool onKeyRelease (int32_t key, int32_t scancode, int32_t modifiers) const noexcept;

			/**
			 * @brief Transfers the character-typed event to surfaces.
			 * @param unicode The Unicode number.
			 * @return bool
			 */
			bool onCharacterType (uint32_t unicode) const noexcept;

			/**
			 * @brief Transfers the pointer movement event to surfaces.
			 * @param positionX The x position of the cursor.
			 * @param positionY The Y position of the cursor.
			 * @return bool
			 */
			bool onPointerMove (float positionX, float positionY) const noexcept;

			/**
			 * @brief Transfers the pointer press event to surfaces.
			 * @param positionX The x position of the cursor.
			 * @param positionY The Y position of the cursor.
			 * @param buttonNumber The mouse button.
			 * @param modifiers Modification keys held.
			 * @return bool
			 */
			bool onButtonPress (float positionX, float positionY, int32_t buttonNumber, int32_t modifiers) const noexcept;

			/**
			 * @brief Transfers the pointer release event to surfaces.
			 * @param positionX The x position of the cursor.
			 * @param positionY The Y position of the cursor.
			 * @param buttonNumber The mouse button.
			 * @param modifiers Modification keys held.
			 * @return bool
			 */
			bool onButtonRelease (float positionX, float positionY, int32_t buttonNumber, int32_t modifiers) const noexcept;

			/**
			 * @brief Transfers the mouse wheel event to surfaces.
			 * @param positionX The x position of the cursor.
			 * @param positionY The Y position of the cursor.
			 * @param xOffset The mouse wheel x offset.
			 * @param yOffset The mouse wheel y offset.
			 * @param modifiers The keyboard modifiers pressed during the scroll.
			 * @return bool
			 */
			bool onMouseWheel (float positionX, float positionY, float xOffset, float yOffset, int32_t modifiers = 0) const noexcept;

		private:

			/**
			 * @brief Reassigns the internal depth of every surface from its index in the
			 * stack vector.
			 * @details Called after every stack mutation (creation, destruction, bring/send,
			 * move above/below). Each surface receives a depth derived from its index, which
			 * the model matrix uses for the Z translation. The user never sees these values.
			 * @note The caller MUST hold m_surfacesMutex when invoking this method.
			 */
			void recomputeDepths () const noexcept EMEN_REQUIRES(m_surfacesMutex);

			/**
			 * @brief Returns whether the caller runs on the owner thread; traces an error otherwise.
			 * @details The surface stack is created, destroyed and reordered on the overlay's main thread only (owner
			 * decision 2026-10-13): a surface reads the shared FramebufferProperties, which that thread rewrites on every
			 * window resize (a data race found by the overlay stress when a surface was created from the logic thread).
			 * Checked in every build: an off-thread call is refused, never undefined. The geometry setters stay usable
			 * from any thread.
			 * @param operation The refused operation, for the trace.
			 * @return bool
			 */
			[[nodiscard]]
			bool isOwnerThread (const char * operation) const noexcept;

			/** @brief What an input dispatch walks: a copy taken under m_surfacesMutex. */
			struct InputTargets
			{
				std::vector< std::shared_ptr< Surface > > surfaces;
				std::shared_ptr< Surface > exclusiveSurface;
				std::shared_ptr< Surface > pointerMoveTapSurface;
			};

			/**
			 * @brief Copies the surface stack and the application-set input targets under m_surfacesMutex.
			 * @details The input dispatchers walk this copy, never m_surfaces: the stack is mutated from any thread
			 * (creation, destruction, reordering), and a surface's input handler may call back into this screen (the
			 * mutex is not recursive). A small allocation per input event, the price of a short lock. The pointer
			 * capture and the press observers stay input-thread state.
			 * @return InputTargets
			 */
			[[nodiscard]]
			InputTargets inputTargets () const noexcept;

			/**
			 * @brief Requests a redraw once the scope ends, AFTER the m_surfacesMutex guard declared after it is released.
			 * @details A redraw request reaches the Overlay::Manager's observers, which may call back into the overlay (a
			 * representation pass takes m_surfacesMutex in processSurfaceUpdates()): never emitted under the lock
			 * (Ave Robustus II, CP.31/32; found by the overlay stress, 2026-10-13). Declare it BEFORE the lock guard, arm()
			 * it where the stack actually changed. Non-owning: the screen outlives the scope.
			 */
			class DeferredRedraw final
			{
				public:

					/**
					 * @brief Binds the request to a screen.
					 * @param screen A reference to the screen.
					 */
					explicit
					DeferredRedraw (const UIScreen & screen) noexcept
						: m_screen{&screen}
					{

					}

					DeferredRedraw (const DeferredRedraw & copy) noexcept = delete;
					DeferredRedraw (DeferredRedraw && copy) noexcept = delete;
					DeferredRedraw & operator= (const DeferredRedraw & copy) noexcept = delete;
					DeferredRedraw & operator= (DeferredRedraw && copy) noexcept = delete;

					/**
					 * @brief Requests the redraw if armed.
					 */
					~DeferredRedraw ()
					{
						if ( m_armed && m_screen->m_redrawRequester )
						{
							m_screen->m_redrawRequester();
						}
					}

					/**
					 * @brief Arms the request.
					 */
					void
					arm () noexcept
					{
						m_armed = true;
					}

				private:

					const UIScreen * m_screen;
					bool m_armed{false};
			};

			/**
			 * @brief STL streams printable object.
			 * @param out A reference to the stream output.
			 * @param obj A reference to the object to print.
			 * @return std::ostream &
			 */
			friend EMEN_API std::ostream & operator<< (std::ostream & out, const UIScreen & obj);
			
			Graphics::Renderer & m_graphicsRenderer;
			const FramebufferProperties & m_framebufferProperties;
			std::thread::id m_ownerThread;
			std::vector< std::shared_ptr< Surface > > m_surfaces EMEN_GUARDED_BY(m_surfacesMutex);
			std::function< void () > m_redrawRequester; ///< Propagated from the Overlay::Manager to request a redraw on any visual mutation (on-demand rendering). @see setRedrawRequester()
			std::weak_ptr< Surface > m_inputExclusiveSurface EMEN_GUARDED_BY(m_surfacesMutex);
			/* NOTE: Implicit pointer capture (grab). The surface that consumes a button
			 * press receives every subsequent move/release/wheel until all of its buttons
			 * are released — regardless of pointer position or alpha test. Mirrors Win32
			 * SetCapture / DOM setPointerCapture semantics. Distinct from the explicit,
			 * app-driven m_inputExclusiveSurface above: this one is set/cleared internally
			 * by the press/release dispatch, never by the application. */
			mutable std::weak_ptr< Surface > m_pointerCaptureSurface;
			mutable uint8_t m_pointerCaptureButtons{0};
			/* NOTE: Surfaces that received the initial button press during the top-down walk
			 * WITHOUT consuming it (e.g. a web-view processing unblocked events while a lower
			 * surface captured the pointer). The capture routes the release to the consuming
			 * surface only; these observers receive it too (return value ignored), otherwise
			 * their internal state would keep the button pressed forever. Managed by
			 * onButtonPress/onButtonRelease alongside the capture members above. */
			mutable std::vector< std::weak_ptr< Surface > > m_pressObserverSurfaces;
			mutable uint8_t m_pressObserverButtons{0};
			/* NOTE: Pointer-move tap (fan-out). A surface that also receives every move event in addition to the
			 * normal routing, regardless of capture, position or alpha test. Set/cleared explicitly by the application
			 * (unlike m_pointerCaptureSurface which is managed internally by the press/release dispatch). Lets a
			 * surface react live to the cursor while another stacked surface holds the pointer capture (e.g. a slider
			 * drag on an overlay view while a 3D view below keeps receiving the moves). */
			std::weak_ptr< Surface > m_pointerMoveTapSurface EMEN_GUARDED_BY(m_surfacesMutex);
			mutable Base::Mutex m_surfacesMutex;
			/* NOTE: Atomic: setVisibility() runs on the application's thread, the render thread reads it in
			 * Overlay::Manager::render() (a data race found by the overlay stress, 2026-10-13). */
			std::atomic_bool m_isVisible{false};
			/* The surfaces being processed by processSurfaceUpdates() (render thread), copied under m_surfacesMutex and
			 * reused: no allocation per frame, no lock held while a surface notifies its observers. */
			std::vector< std::shared_ptr< Surface > > m_surfaceSnapshot;
			bool m_isListeningKeyboard{false};
			bool m_isListeningPointer{false};
			bool m_premultipliedAlpha{false};
			bool m_useBGRAFormat{false};
	};

	/**
	 * @brief Stringifies the object.
	 * @param obj A reference to the object to print.
	 * @return std::string
	 */
	EMEN_API std::string to_string (const UIScreen & obj);
}

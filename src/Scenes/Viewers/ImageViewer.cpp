/*
 * src/Scenes/Viewers/ImageViewer.cpp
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
 */

#include "ImageViewer.hpp"

/* STL inclusions. */
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>

/* Local inclusions. */
#include "BlobTrait.hpp"
#include "Graphics/Geometry/IndexedVertexResource.hpp"
#include "Graphics/Geometry/ResourceGenerator.hpp"
#include "Graphics/Geometry/Types.hpp"
#include "Graphics/ImageResource.hpp"
#include "Graphics/Material/StandardResource.hpp"
#include "Graphics/RasterizationOptions.hpp"
#include "Graphics/Renderable/MeshResource.hpp"
#include "Graphics/RenderableInstance/Abstract.hpp"
#include "Graphics/TextureResource/Texture2D.hpp"
#include "Graphics/Types.hpp"
#include "IO/IO.hpp"
#include "Math/Base.hpp"
#include "Math/Vector.hpp"
#include "PixelFactory/FileIO.hpp"
#include "PixelFactory/Pixmap.hpp"
#include "PixelFactory/Types.hpp"
#include "Resources/Manager.hpp"
#include "Scenes/AbstractEntity.hpp"
#include "Scenes/Component/Camera.hpp"
#include "Scenes/Component/Visual.hpp"
#include "Scenes/Manager.hpp"
#include "Scenes/Node.hpp"
#include "Scenes/OrbitController.hpp"
#include "Scenes/Scene.hpp"
#include "Scenes/StaticEntity.hpp"
#include "Tracer.hpp"

namespace EmEn::Scenes::Viewers
{
	using namespace Base;
	using namespace Base::Math;
	using namespace Graphics;

	std::shared_ptr< Scene >
	ImageViewer::createScene (const std::filesystem::path & filepath) noexcept
	{
		/* NOTE: The image is read on the calling thread, the aspect
		 * ratio is needed right away to size the quad. */
		PixelFactory::Pixmap< uint8_t > pixmap;

		constexpr PixelFactory::ReadOptions readOptions{.targetChannelMode = PixelFactory::TargetChannelMode::RGBA};

		if ( !PixelFactory::FileIO::read(filepath, pixmap, readOptions) )
		{
			TraceError{ClassId} << "Unable to read the image file '" << IO::toU8String(filepath) << "' !";

			return nullptr;
		}

		/* NOTE: A dropped file is a trust boundary: an empty image has no aspect ratio (a division by zero below). */
		if ( pixmap.width() == 0 || pixmap.height() == 0 )
		{
			TraceError{ClassId} << "The image file '" << IO::toU8String(filepath) << "' is empty !";

			return nullptr;
		}

		/* NOTE: A leftover viewer scene blocks the name, remove it first. */
		if ( m_sceneManager.hasSceneNamed(SceneName) && !m_sceneManager.deleteScene(SceneName) )
		{
			return nullptr;
		}

		auto scene = m_sceneManager.newScene(SceneName, SceneBoundary);

		if ( scene == nullptr )
		{
			return nullptr;
		}

		/* NOTE: The content is built in a function of its own: once it returned, nothing of it is held here any more, neither
		 * the scene nor its resources, and deleteScene() needs the last reference to release them (2027-01-01). */
		if ( !this->populateScene(std::move(pixmap), *scene) )
		{
			scene.reset();

			m_sceneManager.deleteScene(SceneName);

			return nullptr;
		}

		return scene;
	}

	bool
	ImageViewer::populateScene (PixelFactory::Pixmap< uint8_t > && pixmap, Scene & scene) noexcept
	{
		const auto ratio = static_cast< float >(pixmap.width()) / static_cast< float >(pixmap.height());
		const auto quadWidth = QuadHeight * ratio;

		/* NOTE: Each viewing session gets its own resource names, a resource
		 * container always returns an existing resource for a known name. */
		static std::atomic< uint32_t > s_sessionCount{0};

		const auto suffix = std::to_string(++s_sessionCount);

		/* NOTE: The light set stays disabled and the material is unlit without any
		 * emissive scaling : with the camera out of HDR, texels reach the screen unmodified. */
		const auto image = m_resourceManager.container< ImageResource >()->getOrCreateResource("+ImageViewerImage" + suffix, [ownedPixmap = std::move(pixmap)] (ImageResource & imageResource) mutable {
			return imageResource.load(std::move(ownedPixmap));
		});

		/* NOTE: Created SYNCHRONOUSLY (the function only links the source): the colour space is set when this returns,
		 * and the material setter checks it — an asynchronous creation would set it later, on a worker (texture identity,
		 * docs/caution-points.md). */
		const auto texture = m_resourceManager.container< TextureResource::Texture2D >()->getOrCreateResourceSync("+ImageViewerTexture" + suffix, [image] (TextureResource::Texture2D & textureResource) {
			/* The image is the albedo, a colour: sRGB, set before load() (the setter requires it). It is shown AS IS: the
			 * full resolution whatever the materials' footprint settings (graphics § 39, D5). */
			if ( !textureResource.enableSRGB(true) || !textureResource.enableFullResolution(true) )
			{
				return false;
			}

			return textureResource.load(image);
		});

		const auto material = m_resourceManager.container< Material::StandardResource >()->getOrCreateResource("+ImageViewerMaterial" + suffix, [texture] (Material::StandardResource & materialResource) {
			if ( !materialResource.setAlbedoComponent(texture, true) )
			{
				return materialResource.setManualLoadSuccess(false);
			}

			materialResource.enableUnlit();

			return materialResource.setManualLoadSuccess(true);
		});

		const Geometry::ResourceGenerator generator{m_resourceManager, Geometry::EnablePrimaryTextureCoordinates};

		const auto geometry = generator.quad(quadWidth, QuadHeight, "+ImageViewerQuad" + suffix);

		/* NOTE: Double-sided : the orbit can pass behind the picture, the back face
		 * shows the image mirrored like a slide viewed from behind. */
		RasterizationOptions rasterizationOptions;
		rasterizationOptions.setCullingMode(CullingMode::None);

		const auto mesh = m_resourceManager.container< Renderable::MeshResource >()->getOrCreateResource("+ImageViewerMesh" + suffix, [geometry, material, rasterizationOptions] (Renderable::MeshResource & meshResource) {
			return meshResource.load(geometry, material, rasterizationOptions);
		});

		if ( mesh == nullptr )
		{
			return false;
		}

		/* NOTE: The quad faces +Z at the scene origin. */
		const auto pictureEntity = scene.createStaticEntity("Picture");

		if ( pictureEntity == nullptr )
		{
			return false;
		}

		pictureEntity->componentBuilder< Component::Visual >("Picture")
			.build(mesh, Graphics::RenderableInstance::Lighting::Unlit);

		/* NOTE: The camera node stays a direct child of the scene root, the
		 * orbit controller positions it in parent space. */
		const auto cameraNode = scene.root()->createChild("ViewerCamera");

		if ( cameraNode == nullptr )
		{
			return false;
		}

		const auto camera = cameraNode->componentBuilder< Component::Camera >("ViewerCamera")
			.asPrimary()
			.build();

		/* NOTE: A classic portrait focal length keeps the perspective distortion low
		 * when orbiting around the picture. The camera is taken out of HDR : with the
		 * light set disabled and an unlit material, texels pass through unmodified. */
		camera->setFocalLength(ViewerFocalLength);
		camera->enableHDR(false);

		/* NOTE: Distance framing the quad in the vertical field of view, with a margin. */
		const auto fieldOfView = Radian(camera->fieldOfView());
		const auto framingDistance = FramingMargin * (0.5F * std::max(QuadHeight, quadWidth)) / std::tan(0.5F * fieldOfView);

		auto & orbitController = scene.orbitController();
		orbitController.setDistanceLimits(QuadHeight * 0.05F, SceneBoundary * 0.5F);
		orbitController.setTarget({0.0F, 0.0F, 0.0F});
		orbitController.setOrientation(0.0F, 0.0F);
		orbitController.setDistance(framingDistance);
		orbitController.controlNode(cameraNode);

		return true;
	}
}

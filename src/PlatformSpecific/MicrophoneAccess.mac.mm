/*
 * src/PlatformSpecific/MicrophoneAccess.mac.mm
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

#include "Helpers.hpp"

/* Third-party inclusions. */
#import <AVFoundation/AVFoundation.h>

namespace EmEn::PlatformSpecific
{
	MicrophoneAccess
	requestMicrophoneAccess () noexcept
	{
		@autoreleasepool
		{
			switch ( [AVCaptureDevice authorizationStatusForMediaType:AVMediaTypeAudio] )
			{
				case AVAuthorizationStatusAuthorized :
					return MicrophoneAccess::Granted;

				case AVAuthorizationStatusNotDetermined :
					/* NOTE: Asynchronous: the system shows its dialog and calls the handler with the answer, on a queue of
					 * its own; nothing waits for it. The next attempt reads the status the user gave. */
					[AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^ (BOOL granted) { static_cast< void >(granted); }];

					return MicrophoneAccess::Requested;

				case AVAuthorizationStatusDenied :
				case AVAuthorizationStatusRestricted :
					return MicrophoneAccess::Denied;
			}

			/* NOTE: A status this SDK does not know: refused, never opened blindly. */
			return MicrophoneAccess::Denied;
		}
	}
}

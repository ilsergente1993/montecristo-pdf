//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.
//
//***************************************************************************

#ifndef __IFXAnimationModifier_h__
#define __IFXAnimationModifier_h__

#include "IFXUnknown.h"
#include "IFXModifier.h"
#include "IFXBones.h"

IFXDEFINE_GUID(IID_IFXAnimationModifier,
0x61dc3058, 0x1358, 0x49ea, 0xb6, 0xc8, 0xf6, 0xb5, 0xf4, 0xb0, 0x46, 0x4b);

class IFXAnimationModifier : virtual public IFXModifier,
							 virtual public IFXMixerQueue
{
public:

	virtual void IFXAPI SetAsKeyframe()	= 0;

	virtual void IFXAPI SetAsBones()		= 0;

	virtual BOOL IFXAPI IsKeyframe()	= 0;

	virtual IFXBonesManager* IFXAPI GetBonesManagerNR(void) = 0;
};

#endif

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

#ifndef __IFXSCENEGRAPH_H__
#define __IFXSCENEGRAPH_H__

#include "IFXUnknown.h"
#include "IFXMarker.h"
#include "IFXSubject.h"

class IFXCoreServices;
class IFXPalette;

IFXDEFINE_GUID(IID_IFXSceneGraph,
0x7a298619, 0x8b01, 0x11d3, 0x84, 0x67, 0x0, 0xa0, 0xc9, 0x39, 0xb1, 0x4);

class IFXSceneGraph : virtual public IFXUnknown
{
public:

	enum EIFXPalette
	{
		MATERIAL,
		GENERATOR,
		SHADER,
		TEXTURE,
		MOTION,
		NODE,
		MIXER,
		SIM_TASK,
		VIEW,
		LIGHT,
		NUMBER_OF_PALETTES,
		FILE_REFERENCE = 100
	};

	virtual IFXRESULT IFXAPI  GetPalette(EIFXPalette palette, IFXPalette** ppPalette)=0;

	enum EIFXSceneGraphDebugFlags
	{
		GROUP_FRAMES  = 1<<1,
		LIGHTS        = 1<<2,
		LIGHT_BOUNDS  = 1<<3,
		LIGHT_FRAMES  = 1<<4,
		LIGHT_LINKS   = 1<<5,
		MODEL_BOUNDS  = 1<<6,
		MODEL_FRAMES  = 1<<7,
		NODE_BOUNDS   = 1<<8,
		VIEW_FRAMES   = 1<<9,
		VIEW_FRUSTUMS = 1<<10,
		POINT_CLOUD   = 1<<11,
		WIRE_FRAME    = 1<<12,
		FLAT_SHADED   = 1<<13,
		BONES		  = 1<<14,
		ALL           = 0xFFFFFFFF
	};

	virtual IFXRESULT IFXAPI  GetDebugFlags(U32* puOutDebugFlags)=0;

	virtual IFXRESULT IFXAPI  SetDebugFlags(U32 uInDebugFlags)=0;

	virtual U32       IFXAPI  CurrentMark(void)=0;

	virtual IFXRESULT IFXAPI  UnmarkAll(void)=0;

	virtual IFXRESULT IFXAPI  Initialize(IFXCoreServices *pCS)=0;

	virtual IFXRESULT IFXAPI  GetCoreServices(IFXCoreServices **ppCS)=0;

	virtual IFXRESULT IFXAPI  GetAnimationEnabledState( BOOL* pState ) = 0;

    virtual IFXRESULT IFXAPI  SetAnimationEnabledState( BOOL state ) = 0;

	virtual IFXRESULT IFXAPI  GetSimClockSubject(IFXSubject** ppOutClockSubject)=0;

	virtual IFXRESULT IFXAPI  Mark( void )=0;

	virtual IFXRESULT IFXAPI  Marked( BOOL* pbOutMarked )=0;

	virtual void IFXAPI  SetPriority( U32 uInPriority,
							  BOOL bRecursive = IFX_TRUE,
							  BOOL bPromotionOnly = IFX_TRUE )=0;
};

#endif

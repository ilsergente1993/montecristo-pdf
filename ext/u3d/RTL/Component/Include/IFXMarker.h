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

#ifndef __IFXMARKER_H__
#define __IFXMARKER_H__

#include "IFXUnknown.h"
#include "IFXMetaDataX.h"

class IFXSceneGraph;

IFXDEFINE_GUID(IID_IFXMarker,
0xa67dbd21, 0x622, 0x11d4, 0x89, 0x5, 0x44, 0x45, 0x53, 0x54, 0x0, 0x0);

class IFXMarker : virtual public IFXMetaDataX
{
public:

	virtual IFXRESULT IFXAPI SetSceneGraph( IFXSceneGraph* pInSceneGraph )=0;

	virtual IFXRESULT IFXAPI GetSceneGraph( IFXSceneGraph** ppOutSceneGraph)=0;

	virtual IFXRESULT IFXAPI  Mark( void )=0;

	virtual IFXRESULT IFXAPI  Marked( BOOL* pbOutMarked )=0;

	virtual U32       IFXAPI  GetPriority( void )=0;

	virtual void      IFXAPI  SetPriority( U32 uInPriority,
								   BOOL bRecursive = IFX_TRUE,
								   BOOL bPromotionOnly = IFX_TRUE )=0;

	virtual void IFXAPI  SetExternalFlag(BOOL bExternalFlag) = 0;

	virtual void IFXAPI  GetExternalFlag(BOOL* bExternalFlag) = 0;
};

#endif

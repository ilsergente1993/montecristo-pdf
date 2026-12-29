//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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

#ifndef __IFXMARKERX_H__
#define __IFXMARKERX_H__

#include "IFXMarker.h"
#include "IFXEncoderX.h"

IFXDEFINE_GUID(IID_IFXMarkerX,
0x66ea2426, 0x99d2, 0x47b5, 0x9d, 0xc5, 0xf0, 0x7f, 0x6a, 0xe6, 0x0, 0x65);

#define IFX_MAXIMUM_QUALITY_FACTOR	1000
#define IFX_DEFAULT_QUALITY_FACTOR	1000

class IFXMarkerX : virtual public IFXMarker
{
public:
	enum EIFXQualityFactorFlags
	{
		POSITION_QUALITY  = 1 << 1,
		TEXCOORD_QUALITY  = 1 << 2,
		NORMAL_QUALITY	  = 1 << 3,
		DIFFUSE_QUALITY   = 1 << 4,
		SPECULAR_QUALITY  = 1 << 5,
		ALL               = 1 << 31
	};

	virtual void IFXAPI  GetEncoderX(IFXEncoderX*& rpEncoderX) = 0;

	virtual void IFXAPI  SetQualityFactorX(
								U32 uQualityFactor,
								U32 uQualityFactorMask = (U32)IFXMarkerX::ALL) = 0;

	virtual void IFXAPI  GetQualityFactorX(
								U32& ruQualityFactor,
								U32 uQualityFactorMask = (U32)IFXMarkerX::ALL) = 0;
};

#endif

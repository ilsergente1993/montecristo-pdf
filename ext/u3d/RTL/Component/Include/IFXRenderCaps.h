//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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
// IFXRenderCaps.h
#ifndef IFX_RENDERCAPS_H
#define IFX_RENDERCAPS_H

#include <memory.h>

class IFXRenderCaps
{
public:

	IFXRenderCaps() {memset(this, 0, sizeof(IFXRenderCaps));}

	~IFXRenderCaps() {}

	U32 m_b16BitColor : 1;
	U32 m_b32BitColor : 1;
	U32 m_b16BitDepth : 1;
	U32 m_b24BitDepth : 1;
	U32 m_b8BitStencil : 1;
	U32 m_bCubeTextures : 1;
	U32 m_bTex8888 : 1;
	U32 m_bTex8880 : 1;
	U32 m_bTex5551 : 1;
	U32 m_bTex5650 : 1;
	U32 m_bTex5550 : 1;
	U32 m_bTex4444 : 1;
	U32 m_bAA2X : 1;
	U32 m_bAA3X : 1;
	U32 m_bAA4X : 1;
	U32 m_bAA4XSW : 1;

	U32 m_uNumHWTexUnits;
	U32 m_uMaxTextureWidth;
	U32 m_uMaxTextureHeight;
};

#endif

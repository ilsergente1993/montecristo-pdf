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

#ifndef __IFXAUTHOR_H__
#define __IFXAUTHOR_H__

#include "IFXDataTypes.h"
#include "IFXEnums.h"
#include <memory.h>

const U32 IFX_BAD_GEN_INDEX32 = 0xFFFFFFFF;

template<class T>
inline void IFXInitStruct(T* p, U32 in_Cnt = 1)
{
	if (p)
	{
		U32 i;
		for(i = 0; i < in_Cnt; ++i)
		{
			memset(p + i, 0, sizeof(T));
		}
	}
}

struct IFXAuthorMaterial
{
	IFXAuthorMaterial();

	U32 m_uNumTextureLayers;

	U32 m_uTexCoordDimensions[IFX_MAX_TEXUNITS];

	U32 m_uOriginalMaterialID;

	BOOL m_uDiffuseColors;

	BOOL m_uSpecularColors;

	BOOL m_uNormals;
};

IFXINLINE IFXAuthorMaterial::IFXAuthorMaterial()
{
	IFXInitStruct(this);
	m_uNormals = TRUE;
}

#endif

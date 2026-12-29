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

#ifndef __IFXPALETTE_H__
#define __IFXPALETTE_H__

#include "IFXUnknown.h"
#include "IFXString.h"

class IFXModel;

IFXDEFINE_GUID(IID_IFXPalette,
			   0xd12ec0a1, 0xadd7, 0x11d3, 0xa0, 0xe9, 0x0, 0xa0, 0xc9, 0xa0, 0xf9, 0x3b);

#define	IFX_SUBJECT_PALETTE_ADD				1
#define IFX_SUBJECT_PALETTE_REMOVE			2
#define IFX_SUBJECT_PALETTE_ADD_HIDDEN		4
#define IFX_SUBJECT_PALETTE_REMOVE_HIDDEN	8
#define IFX_SUBJECT_PALETTE_ADD_RESOURCE	16
#define IFX_SUBJECT_PALETTE_REMOVE_RESOURCE	32

#define IFX_E_PALETTE_INVALID_ENTRY				MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_PALETTE_MANAGER, 0X0001)
#define IFX_E_PALETTE_NULL_RESOURCE_POINTER		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_PALETTE_MANAGER, 0X0002)

#define IFX_NULL_RESOURCE   (U32)-1

class IFXPalette : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(U32 uInitialSize,U32 uGrowthSize=0)=0;

	virtual IFXRESULT IFXAPI  Add(const IFXCHAR* pPaletteEntryName, U32* pPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  Add(IFXString* pPaletteEntryName, U32* pPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  AddHidden(IFXString* pInPaletteEntryName, U32* pOutPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  IsHidden(U32 uInIndex, BOOL* pbOutHidden)=0;

	virtual IFXRESULT IFXAPI  Find(const IFXCHAR* pPaletteEntryName, U32* pPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  Find(const IFXString* pPaletteEntryName, U32* pPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  FindByResourcePtr(IFXUnknown* pPointer, U32* pIndex)=0;

	virtual IFXRESULT IFXAPI  GetName(U32 uPaletteEntryId, IFXCHAR* pPaletteEntryName, U32* pNameLength)=0;

	virtual	IFXRESULT IFXAPI  GetName(U32 uPaletteEntryId, IFXString* pPaletteEntryName)=0;

	virtual IFXRESULT IFXAPI  GetPaletteSize(U32* pPaletteSize)=0;

	virtual IFXRESULT IFXAPI  DeleteByName(const IFXCHAR* pPaletteEntryName)=0;

	virtual IFXRESULT IFXAPI  DeleteByName(IFXString* pPaletteEntryName)=0;

	virtual IFXRESULT IFXAPI  DeleteById(U32 uPaletteEntryId)=0;

	virtual IFXRESULT IFXAPI  GetResourcePtr(U32 uIndex, IFXUnknown** ppObject)=0;

	virtual IFXRESULT IFXAPI  GetResourcePtr(U32 uIndex, IFXREFIID interfaceId, void** ppObject)=0;

	virtual IFXRESULT IFXAPI  SetResourcePtr(U32 uIndex, IFXUnknown* pObject)=0;

	virtual IFXRESULT IFXAPI  SetDefault(IFXString* pPaletteEntryName)=0;

	virtual IFXRESULT IFXAPI  SetDefaultResourcePtr(IFXUnknown* pObject)=0;

	virtual IFXRESULT IFXAPI  DeleteDefault()=0;

	virtual IFXRESULT IFXAPI  SetResourceObserver(U32 uCurrentIndex, U32 uNewIndex, IFXModel* pModel)=0;

	virtual IFXRESULT IFXAPI  First(U32* pID)=0;

	virtual IFXRESULT IFXAPI  Last(U32* pID)=0;

	virtual IFXRESULT IFXAPI  Next(U32* pID)=0;

	virtual IFXRESULT IFXAPI  Previous(U32* pID)=0;
};

#endif

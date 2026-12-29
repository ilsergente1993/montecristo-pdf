//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef __IFXSIMPLELIST_INTERFACES_H__
#define __IFXSIMPLELIST_INTERFACES_H__

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXSimpleList,
0x139c63da, 0x109c, 0x11d4, 0xa1, 0x20, 0x0, 0xa0, 0xc9, 0xa0, 0xf9, 0x3b);

class IFXSimpleList : public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  Initialize(U32 uInitialSize)=0;

	virtual IFXRESULT IFXAPI  Add(IFXUnknown* pObject, U32* pIndex)=0;

	virtual IFXRESULT IFXAPI  Delete(U32 uIndex)=0;

	virtual IFXRESULT IFXAPI  Get(U32 uIndex, IFXUnknown** ppObject)=0;

	virtual IFXRESULT IFXAPI  Set(U32 uIndex, IFXUnknown* pObject)=0;

	virtual IFXRESULT IFXAPI  Insert(U32 uIndex, IFXUnknown* pObject)=0;

	virtual IFXRESULT IFXAPI  GetCount(U32* pCount)=0;

	virtual IFXRESULT IFXAPI  Copy(IFXSimpleList* pDestList)=0;
};

#endif

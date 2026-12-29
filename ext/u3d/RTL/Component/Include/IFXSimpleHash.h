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
// IFXSimpleHash.h
#ifndef IFX_SIMPLEHASH_H
#define IFX_SIMPLEHASH_H

#include "IFXUnknown.h"

IFXDEFINE_GUID(IID_IFXSimpleHash,
0xe8151f85, 0xed11, 0x4b5e, 0xa2, 0x99, 0x56, 0x79, 0x67, 0xad, 0x81, 0x69);

class IFXSimpleHash : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI Initialize(U32 uTableSize)=0;

	virtual IFXRESULT IFXAPI Clear()=0;

	virtual IFXRESULT IFXAPI AddData(U32 uId, IFXUnknownPtr& spUnk)=0;

	virtual IFXRESULT IFXAPI AddData(U32 uId, IFXUnknown* pUnk)=0;

	virtual IFXRESULT IFXAPI GetData(U32 uId, IFXUnknownPtr& spUnk)=0;

	virtual IFXRESULT IFXAPI GetData(U32 uId, IFXUnknown*& pUnk)=0;

	virtual IFXRESULT IFXAPI GetLowestId(U32& uId, IFXUnknownPtr& spUnk)=0;

	virtual IFXRESULT IFXAPI GetLowestId(U32& uId, IFXUnknown*& pUnk)=0;

	virtual IFXRESULT IFXAPI ExtractData(U32 uId, IFXUnknownPtr& spUnk)=0;

	virtual IFXRESULT IFXAPI ExtractData(U32 uId, IFXUnknown*& pUnk)=0;

	virtual IFXRESULT IFXAPI ExtractLowestId(U32& uId, IFXUnknownPtr& spUnk)=0;

	virtual IFXRESULT IFXAPI ExtractLowestId(U32& uId, IFXUnknown*& pUnk)=0;

	virtual IFXRESULT IFXAPI RemoveData(U32 uId)=0;

protected:
};
typedef IFXSmartPtr<IFXSimpleHash> IFXSimpleHashPtr;

#endif

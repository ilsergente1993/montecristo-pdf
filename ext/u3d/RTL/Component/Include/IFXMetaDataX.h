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

#ifndef IFXMetaData_H
#define IFXMetaData_H

#include "IFXUnknown.h"
#include "IFXString.h"

enum IFXMetaDataAttribute
{
	IFXMETADATAATTRIBUTE_STRING = 0,
	IFXMETADATAATTRIBUTE_BINARY = 1,
	IFXMETADATAATTRIBUTE_HIDDEN = 2,
	IFXMETADATAATTRIBUTE_DOUBLECLICK = 0x10,
	IFXMETADATAATTRIBUTE_VALUEINRIGHTCLICKMENU = 0x20,
	IFXMETADATAATTRIBUTE_KEYINRIGHTCLICKMENU = 0x40,
	IFXMETADATAATTRIBUTE_ACTION = 0x100,
	IFXMETADATAATTRIBUTE_FILE = 0x200,
	IFXMETADATAATTRIBUTE_MIME = 0x400
};

IFXDEFINE_GUID(IID_IFXMetaDataX,
0xda0a0a6, 0xb449, 0x479f, 0xa3, 0x12, 0xa0, 0x48, 0xb2, 0xc0, 0xaf, 0xab);

class IFXMetaDataX : virtual public IFXUnknown
{
	public:

		virtual void IFXAPI  GetCountX(U32& rCount)const = 0;

		virtual IFXRESULT IFXAPI  GetIndex(const IFXString& rKey, U32& rIndex) = 0;

		virtual void IFXAPI  GetKeyX(U32 uIndex, IFXString& rOutKey) = 0;

		virtual void IFXAPI  GetAttributeX(U32 uIndex, IFXMetaDataAttribute& rAttribute) = 0;

		virtual void IFXAPI  SetAttributeX(U32 uIndex, const IFXMetaDataAttribute& rAttribute) = 0;

		virtual void IFXAPI  GetBinaryX(U32 uIndex, U8* pDataBuffer) = 0;

		virtual void IFXAPI  GetBinarySizeX(U32 uIndex, U32& rSize) = 0;

		virtual void IFXAPI  GetStringX(U32 uIndex, IFXString& rValue) = 0;

		virtual void IFXAPI  GetPersistenceX(U32 uIndex, BOOL& rPersistence) = 0;

		virtual void IFXAPI  SetBinaryValueX(const IFXString& rKey, U32 size, const U8* pData) = 0;

		virtual void IFXAPI  SetStringValueX(const IFXString& rKey, const IFXString& rValue) = 0;

		virtual void IFXAPI  SetPersistenceX(U32 uIndex, BOOL value) = 0;

		virtual void IFXAPI  DeleteX(U32 uIndex) = 0;

		virtual void IFXAPI  DeleteAll() = 0;

		virtual void IFXAPI  AppendX(IFXMetaDataX* pSource) = 0;

		virtual void IFXAPI  GetEncodedKeyX(U32 uIndex, IFXString& rOutKey) = 0;

		virtual void IFXAPI  GetSubattributesCountX(U32 uIndex, U32& rCountSubattributes) = 0;

		virtual IFXRESULT IFXAPI  GetSubattributeIndex(U32 uIndex, const IFXString& rSubattributeName, U32& rSubattributeIndex) = 0;

		virtual void IFXAPI  GetSubattributeNameX(U32 uIndex, U32 uSubattributeIndex, IFXString& rSubattributeName) = 0;

		virtual void IFXAPI  GetSubattributeValueX(U32 uIndex, U32 uSubattributeIndex, IFXString*& pSubattributeValue) = 0;

		virtual void IFXAPI  SetSubattributeValueX(U32 uIndex, const IFXString& rSubattributeName, const IFXString* pSubattributeValue) = 0;

		virtual void IFXAPI  DeleteSubattributeX(U32 uIndex, U32 uSubattributeIndex) = 0;

		virtual void IFXAPI  DeleteAllSubattributes(U32 uIndex) = 0;
};

#endif

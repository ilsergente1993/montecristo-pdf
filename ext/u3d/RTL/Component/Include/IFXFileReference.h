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

#ifndef __IFXFILEREFERENCE_H__
#define __IFXFILEREFERENCE_H__

#include "IFXUnknown.h"
#include "IFXArray.h"

enum IFXCollisionPolicy
{

	IFXCOLLISIONPOLICY_REPLACE = 0,

	IFXCOLLISIONPOLICY_DISCARD = 1,

	IFXCOLLISIONPOLICY_PREPENDALL = 2,

	IFXCOLLISIONPOLICY_PREPENDCOLLIDED = 3,

	IFXCOLLISIONPOLICY_POSTMANGLE = 4
};

enum IFXObjectFilterType
{
	IFXOBJECTFILTER_NAME = 0,
	IFXOBJECTFILTER_TYPE = 1
};

IFXDEFINE_GUID(IID_IFXFileReference,
0x8c03cf6e, 0xfcdd, 0x4a5e, 0x83, 0x71, 0xab, 0x98, 0x4f, 0xd, 0xf5, 0x1d);

struct IFXObjectFilter
{
	U32 Size;
	IFXObjectFilterType FilterType;
	IFXString ObjectNameFilterValue;
	U32 ObjectTypeFilterValue;
};

typedef IFXArray<IFXObjectFilter> IFXObjectFilters;
typedef IFXArray<IFXString> IFXFileURLs;

struct IFXFileReferenceParams
{
	IFXString ScopeName;
	IFXFileURLs FileURLs;
	IFXObjectFilters ObjectFilters;
	IFXCollisionPolicy CollisionPolicy;
	IFXString WorldAlias;
};

class IFXFileReference : virtual public IFXUnknown
{
public:
	virtual void IFXAPI  SetScopeName(const IFXString& ScopeName) = 0;
	virtual void IFXAPI  GetScopeName(IFXString& rScopeName) = 0;
	virtual void IFXAPI  SetFileURLs(const IFXFileURLs& FileURLs) = 0;
	virtual void IFXAPI  GetFileURLs(IFXFileURLs& rFileURLs) = 0;
	virtual void IFXAPI  SetObjectFilters(const IFXObjectFilters& ObjectFilters) = 0;
	virtual void IFXAPI  GetObjectFilters(IFXObjectFilters& rObjectFilters) = 0;
	virtual void IFXAPI  SetCollisionPolicy(const IFXCollisionPolicy& CollisionPolicy) = 0;
	virtual void IFXAPI  GetCollisionPolicy(IFXCollisionPolicy& rCollisionPolicy) = 0;
	virtual void IFXAPI  SetWorldAlias(const IFXString& WorldAlias) = 0;
	virtual void IFXAPI  GetWorldAlias(IFXString& rWorldAlias) = 0;
};

#endif

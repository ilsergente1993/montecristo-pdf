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

#ifndef IFXModifierChainInternal_H
#define IFXModifierChainInternal_H

#include "IFXModifierChain.h"
#include "IFXModifierDataPacketInternal.h"

IFXDEFINE_GUID(IID_IFXModifierChainInternal,
0x3340F0AE, 0xEB91, 0x4910, 0x98, 0xBA, 0x5E, 0xC8, 0x31, 0x5D, 0xB0, 0x6B);

class IFXModifierChainInternal : virtual public IFXModifierChain
{
public:

	virtual IFXRESULT IFXAPI  Invalidate(
									U32 invalidDataElementIndex,
									U32 modifierIndex ) = 0;

	virtual IFXRESULT IFXAPI  ProcessDependencies(
									U32 dataElementIndex,
									U32 modifierIndex ) = 0;

	virtual IFXRESULT IFXAPI  AddAppendedModifierChain(
									IFXModifierChainInternal* pInModChain)=0;

	virtual IFXRESULT IFXAPI  RemoveAppendedModifierChain(
									IFXModifierChainInternal* pInModChain)=0;

	virtual IFXRESULT IFXAPI  RebuildDataPackets(BOOL isReqValidation) = 0;

	virtual IFXRESULT IFXAPI  BuildCachedState(
									IFXModifierDataPacketInternal* pInDP,
									BOOL isReqValidation) = 0;

	virtual IFXRESULT IFXAPI  RestoreOldState() = 0;

	virtual IFXRESULT IFXAPI  ClearOldState() = 0;

	virtual BOOL IFXAPI NeedTime() = 0;

	virtual void IFXAPI RecheckNeedTime() = 0;

	virtual IFXRESULT IFXAPI  GetDEState(
									U32 dataElementIndex,
									IFXDataElementState** ppDEState) = 0;
	virtual IFXRESULT IFXAPI  GetIntraDeps(IFXIntraDependencies** ppIntraDeps) = 0;
	virtual IFXRESULT IFXAPI  NotifyActive() = 0;
};

#endif

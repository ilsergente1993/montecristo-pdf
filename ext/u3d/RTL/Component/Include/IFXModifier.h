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

#ifndef IFXMODIFIER_H
#define IFXMODIFIER_H

#include "IFXMarker.h"

class IFXSceneGraph;
class IFXModifierDataPacket;
class IFXModifierChain;

IFXDEFINE_GUID(IID_IFXModifier,
0x68d1ff05, 0x90f7, 0x4f52, 0x83, 0x21, 0x92, 0xab, 0xce, 0x45, 0xd4, 0xd5);

#define IFX_W_MODIFIER_OUTPUT_NOT_CHANGED \
	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_MODIFIER, 0X0001)

#define IFX_W_MODIFIER_OVERRIDE_INVALIDATION \
	MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_MODIFIER, 0X0002)

class IFXModifier : virtual public IFXMarker
{
public:

	virtual IFXRESULT IFXAPI  SetDataPacket(
									IFXModifierDataPacket* pInInputDataPacket,
									IFXModifierDataPacket* pInDataPacket ) = 0;

	virtual IFXRESULT IFXAPI  GetDataPacket(
									IFXModifierDataPacket*& rpOutDataPacket ) = 0;

	virtual IFXRESULT IFXAPI  GetOutputs(
									IFXDID**& rpOutOutputs,
									U32&      rOutNumberOfOutputs,
									U32*&	  rpOutUnchangedOutputAttrs ) = 0;

	virtual IFXRESULT IFXAPI  GetDependencies(
	                            IFXDID*   pInOutputDID,
	                            IFXDID**& rppOutInputDependencies,
	                            U32&      rOutNumberInputDependencies,
                                IFXDID**& rppOutOutputDependencies,
	                            U32&      ruOutNumberOfOutputDependencies,
								U32*&	  rpOutOutputDepAttrs )=0;

	virtual IFXRESULT IFXAPI  GenerateOutput(
										U32    inDataElementIndex,
										void*& rpOutData,
										BOOL&  rNeedRelease)=0;

	enum IFXModifierMessage
	{
		DEALLOCATE_INTERMEDIATE_DATA,
		DEALLOCATE_ALL_DATA,
		NEW_MODCHAIN_STATE,
		FORCE_32BIT = 0xFFFFFFFF
	};

	virtual IFXRESULT IFXAPI  Notify(
								IFXModifierMessage eInMessage,
								void*              pMessageContext )=0;

	virtual IFXRESULT IFXAPI  SetModifierChain(
	                               IFXModifierChain* pInModifierChain,
	                               U32               inModifierChainIndex )=0;

	virtual IFXRESULT IFXAPI  GetModifierChain( IFXModifierChain** ppOutModifierChain )=0;

	virtual IFXRESULT IFXAPI  GetModifierChainIndex( U32& rOutModifierChainIndex )=0;
};

#endif

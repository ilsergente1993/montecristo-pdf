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

#ifndef IFXModifierChain_H
#define IFXModifierChain_H

#include "IFXUnknown.h"

class IFXSubject;
class IFXModifier;
class IFXModifierDataPacket;

IFXDEFINE_GUID(IID_IFXModifierChain,
0x5d5757c0, 0xb3a7, 0x41f1, 0xbb, 0x69, 0x2b, 0xcd, 0x8d, 0x5, 0x3d, 0x82);

#define IFX_E_MODIFIERCHAIN_INCOMPATIBLE_MODIFIER \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_MODIFIERCHAIN, 0X0001)

#define IFX_E_MODIFIERCHAIN_EMPTY \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_MODIFIERCHAIN, 0X0002)

#define IFX_W_MODIFIERCHAIN_NOT_APPENDED \
		MAKE_IFXRESULT_PASS( IFXRESULT_COMPONENT_MODIFIERCHAIN, 0X0003)

#define IFX_E_MODIFIER_CHAIN_NOT_VALID \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_MODIFIERCHAIN, 0X0004)

#define IFX_E_MODIFIERCHAIN_VALIDATION_FAILED \
		MAKE_IFXRESULT_FAIL( IFXRESULT_COMPONENT_MODIFIERCHAIN, 0X0005)

class IFXModifierChain : virtual public IFXUnknown
{
public:
	enum
	{
		END_OF_MODCHAIN = (U32)-1
	};
	enum
	{
		NODE = 0,
		RESOURCE = 1,
		TEXTURE = 2
	};
	virtual IFXRESULT IFXAPI  Initialize() = 0;

	virtual IFXRESULT IFXAPI PrependModifierChain(
									IFXModifierChain* pInModifierChain ) = 0;

	virtual IFXRESULT IFXAPI  AddModifier(
									IFXModifier& rInModifier,
									U32 index = END_OF_MODCHAIN,
									BOOL isReqValidation = TRUE ) = 0;

	virtual IFXRESULT IFXAPI  SetModifier(
									IFXModifier& rInModifier,
									U32 index,
									BOOL isReqValidation = TRUE ) = 0;

	virtual IFXRESULT IFXAPI RemoveModifier( U32 index = END_OF_MODCHAIN ) = 0;

	virtual IFXRESULT IFXAPI GetDataPacket(
								IFXModifierDataPacket*& rpOutDataPacket ) = 0;

	virtual IFXRESULT IFXAPI  GetModifierCount( U32& ruOutModifierCount )=0;

	virtual IFXRESULT IFXAPI  GetModifier( U32 index, IFXModifier*& rpOutModifier ) = 0;

  	virtual IFXRESULT IFXAPI SetClock( IFXSubject* pInClockSubject ) = 0;

};

#endif

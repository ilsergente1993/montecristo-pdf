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

#ifndef CIFXModifierChain_H
#define CIFXModifierChain_H

#include "IFXModifierChainInternal.h"
#include "CIFXSubject.h"
#include "IFXModifierDataPacketInternal.h"
#include "IFXDidRegistry.h"
#include "IFXModifier.h"
#include "IFXSet.h"
#include "IFXClock.h"

class IFXModifierChainState;

class CIFXModifierChain : private CIFXSubject,
                  virtual public     IFXModifierChainInternal,
				  virtual public	 IFXObserver
{
public:

	U32		  IFXAPI AddRef ();
	U32		  IFXAPI Release ();
	IFXRESULT IFXAPI QueryInterface (IFXREFIID riid, void **ppv);

	IFXRESULT IFXAPI Initialize();
	IFXRESULT IFXAPI PrependModifierChain( IFXModifierChain* pInModifierChain );
	IFXRESULT IFXAPI AddModifier(IFXModifier& rInModifier, U32 index, BOOL isReqValidation);

	IFXRESULT IFXAPI SetModifier(IFXModifier& rInModifier, U32 index, BOOL isReqValidation);

	IFXRESULT IFXAPI RemoveModifier(U32 index);

	IFXRESULT IFXAPI GetDataPacket( IFXModifierDataPacket*& rpOutDataPacket );

	IFXRESULT IFXAPI GetModifierCount( U32& rOutModifierCount );
	IFXRESULT IFXAPI GetModifier( U32 index, IFXModifier*& rpOutModifier );

	IFXRESULT IFXAPI SetClock( IFXSubject* pInClockSubject );

	IFXRESULT IFXAPI Invalidate(
							U32 invalidDataElementIndex,
							U32 modifierIndex );
	IFXRESULT IFXAPI ProcessDependencies(
							U32 dataElementIndex,
							U32 modifierIndex );
	IFXRESULT IFXAPI AddAppendedModifierChain(
							IFXModifierChainInternal* pModChain);
	IFXRESULT IFXAPI RemoveAppendedModifierChain(
							IFXModifierChainInternal* pModChain);
	IFXRESULT IFXAPI RebuildDataPackets(BOOL isReqValidation);
	IFXRESULT IFXAPI BuildCachedState(
							IFXModifierDataPacketInternal* pDP,
							BOOL isReqValidation );

	IFXRESULT IFXAPI RestoreOldState();
	IFXRESULT IFXAPI ClearOldState();

	BOOL	  IFXAPI NeedTime();
	void	  IFXAPI RecheckNeedTime();

	IFXRESULT IFXAPI GetDEState(U32, IFXDataElementState**);
	IFXRESULT IFXAPI GetIntraDeps(IFXIntraDependencies**);
	IFXRESULT IFXAPI NotifyActive();

	IFXRESULT IFXAPI Update(
						IFXSubject* pInSubject,
						U32 changeBits,
						IFXREFIID rIType );
private:

	U32 m_refCount;

	IFXModifierChainState* m_pModChainState;
	IFXModifierChainState* m_pCachedState;
	IFXModifierChainState* m_pOldState;

	BOOL m_bNeedTime;
	BOOL m_bInApplyState;

	U32             m_Time;
	IFXClock*       m_pClockNR;
	IFXSubject*     m_pClockSubjectNR;

	IFXDidRegistry* m_pDidRegistry;

	IFXSet<IFXModifierChainInternal*> m_appendedChains;

	void Destruct();

	IFXRESULT BuildNewModifierState(
						IFXModifierChainInternal* pBaseChain,
						IFXModifierDataPacketInternal* pInOverrideDP,
						U32 modIdx,
						IFXModifier* pInMod,
						IFXModifierChainState** ppOutModChainState,
						BOOL bReplace,
						BOOL isReqValidation);

	IFXRESULT ApplyNewModifierState( IFXModifierChainState* pInNewState );

			CIFXModifierChain();
	virtual ~CIFXModifierChain();
	friend IFXRESULT IFXAPI_CALLTYPE CIFXModifierChain_Factory(IFXREFIID iid, void** ppv);
};

#endif

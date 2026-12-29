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

#include "IFXModifierChainState.h"
#include "IFXModifierChain.h"
#include "IFXModifierChainInternal.h"
#include "IFXModifierDataPacketInternal.h"
#include "IFXModifier.h"
#include "IFXCoreCIDs.h"
#include <memory.h>

IFXDataPacketState::IFXDataPacketState()
{
	m_NumDataElements = 0;
	m_Enabled = FALSE;
	m_LockedDataElement = INVALID_DATAELEMENT_INDEX;
	m_pDids = NULL;
	m_pDataElements = NULL;
	m_pDataPacket = NULL;
	m_pModifier = NULL;
}

IFXDataPacketState::~IFXDataPacketState()
{
	IFXDELETE_ARRAY(m_pDataElements);
	IFXRELEASE(m_pDataPacket);
	IFXRELEASE(m_pModifier);
}

IFXDataElementState::IFXDataElementState()
{
	State = IFXDATAELEMENTSTATE_INVALID;
	AspectBit = 0;
	Pad = 0;
	pValue = NULL;
	bNeedRelease = FALSE;
	ChangeCount = 0;
	Generator = INVALID_DATAPACKET_INDEX;
	m_uInvCount = 0;
	m_uInvAllocated = 0;
	m_pInvSeq = 0;
}

IFXDataElementState::~IFXDataElementState()
{
	if (bNeedRelease)
		((IFXUnknown*)pValue)->Release();
	IFXDELETE_ARRAY(m_pInvSeq);
}

IFXRESULT IFXDataElementState::AddInv(U32 in_ModIdx, U32 in_ElIdx)
{

	if( m_pInvSeq )
	{
		U32 i;
		for( i = 0; i < m_uInvCount; ++i)
		{
			if(m_pInvSeq[i].uEIndex == in_ElIdx && m_pInvSeq[i].uMIndex == in_ModIdx)
			{
				return IFX_OK;
			}
		}
	}

	if( m_uInvCount == m_uInvAllocated )
	{
		IFXDidInvElement* pTmpInvs = new IFXDidInvElement[m_uInvAllocated + IFXDIDINVSEQGROWSIZE];
		if(!pTmpInvs)
		{
			return IFX_E_OUT_OF_MEMORY;
		}
		if(m_pInvSeq)
		{
			memcpy(pTmpInvs, m_pInvSeq, sizeof(IFXDidInvElement) * (m_uInvAllocated));
			IFXDELETE_ARRAY(m_pInvSeq);
		}
		m_pInvSeq = pTmpInvs;
		m_uInvAllocated += IFXDIDINVSEQGROWSIZE;
	}

	m_pInvSeq[m_uInvCount].uEIndex = in_ElIdx;
	m_pInvSeq[m_uInvCount].uMIndex = in_ModIdx;
	++m_uInvCount;

	return IFX_OK;
}

IFXIntraDependencies::IFXIntraDependencies()
{
	Size = 0;
	AllocatedSize = 0;
	pDepElementsList = NULL;
}

IFXIntraDependencies::~IFXIntraDependencies()
{
	IFXDELETE_ARRAY( pDepElementsList );
}

IFXRESULT IFXIntraDependencies::AddDependentElement(U32 in_DepEl, U32 in_Attr)
{

	U32 i;
	for( i = 0; i < Size; ++i)
	{
		if(pDepElementsList[i].uEIndex == in_DepEl)
		{
			pDepElementsList[i].uDepAttr |= in_Attr;
			return IFX_OK;
		}
	}

	if( AllocatedSize == Size )
	{
		sElementDependency* pTmpDepElementsList = new sElementDependency[AllocatedSize + IFXDIDDEPSEQGROWSIZE];
		if(!pTmpDepElementsList)
		{
			return IFX_E_OUT_OF_MEMORY;
		}
		if(pDepElementsList)
		{
			memcpy(pTmpDepElementsList, pDepElementsList,
				sizeof(sElementDependency) * (Size));
			IFXDELETE_ARRAY(pDepElementsList);
		}
		pDepElementsList = pTmpDepElementsList;
		AllocatedSize += IFXDIDDEPSEQGROWSIZE;
	}

	pDepElementsList[Size].uEIndex = in_DepEl;
	pDepElementsList[Size].uDepAttr = in_Attr;
	++Size;

	return IFX_OK;
}

IFXRESULT IFXIntraDependencies::CopyFrom(IFXIntraDependencies* in_pSrc)
{
	Size = in_pSrc->Size;
	AllocatedSize = in_pSrc->AllocatedSize;
	if(AllocatedSize)
	{
		IFXASSERT( NULL == pDepElementsList );
		pDepElementsList = new sElementDependency[AllocatedSize];
		if(!pDepElementsList)
		{
			return IFX_E_OUT_OF_MEMORY;
		}
		if(in_pSrc->pDepElementsList)
		{
			memcpy(pDepElementsList, in_pSrc->pDepElementsList,
				sizeof(sElementDependency) * (Size));
		}
	}
	return IFX_OK;
}

void IFXIntraDependencies::CopyTo(IFXIntraDependencies* in_pSrc)
{
	Size = in_pSrc->Size;
	AllocatedSize = in_pSrc->AllocatedSize;
	IFXASSERT( !pDepElementsList || ( in_pSrc->pDepElementsList != pDepElementsList ) );
	IFXDELETE_ARRAY( pDepElementsList );
	pDepElementsList = in_pSrc->pDepElementsList;

	in_pSrc->Size = 0;
	in_pSrc->AllocatedSize = 0;
	in_pSrc->pDepElementsList = NULL;
}

IFXModifierChainState::IFXModifierChainState()
{
	m_bNeedTime = FALSE;
	m_NumModifiers = 0;
	m_NumDataElements = 0;
	m_NumAllocatedDataElements = 0;
	m_pDids = NULL;
	m_pDepSeq = NULL;

	m_pDidRegistry = NULL;

	m_pDataPacketState = NULL;

	m_pBaseDataPacket = NULL;
	m_pTime = NULL;

	m_pPreviousModifierChain= NULL;
	m_pModChain = NULL;

	m_pTransform = NULL;
}

IFXModifierChainState::~IFXModifierChainState()
{
	Destruct();
}

IFXRESULT IFXModifierChainState::Destruct()
{
	IFXRELEASE(m_pBaseDataPacket);
	m_pDidRegistry = NULL;

	IFXDELETE_ARRAY(m_pDids);
	IFXDELETE_ARRAY(m_pDepSeq);
	IFXDELETE_ARRAY(m_pDataPacketState);

	m_NumModifiers = 0;
	m_NumAllocatedDataElements = 0;
	m_bNeedTime = FALSE;
	m_NumDataElements = 0;

	IFXRELEASE(m_pPreviousModifierChain);
	m_pModChain = NULL;

	IFXDELETE(m_pTransform);

	return IFX_OK;
}

IFXRESULT IFXModifierChainState::Initialize(IFXModifierChainInternal* in_pModChain,
											IFXModifierChainInternal* in_pBaseChain,
											IFXModifierDataPacketInternal *in_pOverrideDP,
											U32 in_Size,
											IFXDidRegistry* in_pDidRegistry)
{
	IFXRESULT result = IFX_OK;

	m_pModChain = in_pModChain;
	m_pPreviousModifierChain = in_pBaseChain;
	IFXADDREF(m_pPreviousModifierChain);

	if( m_pPreviousModifierChain && !in_pOverrideDP )
	{
		IFXASSERT( !m_pBaseDataPacket );
		IFXModifierDataPacket* pDp = NULL;
		m_pPreviousModifierChain->GetDataPacket(pDp);
		pDp->QueryInterface(IID_IFXModifierDataPacketInternal, (void**)&m_pBaseDataPacket);
		IFXRELEASE(pDp);
	}
	else if( in_pOverrideDP )
	{
		m_pBaseDataPacket = in_pOverrideDP;
		m_pBaseDataPacket->AddRef();
	}

	m_pDidRegistry = in_pDidRegistry;

	if( IFXSUCCESS(result) )
	{
		m_NumModifiers = in_Size+1;

		IFXASSERT(!m_pDataPacketState);
		m_pDataPacketState = new IFXDataPacketState[m_NumModifiers];
		if(!m_pDataPacketState)
		{
			result = IFX_E_OUT_OF_MEMORY;
		}
	}

	if( IFXSUCCESS(result) )
	{

		U32 i;
		for( i = 0; i < m_NumModifiers; ++i)
		{
			IFXModifierDataPacketInternal* pDataPacket = NULL;
			result = IFXCreateComponent( CID_IFXModifierDataPacket,
				IID_IFXModifierDataPacketInternal,
				(void**) &(pDataPacket) );

			if(IFXSUCCESS(result))
			{

				result = pDataPacket->SetModifierChain( in_pModChain,
					i - 1,
					m_pDataPacketState + i);
			}

			if(IFXSUCCESS(result))
			{
				m_pDataPacketState[i].m_pDataPacket = pDataPacket;
			}
			else
			{
				IFXRELEASE(pDataPacket);
			}
		}
	}

	if(IFXFAILURE(result))
	{
		Destruct();
	}

	return result;
}

IFXRESULT IFXModifierChainState::SetModifier(U32 in_Idx, IFXModifier* in_pMod,
											 BOOL in_bEnabled)
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(in_Idx < m_NumModifiers);

	if(IFXSUCCESS(result) && in_pMod)
	{
		m_pDataPacketState[in_Idx].m_pModifier = in_pMod;
		m_pDataPacketState[in_Idx].m_Enabled  = in_bEnabled;
		if(in_pMod)
			in_pMod->AddRef();
	}

	return result;
}

IFXRESULT IFXModifierChainState::GetModifier(U32  in_Idx,
											 IFXModifier** out_ppMod)
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(in_Idx < m_NumModifiers);

	if (!out_ppMod)
		result = IFX_E_INVALID_POINTER;
	else if (in_Idx >= m_NumModifiers || !m_pDataPacketState[in_Idx].m_pModifier)
		result = IFX_E_INVALID_RANGE;

	if(IFXSUCCESS(result))
	{
		*out_ppMod = m_pDataPacketState[in_Idx].m_pModifier;
		(*out_ppMod)->AddRef();
	}

	return result;
}

IFXRESULT IFXModifierChainState::GetModifierDataPacket(U32  in_Idx,
													   IFXModifierDataPacket** out_ppModDP)
{
	IFXRESULT result = IFX_OK;

	if(in_Idx > (m_NumModifiers - 1))
	{
		result = IFX_E_INVALID_RANGE;
	}

	if(IFXSUCCESS(result))
	{
		result = m_pDataPacketState[in_Idx].m_pDataPacket->QueryInterface(
			IID_IFXModifierDataPacket,
			(void**)out_ppModDP);
	}

	return result;

}

IFXRESULT IFXModifierChainState::SetActive()
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(m_pDataPacketState);
	IFXModifier* pMod = NULL;

	if(m_NumModifiers > 1)
	{
		pMod = m_pDataPacketState[1].m_pModifier;
		if(pMod)
		{
			if(m_pDataPacketState[1].m_Enabled )
			{

				pMod->SetModifierChain( m_pModChain, 0 );
				result = pMod->SetDataPacket( GetBaseDataPacketNR(),
					m_pDataPacketState[1].m_pDataPacket);
			}
			else
			{
				pMod->SetModifierChain( NULL, (U32)-1 );
				pMod->SetDataPacket( NULL, NULL );
			}
		}
	}

	U32 stage;
	for(  stage=2; stage<m_NumModifiers && IFXSUCCESS(result); stage++ )
	{
		pMod = m_pDataPacketState[stage].m_pModifier;
		if( pMod )
		{
			if(m_pDataPacketState[stage].m_Enabled )
			{
				pMod->SetModifierChain( m_pModChain, stage-1 );
				result = pMod->SetDataPacket( m_pDataPacketState[stage-1].m_pDataPacket,
					m_pDataPacketState[stage].m_pDataPacket);
			}
			else
			{
				pMod->SetModifierChain( NULL, (U32)-1 );
				pMod->SetDataPacket( NULL, NULL );
			}
		}
	}
	return result;
}

IFXRESULT IFXModifierChainState::NotifyActive()
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(m_pDataPacketState);
	U32 stage;
	for (  stage=1; stage<m_NumModifiers && IFXSUCCESS(result)
		; stage++ )
	{
		if(m_pDataPacketState[stage].m_Enabled )
		{
			m_pDataPacketState[stage].m_pModifier->Notify(IFXModifier::NEW_MODCHAIN_STATE, NULL);
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::Build(BOOL in_bReqValidation)
{
	IFXRESULT result = IFX_OK;

	IFXASSERT(m_pDataPacketState);

	if(IFXSUCCESS(result))
	{
		result = BuildProxyDataPacket();
	}
	IFXASSERT(IFXSUCCESS(result));

	if(IFXSUCCESS(result))
	{
		U32 i;
		for( i = 1; i < m_NumModifiers; ++i)
		{
			result = BuildModifierDataPacket(i, in_bReqValidation);
			IFXASSERT(IFXSUCCESS(result));
		}
	}

	if(IFXSUCCESS(result))
	{
		result = AddAppendedChainInvSeq();
	}

	return result;
}

IFXRESULT IFXModifierChainState::BuildProxyDataPacket()
{
	IFXRESULT result = IFX_OK;

	if( m_pBaseDataPacket )
	{
		U32 NumDids = 0;
		IFXDataPacketState* pState = NULL;
		IFXDidEntry* pDids = NULL;
		IFXIntraDependencies* pDepSeq = NULL;

		result = m_pBaseDataPacket->GetDataPacketState( &pState, &pDepSeq );

		if(IFXSUCCESS(result))
		{
			NumDids = pState->m_NumDataElements;
			pDids = pState->m_pDids;

			if(!GrowDids(NumDids))
			{
				result = IFX_E_OUT_OF_MEMORY;
			}
		}

		if(IFXSUCCESS(result))
		{
			memcpy(m_pDids, pDids, sizeof(IFXDidEntry) * NumDids);
			m_NumDataElements = NumDids;

			m_pDataPacketState[0].m_NumDataElements = NumDids;
			m_pDataPacketState[0].m_Enabled  = TRUE;

			IFXDataElementState* pDEState = new IFXDataElementState[NumDids];
			IFXASSERT( NULL == m_pDataPacketState[0].m_pDataElements );
			m_pDataPacketState[0].m_pDataElements = pDEState;
			IFXDataElementState* pSrcDEState = pState->m_pDataElements;
			U32 i;
			for( i = 0; i < NumDids; ++i)
			{
				pDEState[i].State = IFXDATAELEMENTSTATE_INVALID;
				if (pDEState[i].bNeedRelease && pDEState[i].pValue)
					((IFXUnknown*)pDEState[i].pValue)->Release();
				pDEState[i].bNeedRelease = pSrcDEState[i].bNeedRelease;
				pDEState[i].pValue = pSrcDEState[i].pValue;
				if (pDEState[i].bNeedRelease)
					((IFXUnknown*)pDEState[i].pValue)->AddRef();
				pDEState[i].ChangeCount = pSrcDEState[i].ChangeCount;
				pDEState[i].Generator = PROXY_DATAPACKET_INDEX;

				m_pDepSeq[i].CopyFrom(pDepSeq+i);
			}
		}
	}
	else
	{

		IFXASSERT( 0 == TIME_ELEMENT_INDEX );
		IFXASSERT( 1 == TRANSFORM_ELEMENT_INDEX );

		if(INVALID_DATAELEMENT_INDEX == AppendDid(DID_IFXSimulationTime, 0))
		{
			result = IFX_E_OUT_OF_MEMORY;
		}

		if(INVALID_DATAELEMENT_INDEX == AppendDid(DID_IFXTransform, 0))
		{
			result = IFX_E_OUT_OF_MEMORY;
		}

		IFXDataElementState* pDEState = new IFXDataElementState[2];
		IFXASSERT( NULL == m_pDataPacketState[0].m_pDataElements );
		m_pDataPacketState[0].m_pDataElements = pDEState;
		pDEState[0].State = IFXDATAELEMENTSTATE_INVALID;
		pDEState[0].pValue = NULL;
		pDEState[0].bNeedRelease = FALSE;
		pDEState[0].ChangeCount = 0;
		pDEState[0].Generator = 0;

		IFXDELETE( m_pTransform );
		m_pTransform = new IFXArray<IFXMatrix4x4>;
		IFXASSERT( NULL != m_pTransform );
		m_pTransform->CreateNewElement();
		m_pTransform->GetElement(0).MakeIdentity();

		pDEState[1].State = IFXDATAELEMENTSTATE_VALID;
		pDEState[1].pValue = m_pTransform;
		pDEState[1].bNeedRelease = FALSE;
		pDEState[1].ChangeCount = 0;
		pDEState[1].Generator = 0;
	}

	return IFX_OK;
}

IFXRESULT IFXModifierChainState::AddAppendedChainInvSeq()
{
	IFXRESULT result = IFX_OK;
	IFXDataElementState* pDEState = NULL;
	U32 NumDE = 0;
	if( IFXSUCCESS(result) )
	{
		pDEState = m_pDataPacketState[m_NumModifiers-1].m_pDataElements;
		NumDE = m_pDataPacketState[m_NumModifiers-1].m_NumDataElements;
	}

	if( IFXSUCCESS(result) )
	{

		U32 i;
		for(  i = 0; i < NumDE; i++ )
		{
			if( pDEState->State != IFXDATAELEMENTSTATE_CONSUMED )
			{
				U32 GenIdx = (pDEState->Generator == PROXY_DATAPACKET_INDEX) ? 0 : pDEState->Generator;
				IFXASSERT(GenIdx < m_NumModifiers);
				m_pDataPacketState[GenIdx].m_pDataElements[i].AddInv( APPENDED_DATAPACKET_INDEX, i );
			}
			pDEState++;
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BuildModifierDataPacket(U32 in_ModIdx,
														 BOOL in_bReqValidation)
{
	IFXRESULT result = IFX_OK;

	IFXGUID** pOutputs               = NULL;
	U32*    upOutputUnchangedAttrs = NULL;
	U32       uOutputCount           = 0;

	IFXGUID** pInputs                = NULL;
	U32       uInputCount            = 0;

	IFXGUID** pOutputDependencies    = NULL;
	U32*    upOutputDependencyAttrs = NULL;
	U32       uOutputDependencyCount = 0;

	U32 o = 0;

	IFXDataPacketState* pDPState = &(m_pDataPacketState[in_ModIdx]);

	IFXModifier* pMod = m_pDataPacketState[in_ModIdx].m_pModifier;

	U32* pOutputIndexes = NULL;

	if( !pMod )
	{

		pDPState->m_NumDataElements = m_pDataPacketState[in_ModIdx-1].m_NumDataElements;
		result = BMDPPopulateDataElements(in_ModIdx);
		return result;
	}

	if( IFXSUCCESS(result) )
	{
		result = pMod->GetOutputs( pOutputs, uOutputCount,
			upOutputUnchangedAttrs );
	}

	if( IFXSUCCESS(result) )
	{
		result = BMDPVerifyInputs( in_ModIdx, pMod, pOutputs, uOutputCount );
		if( IFXFAILURE(result) )
		{

			if( !in_bReqValidation || pDPState->m_Enabled  == FALSE )
			{
				pDPState->m_NumDataElements = m_pDataPacketState[in_ModIdx-1].m_NumDataElements;
				result = BMDPPopulateDataElements(in_ModIdx);

				pDPState->m_Enabled  = FALSE;
				return result;
			}
			return IFX_E_MODIFIERCHAIN_VALIDATION_FAILED;
		}
		else
		{
			pDPState->m_Enabled = TRUE;
		}
	}

	if( IFXSUCCESS(result) )
	{
		pOutputIndexes = new U32[uOutputCount];
		if( pOutputIndexes )
		{
			memset( pOutputIndexes, 0, sizeof(U32) * uOutputCount );
		}
		else
		{
			result = IFX_E_OUT_OF_MEMORY;
		}
	}

	if( IFXSUCCESS(result) )
	{
		pDPState->m_NumDataElements = m_pDataPacketState[in_ModIdx-1].m_NumDataElements;
		result = BMDPAddOutputs( in_ModIdx, pOutputs, uOutputCount, pOutputIndexes );
	}

	if( IFXSUCCESS(result) )
	{
		result = BMDPPopulateDataElements( in_ModIdx );
	}

	if( IFXSUCCESS(result) )
	{
		result = BMDPConfigureOutputs( in_ModIdx, uOutputCount,
			pOutputIndexes );
	}

	o = uOutputCount;
	while( o-- && IFXSUCCESS(result) )
	{
		if ((*(pOutputs[o]) == DTS_IFXRenderable) || (*(pOutputs[o]) == DTS_IFXBound))
		{

		}
		else
		{

			if( IFXSUCCESS(result) )
			{
				result = BMDPConsumeElements( in_ModIdx, pOutputIndexes[o],
					upOutputUnchangedAttrs ? upOutputUnchangedAttrs[o] : 0 );
			}
		}
	}

	o = uOutputCount;
	while( o-- && IFXSUCCESS(result) )
	{

		if( IFXSUCCESS(result) )
		{
			result = pMod->GetDependencies( pOutputs[o],
				pInputs,
				uInputCount,
				pOutputDependencies,
				uOutputDependencyCount,
				upOutputDependencyAttrs );
		}

		if( IFXSUCCESS(result) )
		{
			result = BMDPScheduleInvalidations( in_ModIdx,
				pOutputIndexes[o], pOutputs[o], pInputs, uInputCount );
		}

		if( IFXSUCCESS(result) )
		{
			result = BMDPSetOutputDeps( in_ModIdx,
				pOutputIndexes[o],
				pOutputs[o],
				pOutputDependencies,
				uOutputDependencyCount,
				upOutputDependencyAttrs);
		}
	}

	if( IFXSUCCESS(result) )
	{
		result = BMDPScheduleDefaultInvalidations(in_ModIdx);
	}

	IFXDELETE_ARRAY(pOutputIndexes);
	return result;
}

IFXRESULT IFXModifierChainState::BMDPVerifyInputs(U32 in_ModIdx,
												  IFXModifier* pMod,
												  IFXDID** ppOutputs,
												  U32 NumOutputs)
{
	IFXRESULT result = IFX_OK;
	IFXGUID** pInputs                = NULL;
	U32       uInputCount            = 0;

	IFXGUID** pOutputDependencies    = NULL;
	U32*    upOutputDependencyAttrs = NULL;
	U32       uOutputDependencyCount = 0;

	U32 i;
	for(  i = 0; i < NumOutputs && IFXSUCCESS(result); ++i)
	{
		result = pMod->GetDependencies( ppOutputs[i],
			pInputs,
			uInputCount,
			pOutputDependencies,
			uOutputDependencyCount,
			upOutputDependencyAttrs );

		if( IFXSUCCESS(result) )
		{
			U32 j;
			for(  j = 0; j < uInputCount; ++j )
			{
				U32 uDidIndex = GetDidIndex(*(pInputs[j]), in_ModIdx-1);

				if( INVALID_DATAPACKET_INDEX == uDidIndex )
				{
					result = IFX_E_DATAPACKET_ELEMENT_NOT_FOUND;
					break;
				}

				else if( m_pDataPacketState[in_ModIdx-1].m_pDataElements[uDidIndex].State == IFXDATAELEMENTSTATE_CONSUMED )
				{

					result = IFX_E_MODIFIER_DATAPACKET_ENTRY_CONSUMED;
					break;
				}
			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPAddOutputs( U32 in_ModIdx,
												IFXDID** in_ppOutputs,
												U32 in_uNumOutputs,
												U32* pOutputIndices )
{
	IFXRESULT result = IFX_OK;
	U32 o = in_uNumOutputs;

	while( o-- && IFXSUCCESS(result) )
	{
		if ( (DTS_IFXRenderable == *(in_ppOutputs[o])) || (DTS_IFXBound == *(in_ppOutputs[o])) )
		{
			pOutputIndices[o] = INVALID_DATAELEMENT_INDEX;
		}
		else
		{
			pOutputIndices[o] = GetDidIndex( *(in_ppOutputs[o]), in_ModIdx );
			if( pOutputIndices[o] == INVALID_DATAELEMENT_INDEX )
			{
				pOutputIndices[o] = AppendDid(*(in_ppOutputs[o]), in_ModIdx);
				if( INVALID_DATAELEMENT_INDEX == pOutputIndices[o] )
				{
					result = IFX_E_OUT_OF_MEMORY;
				}
			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPPopulateDataElements(U32 in_ModIdx)
{
	IFXDataPacketState*  pDPState = &(m_pDataPacketState[in_ModIdx]);

	IFXDataElementState* pDE = new IFXDataElementState[pDPState->m_NumDataElements];
	if( !pDE )
	{
		return IFX_E_OUT_OF_MEMORY;
	}

	IFXDELETE_ARRAY( pDPState->m_pDataElements );
	pDPState->m_pDataElements = pDE;

	U32 NumSrcDE = m_pDataPacketState[in_ModIdx-1].m_NumDataElements;
	IFXDataElementState* pSrcDE = m_pDataPacketState[in_ModIdx-1].m_pDataElements;

	U32 i;
	for(  i = 0; i < NumSrcDE; i++ )
	{
		pDE[i].Generator = pSrcDE[i].Generator;
		pDE[i].ChangeCount = pSrcDE[i].ChangeCount;
		pDE[i].State = pSrcDE[i].State;
		if (pDE[i].bNeedRelease && pDE[i].pValue)
			((IFXUnknown*)pDE[i].pValue)->Release();
		pDE[i].bNeedRelease = pSrcDE[i].bNeedRelease;
		pDE[i].pValue = pSrcDE[i].pValue;
		if (pDE[i].bNeedRelease)
			((IFXUnknown*)pDE[i].pValue)->AddRef();
	}

	return IFX_OK;
}

IFXRESULT IFXModifierChainState::BMDPConfigureOutputs( U32 in_ModIdx,
													  U32 in_uNumOutputs,
													  U32* pOutputIndices)
{
	IFXRESULT result = IFX_OK;
	U32 o = in_uNumOutputs;

	IFXDataElementState* pDEStates = m_pDataPacketState[in_ModIdx].m_pDataElements;

	while( o-- && IFXSUCCESS(result) )
	{

		if( pOutputIndices[o] != INVALID_DATAELEMENT_INDEX)

		{

			pDEStates[pOutputIndices[o]].State = IFXDATAELEMENTSTATE_INVALID;
			pDEStates[pOutputIndices[o]].Generator = in_ModIdx;
		}
		else
		{

			U32 NumElements = m_pDataPacketState[in_ModIdx-1].m_NumDataElements;
			IFXDataElementState* pSrcDEStates =
				m_pDataPacketState[in_ModIdx-1].m_pDataElements;

			U32 i;
			for( i = 0; i < NumElements; ++i)
			{
				if(((m_pDids[i].Flags & IFX_DID_RENDERABLE) || ((m_pDids[i].Flags & IFX_DID_BOUND)))
					&& pSrcDEStates[i].State != IFXDATAELEMENTSTATE_CONSUMED)
				{
					pDEStates[i].State = IFXDATAELEMENTSTATE_INVALID;
					pSrcDEStates[i].AddInv(in_ModIdx, i);
					pDEStates[i].Generator = in_ModIdx;
				}
			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPConsumeElements(U32 in_ModIdx,
													 U32 in_OutputIdx,
													 U32 in_UnChangedAttrs)
{
	IFXRESULT result = IFX_OK;

	if(IFXSUCCESS(result))
	{
		U32 idx = 0;
		IFXDataElementState* pDEState =
			m_pDataPacketState[in_ModIdx].m_pDataElements;

		IFXIntraDependencies* pOutElDeps = &(m_pDepSeq[in_OutputIdx]);

		sElementDependency* pElDepsList = pOutElDeps->pDepElementsList;

		U32 i;
		for(  i = 0; i < pOutElDeps->Size; i++ )
		{
			idx = pElDepsList[i].uEIndex;

			if( (pElDepsList[i].uDepAttr & in_UnChangedAttrs) != pElDepsList[i].uDepAttr )
			{

				if( pDEState[idx].Generator != in_ModIdx && pDEState[idx].Generator != PROXY_DATAPACKET_INDEX )
				{

					pDEState[idx].State = IFXDATAELEMENTSTATE_CONSUMED;
				}

				if( i != (pOutElDeps->Size - 1) )
				{

					pOutElDeps->pDepElementsList[i]
					= pElDepsList[pOutElDeps->Size-1];

					i--;
				}
				pOutElDeps->Size--;

			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPScheduleInvalidations( U32 in_ModIdx,
														   U32 uOutputIdx,
														   IFXDID* pOutputDid,
														   IFXDID** in_ppInputs,
														   U32 uInputCount )
{
	IFXRESULT result = IFX_OK;

	U32 e = uInputCount, uTmpIndex;
	IFXDataPacketState* pPrevState = &(m_pDataPacketState[in_ModIdx-1]);
	IFXDataElementState* pPrevDE = pPrevState->m_pDataElements;

	while ( e-- && IFXSUCCESS(result) )
	{
		if ( *(in_ppInputs[e]) == DTS_IFXRenderable )
		{
			IFXASSERT(!(*pOutputDid == *(in_ppInputs[e])));

			U32 cnt = pPrevState->m_NumDataElements;

			while( cnt-- )
			{
				if ( m_pDids[cnt].Flags & IFX_DID_RENDERABLE
					&& pPrevDE[cnt].State != IFXDATAELEMENTSTATE_CONSUMED )
				{

					IFXASSERT(pPrevDE[cnt].Generator != INVALID_DATAPACKET_INDEX);
					m_pDataPacketState[pPrevDE[cnt].Generator].m_pDataElements[cnt]
					.AddInv(in_ModIdx, uOutputIdx);
				}
			}
		}
		if ( *(in_ppInputs[e]) == DTS_IFXBound )
		{
			IFXASSERT(!(*pOutputDid == *(in_ppInputs[e])));

			U32 cnt = pPrevState->m_NumDataElements;

			while( cnt-- )
			{
				if( m_pDids[cnt].Flags & IFX_DID_BOUND
					&& pPrevDE[cnt].State != IFXDATAELEMENTSTATE_CONSUMED )
				{

					IFXASSERT(pPrevDE[cnt].Generator != INVALID_DATAPACKET_INDEX);
					m_pDataPacketState[pPrevDE[cnt].Generator].m_pDataElements[cnt]
					.AddInv(in_ModIdx, uOutputIdx);
				}
			}
		}
		else
		{
			uTmpIndex = GetDidIndex( *(in_ppInputs[e]), in_ModIdx-1 );

			IFXDataElementState* pDEState = &(pPrevDE[uTmpIndex]);
			IFXASSERT(pDEState->Generator != INVALID_DATAPACKET_INDEX);

			U32 GenIdx = pDEState->Generator == PROXY_DATAPACKET_INDEX ? 0 : pDEState->Generator;

			IFXDataElementState* pGenDE =
				&(m_pDataPacketState[GenIdx].m_pDataElements[uTmpIndex]);
			pGenDE->AddInv(in_ModIdx, uOutputIdx);

			if( *(in_ppInputs[e]) == DID_IFXSimulationTime )
			{
				m_bNeedTime = TRUE;
			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPSetOutputDeps(
	U32 in_ModIdx,
	U32 uOutputIdx,
	IFXDID* pOutputDid,
	IFXDID** ppOutputDependencies,
	U32 uNumOutputDeps,
	U32* upOutputDependencyAttrs)
{
	IFXRESULT result = IFX_OK;
	U32 uTmpIndex = 0;
	U32 e = uNumOutputDeps;

	while( e-- && IFXSUCCESS(result) )
	{

		IFXASSERT(!(*pOutputDid == *(ppOutputDependencies[e])));

		if( *(ppOutputDependencies[e]) == DTS_IFXRenderable)
		{
			IFXASSERT(!(*pOutputDid == *(ppOutputDependencies[e])));
			U32 cnt = m_pDataPacketState[in_ModIdx].m_NumDataElements;

			IFXDataElementState* pDEState = m_pDataPacketState[in_ModIdx].m_pDataElements;

			while(cnt--)
			{
				if( m_pDids[cnt].Flags & IFX_DID_RENDERABLE
					&& uOutputIdx != cnt)
				{

					m_pDepSeq[cnt].AddDependentElement(uOutputIdx,
						upOutputDependencyAttrs?upOutputDependencyAttrs[e]:0xFFFFFFFF);

					pDEState[cnt].AddInv(in_ModIdx, uOutputIdx);
				}
			}
		}
		if( *(ppOutputDependencies[e]) == DTS_IFXBound)
		{
			IFXASSERT(!(*pOutputDid == *(ppOutputDependencies[e])));
			U32 cnt = m_pDataPacketState[in_ModIdx].m_NumDataElements;

			IFXDataElementState* pDEState = m_pDataPacketState[in_ModIdx].m_pDataElements;

			while(cnt--)
			{
				if( m_pDids[cnt].Flags & IFX_DID_BOUND
					&& uOutputIdx != cnt)
				{

					m_pDepSeq[cnt].AddDependentElement(uOutputIdx,
						upOutputDependencyAttrs?upOutputDependencyAttrs[e]:0xFFFFFFFF);

					pDEState[cnt].AddInv(in_ModIdx, uOutputIdx);
				}
			}
		}
		else
		{
			uTmpIndex = GetDidIndex(*(ppOutputDependencies[e]), in_ModIdx);
			IFXASSERT(uTmpIndex  != INVALID_DATAELEMENT_INDEX);
			IFXDataElementState* pDEState =
				&(m_pDataPacketState[in_ModIdx].m_pDataElements[uTmpIndex]);

			if (IFXSUCCESS(result))
			{

				m_pDepSeq[uTmpIndex].AddDependentElement(uOutputIdx,
					upOutputDependencyAttrs?upOutputDependencyAttrs[e]:0xFFFFFFFF);

				pDEState->AddInv(in_ModIdx, uOutputIdx);
			}
		}
	}

	return result;
}

IFXRESULT IFXModifierChainState::BMDPScheduleDefaultInvalidations(U32 in_ModIdx)
{
	IFXRESULT result = IFX_OK;

	U32 DataElementCount = m_pDataPacketState[in_ModIdx].m_NumDataElements;
	IFXDataElementState* pDEState = m_pDataPacketState[in_ModIdx].m_pDataElements;

	U32 i;
	for(  i = 0; i < DataElementCount; i++ )
	{

		U32 GenIdx = pDEState[i].Generator == PROXY_DATAPACKET_INDEX ? 0 : pDEState[i].Generator;

		IFXASSERT(GenIdx != INVALID_DATAPACKET_INDEX);
		if( GenIdx != in_ModIdx )
		{
			m_pDataPacketState[GenIdx].m_pDataElements[i].AddInv( in_ModIdx, i );
		}
	}

	return result;
}

U32 IFXModifierChainState::GetDidIndex(const IFXDID& in_Did, U32 in_ModIdx)
{
	U32 NumDids = m_pDataPacketState[in_ModIdx].m_NumDataElements;

	U32 i;
	for(  i = 0; i < NumDids; i++ )
	{
		if( m_pDids[i].Did == in_Did )
		{
			return i;
		}
	}

	return INVALID_DATAELEMENT_INDEX;
}

U32 IFXModifierChainState::AppendDid(const IFXDID& in_Did , U32 in_ModIdx)
{
	if(m_NumDataElements == m_NumAllocatedDataElements)
	{
		if(!GrowDids(m_NumAllocatedDataElements+16))
		{
			return INVALID_DATAELEMENT_INDEX;
		}
	}

	m_pDids[m_NumDataElements].Did = in_Did;
	m_pDids[m_NumDataElements].Flags = m_pDidRegistry->GetDidFlags(in_Did);
	m_NumDataElements++;
	m_pDataPacketState[in_ModIdx].m_NumDataElements++;

	return m_NumDataElements-1;
}

BOOL IFXModifierChainState::GrowDids(U32 in_Size)
{
	IFXDidEntry* pNewDids = new IFXDidEntry[in_Size];

	if(!pNewDids)
	{
		return FALSE;
	}

	IFXIntraDependencies* pDepSeq = new IFXIntraDependencies[in_Size];
	if(!pDepSeq)
	{
		IFXDELETE_ARRAY(pNewDids);
		return FALSE;
	}

	if(m_pDids)
	{
		memcpy(pNewDids, m_pDids, sizeof(IFXDidEntry) * m_NumDataElements);
		delete[] m_pDids;
	}

	if(m_pDepSeq)
	{
		U32 i;
		for( i = 0; i < m_NumDataElements; ++i)
		{

			pDepSeq[i].CopyTo(&m_pDepSeq[i]);
		}
		delete[] m_pDepSeq;
	}

	m_pDids = pNewDids;
	m_pDepSeq = pDepSeq;
	m_NumAllocatedDataElements = in_Size;

	U32 i;
	for( i = 0; i < m_NumModifiers; ++i)
	{
		m_pDataPacketState[i].m_pDids = m_pDids;
	}

	return TRUE;
}

void IFXModifierChainState::AttachToPrevChain()
{
	if(m_pPreviousModifierChain)
	{
		m_pPreviousModifierChain->AddAppendedModifierChain(m_pModChain);
	}
}

void IFXModifierChainState::DetachFromPrevChain()
{
	if(m_pPreviousModifierChain)
	{
		m_pPreviousModifierChain->RemoveAppendedModifierChain(m_pModChain);
	}
}

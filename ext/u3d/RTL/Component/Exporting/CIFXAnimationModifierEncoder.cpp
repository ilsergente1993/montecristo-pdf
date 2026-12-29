//***************************************************************************
//
//  Copyright (c) 2002 - 2006 Intel Corporation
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

#include "CIFXAnimationModifierEncoder.h"
#include "IFXBlockTypes.h"
#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"
#include "IFXException.h"
#include "IFXAnimationModifier.h"
#include "IFXMetaDataX.h"
#include "IFXAutoRelease.h"

CIFXAnimationModifierEncoder::CIFXAnimationModifierEncoder()
{
	m_bInitialized = FALSE;
	m_pBitStream = NULL;
	m_pCoreServices = NULL;
	m_pObject = NULL;
	m_uRefCount = 0;
}

CIFXAnimationModifierEncoder::~CIFXAnimationModifierEncoder()
{
	IFXRELEASE( m_pBitStream );
	IFXRELEASE( m_pCoreServices );
	IFXRELEASE( m_pObject );
}

U32 CIFXAnimationModifierEncoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXAnimationModifierEncoder::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXAnimationModifierEncoder::QueryInterface( IFXREFIID	interfaceId,
														    void**		ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXEncoderX )
		{
			*ppInterface = ( IFXEncoderX* ) this;
			this->AddRef();
		}
		else if ( interfaceId == IID_IFXUnknown )
		{
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		}
		else
		{
			*ppInterface = NULL;
			rc = IFX_E_UNSUPPORTED;
		}
	}
	else
		rc = IFX_E_INVALID_POINTER;

	IFXRETURN(rc);
}

void CIFXAnimationModifierEncoder::EncodeX( IFXString& rName, IFXDataBlockQueueX& rDataBlockQueue, F64 units )
{
	IFXDataBlockX*		pDataBlock = NULL;
	IFXAnimationModifier*	pBonesModifier = NULL;
	IFXModifier*		pModifier = NULL;

	try
	{

		if ( FALSE == m_bInitialized )
			throw IFXException( IFX_E_NOT_INITIALIZED );
		if ( NULL == m_pObject )
			throw IFXException( IFX_E_CANNOT_FIND );

		IFXCHECKX( m_pObject->QueryInterface( IID_IFXModifier, (void**)&pModifier ) );
		IFXCHECKX( m_pObject->QueryInterface( IID_IFXAnimationModifier, (void**)&pBonesModifier ) );

		m_pBitStream->WriteIFXStringX(rName);

		U32 uIndex = 0;
		IFXCHECKX( pModifier->GetModifierChainIndex( uIndex ) );
		m_pBitStream->WriteU32X( uIndex );

		U32 attributes		= 0x00000000;
		U32 isPlaying		= 0x00000001;
		U32 isRootLock		= 0x00000002;
		U32 isSingleTrack	= 0x00000004;
		U32 autoblend		= 0x00000008;

		if (pBonesModifier->Playing())
			attributes |= isPlaying;
		if (pBonesModifier->RootLock())
			attributes |= isRootLock;
		if ( pBonesModifier->IsKeyframe() == TRUE )
			attributes |= isSingleTrack;
		if (pBonesModifier->AutoBlend())
			attributes |= autoblend;

		m_pBitStream->WriteU32X(attributes);

		m_pBitStream->WriteF32X(pBonesModifier->TimeScale());

		U32 mixerCount = pBonesModifier->GetNumberQueued();
		m_pBitStream->WriteU32X(mixerCount);

		U32 m;
		for (m = 0; m < mixerCount; m++)
		{
			IFXMotionMixer* pMixer = pBonesModifier->GetMotionMixerNR( m );

			if ( pMixer )
			{

				IFXString mixerName = pMixer->GetPrimaryMotionName();

				m_pBitStream->WriteIFXStringX(mixerName);

				U32 attributes = 0x00;
				if (pMixer->Loop())
					attributes |= 0x01;
				if (pMixer->Sync())
					attributes |= 0x02;

				m_pBitStream->WriteU32X(attributes);

				F32 fTimeOffset	= 0.0f;
				pMixer->GetTimeOffset( &fTimeOffset );
				m_pBitStream->WriteF32X(fTimeOffset);

				F32 fTimeScaling = pMixer->TimeScale();
				m_pBitStream->WriteF32X(fTimeScaling);
			}
			else
				throw IFXException( IFX_E_NOT_INITIALIZED );
		}

		m_pBitStream->WriteF32X(pBonesModifier->BlendTime());

		m_pBitStream->GetDataBlockX(pDataBlock);

		pDataBlock->SetBlockTypeX(BlockType_ModifierAnimationU3D);

		pDataBlock->SetPriorityX(0);

		IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
		IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
		pDataBlock->QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
		pBonesModifier->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
		pBlockMD->AppendX(pObjectMD);

		rDataBlockQueue.AppendBlockX(*pDataBlock);

		IFXRELEASE( pDataBlock );
		IFXRELEASE( pModifier );
		IFXRELEASE( pBonesModifier );
	}
	catch ( ... )
	{
		IFXRELEASE( pDataBlock );
		IFXRELEASE( pBonesModifier );
		IFXRELEASE( pModifier );

		throw;
	}
}

void CIFXAnimationModifierEncoder::InitializeX( IFXCoreServices& rCoreServices )
{
	try
	{

		IFXRELEASE( m_pCoreServices )
		m_pCoreServices = &rCoreServices;
		m_pCoreServices->AddRef();

		IFXRELEASE( m_pBitStream );
		IFXCHECKX( IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX,
									   (void**)&m_pBitStream ) );

		m_bInitialized = TRUE;
	}
	catch ( ... )
	{
		IFXRELEASE( m_pCoreServices );
		throw;
	}
}

void CIFXAnimationModifierEncoder::SetObjectX( IFXUnknown& rObject )
{
	try
	{

		IFXRELEASE( m_pObject );
		m_pObject = &rObject;
		m_pObject->AddRef();
	}
	catch ( ... )
	{
		throw;
	}
}

IFXRESULT IFXAPI_CALLTYPE CIFXAnimationModifierEncoder_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT rc = IFX_OK;

	if ( ppInterface )
	{

		CIFXAnimationModifierEncoder *pComponent = new CIFXAnimationModifierEncoder;

		if ( pComponent )
		{

			pComponent->AddRef();

			rc = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}

		else
			rc = IFX_E_OUT_OF_MEMORY;
	}

	else
		rc = IFX_E_INVALID_POINTER;

	IFXRETURN( rc );
}

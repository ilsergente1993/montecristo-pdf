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

#include "IFXSceneGraphPCH.h"
#include "CIFXMixerConstruct.h"
#include "IFXMotionResource.h"
#include "IFXException.h"

CIFXMixerConstruct::CIFXMixerConstruct() :
	m_refCount( 0 )
{

	m_pIFXMotionResource = 0;
	m_EntryList.SetAutoDestruct(true);
	m_Duration = 0;

	m_type = NONE;
	m_pSceneGraph = NULL;
}

CIFXMixerConstruct::~CIFXMixerConstruct()
{
	IFXRELEASE(m_pIFXMotionResource);
}

IFXRESULT IFXAPI_CALLTYPE CIFXMixerConstruct_Factory( IFXREFIID	interfaceId, void**	ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXMixerConstruct	*pComponent	= new CIFXMixerConstruct;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN(result);
}

U32 CIFXMixerConstruct::AddRef()
{
	return ++m_refCount;
}

U32 CIFXMixerConstruct::Release()
{
	if ( !( --m_refCount ) )
	{
		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXMixerConstruct::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXMixerConstruct )
			*ppInterface = ( IFXMixerConstruct* ) this;
		else if ( interfaceId == IID_IFXMarker )
			*ppInterface = ( IFXMarker* ) this;
		else if ( interfaceId == IID_IFXMarkerX )
			*ppInterface = ( IFXMarkerX* ) this;
		else if ( interfaceId == IID_IFXSubject )
			*ppInterface = ( IFXSubject* ) this;
		else if ( interfaceId == IID_IFXMetaDataX )
			*ppInterface = ( IFXMetaDataX* ) this;
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN(result);
}

void		CIFXMixerConstruct::GetEncoderX(IFXEncoderX*& rpEncoderX)
{
	throw IFXException(IFX_E_UNSUPPORTED);

}

void CIFXMixerConstruct::SetMotionResource(IFXMotionResource* pIFXMotionResource)
{
	IFXRELEASE(m_pIFXMotionResource);
	m_pIFXMotionResource = pIFXMotionResource;
	if (m_pIFXMotionResource)
	{
		m_pIFXMotionResource->AddRef();
		m_pIFXMotionResource->GetDuration(&m_Duration);

		U32 numTracks = 0;
		m_pIFXMotionResource->GetTrackCount(&numTracks);
		if (0==numTracks)
			m_type = NONE;
		else if (1==numTracks)
			m_type = SINGLETRACK;
		else
			m_type = MULTITRACK;
	}
	else
	{
		m_Duration = 0;
	}
}

IFXMotionResource* CIFXMixerConstruct::GetMotionResource()
{
	IFXMotionResource* rval = 0;
	if (m_pIFXMotionResource)
	{
		m_pIFXMotionResource->AddRef();
		rval = m_pIFXMotionResource;
	}
	return rval;
}

void CIFXMixerConstruct::AddMapping( IFXMixerConstruct* pMixer, IFXString* pBoneName)
{
	IFXASSERT(pMixer && pBoneName);

	if (pBoneName->IsEmpty())
	{
		m_EntryList.Clear();
		IFXMotionResource* pResource = NULL;
		pResource = GetMotionResource();
		SetMotionResource(pResource);
		IFXRELEASE( pResource );
	}

	F32 duration = pMixer->GetDuration();
	if (duration > m_Duration) m_Duration = duration;

	IFXMapEntry *pEntry=*(m_EntryList.Append(new IFXMapEntry));

	pEntry->m_pMixerConstruct = pMixer;
	pMixer->AddRef();
	pEntry->m_boneName = *pBoneName;

	MotionType type = pMixer->GetType();
	if ( (MULTITRACK == type) || ((SINGLETRACK == type) && (NONE == m_type)) )
		m_type = type;
}

F32 CIFXMixerConstruct::GetDuration()
{
	return m_Duration;
}

IFXMixerConstruct::MotionType CIFXMixerConstruct::GetType()
{
	return m_type;
}

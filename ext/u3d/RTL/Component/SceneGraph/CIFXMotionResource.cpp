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
#include "CIFXMotionResource.h"
#include "IFXMotion.h"
#include "IFXCheckX.h"
#include "IFXEncoderX.h"
#include "IFXException.h"

#include "IFXExportingCIDs.h"

CIFXMotionResource::CIFXMotionResource() :
	m_refCount( 0 )
{

	m_pMotion = NULL;
}

CIFXMotionResource::~CIFXMotionResource()
{
	if (m_pMotion)
		delete m_pMotion;
}

IFXRESULT IFXAPI_CALLTYPE CIFXMotionResource_Factory( IFXREFIID	interfaceId, void**	ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		CIFXMotionResource	*pComponent	= new CIFXMotionResource;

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

U32 CIFXMotionResource::AddRef()
{
	return ++m_refCount;
}

U32 CIFXMotionResource::Release()
{
	if ( !( --m_refCount ) )
	{
		delete this;

		return 0;
	}

	return m_refCount;
}

IFXRESULT CIFXMotionResource::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT result = IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXMotionResource )
			*ppInterface = ( IFXMotionResource* ) this;
		else if ( interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXUnknown* ) this;
		else if ( interfaceId == IID_IFXSubject )
			*ppInterface = ( IFXSubject* ) this;
		else if ( interfaceId == IID_IFXMarker )
			*ppInterface = (IFXMarker*)this;
		else if ( interfaceId == IID_IFXMarkerX )
			*ppInterface = (IFXMarkerX*)this;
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

IFXRESULT CIFXMotionResource::SetSceneGraph( IFXSceneGraph* pInSceneGraph )
{
	IFXRESULT rc = IFX_OK ;

	rc = CIFXMarker::SetSceneGraph( pInSceneGraph );

	if (IFXSUCCESS(rc))
	{
		IFXDELETE( m_pMotion );

		m_pMotion = new IFXMotion ;

		if (m_pMotion == NULL)
			rc = IFX_E_OUT_OF_MEMORY;
	}

	IFXRETURN(rc);
}

void CIFXMotionResource::GetEncoderX(IFXEncoderX*& rpEncoderX)
{
	CIFXMarker::GetEncoderX(CID_IFXMotionResourceEncoder, rpEncoderX);
}

IFXRESULT CIFXMotionResource::GetTrackCount(U32 *puTrackCount)
{
	*puTrackCount=m_pMotion->GetTracks().GetNumberElements();
	IFXRETURN(IFX_OK);
}

IFXRESULT CIFXMotionResource::FindTrack(IFXString *pTrackName,U32 *puTrackID)
{
	long trackid=m_pMotion->GetTrackIndexByName(pTrackName->Raw());

	if(trackid>=0)
	{
		*puTrackID=trackid;
		return IFX_OK;
	}

	*puTrackID=0;
	IFXRETURN(IFX_E_INVALID_HANDLE);
}

IFXRESULT CIFXMotionResource::AddTrack(IFXString *pTrackName, U32 *puTrackID)
{
	IFXKeyTrack& track = m_pMotion->GetTracks().CreateNewElement();

	track.SetName(pTrackName->Raw());

	*puTrackID=m_pMotion->GetTracks().GetNumberElements()-1;
	return IFX_OK;
}

IFXRESULT CIFXMotionResource::GetTrackName(U32 uTrackID, IFXString *pTrackName)
{
	IFXKeyTrack& keyTrack = m_pMotion->GetTrack(uTrackID);

	pTrackName->Assign( &( keyTrack.GetNameConst() ) );
	return IFX_OK;
}

IFXRESULT CIFXMotionResource::ClearTrack(U32 uTrackID)
{
	m_pMotion->GetTrack(uTrackID).DeleteAll();
	return IFX_OK;
}

IFXRESULT CIFXMotionResource::FilterAndCompress(F32 deltatime,
						F32 deltalocation,F32 deltarotation,F32 deltascale)
{
	m_pMotion->FilterAllTracks(deltatime);
	m_pMotion->CompressAllTracks(deltalocation,deltarotation,deltascale);
	return IFX_OK;
}

IFXRESULT CIFXMotionResource::InsertKeyFrames(U32 uTrackID,U32 uKeyFrameCount,
												IFXKeyFrame *pKeyFrameArray)
{
	IFXKeyTrack &track=m_pMotion->GetTrack(uTrackID);

	U32 m;
	for(m=0;m<uKeyFrameCount;m++)
		{

		track.InsertNewKeyFrame(pKeyFrameArray[m].Time(),pKeyFrameArray[m]);
		}

	return IFX_OK;
}

IFXRESULT CIFXMotionResource::GetKeyFrameCount(U32 uTrackID,
												U32 *puKeyFrameCount)
{
	*puKeyFrameCount=m_pMotion->GetTrack(uTrackID).GetNumberElements();
	return IFX_OK;
}

IFXRESULT CIFXMotionResource::GetKeyFrames(U32 uTrackID,U32 uKeyFrameStart,
							U32 uKeyFrameCount,IFXKeyFrame *pKeyFrameArray)
{
	IFXKeyTrack &track=m_pMotion->GetTrack(uTrackID);
	IFXListContext context;

	track.ToHead(context);

	U32 m;
	for(m=0;m<uKeyFrameStart;m++)
		track.PostIncrement(context);

	for(m=0;m<uKeyFrameCount;m++)
		pKeyFrameArray[m]=*track.PostIncrement(context);

	return IFX_OK;
}

IFXRESULT CIFXMotionResource::GetInterpolatedFrame(U32 uTrackID,F32 fTime,
												IFXKeyFrame *pKeyFrame)
{

	m_pMotion->CalcInstantConst(fTime,uTrackID,pKeyFrame);

	pKeyFrame->SetTime(fTime);

	return IFX_OK;
}

IFXRESULT CIFXMotionResource::GetDuration(U32 uTrackID, F32* pfOutDuration)
{
	IFXRESULT result = IFX_OK;

	if ( pfOutDuration )
		if (m_pMotion)
			{
			F32 min,max;
			m_pMotion->GetTimeLimits(&min,&max);
			*pfOutDuration=max-min;

			}
		else
			result = IFX_E_NOT_INITIALIZED;
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN(result);
}

IFXRESULT CIFXMotionResource::GetDuration(F32* pfOutDuration)
{
	IFXRESULT result = IFX_OK;

	if ( pfOutDuration )
		if (m_pMotion)

			if (m_pMotion->GetTracks().GetNumberElements()
				&& m_pMotion->GetTrackConst(0).GetHead()
				&& m_pMotion->GetTrackConst(0).GetTail())
				*pfOutDuration =
					m_pMotion->GetTrackConst(0).GetTail()->Time() -
					m_pMotion->GetTrackConst(0).GetHead()->Time();
			else
				*pfOutDuration = 0;
		else
			result = IFX_E_NOT_INITIALIZED;
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN(result);
}

IFXMotion* CIFXMotionResource::GetMotionRef( void )
{
	return m_pMotion;
}

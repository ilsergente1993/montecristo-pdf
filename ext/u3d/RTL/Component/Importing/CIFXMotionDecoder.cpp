//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#include "CIFXMotionDecoder.h"
#include "IFXMotion.h"
#include "IFXBitStreamCompressedX.h"
#include "IFXBlockTypes.h"
#include "IFXMotionResource.h"
#include "IFXACContext.h"
#include "IFXCheckX.h"
#include "IFXMixerConstruct.h"

CIFXMotionDecoder::CIFXMotionDecoder() :
IFXDEFINEMEMBER(m_pObject),
IFXDEFINEMEMBER(m_pCoreServices),
IFXDEFINEMEMBER(m_pDataBlockQueueX)
{
	m_uRefCount = 0;
	m_uLoadId = 0;
}

CIFXMotionDecoder::~CIFXMotionDecoder()
{
}

U32 CIFXMotionDecoder::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXMotionDecoder::Release( )
{
	if( 1  == m_uRefCount )
	{
		delete this;
		return 0;
	}
	return --m_uRefCount;
}

IFXRESULT CIFXMotionDecoder::QueryInterface(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT rc = IFX_OK;

	if (ppInterface) {
		if ( interfaceId == IID_IFXDecoderX )
		{
			*ppInterface = ( IFXDecoderX* ) this;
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
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	return rc;
}

void CIFXMotionDecoder::InitializeX( const IFXLoadConfig &lc )
{

	IFXRELEASE(m_pDataBlockQueueX);
	IFXCHECKX(IFXCreateComponent( CID_IFXDataBlockQueueX, IID_IFXDataBlockQueueX, (void**)&m_pDataBlockQueueX ));

	lc.m_pCoreServices->AddRef();
	IFXRELEASE(m_pCoreServices);
	m_pCoreServices = lc.m_pCoreServices;
	m_uLoadId = lc.m_loadId;
	m_bExternal = lc.m_external;
}

void CIFXMotionDecoder::ProcessMotionCompressedX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pCoreServices) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
	IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph,( void** )&pSceneGraph ));

	IFXDECLARELOCAL(IFXMetaDataX, pBlockMD);
	IFXDECLARELOCAL(IFXMetaDataX, pObjectMD);
	rDataBlockX.QueryInterface(IID_IFXMetaDataX, (void**)&pBlockMD);
	m_pObject->QueryInterface(IID_IFXMetaDataX, (void**)&pObjectMD);
	pObjectMD->AppendX(pBlockMD);

	IFXDECLARELOCAL(IFXBitStreamCompressedX,pBitStreamX);
	IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamCompressedX, ( void** )&pBitStreamX ));
	IFXDECLARELOCAL(IFXNameMap, pNameMap);
	m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
	U32 uProfile;
	pNameMap->GetProfile(m_uLoadId, uProfile);
	pBitStreamX->SetNoCompressionMode((uProfile & IFXPROFILE_NOCOMPRESSION) ? TRUE : FALSE);

	U32 uBlockType = 0;
	rDataBlockX.GetBlockTypeX(uBlockType);
	pBitStreamX->SetDataBlockX( rDataBlockX );

	IFXString stringMotionName;

	pBitStreamX->ReadIFXStringX( stringMotionName );
	IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::MOTION, stringMotionName));

	IFXDECLARELOCAL(IFXMotionResource,pMotionResource);
	IFXCHECKX(m_pObject->QueryInterface( IID_IFXMotionResource, (void**)&pMotionResource ));

	pMotionResource->GetMotionRef()->SetName(stringMotionName);

	U32 uTrackCount = 0;
	pBitStreamX->ReadU32X( uTrackCount );

	F32 fInverseQuantTime = 1.0;
	pBitStreamX->ReadF32X( fInverseQuantTime );

	F32 fInverseQuantRotation = 1.0;
	pBitStreamX->ReadF32X( fInverseQuantRotation );

	U32 i = 0;
	for( i=0; i < uTrackCount; i++ )
	{

		IFXString trackName;
		pBitStreamX->ReadIFXStringX( trackName );
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::MOTION, trackName));

		U32 uTrackID = 0;
		IFXRESULT iFindResult = pMotionResource->FindTrack( &trackName, &uTrackID );
		if( IFXFAILURE( iFindResult ) ) {
			IFXCHECKX(pMotionResource->AddTrack( &trackName, &uTrackID ));
		}

		U32 uTimeCount = 0;
		pBitStreamX->ReadU32X( uTimeCount );

		if( uTimeCount > (1u << 24) ||
			(U64)uTimeCount > (U64)pBitStreamX->GetRemainingBytesX() * 64 + 64 )
			IFXCHECKX( IFX_E_INVALID_FILE );
		IFXKeyFrame *pKeyFrameArray = NULL;
		pKeyFrameArray = new IFXKeyFrame[uTimeCount];
		if( NULL == pKeyFrameArray ) {
			IFXCHECKX(IFX_E_OUT_OF_MEMORY);
		}

		F32 fInverseQuantDisplacement = 1.0;
		pBitStreamX->ReadF32X(fInverseQuantDisplacement);

		F32 fInverseQuantScale = 1.0;
		pBitStreamX->ReadF32X(fInverseQuantScale);

		IFXKeyFrame thePredictedKeyFrame;
		U32 j = 0;
		for( j=0;  j < uTimeCount; j++ )
		{

			F32 fDiffTime = 0.0f;
			if(0==j || (uTimeCount-1) == j)
			{
				pBitStreamX->ReadF32X(fDiffTime);
			}
			else
			{
				U32 uDiffTime = 0;
				U8 u8SignTime = 0;
				pBitStreamX->ReadCompressedU8X(uACContextMotionSignTime,u8SignTime);
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffTime, uDiffTime );
				fDiffTime = (fInverseQuantTime*uDiffTime);
				if(u8SignTime & 1) {
					fDiffTime *= -1.0f;
				}
			}

			F32 fPredictedTime = thePredictedKeyFrame.Time();
			F32 fTime = fDiffTime + fPredictedTime;
			pKeyFrameArray[j].SetTime( fTime );

			F32 fdX=0.0f, fdY=0.0f, fdZ=0.0f;
			if(0==j || ((uTimeCount-1) == j && BlockType_ResourceMotionU3D == uBlockType ))
			{
				pBitStreamX->ReadF32X(fdX);
				pBitStreamX->ReadF32X(fdY);
				pBitStreamX->ReadF32X(fdZ);
			}
			else
			{
				U8 u8SignDisplacement = 0;
				U32 udX = 0;
				U32 udY = 0;
				U32 udZ = 0;
				pBitStreamX->ReadCompressedU8X(uACContextMotionSignDisplacement, u8SignDisplacement);
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffDisplacement, udX );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffDisplacement, udY );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffDisplacement, udZ );
				fdX = fInverseQuantDisplacement*udX;
				fdY = fInverseQuantDisplacement*udY;
				fdZ = fInverseQuantDisplacement*udZ;
				if(u8SignDisplacement & 1) {
					fdX *= -1.0;
				}
				if(u8SignDisplacement & 2) {
					fdY *= -1.0;
				}
				if(u8SignDisplacement & 4) {
					fdZ *= -1.0;
				}
			}

			IFXVector3 vDisplacement(0.0f,0.0f,0.0f);
			IFXVector3 vPredictedDisplacement = thePredictedKeyFrame.Location();
			IFXVector3 vDiffDisplacement(fdX,fdY,fdZ);
			vDisplacement.Add(vDiffDisplacement,vPredictedDisplacement);
			pKeyFrameArray[j].Location() = vDisplacement;

			U8 u8SignRot = 0;
			U32 uB=0,uC=0,uD=0;
			if(0==j || ((uTimeCount-1) == j && BlockType_ResourceMotionU3D == uBlockType ))
			{
				F32 fao,fbo,fco,fdo;
				pBitStreamX->ReadF32X(fao);
				pBitStreamX->ReadF32X(fbo);
				pBitStreamX->ReadF32X(fco);
				pBitStreamX->ReadF32X(fdo);
				IFXQuaternion vRotation(1.0f,0.0f,0.0f,0.0f);
				vRotation.Set(fao,fbo,fco,fdo);
				pKeyFrameArray[j].Rotation() = vRotation;
			} else {
				pBitStreamX->ReadCompressedU8X(uACContextMotionSignRotation,u8SignRot);
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffRotation, uB );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffRotation, uC );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffRotation, uD );
				F32 fb = fInverseQuantRotation*uB;
				F32 fc = fInverseQuantRotation*uC;
				F32 fd = fInverseQuantRotation*uD;
				if(fb > 1.0f) fb = 1.0f;
				if(fc > 1.0f) fc = 1.0f;
				if(fd > 1.0f) fd = 1.0f;
				F32 fa = (F32) sqrt(fabs(1.0 - ((F64)fb)*((F64)fb) - ((F64)fc)*((F64)fc) - ((F64)fd)*((F64)fd)));
				if(u8SignRot & 1) {
					fa *= -1.0;
				}
				if(u8SignRot & 2) {
					fb *= -1.0;
				}
				if(u8SignRot & 4) {
					fc *= -1.0;
				}
				if(u8SignRot & 8) {
					fd *= -1.0;
				}

				IFXQuaternion vDiffRotation( fa,fb,fc,fd );
				IFXQuaternion vPredictedRotation = thePredictedKeyFrame.Rotation();
				IFXQuaternion vRotationQ(1.0f,0.0f,0.0f,0.0f);
				vRotationQ.Multiply(vPredictedRotation,vDiffRotation);
				pKeyFrameArray[j].Rotation() = vRotationQ;
			}

			F32 fdsX=0.0f, fdsY=0.0f, fdsZ=0.0f;
			if(0==j || ((uTimeCount-1) == j && BlockType_ResourceMotionU3D == uBlockType ))
			{
				pBitStreamX->ReadF32X(fdsX);
				pBitStreamX->ReadF32X(fdsY);
				pBitStreamX->ReadF32X(fdsZ);
			} else {
				U8 u8SignScale = 0;
				U32 udsX = 0;
				U32 udsY = 0;
				U32 udsZ = 0;
				pBitStreamX->ReadCompressedU8X(uACContextMotionSignScale, u8SignScale);
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffScale, udsX );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffScale, udsY );
				pBitStreamX->ReadCompressedU32X(uACContextMotionDiffScale, udsZ );
				fdsX = fInverseQuantScale*udsX;
				fdsY = fInverseQuantScale*udsY;
				fdsZ = fInverseQuantScale*udsZ;
				if(u8SignScale & 1) {
					fdsX *= -1.0;
				}
				if(u8SignScale & 2) {
					fdsY *= -1.0;
				}
				if(u8SignScale & 4) {
					fdsZ *= -1.0;
				}
			}

			IFXVector3 vScaleQ(0.0f,0.0f,0.0f);
			IFXVector3 vPredictedScaleQ = thePredictedKeyFrame.Scale();
			IFXVector3 vDiffScaleQ(fdsX,fdsY,fdsZ);
			vScaleQ.Add(vDiffScaleQ,vPredictedScaleQ);
			pKeyFrameArray[j].Scale() = vScaleQ;

			thePredictedKeyFrame = pKeyFrameArray[j];
		}

		IFXCHECKX(pMotionResource->ClearTrack( uTrackID ));
		IFXCHECKX(pMotionResource->InsertKeyFrames( uTrackID,uTimeCount,pKeyFrameArray ));
		IFXDELETE_ARRAY( pKeyFrameArray );
	}

	{
		U32 uMixerID = 0;
		IFXDECLARELOCAL(IFXPalette,pMixerPalette);
		IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::MIXER, &pMixerPalette ));
		IFXRESULT iFindResult = pMixerPalette->Find( &stringMotionName,&uMixerID );

		if ( IFXFAILURE( iFindResult ) ) {
			IFXCHECKX(pMixerPalette->Add( &stringMotionName,&uMixerID ));
		}

		IFXDECLARELOCAL(IFXMixerConstruct, pMixerConstruct );
		IFXRESULT iGetResourceResult = pMixerPalette->GetResourcePtr(uMixerID,IID_IFXMixerConstruct,(void**)&pMixerConstruct);

		if (IFXFAILURE(iGetResourceResult)) {
			IFXCHECKX(IFXCreateComponent( CID_IFXMixerConstruct, IID_IFXMixerConstruct,( void** )&pMixerConstruct ));
			IFXASSERT(pMotionResource);
			pMixerConstruct->SetMotionResource(pMotionResource);

			IFXCHECKX(pMixerConstruct->SetSceneGraph( pSceneGraph ));
			pMixerConstruct->SetExternalFlag(m_bExternal);
			pMixerConstruct->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);

			IFXDECLARELOCAL(IFXUnknown,pUnknown);
			IFXCHECKX(pMixerConstruct->QueryInterface(IID_IFXUnknown, (void**)&pUnknown));
			IFXCHECKX(pMixerPalette->SetResourcePtr( uMixerID,pUnknown ));
		}
	}
}

void CIFXMotionDecoder::PutNextBlockX( IFXDataBlockX &rDataBlockX )
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	m_pDataBlockQueueX->AppendBlockX( rDataBlockX );

	if (NULL == m_pObject) {
		U32 uBlockType;
		rDataBlockX.GetBlockTypeX(uBlockType);

		IFXDECLARELOCAL(IFXUnknown,pObject);
		IFXCHECKX(IFXCreateComponent( CID_IFXMotionResource, IID_IFXUnknown, (void**)&pObject ));
		IFXDECLARELOCAL(IFXMarker,pMarker );
		IFXCHECKX(pObject->QueryInterface( IID_IFXMarker, (void**)&pMarker ));
		IFXDECLARELOCAL(IFXSceneGraph,pSceneGraph);
		IFXCHECKX(m_pCoreServices->GetSceneGraph( IID_IFXSceneGraph, (void**)&pSceneGraph ));
		IFXCHECKX(pMarker->SetSceneGraph( pSceneGraph ));
		pMarker->SetExternalFlag(m_bExternal);
		pMarker->SetPriority(rDataBlockX.GetPriorityX(), FALSE, FALSE);

		IFXDECLARELOCAL( IFXBitStreamX, pBitStreamX );
		IFXCHECKX(IFXCreateComponent( CID_IFXBitStreamX, IID_IFXBitStreamX, (void**)&pBitStreamX ));
		pBitStreamX->SetDataBlockX( rDataBlockX );

		IFXString sBlockName;
		pBitStreamX->ReadIFXStringX( sBlockName );
		IFXDECLARELOCAL(IFXNameMap, pNameMap);
		m_pCoreServices->GetNameMap(IID_IFXNameMap, (void**)&pNameMap);
		IFXCHECKX(pNameMap->Map(m_uLoadId, IFXSceneGraph::MOTION, sBlockName));

		IFXDECLARELOCAL(IFXPalette,pSGPalette);
		IFXCHECKX(pSceneGraph->GetPalette( IFXSceneGraph::MOTION, &pSGPalette ));

		U32 uResourceID;
		IFXRESULT iResultPaletteFind = pSGPalette->Find( &sBlockName, &uResourceID );
		if ( IFX_E_CANNOT_FIND == iResultPaletteFind  ) {
			IFXCHECKX(pSGPalette->Add( &sBlockName, &uResourceID ));
		}
		IFXCHECKX(pSGPalette->SetResourcePtr( uResourceID, pObject ));

		pObject->AddRef();
		IFXRELEASE(m_pObject);
		m_pObject = pObject;
	}
}

void CIFXMotionDecoder::TransferX(IFXRESULT &rWarningPartialTransfer)
{
	if(NULL == m_pDataBlockQueueX) {
		IFXCHECKX(IFX_E_NOT_INITIALIZED);
	}

	BOOL bDone = FALSE;
	while (FALSE == bDone) {

		IFXDECLARELOCAL(IFXDataBlockX,pDataBlockX);
		m_pDataBlockQueueX->GetNextBlockX( pDataBlockX, bDone);

		if(pDataBlockX) {

			U32 uBlockType = 0;
			pDataBlockX->GetBlockTypeX( uBlockType );

			switch ( uBlockType ) {
				case BlockType_ResourceMotionU3D:
					ProcessMotionCompressedX( *pDataBlockX );
					break;

				default:
					IFXCHECKX(IFX_E_UNSUPPORTED);
					break;
			}
		}
	}

	rWarningPartialTransfer = IFX_OK;
}

IFXRESULT IFXAPI_CALLTYPE CIFXMotionDecoder_Factory(  IFXREFIID interfaceId, void** ppInterface  )
{
	IFXRESULT rc = IFX_OK;

	if (  ppInterface  )
	{

		CIFXMotionDecoder *pComponent = new CIFXMotionDecoder;

		if (  pComponent  )
		{

			pComponent->AddRef();

			rc = pComponent->QueryInterface(  interfaceId, ppInterface  );

			pComponent->Release();
		} else {
			rc = IFX_E_OUT_OF_MEMORY;
		}
	} else {
		rc = IFX_E_INVALID_POINTER;
	}

	IFXRETURN( rc );
}

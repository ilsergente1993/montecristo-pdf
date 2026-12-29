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

#ifndef CIFXMOTIONRESOURCE_H__
#define CIFXMOTIONRESOURCE_H__

#include "IFXMotionResource.h"
#include "CIFXSubject.h"
#include "CIFXMarker.h"
#include "IFXListContext.h"

class IFXMotion;

class CIFXMotionResource : private CIFXSubject,
                           private CIFXMarker,
                   virtual public  IFXMotionResource
{
public:

	U32 IFXAPI        AddRef ();
	U32 IFXAPI        Release ();
	IFXRESULT IFXAPI  QueryInterface (IFXREFIID riid, void **ppv);

	IFXRESULT IFXAPI SetSceneGraph( IFXSceneGraph* pInSceneGraph );

	void IFXAPI 		GetEncoderX (IFXEncoderX*& rpEncoderX);

	virtual IFXRESULT IFXAPI  GetTrackCount(U32 *puTrackCount);

	virtual IFXRESULT IFXAPI  FindTrack(IFXString *pTrackName, U32 *puTrackID);

	virtual IFXRESULT IFXAPI  AddTrack(IFXString *pTrackName, U32 *puTrackID);

	virtual IFXRESULT IFXAPI  GetTrackName(U32 uTrackID, IFXString *pTrackName);

	virtual IFXRESULT IFXAPI  ClearTrack(U32 uTrackID);

	virtual IFXRESULT IFXAPI  FilterAndCompress(F32 deltatime=0.01f,
							F32 deltalocation=0.01f,F32 deltarotation=0.001f,
							F32 deltascale=0.01f);

	virtual IFXRESULT IFXAPI  InsertKeyFrames(U32 uTrackID, U32 uKeyFrameCount, IFXKeyFrame *pKeyFrameArray);

	virtual IFXRESULT IFXAPI  GetKeyFrameCount(U32 uTrackID, U32 *puKeyFrameCount);
	virtual IFXRESULT IFXAPI  GetKeyFrames(U32 uTrackID,U32 uKeyFrameStart,
							U32 uKeyFrameCount,IFXKeyFrame *pKeyFrameArray);

	virtual IFXRESULT IFXAPI  GetInterpolatedFrame(U32 uTrackID, F32 fTime, IFXKeyFrame *pKeyFrame);

	virtual IFXRESULT IFXAPI  GetDuration(U32 uTrackID, F32* pOutDuration);

	virtual IFXRESULT IFXAPI  GetDuration(F32* pOutDuration);

	virtual IFXMotion* IFXAPI GetMotionRef( void );

private:
	          CIFXMotionResource();
	virtual  ~CIFXMotionResource();
	friend
	IFXRESULT IFXAPI_CALLTYPE CIFXMotionResource_Factory( IFXREFIID interfaceId,
	                                      void**    ppInterface );

	U32            m_refCount;

	IFXMotion*     m_pMotion;
	IFXListContext m_interpolateContext;
	IFXListContext m_insertContext;
};

#endif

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

#ifndef IFXMOTIONRESOURCE_H__
#define IFXMOTIONRESOURCE_H__

#include "IFXUnknown.h"
#include "IFXInstant.h"
#include "IFXKeyFrame.h"
#include "IFXMarkerX.h"

class IFXMotion;

IFXDEFINE_GUID(IID_IFXMotionResource,
0x5cc4ff83, 0x1794, 0x11d4, 0x8e, 0xd6, 0x0, 0x90, 0x27, 0xa6, 0xd7, 0xb4);

class IFXMotionResource : virtual public IFXMarkerX
{
	public:

virtual IFXRESULT IFXAPI 	GetTrackCount(U32 *puTrackCount)						=0;

virtual IFXRESULT IFXAPI 	FindTrack(IFXString *pTrackName, U32 *puTrackID)		=0;

virtual IFXRESULT IFXAPI 	AddTrack(IFXString *pTrackName, U32 *puTrackID)			=0;

virtual IFXRESULT IFXAPI 	GetTrackName(U32 uTrackID, IFXString *pTrackName)		=0;

virtual IFXRESULT IFXAPI 	ClearTrack(U32 uTrackID)								=0;

virtual IFXRESULT IFXAPI 	FilterAndCompress(F32 deltatime=0.01f,
						F32 deltalocation=0.01f,F32 deltarotation=0.001f,
						F32 deltascale=0.01f)								=0;

virtual IFXRESULT IFXAPI 	InsertKeyFrames(U32 uTrackID,U32 uKeyFrameCount,
										IFXKeyFrame *pKeyFrameArray)		=0;

virtual IFXRESULT IFXAPI 	GetKeyFrameCount(U32 uTrackID, U32 *puKeyFrameCount)	=0;

virtual IFXRESULT IFXAPI 	GetKeyFrames(U32 uTrackID,U32 uKeyFrameStart,
						U32 uKeyFrameCount,IFXKeyFrame *pKeyFrameArray)		=0;

virtual IFXRESULT IFXAPI 	GetInterpolatedFrame(U32 uTrackID,F32 fTime,
												IFXKeyFrame *pKeyFrame)		=0;

virtual IFXRESULT IFXAPI 	GetDuration(F32* pOutDuration)							=0;

virtual IFXRESULT IFXAPI 	GetDuration(U32 uTrackID, F32* pOutDuration)			=0;

virtual IFXMotion*	IFXAPI GetMotionRef(void)										=0;
};

#endif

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

#ifndef IFXMIXERQUEUE_H
#define IFXMIXERQUEUE_H

#include "IFXTransform.h"
#include "IFXMotionMixer.h"

class IFXMixerQueue
{
	public:
	virtual ~IFXMixerQueue() {}
	enum LockAxis
	{
		TranslationX=	0x0001,
		TranslationY=	0x0002,
		TranslationZ=	0x0004,
		TranslationAll= 0x0007
	};

	enum Cat
	{
		CatTx=			0x0001,
		CatTy=			0x0002,
		CatTz=			0x0004,
		CatLocation=	0x0007,
		CatRx=			0x0010,
		CatRy=			0x0020,
		CatRz=			0x0040,
		CatRotation=	0x0070,
		CatSx=			0x0100,
		CatSy=			0x0200,
		CatSz=			0x0400,
		CatScale=		0x0700,
		CatAll=			0x0777
	};

virtual	IFXRESULT	 IFXAPI 	Pause(void)											=0;

virtual	IFXRESULT	 IFXAPI 	Play(void)											=0;

virtual	IFXRESULT	 IFXAPI 	Push(const IFXString& name, F32 *localOffset,
								F32 *localStartTime, F32 *localEndTime,
								F32 *timeScale, BOOL *loop,BOOL *sync,
								BOOL delaymap = false, BOOL tail=false)		=0;

virtual	IFXRESULT	 IFXAPI 	Queue(const IFXString& name,F32 *localOffset,
								F32 *localStartTime,F32 *localEndTime,
								F32 *timeScale, BOOL *loop,BOOL *sync,
								BOOL delayMap = false)						=0;

virtual	IFXRESULT	 IFXAPI 	Pop(BOOL tail = false)								=0;

virtual	IFXRESULT	 IFXAPI 	UnQueue(void)										=0;

virtual	IFXRESULT	 IFXAPI 	GetLocalTime(U32 index, F32 *localtime)				=0;

virtual	IFXRESULT	 IFXAPI 	SetLocalTime(U32 index, F32 localtime)				=0;

virtual	IFXMotionMixer	*GetMotionMixerNR(U32 index)						=0;

virtual	IFXMotionMixer	*UseMotionMixerNoMap(U32 index)						=0;

virtual	IFXMotionMixer	*UseHistoricalMixer(U32 index)						=0;

virtual	IFXTransform	&RootTransform(void)								=0;
virtual	IFXTransform	&DefaultTransform(void)								=0;

virtual	F32				&TimeScale(void)									=0;

virtual	BOOL			&RootLock(void)										=0;

virtual	BOOL			&Playing(void)										=0;

virtual	U32				&Concatenation(void)								=0;

virtual	U32				&AxisLock(void)										=0;

virtual	IFXVector3		&AxisOffset(void)									=0;

virtual	BOOL			&AutoBlend(void)									=0;

virtual	F32				&BlendTime(void)									=0;

virtual	F32				&BlendFraction(void)								=0;

virtual	U32			 IFXAPI 	GetNumberQueued(void)								=0;

virtual	U32			 IFXAPI 	GetNumberHistory(void)								=0;

virtual IFXRESULT	 IFXAPI 	GetRelativeTransform(U32 boneID,F32 *pMatrix16)		=0;

virtual IFXRESULT	 IFXAPI 	SetRelativeTransform(U32 boneID,F32 *pMatrix16)		=0;

virtual IFXRESULT	 IFXAPI 	Advance(void)										=0;

virtual	U32				&Updated(void)										=0;
};

#endif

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

#ifndef IFXSKELETONMIXER_H
#define IFXSKELETONMIXER_H

#include "IFXUnknown.h"
#include "IFXBones.h"
class IFXSkeletonModifierParam;
class IFXModel;

IFXDEFINE_GUID(IID_IFXSkeletonMixer,
0xa1a6f423, 0x2be7, 0x11d4, 0xbe, 0x4c, 0x0, 0xa0, 0xc9, 0xd6, 0xab, 0x25);

class IFXSkeletonMixer : virtual public IFXUnknown
{
public:
	enum IFXSX_EventState
	{ IFXSX_Normal,IFXSX_WaitStart,IFXSX_WaitEnd};

	virtual	IFXRESULT IFXAPI 	MapFullMotion(U32 motionId)								=0;

	virtual IFXRESULT IFXAPI 	MapSubMotion(U32 motionId,long fromboneid)				=0;

	virtual	IFXRESULT IFXAPI 	MapMotionTrackToBone(U32 motionId,const IFXString& trackname,
																U32 boneID)	=0;

	virtual	BOOL&	IFXAPI DefaultOffset(void)									=0;

	virtual	F32&	IFXAPI TimeOffset(void)										=0;

	virtual	F32&	IFXAPI LocalStartTime(void)									=0;

	virtual	F32&	IFXAPI LocalEndTime(void)										=0;

	virtual	IFXSX_EventState &EventState(void)									=0;

	virtual	F32&	IFXAPI TimeScale(void)										=0;

	virtual	BOOL&	IFXAPI Loop(void)												=0;

	virtual	BOOL&	IFXAPI Sync(void)												=0;

	virtual	BOOL&	IFXAPI Running(void)											=0;

	virtual	BOOL&	IFXAPI DelayMap(void)											=0;

	virtual	BOOL&	IFXAPI Started(void)											=0;

	virtual IFXRESULT IFXAPI 	GetMotionTimeLimits(F32 *pMin,F32 *pMax)				=0;

	virtual	IFXRESULT IFXAPI 	GetRelativeTransform(U32 boneID,F32 *pMatrix16)			=0;

	virtual	IFXRESULT IFXAPI 	SetRelativeTransform(U32 boneID,F32 *pMatrix16)			=0;

	virtual	IFXRESULT IFXAPI 	GetWorldTransform(U32 boneID,F32 *pMatrix16)			=0;

	virtual	IFXString IFXAPI 	GetPrimaryMotionName(void)								=0;

	virtual	void	 IFXAPI 	SetPrimaryMotionName(const IFXString& name)					=0;

	virtual void	 IFXAPI 	SetModel(IFXModel *pModel)								=0;

	virtual void	 IFXAPI 	SetParam(IFXSkeletonModifierParam *pParam)				=0;

	virtual	IFXMotionMixer*	IFXAPI GetMotionMixer(void)								=0;
};

#endif

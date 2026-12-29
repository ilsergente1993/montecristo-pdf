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

#ifndef IFXMOTIONMIXER_H
#define IFXMOTIONMIXER_H

class IFXBonesManager;
class IFXVector3;
class IFXQuaternion;
class IFXMotionReader;
class IFXMotionManager;

#include "IFXMatrix4x4.h"

class IFXMotionMixer
{
	public:
virtual U32		 IFXAPI 	AddRef( void ) = 0;
virtual U32		 IFXAPI 	Release( void ) = 0;
	virtual ~IFXMotionMixer() {}

	public:
		enum		IFXSX_EventState
					{ IFXSX_Normal,IFXSX_WaitStart,IFXSX_WaitEnd};

virtual	IFXRESULT IFXAPI 	Reset(void)												=0;

virtual	IFXRESULT IFXAPI 	AssociateWithMotionManager(IFXMotionManager *set)		=0;

virtual	IFXRESULT IFXAPI 	AssociateWithBonesManager(IFXBonesManager *set)			=0;

virtual	IFXRESULT IFXAPI 	MapFullMotionToCharacter(I32 motionid)					=0;

virtual IFXRESULT IFXAPI 	SubMapMotionToCharacter(I32 motionid,I32 fromboneid)	=0;

virtual	IFXRESULT IFXAPI 	MapMotionTrackToBone(I32 motionid,
										const IFXString& rTrackName,I32 boneid)	=0;

virtual	IFXRESULT IFXAPI 	SetPositionExplicitly(I32 boneid,
										const IFXVector3 *location,
										const IFXQuaternion *rotation=NULL,
										const IFXVector3 *scale=NULL)		=0;

virtual IFXRESULT IFXAPI 	GetMotionTimeLimits(F32 *min,F32 *max)				=0;

virtual	IFXRESULT IFXAPI 	ActivateIK(I32 boneid,bool on)							=0;

virtual IFXRESULT IFXAPI 	IncrementTimeOffset(F32 deltaOffset)					=0;
virtual IFXRESULT IFXAPI 	SetTimeOffset(F32 offset)								=0;
virtual IFXRESULT IFXAPI 	GetTimeOffset(F32 *offset) const						=0;

virtual	IFXRESULT IFXAPI 	GetBonePosition(I32 boneid,IFXVector3 *location,
												IFXQuaternion *rotation=NULL,
												IFXVector3 *scale=NULL)		=0;

virtual IFXRESULT IFXAPI 	GetAbsoluteBoneMatrix(I32 boneid,IFXMatrix4x4 *matrix)	=0;

virtual	IFXRESULT IFXAPI 	CalcBonePositionAtTime(I32 boneid,F32 time,
												IFXVector3 *location,
												IFXQuaternion *rotation=NULL,
												IFXVector3 *scale=NULL)		=0;

virtual IFXRESULT IFXAPI 	ApplyMotion(F32 time,bool toblend)						=0;

virtual IFXRESULT IFXAPI 	ApplyIK(void)											=0;

virtual IFXRESULT IFXAPI 	GetMotionReader(I32 boneid,IFXMotionReader **reader)	=0;

virtual BOOL		&DefaultOffset(void)									=0;

virtual F32			&QueueOffset(void)										=0;

virtual F32			&LocalStartTime(void)									=0;

virtual F32			&LocalEndTime(void)										=0;

virtual IFXSX_EventState &EventState(void)									=0;

virtual F32			&TimeScale(void)										=0;

virtual BOOL		&Loop(void)												=0;

virtual BOOL		&Sync(void)												=0;

virtual BOOL		&Running(void)											=0;

virtual BOOL		&DelayMap(void)											=0;

virtual BOOL		&Started(void)											=0;

virtual IFXRESULT IFXAPI 	GetRelativeTransform(U32 boneID,F32 *pMatrix16)			=0;

virtual IFXRESULT IFXAPI 	SetRelativeTransform(U32 boneID,F32 *pMatrix16)			=0;

virtual IFXString IFXAPI 	GetPrimaryMotionName(void)								=0;

virtual void	 IFXAPI 	SetPrimaryMotionName(const IFXString& rName)			=0;
};

#endif

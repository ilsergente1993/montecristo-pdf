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
//
//	IFXNotificationInfo.h
//
//	DESCRIPTION
//		This module defines the IFXNotificationInfo class.  It is used to...
//
//	NOTES
//
//***************************************************************************

#ifndef __IFXNotificationInfo_H__
#define __IFXNotificationInfo_H__

#include "IFXUnknown.h"
#include "IFXTaskData.h"
#include "IFXString.h"

enum IFXNotificationType
{

	IFXNotificationType_Nil =  0,
	IFXNotificationType_Animation,
	IFXNotificationType_Collision,

	IFXNotificationType_Error,
	IFXNotificationType_Idle,
	IFXNotificationType_Input,

	IFXNotificationType_System,
	IFXNotificationType_Task,
	IFXNotificationType_Time,
	IFXNotificationType_Update,
	IFXNotificationType_Script,

	IFXNotificationType_User = 0x08000000,
	IFXNotificationType_Auto = 0x10000000,
	IFXNotificationType_Invalid = 0xFFFFFFFF
};

enum IFXNotificationId
{
	IFXNotificationId_Nil = 0,

	IFXNotificationId_AnimationQueued,
	IFXNotificationId_AnimationStarted,
	IFXNotificationId_AnimationEnded,

	IFXNotificationId_CollisionDetected,
	IFXNotificationId_CollisionDetectedBone,
	IFXNotificationId_CollisionResolved,

	IFXNotificationId_MouseDown,
	IFXNotificationId_MouseUp,
	IFXNotificationId_MouseDrag,
	IFXNotificationId_KeyDown,
	IFXNotificationId_KeyUp,

	IFXNotificationId_ClockStarted,
	IFXNotificationId_ClockStopped,
	IFXNotificationId_ClockChanged,
	IFXNotificationId_UnknownBlockSkipped,

	IFXNotificationId_TaskRegistered,
	IFXNotificationId_TaskUnregistered,
	IFXNotificationId_TaskReset,

	IFXNotificationId_StreamState,

	IFXNotificationId_User = 0x08000000,
	IFXNotificationId_Auto = 0x10000000,
	IFXNotificationId_Invalid = 0xFFFFFFFF
};

class IFXNotificationInfo : public IFXTaskData
{
public:

	virtual IFXRESULT IFXAPI  SetNotificationData(void * pPointer) = 0;

	virtual IFXRESULT IFXAPI  GetNotificationData(void ** ppPointer) = 0;

	virtual IFXRESULT IFXAPI  SetType(IFXNotificationType type) = 0;

	virtual IFXRESULT IFXAPI  GetType(IFXNotificationType * pType) = 0;

	virtual IFXRESULT IFXAPI  SetId(IFXNotificationId id) = 0;

	virtual IFXRESULT IFXAPI  GetId(IFXNotificationId * pId) = 0;

	virtual IFXRESULT IFXAPI  SetName(IFXString name) = 0;

	virtual IFXRESULT IFXAPI  GetName(IFXString &name) = 0;

	virtual IFXRESULT IFXAPI  SetKeyFilter(U32 keyFilter) = 0;

	virtual IFXRESULT IFXAPI  GetKeyFilter(U32 *pKeyFilter) = 0;

	virtual IFXRESULT IFXAPI  SetBitFilter(U32 bitFilter) = 0;

	virtual IFXRESULT IFXAPI  GetBitFilter(U32 *pBitFilter) = 0;

	virtual IFXRESULT IFXAPI  SetObjectFilter(IFXUnknown * pObjectFilter) = 0;

	virtual IFXRESULT IFXAPI  GetObjectFilter(IFXUnknown ** ppObjectFilter) = 0;
};

IFXDEFINE_GUID(IID_IFXNotificationInfo,
0x76e95c85, 0xa633, 0x11d5, 0x9a, 0xe3, 0x0, 0xd0, 0xb7, 0x3f, 0xb7, 0x55);

#endif

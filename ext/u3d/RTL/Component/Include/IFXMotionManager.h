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

#ifndef IFXMOTIONMANAGER_H
#define IFXMOTIONMANAGER_H

#include "IFXString.h"
#include "IFXMotion.h"

class IFXMotionMixer;
class IFXBonesManager;

class IFXMotionManager
{
public:
	virtual ~IFXMotionManager() {}

	virtual IFXRESULT IFXAPI 	Reset(void)	=0;

	virtual	IFXRESULT IFXAPI 	FindMotion(const IFXString& rName,U32* pMotionId) =0;

	virtual	IFXRESULT IFXAPI 	PopulateMotionMixer(
									const IFXString& rMixerName,
									IFXMotionMixer *pMotionMixer)
								{	return IFX_E_UNSUPPORTED; }

	virtual	IFXRESULT IFXAPI 	GetMotion(
									I32 motionid,
									IFXMotion** ppMotion,
									IFXString* pSourceName)	=0;
};

#endif

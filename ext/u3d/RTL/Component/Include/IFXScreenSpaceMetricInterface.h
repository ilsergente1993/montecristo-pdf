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

#ifndef IFXSREENSPACEMETRICINTERFACE_DOT_H
#define IFXSREENSPACEMETRICINTERFACE_DOT_H

#include "IFXAdaptiveMetric.h"

class IFXTQTTriangle;

class IFXScreenSpaceMetricInterface : public IFXAdaptiveMetric
{

public:
	virtual ~IFXScreenSpaceMetricInterface() {}

	virtual void EvaluateTriangle (IFXTQTTriangle *pTriangle, Action *pAction) = 0;

     virtual void IFXAPI  UpdateViewpoint (IFXVector3 &pCameraX, IFXVector3 &pCameraY,
								  IFXVector3 &pCameraZ, IFXVector3 &pCameraPos,
								  F32 fAspect, F32 fFieldOfView) = 0;

	virtual F32 IFXAPI  GetPixelTolerance() = 0;

	virtual void IFXAPI  SetPixelTolerance(F32 factor) = 0;

	virtual F32 IFXAPI  GetFieldofView() = 0;

	virtual void IFXAPI  SetFieldofView(F32 degrees) = 0;

	virtual BOOL IFXAPI  GetViewpointLock() = 0;

	virtual void IFXAPI  SetViewpointLock(BOOL state) = 0;
};

#endif

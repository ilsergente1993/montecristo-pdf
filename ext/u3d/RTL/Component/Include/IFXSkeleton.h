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

#ifndef IFXSKELETON_H__
#define IFXSKELETON_H__

#include "IFXUnknown.h"
#include "IFXBones.h"

IFXDEFINE_GUID(IID_IFXSkeleton,
0x1fc935d0, 0x47cb, 0x4077, 0x80, 0xba, 0x9a, 0xe8, 0x90, 0x70, 0xb7, 0x96);

struct IFXBoneInfo
{
	IFXBoneInfo(void)
	{

		stringBoneName=L"<unnamed>";
		stringParentName=L"<unnamed>";
		iParentBoneID=				-1;
		fBoneLength=				1.0f;
		v3BoneDisplacement.Reset();
		v4BoneRotation.Set(1.0f,0.0f,0.0f,0.0f);
		uBoneAttributes=			0x0;
		fRotationConstraintXMax=	0.0f;
		fRotationConstraintXMin=	0.0f;
		fRotationConstraintYMax=	0.0f;
		fRotationConstraintYMin=	0.0f;
		fRotationConstraintZMax=	0.0f;
		fRotationConstraintZMin=	0.0f;
		uNumLinks=					0;
		fLinkLength=				1.0f;
		v2StartJointCenter.Reset();
		v2StartJointScale.Reset();
		v2EndJointCenter.Reset();
		v2EndJointScale.Reset();
		iLinkBoneID=				0;
	};

	IFXString			stringBoneName;
	IFXString			stringParentName;
	I32					iParentBoneID;
	F32					fBoneLength;
	IFXVector3			v3BoneDisplacement;
	IFXVector4			v4BoneRotation;
	U32					uBoneAttributes;
	F32					fRotationConstraintXMax;
	F32					fRotationConstraintXMin;
	F32					fRotationConstraintYMax;
	F32					fRotationConstraintYMin;
	F32					fRotationConstraintZMax;
	F32					fRotationConstraintZMin;
	U32					uNumLinks;
	F32					fLinkLength;
	IFXVector2			v2StartJointCenter;
	IFXVector2			v2StartJointScale;
	IFXVector2			v2EndJointCenter;
	IFXVector2			v2EndJointScale;
	I32					iLinkBoneID;
};

class IFXSkeleton : virtual public IFXUnknown
{
public:

		virtual	IFXRESULT IFXAPI 	SetBoneInfo(U32 uBoneID, IFXBoneInfo *pBoneInfo)	=0;

		virtual	IFXRESULT IFXAPI 	GetBoneInfo(U32 uBoneID, IFXBoneInfo *pBoneInfo)	=0;

		virtual IFXRESULT IFXAPI 	GetNumBones(U32& uNumBones)						=0;

		virtual IFXRESULT IFXAPI 	SetBlockTypeBase(U32 BlockType)					=0;

		virtual IFXRESULT IFXAPI 	GetBlockTypeBase(U32* pBlockType)				=0;

		virtual IFXBonesManager* IFXAPI GetBonesManagerNR(void)						=0;
};

#define IFXSKELETON_LINKPRESENT					(1 << 0)
#define IFXSKELETON_JOINTPRESENT				(1 << 1)
#define IFXSKELETON_ROTATIONCONSTRAINTACTIVE_X	(1 << 2)
#define IFXSKELETON_ROTATIONCONSTRAINTLIMITED_X	(1 << 3)
#define IFXSKELETON_ROTATIONCONSTRAINTACTIVE_Y	(1 << 4)
#define IFXSKELETON_ROTATIONCONSTRAINTLIMITED_Y	(1 << 5)
#define IFXSKELETON_ROTATIONCONSTRAINTACTIVE_Z	(1 << 6)
#define IFXSKELETON_ROTATIONCONSTRAINTLIMITED_Z	(1 << 7)

#endif

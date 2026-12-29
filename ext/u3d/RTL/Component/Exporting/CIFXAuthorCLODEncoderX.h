//***************************************************************************
//
//  Copyright (c) 2001 - 2006 Intel Corporation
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

#ifndef CIFXAuthorCLODEncoderX_H__
#define CIFXAuthorCLODEncoderX_H__

#include "IFXEncoderX.h"
#include "IFXBitStreamCompressedX.h"
#include "IFXDataBlockQueueX.h"
#include "IFXAuthorCLODResource.h"
#include "IFXSetAdjacencyX.h"
#include "IFXAutoRelease.h"

class CIFXAuthorCLODEncoderX : virtual public IFXEncoderX
{
public:

	U32 IFXAPI  AddRef ( void );
	U32 IFXAPI  Release ( void );
	IFXRESULT IFXAPI  QueryInterface (IFXREFIID interfaceId, void** ppInterface);

	void IFXAPI	SetObjectX(IFXUnknown &rObject);

	void IFXAPI	InitializeX(IFXCoreServices &rCoreServices);

	void IFXAPI	EncodeX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, F64 units = 1.0f);

	friend IFXRESULT IFXAPI_CALLTYPE CIFXAuthorCLODEncoderX_Factory(IFXREFIID interfaceId,
		void** ppInterface);

private:

	CIFXAuthorCLODEncoderX();
	virtual ~CIFXAuthorCLODEncoderX();

	void CalculateQuantizationFactorsX();

	void PrepareForMakingBlocksX();

	void MakeAuthorCLODDeclarationBlockX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue);

	void MakeAuthorCLODStaticGeometryBlockX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, IFXMeshMap &rMeshMap);

	void MakeAuthorCLODProgressiveGeometryBlocksX(IFXString &rName, IFXDataBlockQueueX &rDataBlockQueue, IFXMeshMap*& rpMeshMap);

	void CalculateFaceNormalX(U32 uFaceIndex, IFXVector3& rvFaceNormal);

	U32  m_uRefCount;
	U32 m_uPriorityIncrement;
	U32 m_uPriorityCurrent;

	F32 m_fQuantPosition;
	F32 m_fQuantNormal;
	F32 m_fQuantTexCoord;
	F32 m_fQuantDiffuseColor;
	F32 m_fQuantSpecularColor;
	F32 m_fInverseQuantPosition;
	F32 m_fInverseQuantNormal;
	F32 m_fInverseQuantTexCoord;
	F32 m_fInverseQuantDiffuseColor;
	F32 m_fInverseQuantSpecularColor;

	F32 m_fNormalCreaseParameter;
	F32 m_fNormalUpdateParameter;
	F32 m_fNormalTolerance;

	F64 m_unitScale;

	static const U32 m_puNumResChangesPerGeomBlock[] ;
	static const U32 m_uNumGeomBlockResChanges ;

	IFXDECLAREMEMBER(IFXCoreServices,m_pCoreServices);
	IFXDECLAREMEMBER(IFXAuthorCLODResource,m_pAuthorCLODResource);
	IFXDECLAREMEMBER(IFXAuthorCLODMesh,m_pOriginalAuthorCLODMesh);
	IFXDECLAREMEMBER(IFXAuthorCLODMesh,m_pReconstructedAuthorCLODMesh);
};

#endif

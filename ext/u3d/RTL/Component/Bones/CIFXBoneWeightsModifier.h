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

#ifndef CIFXBONESWEIGHTSMODIFIER_H
#define CIFXBONESWEIGHTSMODIFIER_H

#include "IFXBoneWeightsModifier.h"
#include "CIFXModifier.h"
#include "IFXPackWeights.h"
#include "IFXMeshMap.h"
#include "IFXCharacter.h"

class IFXVertexBoneWeights
{
public:
	IFXVertexBoneWeights();
	~IFXVertexBoneWeights();

	U32 GetVertexIdx( void ) { return m_vertexIdx; };
	U32 GetWeightCnt( void ) { return m_weightCnt; };
	U32 *GetBoneIDs( void ) { return m_pBoneIDs; };
	F32 *GetWeights( void ) { return m_pWeights; };
	void SetVertexIdx( U32 v ) { m_vertexIdx = v; };
	void SetWeightCnt( U32 w );
	void SetBoneID( U32 i, U32 id );
	void SetWeight( U32 i, F32 wg );

	static const U32 m_sVertexIdxUndefinedMarker = U32(-1);

private:
	U32 m_vertexIdx;
	U32 m_weightCnt;

	U32 *m_pBoneIDs;
	F32 *m_pWeights;
};

class CIFXBoneWeightsModifier :     virtual public IFXBoneWeightsModifier,
									private CIFXModifier
{
public:
	friend IFXRESULT IFXAPI_CALLTYPE CIFXBoneWeightsModifier_Factory(IFXREFIID interfaceId, void** ppInterface);

	U32 IFXAPI          AddRef (void);
	U32 IFXAPI          Release (void);

	IFXRESULT IFXAPI    QueryInterface (IFXREFIID riid, void **ppv);

	void IFXAPI         GetEncoderX (IFXEncoderX*& rpEncoderX);

	IFXRESULT IFXAPI  GetOutputs ( IFXGUID**& rppOutOutputs,
						  U32&       rOutNumberOfOutputs,
						  U32*&      rpOutOutputDepAttrs );
	IFXRESULT IFXAPI  GetDependencies (    IFXGUID*   pInOutputDID,
								  IFXGUID**& rppOutInputDependencies,
								  U32&       rOutNumberInputDependencies,
								  IFXGUID**& rppOutOutputDependencies,
								  U32&       rOutNumberOfOutputDependencies,
								  U32*&      rpOutOutputDepAttrs );

	IFXRESULT IFXAPI  GenerateOutput (
									U32    inOutputDataElementIndex,
									void*& rpOutData, BOOL& rNeedRelease );

	IFXRESULT IFXAPI  SetDataPacket ( IFXModifierDataPacket* pInInputDataPacket,
									 IFXModifierDataPacket* pInDataPacket );
	IFXRESULT IFXAPI  Notify (IFXModifierMessage eInMessage, void *pMessageContext );

	IFXRESULT SetTotalBoneWeightCount(  U32 meshIndex,
										U32 totalVertexCount,
										U32 totalWeightCount );

	IFXRESULT  IFXAPI   GetTotalBoneWeightCount(
										U32 meshIndex,
										U32 *pTotalWeightCount );

	IFXRESULT SetBoneWeights(   U32 vertexIndex,
								U32 meshIndex,
								U32 weightCount,
								U32 *pBoneIDs,
								F32 *pBoneWeights );

	IFXRESULT GotoVertex(   U32 uVertexIndex,
							U32 uMeshIndex );

	IFXRESULT  IFXAPI   GetBoneWeightCount( U32 vertexIndex,
									U32 meshIndex,
									U32 *pWeightCount );

	IFXRESULT  IFXAPI   GetBoneWeights( U32 uVertexIndex,
								U32 uMeshIndex,
								U32 uWeightCount,
								U32 *puBoneIDs,
								F32 *pfBoneWeights );

	IFXRESULT IFXAPI SetTotalBoneWeightCountForAuthorMesh(  U32 totalVertexCount );

	IFXRESULT IFXAPI SetBoneWeightsForAuthorMesh( U32 vertexIndex,
								U32 weightCount,
								U32 *pBoneIDs,
								F32 *pBoneWeights );

	IFXRESULT IFXAPI GetAuthorMeshBoneWeights( U32 vertexIndex,
								U32 *pWeightCount,
								const U32 **ppBoneIDs,
								const F32 **ppBoneWeights );

	BOOL IFXAPI boneWeightsAreValid()
	{
		BOOL ret = TRUE;

		if (!m_pBoneWeights || !m_pBonesMgr)
		{
			ret = FALSE;
		}
		else
		{
			IFXCharacter *pCharacter = NULL;
			IFXRESULT rc = m_pBonesMgr->GetCharacter(&pCharacter);

			if(IFXSUCCESS(rc))
				ret = (pCharacter->GetSkin()->GetPackVertexWeightsCreatorID() == this);
			else
				ret = FALSE;
		}

		return ret;
	}

protected:

	IFXRESULT Initialize( void );

	CIFXBoneWeightsModifier();
	virtual ~CIFXBoneWeightsModifier();

	virtual IFXRESULT IFXAPI  Construct();

	U32 m_BonesManagerIndex;
	U32 m_BoneWeightsIndex;

	IFXBonesManager*            m_pBonesMgr;
	IFXArray<IFXPackWeights>*   m_pBoneWeights;

	IFXArray<U32>                   m_totalWeights;
	IFXArray<U32>                   m_lastGoodVertID;
	IFXArray<U32>                   m_lastReadOffset;
	IFXArray<const IFXPackVertex*>  m_pLastVertex;
	U32                             m_LastResolution;

	IFXVertexBoneWeights    *m_pAuthorBoneWeights;
	U32                      m_uABWSize;

private:

	IFXRESULT InitializeMeshMapFromCLODResource( IFXMeshMap **ppMeshMap);
	IFXRESULT InitializeMeshMapFromLineSetResource( IFXMeshMap **ppMeshMap);
	IFXRESULT InitializeMeshMapFromPointSetResource( IFXMeshMap **ppMeshMap);

	U32 m_uRefCount;

	U32 m_resourceType;
};

#endif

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

#ifndef __IFXBOUNDHIERARCHY_INTERFACE_H__
#define __IFXBOUNDHIERARCHY_INTERFACE_H__

#include "IFXUnknown.h"
#include "IFXMatrix4x4.h"

IFXDEFINE_GUID(IID_IFXBoundHierarchy,
0xc7f29c4a, 0xbd0d, 0x4727, 0xb9, 0xf3, 0x77, 0xe, 0x17, 0x48, 0xfa, 0x23);

enum EIFXBVType
{
	IFX_BV_AABB
};

class CIFXBTreeNode;
class CIFXResultAllocator;
class CIFXCollisionResult;
class IFXMeshGroup;

class IFXBoundHierarchy : virtual public IFXUnknown
{
public:

	enum SplitType {MIDPOINT, MEDIAN, SORTED_MEDIAN};

	virtual void IFXAPI DeallocateResultList() = 0;

	virtual IFXRESULT IFXAPI GetCollisionResultPointer( U32 uModelIndex,
												 CIFXCollisionResult** ppResultPointer ) = 0;

	virtual IFXVector3* IFXAPI GetVertexList() = 0;

	virtual IFXRESULT IFXAPI GetFaceCounts(U32** puFaceCounts) = 0;

	virtual void IFXAPI GetMatrixComponents( U32           uIndex,
									  IFXVector3&   mTranslation,
									  IFXVector3&   mScaleFactor,
									  IFXMatrix4x4& mTargetMatrix ) = 0;

	virtual U32 IFXAPI GetNumResults(U32 uIndex) = 0;

	virtual U32 IFXAPI GetNumVerts() = 0;

	virtual IFXRESULT IFXAPI GetPositionCounts(U32** puPositionCounts) = 0;

	virtual U32 IFXAPI GetSplitType() = 0;

	virtual IFXRESULT IFXAPI GetRoot(CIFXBTreeNode** ppRoot) = 0;

	virtual void IFXAPI GetScaleFactor( U32         uIndex,
								 IFXVector3& vScaleFactor ) = 0;

	virtual void IFXAPI GetTransposeMatrix( U32           uIndex,
				 				     IFXMatrix4x4& mTransposeMatrix ) = 0;

	virtual void IFXAPI GetWorldMatrix( U32           uIndex,
								 IFXMatrix4x4& mWorldMatrix ) = 0;

	virtual IFXRESULT IFXAPI InitHierarchy( IFXMeshGroup* pMeshGroup,
									 IFXVector3**  ppVertexList ) = 0;

	virtual IFXRESULT IFXAPI IntersectBoxSphere(IFXBoundHierarchy*  pHierarchy,
										 F32                 fRadiusSquared,
		 								 IFXVector3&         vSphereCentroid,
										 IFXVector3&         vContactPoint,
										 IFXVector3          vContactNormal[2]) = 0;

	virtual IFXRESULT IFXAPI IntersectHierarchy(IFXBoundHierarchy* pHierarchy) = 0;

	virtual IFXRESULT IFXAPI IntersectHierarchyQuick(IFXBoundHierarchy*  pHierarchy,
											  IFXVector3          vMin[2],
											  IFXVector3          vMax[2]) = 0;

	virtual IFXRESULT IFXAPI IntersectRay(IFXVector3&           vOrigin,
								   IFXVector3&           vDirection,
								   U32                   uPickType,
								   CIFXCollisionResult** ppResultPointer) = 0;

	virtual void IFXAPI SetMatrix( U32           uModelIndex,
							IFXMatrix4x4& mMatrix,
							IFXVector3&   vScale ) = 0;

 	virtual IFXRESULT IFXAPI SetResult( U32          uModelIndex,
								 U32          uMeshID,
								 U32          uFaceID,
				  				 IFXVector3&  vIntersectPoint,
								 IFXVector3&  vIntersectNormal ) = 0;

	virtual IFXRESULT IFXAPI SetResult(U32         uMeshID,
								U32         uFaceID,
								IFXVector3  vVerts[3],
								F32         fU,
								F32         fV,
								F32         fT) = 0;

	virtual void IFXAPI SetSplitType(SplitType uSplitType) = 0;
};

#endif

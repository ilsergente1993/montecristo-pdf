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

#ifndef IFXAuthorPointSetResource_H
#define IFXAuthorPointSetResource_H

#include "IFXModifier.h"
#include "IFXMarkerX.h"
#include "IFXGenerator.h"
#include "IFXDataBlockQueueX.h"
#include "IFXAuthorPointSet.h"
#include "IFXSkeleton.h"
#include "IFXMeshMap.h"

IFXDEFINE_GUID(IID_IFXAuthorPointSetResource,
0x1739e931, 0xdc5b, 0x4f2c, 0x8f, 0x3a, 0xe9, 0x45, 0x50, 0x82, 0x48, 0x7d);

class IFXAuthorPointSetResource : virtual public IFXModifier,
								  virtual public IFXGenerator,
								  virtual public IFXMarkerX
{
public:

	virtual IFXRESULT IFXAPI BuildDataBlockQueue() = 0;

	virtual void IFXAPI GetDataBlockQueueX(IFXDataBlockQueueX*& rpDataBlockQueueX) = 0;

	virtual const IFXVector4& IFXAPI GetBoundingSphere()=0;

	virtual IFXRESULT IFXAPI SetBoundingSphere(const IFXVector4& rBoundingSphere)=0;

	virtual const IFXMatrix4x4& IFXAPI GetTransform()=0;

	virtual IFXRESULT IFXAPI SetTransform(const IFXMatrix4x4& rTransform) = 0;

	virtual IFXRESULT IFXAPI GetAuthorPointSet(
									IFXAuthorPointSet*& rpAuthorPointSet) = 0;

	virtual IFXRESULT IFXAPI SetAuthorPointSet(IFXAuthorPointSet* pAuthorPointSet) = 0;

	virtual IFXRESULT IFXAPI GetMeshGroup(IFXMeshGroup** ppMeshGroup) = 0;

	virtual IFXRESULT IFXAPI Transfer() = 0;

	virtual IFXSkeleton* IFXAPI GetBones( void ) = 0;
	virtual IFXRESULT IFXAPI SetBones( IFXSkeleton* pBonesGen ) = 0;
 	virtual IFXRESULT IFXAPI GetRenderMeshMap(IFXMeshMap** ppRenderLineSetMap) = 0;
 	virtual IFXRESULT IFXAPI SetRenderMeshMap(IFXMeshMap* pRenderLineSetMap) = 0;

};

#endif

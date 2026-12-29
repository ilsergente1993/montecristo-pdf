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

#ifndef IFXMESHINTERFACE_H
#define IFXMESHINTERFACE_H

#include "IFXVertexIndexer.h"

class IFXMeshInterface
{
public:
	virtual ~IFXMeshInterface() {}
	IFXMeshInterface(void)
	{
		m_meshid = 999999999L;
	}

virtual void    IFXAPI      ChooseMeshIndex(U32 set)    { m_meshid=set; }
		U32                 GetMeshIndex(void) const    { return m_meshid; }
virtual U32     IFXAPI      GetNumberMeshes(void) const { return 0; }

virtual U32      IFXAPI     GetNumberVertices(void) const =0;
virtual U32      IFXAPI     GetNumberNormals(void) const =0;
virtual U32      IFXAPI     GetNumberTexCoords(void) const { return 0; }
virtual U32      IFXAPI     GetNumberFaces(void) const =0;

virtual void     IFXAPI     SetNumberVertices(U32 set)  {}

virtual U32      IFXAPI     GetMaxNumberVertices(void) const
											{ return GetNumberVertices(); }
virtual U32      IFXAPI     GetMaxNumberNormals(void) const
											{ return GetNumberNormals(); }
virtual U32      IFXAPI     GetMaxNumberTexCoords(void) const
											{ return GetNumberTexCoords(); }
virtual U32      IFXAPI     GetMaxNumberFaces(void) const
											{ return GetNumberFaces(); }

virtual const F32* GetVertexConst(U32 index) const =0;
virtual const F32* GetNormalConst(U32 index) const =0;
virtual const F32* GetTexCoordConst(U32 index) const { return NULL; }

virtual const U32* GetFaceVerticesConst(U32 index) const =0;
virtual const U32* GetFaceNormalsConst(U32 index) const =0;
virtual const U32* GetFaceTexCoordsConst(U32 index) const   { return NULL; }

virtual BOOL    IFXAPI  CreateMeshes(U32 meshes) { return false; }
virtual BOOL    IFXAPI  CreateMesh(U32 vertices,U32 faces)  { return false; }
virtual BOOL    IFXAPI  ResizeMesh(U32 vertices,U32 faces)  { return false; }

virtual void    IFXAPI  SetVertex(U32 index, const F32 vert[3]) =0;
virtual void    IFXAPI  SetNormal(U32 index, const F32 vert[3]) =0;
virtual void    IFXAPI  SetTexCoord(U32 index, const F32 vert[2]) {}

virtual IFXVertexIndexer* GetVertexIndexer(void) { return NULL; }

virtual void     IFXAPI     SetFaceVertices(U32 index, const U32 vertID[3])         {}
virtual void     IFXAPI     SetFaceNormals(U32 index, const U32 normID[3])          {}
virtual void     IFXAPI     SetFaceTexCoords(U32 index, const U32 coordID[3])       {}

protected:
	U32 GetMeshID(void) const { return m_meshid; }

private:
	U32 m_meshid;
};

#endif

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

#ifndef IFX_ITERATORS_H
#define IFX_ITERATORS_H

#include "IFXEnums.h"
#include "IFXVertexAttributes.h"
#include "IFXFace.h"
#include "IFXLine.h"
#include "IFXVector2.h"
#include "IFXVector3.h"
#include "IFXVector4.h"

class IFXIterator
{
public:

  IFXIterator(U32 uDataSize=0)
  {
    m_pBaseData = 0;
    m_pData = 0;
    m_uStride = 0;
    m_uDataSize = uDataSize;
  }

  void SetStride(U32 uStride)
  {
    m_uStride = uStride;
  }

  void SetData(U8* pData)
  {
    m_pBaseData = m_pData = pData;
  }

  U32 GetStride() const { return m_uStride; }

  U32 GetDataSize() const { return m_uDataSize; }

  void Clone(const IFXIterator* pSrcIter) { *this = *pSrcIter; }

  void PointAt(U32 uIndex) { m_pData = m_pBaseData + uIndex*m_uStride; }

protected:
  U8* m_pBaseData;
  U8* m_pData;
  U32 m_uStride;
  U32 m_uDataSize;
};

template <class T>
class IFXIteratorT : virtual public IFXIterator
{
public:

  IFXIteratorT() : IFXIterator((U32)sizeof(T)) {}

  T* Get() { return (T*)m_pData; }

  T* Index(U32 uIndex) const { return (T*)(m_pData + (uIndex*m_uStride)); }

  T* Next() { T* pRet = (T*)m_pData; m_pData += m_uStride; return pRet; }
};

typedef IFXIteratorT<F32>    IFXFloatIter;

typedef IFXIteratorT<F32>    IFXF32Iter;

typedef IFXIteratorT<IFXVector2> IFXVector2Iter;

typedef IFXIteratorT<IFXVector3> IFXVector3Iter;

typedef IFXIteratorT<IFXVector4> IFXVector4Iter;

typedef IFXIteratorT<U32>    IFXU32Iter;

typedef IFXIteratorT<U32>    IFXU16Iter;

typedef IFXIteratorT<IFXU16Face> IFXU16FaceIter;

typedef IFXIteratorT<IFXU32Face> IFXU32FaceIter;

typedef IFXIteratorT<IFXU16Line> IFXU16LineIter;

typedef IFXIteratorT<IFXU32Line> IFXU32LineIter;

class IFXFaceIter : virtual public IFXIterator
{
public:

  IFXFaceIter() : IFXIterator((U32)sizeof(IFXU32Face))
  {
    m_pFace =0;
    Set32Bit(TRUE);
  }

  ~IFXFaceIter()
  {
    IFXDELETE(m_pFace);
  }

  void Set32Bit(BOOL b32)
  {
    IFXDELETE(m_pFace);
    if(b32)
    {
      m_pFace = new IFXGenFaceU32;
      m_uDataSize = (U32)sizeof(IFXU32Face);
    }
    else
    {
      m_pFace = new IFXGenFaceU16;
      m_uDataSize = (U32)sizeof(IFXU16Face);
    }
  }

  IFXFace* Get()
  {
    m_pFace->SetDataPtr(m_pData);
    return m_pFace;
  }

  IFXFace* Index(U32 uIndex)
  {
    m_pFace->SetDataPtr(m_pData + (uIndex*m_uStride));
    return m_pFace;
  }

  IFXFace* Next()
  {
    m_pFace->SetDataPtr(m_pData);
    m_pData += m_uStride;
    return m_pFace;
  }

  U8* IndexPtr(U32 uIndex)
  {
    return m_pData = m_pBaseData + (uIndex * m_uStride);
  }

  U8* GetPtr()
  {
    return m_pData;
  }

  IFXFaceIter& operator=(const IFXFaceIter& operand)
  {
    if(operand.m_uDataSize == sizeof(IFXU32Face))
    {
      Set32Bit(TRUE);
    }
    else
    {
      Set32Bit(FALSE);
    }
    m_pFace->Clone(*operand.m_pFace);
    m_pData = operand.m_pData;
    m_uStride = operand.m_uStride;
    m_uDataSize = operand.m_uDataSize;

    return *this;
  }

protected:
  IFXFace*  m_pFace;
};

class IFXLineIter : virtual public IFXIterator
{
public:

  IFXLineIter() : IFXIterator((U32)sizeof(IFXU32Line))
  {
    m_pLine =0;
    Set32Bit(TRUE);
  }

  ~IFXLineIter()
  {
    IFXDELETE(m_pLine);
  }

  void Set32Bit(BOOL b32)
  {
    IFXDELETE(m_pLine);
    if(b32)
    {
      m_pLine = new IFXGenLineU32;
      m_uDataSize = (U32)sizeof(IFXU32Line);
    }
    else
    {
      m_pLine = new IFXGenLineU16;
      m_uDataSize = (U32)sizeof(IFXU16Line);
    }
  }

  IFXLine* Get()
  {
    m_pLine->SetDataPtr(m_pData);
    return m_pLine;
  }

  IFXLine* Index(U32 uIndex)
  {
    m_pLine->SetDataPtr(m_pData + (uIndex*m_uStride));
    return m_pLine;
  }

  IFXLine* Next()
  {
    m_pLine->SetDataPtr(m_pData);
    m_pData += m_uStride;
    return m_pLine;
  }

  U8* IndexPtr(U32 uIndex)
  {
    return m_pData = m_pBaseData + (uIndex * m_uStride);
  }

  U8* GetPtr()
  {
    return m_pData;
  }

  IFXLineIter& operator=(const IFXLineIter& operand)
  {
    if(operand.m_uDataSize == (U32)sizeof(IFXU32Line))
    {
      Set32Bit(TRUE);
    }
    else
    {
      Set32Bit(FALSE);
    }
    m_pLine->Clone(*operand.m_pLine);
    m_pData = operand.m_pData;
    m_uStride = operand.m_uStride;
    m_uDataSize = operand.m_uDataSize;

    return *this;
  }

protected:
  IFXLine*  m_pLine;
};

 class IFXVertexIter : virtual public IFXIterator
{
public:

  IFXVertexIter() : IFXIterator(0) {}

  void* Get();

  void* Index(U32 uIndex) const;

  void* Next();

  void PointAt(U32 uIndex);

  void SetVertexAttributes(IFXVertexAttributes vaAttribs);

  void SetDataPtr(IFXenum eMeshAttribute, U8* pData);

  void SetDataStride(IFXenum eMeshAttribute, U32 uStride);

  U32  GetDataStride(IFXenum eMeshAttribute)
  {
    return m_puStride[eMeshAttribute];
  }

  IFXVertexAttributes GetAttributes() const { return m_vaAttribs; }

  U32 GetNumTextureLayers() const { return m_vaAttribs.m_uData.m_uNumTexCoordLayers; }

  IFXVector3* GetPosition() const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppData[IFX_MESH_POSITION]);
  }

  IFXVector3* GetIndexPosition(U32 uIndex) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppBaseData[IFX_MESH_POSITION] + uIndex * m_puStride[IFX_MESH_POSITION]);
  }

  IFXVector3* GetNormal() const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasNormals,
      "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppData[IFX_MESH_NORMAL]);
  }

  IFXVector3* GetIndexNormal(U32 uIndex) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasNormals,
      "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppBaseData[IFX_MESH_NORMAL] + uIndex * m_puStride[IFX_MESH_NORMAL]);
  }

  U32* GetColor(U32 uColorLayer=0) const
  {
    IFXASSERTBOX((m_vaAttribs.m_uData.m_bHasDiffuseColors) ||
      (m_vaAttribs.m_uData.m_bHasSpecularColors && uColorLayer),
      "Accessing non-valid vertex data!");
    IFXASSERTBOX(uColorLayer < 2, "Accessing non-valid vertex data!");

    return (U32*)(m_ppData[IFX_MESH_DIFFUSE_COLOR + uColorLayer]);
  }

  IFXVector3* GetIndexColor(U32 uIndex, U32 uColorLayer=0) const
  {
    IFXASSERTBOX((m_vaAttribs.m_uData.m_bHasDiffuseColors) ||
      (m_vaAttribs.m_uData.m_bHasSpecularColors && uColorLayer),
      "Accessing non-valid vertex data!");
    IFXASSERTBOX(uColorLayer < 2, "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppBaseData[IFX_MESH_DIFFUSE_COLOR + uColorLayer]
               + uIndex * m_puStride[IFX_MESH_DIFFUSE_COLOR + uColorLayer]);
  }

  F32* GetTexCoordV1(U32 uLayer = 0) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");
    IFXASSERTBOX( ValidTCAccess(1,m_vaAttribs,uLayer),
      "Accessing non-valid vertex data!");

    return (F32*)(m_ppData[IFX_MESH_TC0 + uLayer]);
  }

  IFXVector2* GetTexCoordV2(U32 uLayer = 0) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");
    IFXASSERTBOX( ValidTCAccess(2,m_vaAttribs,uLayer),
      "Accessing non-valid vertex data!");

    return (IFXVector2*)(m_ppData[IFX_MESH_TC0 + uLayer]);
  }

  IFXVector3* GetTexCoordV3(U32 uLayer = 0) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");
    IFXASSERTBOX( ValidTCAccess(3,m_vaAttribs,uLayer),
      "Accessing non-valid vertex data!");

    return (IFXVector3*)(m_ppData[IFX_MESH_TC0 + uLayer]);
  }

  IFXVector4* GetTexCoordV4(U32 uLayer = 0) const
  {
    IFXASSERTBOX( m_vaAttribs.m_uData.m_bHasPositions,
      "Accessing non-valid vertex data!");
    IFXASSERTBOX( ValidTCAccess(4,m_vaAttribs,uLayer),
      "Accessing non-valid vertex data!");

    return (IFXVector4*)(m_ppData[IFX_MESH_TC0 + uLayer]);
  }

  IFXVector2* GetTexCoord(U32 uLayer = 0) const
  {
    return GetTexCoordV2(uLayer);
  }

  IFXVector2* GetIndexTexCoord(U32 uIndex, U32 uLayer = 0) const
  {
    return (IFXVector2*)(m_ppBaseData[IFX_MESH_TC0 + uLayer] +
               uIndex * m_puStride[IFX_MESH_TC0 + uLayer]);
  }

  void Clone(IFXVertexIter* pIter)
  {
    *this = *pIter;
  }

protected:
  IFXVertexAttributes m_vaAttribs;

  U8* m_ppBaseData[IFX_MESH_FACE];
  U8* m_ppData[IFX_MESH_FACE];
  U32 m_puStride[IFX_MESH_FACE];
};

IFXINLINE void IFXVertexIter::SetDataPtr(IFXenum eMeshAttribute, U8* pData)
{
	IFXASSERTBOX(eMeshAttribute < IFX_MESH_FACE, "Invalid mesh attribute");
	if(eMeshAttribute < IFX_MESH_FACE)
	{
		m_ppBaseData[eMeshAttribute] = pData;
		m_ppData[eMeshAttribute] = pData;
	}
}

IFXINLINE void IFXVertexIter::SetDataStride(IFXenum eMeshAttribute, U32 uStride)
{
	IFXASSERTBOX(eMeshAttribute < IFX_MESH_FACE, "Invalid mesh attribute");
	if(eMeshAttribute < IFX_MESH_FACE)
	{
		m_puStride[eMeshAttribute] = uStride;
	}
}

IFXINLINE void IFXVertexIter::SetVertexAttributes(IFXVertexAttributes vaAttribs)
{
	m_vaAttribs = vaAttribs;
	U32 uStride = 0;

	if(m_vaAttribs.m_uData.m_bHasPositions)
	{
		uStride += (U32)sizeof(IFXVector3);
	}

	if(m_vaAttribs.m_uData.m_bHasNormals)
	{
		uStride += (U32)sizeof(IFXVector3);
	}

	if(m_vaAttribs.m_uData.m_bHasDiffuseColors)
	{
		uStride += (U32)sizeof(U32);
	}

	if(m_vaAttribs.m_uData.m_bHasSpecularColors)
	{
		uStride += (U32)sizeof(U32);
	}

	U32 i;
	for(i = 0; i < m_vaAttribs.m_uData.m_uNumTexCoordLayers; i++)
	{
		uStride += m_vaAttribs.GetTexCoordSize(i) * (U32)sizeof(F32);
	}

	SetStride(uStride);
}

IFXINLINE void* IFXVertexIter::Get()
{
	return (void*)m_ppData[IFX_MESH_POSITION];
}

IFXINLINE void* IFXVertexIter::Index(U32 uIndex) const
{
	return (void*)(m_ppData[IFX_MESH_POSITION] + uIndex*m_puStride[IFX_MESH_POSITION]);
}

IFXINLINE void* IFXVertexIter::Next()
{
	void* pRet = m_ppData[IFX_MESH_POSITION];

	U32 i;
	for(i = 0; i < IFX_MESH_FACE; i++)
	{
		m_ppData[i] += m_puStride[i];
	}

	return pRet;
}

IFXINLINE void IFXVertexIter::PointAt(U32 uIndex)
{
	U32 i;
	for(i=0; i < IFX_MESH_FACE; i++)
	{
		m_ppData[i] = m_ppBaseData[i] + uIndex*m_puStride[i];
	}
}

#endif

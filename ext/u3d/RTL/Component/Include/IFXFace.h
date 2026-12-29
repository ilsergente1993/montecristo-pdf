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

#ifndef IFX_FACE_H
#define IFX_FACE_H

#include "IFXDebug.h"

template<class INDEX>
class IFXFaceT
{
public:

  void IFXAPI Set(INDEX a, INDEX b, INDEX c)
  {
    m_pData[0] = a;
    m_pData[1] = b;
    m_pData[2] = c;
  }

  void IFXAPI SetA(INDEX a)
  {
    m_pData[0] = a;
  }

  void IFXAPI SetB(INDEX b)
  {
    m_pData[1] = b;
  }

  void IFXAPI SetC(INDEX c)
  {
    m_pData[2] = c;
  }

  void IFXAPI Set(U32 uIndex, INDEX uVal)
  {
    IFXASSERTBOX(uIndex < 3, "Face corner index out of range!");
    m_pData[uIndex] = uVal;
  }

  INDEX IFXAPI VertexA() const { return m_pData[0]; }

  INDEX IFXAPI VertexB() const { return m_pData[1]; }

  INDEX IFXAPI VertexC() const { return m_pData[2]; }

  INDEX IFXAPI Vertex(U32 uIndex) const
  {
    IFXASSERTBOX(uIndex < 3, "Face corner index out of range!");
    return m_pData[uIndex];
  }
protected:
  INDEX m_pData[3];
};
typedef IFXFaceT<U16> IFXU16Face;
typedef IFXFaceT<U32> IFXU32Face;

class IFXFace
{
public:
  IFXFace() {}
  virtual ~IFXFace() {}

  virtual void* IFXAPI GetDataPtr() const=0;

  virtual void IFXAPI SetDataPtr(void* pData)=0;

  virtual void IFXAPI Set(U32 a, U32 b, U32 c)=0;

  virtual void IFXAPI SetA(U32 a)=0;

  virtual void IFXAPI SetB(U32 b)=0;

  virtual void IFXAPI SetC(U32 c)=0;

  virtual void IFXAPI Set(U32 uIndex, U32 uVal)=0;

  virtual U32 IFXAPI VertexA() const=0;

  virtual U32 IFXAPI VertexB() const=0;

  virtual U32 IFXAPI VertexC() const=0;

  virtual U32 IFXAPI Vertex(U32 uIndex) const=0;

  const IFXFace& IFXAPI operator=(const IFXFace& operand);

  void IFXAPI Clone(const IFXFace& operand);
};

template <class INDEX>
class IFXGenFaceT : public IFXFace
{
public:
  IFXGenFaceT() {SetDataPtr(0);}
  virtual ~IFXGenFaceT() {}

  void* IFXAPI GetDataPtr() const
  {
    return (void*)m_pFace;
  }
  void IFXAPI SetDataPtr(void* pData)
  {
    m_pFace = (IFXFaceT<INDEX>*)pData;
  }
  void IFXAPI Set(U32 a, U32 b, U32 c)
  {
    m_pFace->Set((INDEX)a, (INDEX)b, (INDEX)c);
  }
  void IFXAPI SetA(U32 a)
  {
    m_pFace->SetA((INDEX)a);
  }
  void IFXAPI SetB(U32 b)
  {
    m_pFace->SetB((INDEX)b);
  }
  void IFXAPI SetC(U32 c)
  {
    m_pFace->SetC((INDEX)c);
  }

  void IFXAPI Set(U32 uIndex, U32 uVal)
  {
    m_pFace->Set(uIndex, (INDEX)uVal);
  }

  U32 IFXAPI VertexA() const
  {
    return (U32)m_pFace->VertexA();
  }
  U32 IFXAPI VertexB() const
  {
    return (U32)m_pFace->VertexB();
  }
  U32 IFXAPI VertexC() const
  {
    return (U32)m_pFace->VertexC();
  }

  U32 IFXAPI Vertex(U32 uIndex) const
  {
    return (U32)m_pFace->Vertex(uIndex);
  }

private:
  IFXFaceT<INDEX>* m_pFace;
};
typedef IFXGenFaceT<U16> IFXGenFaceU16;
typedef IFXGenFaceT<U32> IFXGenFaceU32;

IFXINLINE const IFXFace& IFXFace::operator=(const IFXFace& operand)
{
  Set(operand.VertexA(), operand.VertexB(), operand.VertexC());

  return *this;
}

IFXINLINE void IFXFace::Clone(const IFXFace& operand)
{
  SetDataPtr(operand.GetDataPtr());
}

#endif

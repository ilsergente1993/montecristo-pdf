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

#ifndef __IFXLINE_H__
#define __IFXLINE_H__

#include "IFXDebug.h"

template<class INDEX>
class IFXLineT
{
public:

	void IFXAPI Set(INDEX a, INDEX b)
	{
		m_pData[0] = a;
		m_pData[1] = b;
	}

	void IFXAPI SetA(INDEX a)
	{
		m_pData[0] = a;
	}

	void IFXAPI SetB(INDEX b)
	{
		m_pData[1] = b;
	}

	void IFXAPI SetAtIndex(U32 idx, INDEX val)
	{
		IFXASSERTBOX(idx < 2, "Line corner index out of range!");
		m_pData[idx] = val;
	}

	INDEX IFXAPI VertexA() const { return m_pData[0]; }

	INDEX IFXAPI VertexB() const { return m_pData[1]; }

	INDEX IFXAPI Vertex(U32 idx) const
	{
		IFXASSERTBOX(idx < 2, "Line corner index out of range!");
		return m_pData[idx];
	}
protected:
	INDEX m_pData[2];
};
typedef IFXLineT<U16> IFXU16Line;
typedef IFXLineT<U32> IFXU32Line;

class IFXLine
{
public:
	IFXLine() {}
	virtual ~IFXLine() {}

	virtual void* IFXAPI GetDataPtr() const=0;

	virtual void IFXAPI SetDataPtr(void* pData)=0;

	virtual void IFXAPI Set(U32 a, U32 b)=0;

	virtual void IFXAPI SetA(U32 a)=0;

	virtual void IFXAPI SetB(U32 b)=0;

	virtual void IFXAPI SetAtIndex(U32 idx, U32 val)=0;

	virtual U32 IFXAPI VertexA() const=0;

	virtual U32 IFXAPI VertexB() const=0;

	virtual U32 IFXAPI Vertex(U32 idx) const=0;

	const IFXLine& IFXAPI operator=(const IFXLine& operand);

	void IFXAPI Clone(const IFXLine& operand);
};

template <class INDEX>
class IFXGenLineT : public IFXLine
{
public:

	IFXGenLineT() {SetDataPtr(0);}
	virtual ~IFXGenLineT() {}

	void* IFXAPI GetDataPtr() const
	{
		return (void*)m_pLine;
	}

	void IFXAPI SetDataPtr(void* pData)
	{
		m_pLine = (IFXLineT<INDEX>*)pData;
	}

	void IFXAPI Set(U32 a, U32 b)
	{
		m_pLine->Set((INDEX)a, (INDEX)b );
	}

	void IFXAPI SetA(U32 a)
	{
		m_pLine->SetA((INDEX)a);
	}

	void IFXAPI SetB(U32 b)
	{
		m_pLine->SetB((INDEX)b);
	}

	void IFXAPI SetAtIndex(U32 idx, U32 val)
	{
		m_pLine->SetAtIndex(idx, (INDEX)val);
	}

	U32 IFXAPI VertexA() const
	{
		return (U32)m_pLine->VertexA();
	}

	U32 IFXAPI VertexB() const
	{
		return (U32)m_pLine->VertexB();
	}

	U32 IFXAPI Vertex(U32 idx) const
	{
		return (U32)m_pLine->Vertex(idx);
	}

private:
	IFXLineT<INDEX>* m_pLine;
};
typedef IFXGenLineT<U16> IFXGenLineU16;
typedef IFXGenLineT<U32> IFXGenLineU32;

IFXINLINE const IFXLine& IFXLine::operator=(const IFXLine& operand)
{
	Set(operand.VertexA(), operand.VertexB());

	return *this;
}

IFXINLINE void IFXLine::Clone(const IFXLine& operand)
{
	SetDataPtr(operand.GetDataPtr());
}

#endif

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

#ifndef __IFXVector3_h__
#define __IFXVector3_h__

#include "IFXDebug.h"
#include "IFXDataTypes.h"
#include "IFXString.h"
#include "IFXVector2.h"

class IFXVector3
{
public:

	IFXVector3(void)        { }

	IFXVector3(F32 x,F32 y,F32 z) { Set(x,y,z); }

	IFXVector3(const float *floats) { operator=(floats); }

	IFXVector3(const IFXVector3 &operand)
	{ operator=(operand); }

	IFXVector3(const IFXVector2 &operand)
	{ operator=(operand); }

	void      Reset(void);

	void      Set(F32 x,F32 y,F32 z);

	IFXVector3    &operator=(const F32 *floats);

	IFXVector3    &operator=(const IFXVector3 &operand);

	IFXVector3    &operator=(const IFXVector2 &operand);

	BOOL      operator==(const IFXVector3 &operand) const;

	BOOL      IsApproximately(const IFXVector3 &operand,
		F32 margin) const;

	F32       *Raw(void)            { return m_value; };

	const F32       *RawConst(void) const     { return m_value; };

	F32       &operator[](U32 n);

	F32       operator[](U32 n) const;

	F32       &Value(U32 index);

	F32       Value(U32 index) const;

	F32       &X(void)            { return m_value[0]; }

	F32       &Y(void)            { return m_value[1]; }

	F32       &Z(void)            { return m_value[2]; }

	F32       XC(void)  const       { return m_value[0]; }

	F32       YC(void)  const       { return m_value[1]; }

	F32       ZC(void)  const       { return m_value[2]; }

	BOOL      IsNonZero(void) const;

	BOOL      HasZeroComponent(void) const;

	IFXVector3    &Add(const IFXVector3 &operand);

	IFXVector3    &Add(const IFXVector3 &left,const IFXVector3 &right);

	IFXVector3    &AddScaled(const IFXVector3 &operand,F32 scalar);

	IFXVector3    &Subtract(const IFXVector3 &operand);

	IFXVector3    &Subtract(const IFXVector3 &left,
		const IFXVector3 &right);

	IFXVector3    &Multiply(const IFXVector3 &operand);

	IFXVector3    &Multiply(const IFXVector3 &left,
		const IFXVector3 &right);

	IFXVector3    &Divide(const IFXVector3 &operand);

	IFXVector3    &Divide(const IFXVector3 &left,const IFXVector3 &right);

	IFXVector3    &Scale(F32 scalar);

	IFXVector3    &Rescale(F32 magnitude);

	IFXVector3    &Negate(void);

	IFXVector3    &Reciprocate(void);

	IFXVector3    &Invert(void)         { return Negate(); };

	F32       DotProduct(const IFXVector3 &operand) const;

	static  F32       DotProduct(const IFXVector3 &left,
		const IFXVector3 &right);

	IFXVector3    &CrossProduct(const IFXVector3 &left,
		const IFXVector3 &right);

	IFXVector3    &Normalize(void);

	IFXVector3    &SafeNormalize(void);

	F32       CalcMagnitude(void) const;

	F32       CalcMagnitudeSquared(void) const;

	F32       CalcDistanceFrom(const IFXVector3 &operand) const;

	F32       CalcDistanceSquaredFrom(const IFXVector3 &operand)const;

	F32       CalcCosAngleFrom(const IFXVector3 &operand)const;

	F32       CalcCosAngleSquaredFrom(const IFXVector3 &operand)const;

	void      Interpolate(F32 t,const IFXVector3 &from,
		const IFXVector3 &to);

	IFXString   Out(BOOL verbose=false) const;

private:
	F32       m_value[3];
};

IFXINLINE void IFXVector3::Reset(void)
{
	m_value[0]=0.0f;
	m_value[1]=0.0f;
	m_value[2]=0.0f;
}

IFXINLINE void IFXVector3::Set(F32 x,F32 y,F32 z)
{
	m_value[0]=x;
	m_value[1]=y;
	m_value[2]=z;
}

IFXINLINE F32 &IFXVector3::operator[](U32 n)
{
	IFXASSERT(n<3);
	return m_value[n];
}
IFXINLINE F32 IFXVector3::operator[](U32 n) const
{
	IFXASSERT(n<3);
	return m_value[n];
}

IFXINLINE F32 &IFXVector3::Value(U32 index)
{
	IFXASSERT(index<3);
	return m_value[index];
}
IFXINLINE F32 IFXVector3::Value(U32 index) const
{
	IFXASSERT(index<3);
	return m_value[index];
}

IFXINLINE BOOL IFXVector3::IsNonZero(void) const
{
	return (m_value[0]!=0.0f || m_value[1]!=0.0f || m_value[2]!=0.0f);
}

IFXINLINE BOOL IFXVector3::HasZeroComponent(void) const
{
	return (m_value[0]==0.0f || m_value[1]==0.0f || m_value[2]==0.0f);
}

IFXINLINE IFXVector3 &IFXVector3::operator=(const F32 *floats)
{

	m_value[0]=floats[0];
	m_value[1]=floats[1];
	m_value[2]=floats[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::operator=(const IFXVector3 &operand)
{
	m_value[0]=operand.m_value[0];
	m_value[1]=operand.m_value[1];
	m_value[2]=operand.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::operator=(const IFXVector2 &operand)
{
	m_value[0]=operand.RawConst()[0];
	m_value[1]=operand.RawConst()[1];
	m_value[2]=0.0f;

	return *this;
}

IFXINLINE BOOL IFXVector3::operator==(const IFXVector3 &operand) const
{

	if( m_value[0] != operand.m_value[0]
	|| m_value[1] != operand.m_value[1]
	|| m_value[2] != operand.m_value[2] )
		return false;

	return true;
}

IFXINLINE BOOL IFXVector3::IsApproximately(
	IFXVector3 const &operand,
	F32 margin) const
{
	BOOL res = FALSE;

	if( fabs(m_value[0]-operand.m_value[0])<margin &&
		fabs(m_value[1]-operand.m_value[1])<margin &&
		fabs(m_value[2]-operand.m_value[2])<margin )
	{
		res = TRUE;
	}
	else
	{
		res = FALSE;
	}

	return res;
}

IFXINLINE IFXVector3 &IFXVector3::Add(const IFXVector3 &operand)
{
	m_value[0]+=operand.m_value[0];
	m_value[1]+=operand.m_value[1];
	m_value[2]+=operand.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Add(const IFXVector3 &left,
									  const IFXVector3 &right)
{
	m_value[0]=left.m_value[0]+right.m_value[0];
	m_value[1]=left.m_value[1]+right.m_value[1];
	m_value[2]=left.m_value[2]+right.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::AddScaled(const IFXVector3 &operand,
											F32 scalar)
{
	m_value[0]+=operand.m_value[0]*scalar;
	m_value[1]+=operand.m_value[1]*scalar;
	m_value[2]+=operand.m_value[2]*scalar;

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Subtract(const IFXVector3 &operand)
{
	m_value[0]-=operand.m_value[0];
	m_value[1]-=operand.m_value[1];
	m_value[2]-=operand.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Subtract(const IFXVector3 &left,
										   const IFXVector3 &right)
{
	m_value[0]=left.m_value[0]-right.m_value[0];
	m_value[1]=left.m_value[1]-right.m_value[1];
	m_value[2]=left.m_value[2]-right.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Multiply(const IFXVector3 &operand)
{
	m_value[0]*=operand.m_value[0];
	m_value[1]*=operand.m_value[1];
	m_value[2]*=operand.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Multiply(const IFXVector3 &left,
										   const IFXVector3 &right)
{
	m_value[0]=left.m_value[0]*right.m_value[0];
	m_value[1]=left.m_value[1]*right.m_value[1];
	m_value[2]=left.m_value[2]*right.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Divide(const IFXVector3 &operand)
{
	IFXASSERT(!operand.HasZeroComponent());

	if(operand.m_value[0]!=0.0f)
		m_value[0]/=operand.m_value[0];
	if(operand.m_value[1]!=0.0f)
		m_value[1]/=operand.m_value[1];
	if(operand.m_value[2]!=0.0f)
		m_value[2]/=operand.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Divide(const IFXVector3 &left,
										 const IFXVector3 &right)
{
	IFXASSERT(!right.HasZeroComponent());

	if(right.m_value[0]!=0.0f)
		m_value[0]=left.m_value[0]/right.m_value[0];
	if(right.m_value[1]!=0.0f)
		m_value[1]=left.m_value[1]/right.m_value[1];
	if(right.m_value[2]!=0.0f)
		m_value[2]=left.m_value[2]/right.m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::CrossProduct(const IFXVector3 &left,
											   const IFXVector3 &right)
{
	IFXASSERT(this!=&left);
	IFXASSERT(this!=&right);
	m_value[0]= left.m_value[1]*right.m_value[2]-
		left.m_value[2]*right.m_value[1];
	m_value[1]= left.m_value[2]*right.m_value[0]-
		left.m_value[0]*right.m_value[2];
	m_value[2]= left.m_value[0]*right.m_value[1]-
		left.m_value[1]*right.m_value[0];

	return *this;
}

IFXINLINE F32 IFXVector3::DotProduct(const IFXVector3 &left,
									 const IFXVector3 &right)
{
	return  left.m_value[0]*right.m_value[0]+
		left.m_value[1]*right.m_value[1]+
		left.m_value[2]*right.m_value[2];
}

IFXINLINE F32 IFXVector3::DotProduct(const IFXVector3 &operand) const
{
	return  m_value[0]*operand.m_value[0]+
		m_value[1]*operand.m_value[1]+
		m_value[2]*operand.m_value[2];
}

IFXINLINE IFXVector3 &IFXVector3::Scale(F32 scalar)
{
	m_value[0]*=scalar;
	m_value[1]*=scalar;
	m_value[2]*=scalar;

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Negate(void)
{
	m_value[0]= -m_value[0];
	m_value[1]= -m_value[1];
	m_value[2]= -m_value[2];

	return *this;
}

IFXINLINE IFXVector3 &IFXVector3::Reciprocate(void)
{
	m_value[0]= (m_value[0]==0.0f)? 0.0f: 1.0f/m_value[0];
	m_value[1]= (m_value[1]==0.0f)? 0.0f: 1.0f/m_value[1];
	m_value[2]= (m_value[2]==0.0f)? 0.0f: 1.0f/m_value[2];

	return *this;
}

IFXINLINE F32 IFXVector3::CalcMagnitude(void) const
{
#if FALSE
	return ifxFastMagnitude(m_value);
#else
	return sqrtf(m_value[0]*m_value[0]+
		m_value[1]*m_value[1]+
		m_value[2]*m_value[2]);
#endif
}

IFXINLINE F32 IFXVector3::CalcMagnitudeSquared(void) const
{
	return m_value[0]*m_value[0]+m_value[1]*m_value[1]+m_value[2]*m_value[2];
}

IFXINLINE F32 IFXVector3::CalcDistanceFrom(
	const IFXVector3 &operand) const
{
	return sqrtf(CalcDistanceSquaredFrom(operand));
}

IFXINLINE F32 IFXVector3::CalcDistanceSquaredFrom(
	const IFXVector3 &operand) const
{
	F32 part=m_value[0]-operand.m_value[0];
	F32 sum=part*part;

	part=m_value[1]-operand.m_value[1];
	sum+=part*part;

	part=m_value[2]-operand.m_value[2];
	return sum+part*part;
}

IFXINLINE F32 IFXVector3::CalcCosAngleFrom(const IFXVector3 &operand) const
{
	return sqrtf(CalcCosAngleSquaredFrom(operand));
}

IFXINLINE F32 IFXVector3::CalcCosAngleSquaredFrom(
	const IFXVector3 &operand) const
{
	IFXASSERT(IsNonZero());
	IFXASSERT(operand.IsNonZero());

	F32 dot=DotProduct(operand);
	return ( (dot*dot) /
		(CalcMagnitudeSquared()*operand.CalcMagnitudeSquared()) );
}

IFXINLINE IFXVector3 &IFXVector3::Normalize(void)
{
	IFXASSERT(IsNonZero());
	return Scale(1.0f/CalcMagnitude());
}

IFXINLINE IFXVector3 &IFXVector3::SafeNormalize(void)
{
	F32 fMag = CalcMagnitude();
	if(fMag)
		return Scale(1.0f / fMag);
	else
		return (*this);
}

IFXINLINE IFXVector3 &IFXVector3::Rescale(F32 magnitude)
{
	IFXASSERT(IsNonZero());
	return Scale(magnitude/CalcMagnitude());
}

#endif

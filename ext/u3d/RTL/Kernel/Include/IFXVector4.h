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

#ifndef IFXVector4_h
#define IFXVector4_h

#include "IFXDebug.h"
#include "IFXDataTypes.h"
#include "IFXVector3.h"

class IFXVector4
{
public:

	IFXVector4(void)          { }

	IFXVector4(F32 r,F32 g,F32 b)   { Set(r,g,b); }

	IFXVector4(F32 r,F32 g,F32 b,F32 a) { Set(r,g,b,a); }

	IFXVector4(const F32 *floats)   { operator=(floats); }

	IFXVector4(const IFXVector4 &operand) {operator=(operand);}

	IFXVector4(const IFXVector3 &operand) {operator=(operand);}

	IFXVector4  &operator=(const F32 *floats);

	IFXVector4  &operator=(const IFXVector4 &operand);

	IFXVector4  &operator=(const IFXVector3 &operand);

	operator IFXVector3&(void) { return *(IFXVector3*)this; }

	BOOL    operator==(const IFXVector4& operand) const;

	BOOL    operator!=(const IFXVector4& operand) const;

	BOOL    NearlyEquals(const IFXVector4& operand,F32 margin) const;

	void    Reset(void);

	void    Set(F32 r, F32 g, F32 b, F32 a=1.0f);

	void    Set3(F32 r,F32 g,F32 b);

	F32     *Raw(void)              { return m_value; }

	const F32     *RawConst(void) const       { return m_value; }

	F32     &operator[](U32 n);

	F32     operator[](U32 n) const;

	F32&    Value(U32 index);

	F32     Value(U32 index) const;

	F32&    R(void)               { return m_value[0]; }

	F32&    G(void)               { return m_value[1]; }

	F32&    B(void)               { return m_value[2]; }

	F32&    A(void)               { return m_value[3]; }

	F32&    X(void)               { return m_value[0]; }

	F32&    Y(void)               { return m_value[1]; }

	F32&    Z(void)               { return m_value[2]; }

	F32&    H(void)               { return m_value[3]; }

	F32&    U(void)               { return m_value[0]; }

	F32&    V(void)               { return m_value[1]; }

	F32&    W(void)               { return m_value[2]; }

	F32&    T(void)               { return m_value[3]; }

	F32     R(void) const           { return m_value[0]; }

	F32     G(void) const           { return m_value[1]; }

	F32     B(void) const           { return m_value[2]; }

	F32     A(void) const           { return m_value[3]; }

	F32     X(void) const           { return m_value[0]; }

	F32     Y(void) const           { return m_value[1]; }

	F32     Z(void) const           { return m_value[2]; }

	F32     H(void) const           { return m_value[3]; }

	F32     U(void) const           { return m_value[0]; }

	F32     V(void) const           { return m_value[1]; }

	F32     W(void) const           { return m_value[2]; }

	F32     T(void) const           { return m_value[3]; }

	F32&    Radius(void)            { return m_value[3]; }

	F32     Radius(void) const          { return m_value[3]; }

	IFXVector4  &Add(const IFXVector4& right);

	IFXVector4  &Add(const IFXVector4& left, const IFXVector4& right);

	IFXVector4  &Subtract(const IFXVector4& right);

	IFXVector4  &Subtract(const IFXVector4& left, const IFXVector4& right);

	IFXVector4  &Multiply(const IFXVector4& right);

	IFXVector4  &Multiply(const IFXVector4& left, const IFXVector4& right);

	IFXVector4  &Scale(F32 scalar);

	IFXVector4  &Scale3(const F32 fScale);

	IFXVector4  &Min(const IFXVector4& operand);

	IFXVector4  &Min(const F32* floats);

	IFXVector4  &Max(const IFXVector4& operand);

	IFXVector4  &Max(const F32* floats);

	F32     DotProduct3(const IFXVector4 &operand) const;

	IFXVector4  &CrossProduct3(const IFXVector4 &left,
		const IFXVector4 &right);

	F32     CalcMagnitude3(void) const;

	F32     CalcMagnitudeSquared3(void) const;

	IFXVector4  &Normalize3(void);

	F32     CalcDistanceFrom(const IFXVector4 &operand) const;

	void    IncorporateSphere(const IFXVector4 &bound);

	void    IncorporateSphere(const IFXVector4 *pBound);

    U32     GetRGBA() const;

    U32     GetBGRA() const;

	void    BGR();

	IFXString Out(BOOL verbose=false) const;

private:
	F32 m_value[4];
};

IFXINLINE IFXVector4 &IFXVector4::operator=(const F32 *floats)
{

	m_value[0]=floats[0];
	m_value[1]=floats[1];
	m_value[2]=floats[2];
	m_value[3]=floats[3];
	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::operator=(const IFXVector3 &operand)
{
	const F32 *v=operand.RawConst();
	m_value[0]=v[0];
	m_value[1]=v[1];
	m_value[2]=v[2];
	m_value[3]=1.0f;
	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::operator=(const IFXVector4 &operand)
{
	m_value[0]=operand.m_value[0];
	m_value[1]=operand.m_value[1];
	m_value[2]=operand.m_value[2];
	m_value[3]=operand.m_value[3];
	return *this;
}

IFXINLINE BOOL IFXVector4::operator==(const IFXVector4 &operand) const
{

	if( m_value[0] != operand.m_value[0]
	|| m_value[1] != operand.m_value[1]
	|| m_value[2] != operand.m_value[2]
	|| m_value[3] != operand.m_value[3] )
		return false;

	return true;

}

IFXINLINE BOOL IFXVector4::operator!=(const IFXVector4 &operand) const
{
	return !(*this==operand);
}

IFXINLINE BOOL IFXVector4::NearlyEquals(const IFXVector4& operand,
										F32 margin) const
{
	return (fabs(m_value[0]-operand.m_value[0])<margin &&
		fabs(m_value[1]-operand.m_value[1])<margin &&
		fabs(m_value[2]-operand.m_value[2])<margin);
}

IFXINLINE void IFXVector4::Reset(void)
{
	m_value[0] = 0.0f;
	m_value[1] = 0.0f;
	m_value[2] = 0.0f;
	m_value[3] = 1.0f;
}

IFXINLINE void IFXVector4::Set(F32 r,F32 g,F32 b,F32 a)
{
	m_value[0] = r;
	m_value[1] = g;
	m_value[2] = b;
	m_value[3] = a;
}

IFXINLINE void IFXVector4::Set3(F32 r,F32 g,F32 b)
{
	m_value[0] = r;
	m_value[1] = g;
	m_value[2] = b;
}

IFXINLINE F32& IFXVector4::Value(U32 index)
{
	IFXASSERT(index < 4);
	return m_value[index];
}

IFXINLINE IFXVector4 &IFXVector4::Multiply(const IFXVector4& right)
{
	m_value[0] *= right.m_value[0];
	m_value[1] *= right.m_value[1];
	m_value[2] *= right.m_value[2];
	m_value[3] *= right.m_value[3];

	return *this;
}

IFXINLINE F32 &IFXVector4::operator[](U32 n)
{
	IFXASSERT(n<4);
	return m_value[n];
}

IFXINLINE F32 IFXVector4::operator[](U32 n) const
{
	IFXASSERT(n<4);
	return m_value[n];
}

IFXINLINE IFXVector4 &IFXVector4::Multiply(const IFXVector4& left,
										   const IFXVector4& right)
{
	m_value[0] = left.m_value[0] * right.m_value[0];
	m_value[1] = left.m_value[1] * right.m_value[1];
	m_value[2] = left.m_value[2] * right.m_value[2];
	m_value[3] = left.m_value[3] * right.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Add(const IFXVector4& right)
{
	m_value[0] += right.m_value[0];
	m_value[1] += right.m_value[1];
	m_value[2] += right.m_value[2];
	m_value[3] += right.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Add(const IFXVector4& left,
									  const IFXVector4& right)
{
	m_value[0] = left.m_value[0] + right.m_value[0];
	m_value[1] = left.m_value[1] + right.m_value[1];
	m_value[2] = left.m_value[2] + right.m_value[2];
	m_value[3] = left.m_value[3] + right.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Min(const IFXVector4& operand)
{
	if(operand.m_value[0] < m_value[0]) m_value[0] = operand.m_value[0];
	if(operand.m_value[1] < m_value[1]) m_value[1] = operand.m_value[1];
	if(operand.m_value[2] < m_value[2]) m_value[2] = operand.m_value[2];
	if(operand.m_value[3] < m_value[3]) m_value[3] = operand.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Min(const F32* floats)
{
	if(floats[0] < m_value[0]) m_value[0] = floats[0];
	if(floats[1] < m_value[1]) m_value[1] = floats[1];
	if(floats[2] < m_value[2]) m_value[2] = floats[2];
	if(floats[3] < m_value[3]) m_value[3] = floats[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Max(const IFXVector4& operand)
{
	if(operand.m_value[0] > m_value[0]) m_value[0] = operand.m_value[0];
	if(operand.m_value[1] > m_value[1]) m_value[1] = operand.m_value[1];
	if(operand.m_value[2] > m_value[2]) m_value[2] = operand.m_value[2];
	if(operand.m_value[3] > m_value[3]) m_value[3] = operand.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Max(const F32* floats)
{
	if(floats[0] > m_value[0]) m_value[0] = floats[0];
	if(floats[1] > m_value[1]) m_value[1] = floats[1];
	if(floats[2] > m_value[2]) m_value[2] = floats[2];
	if(floats[3] > m_value[3]) m_value[3] = floats[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Subtract(const IFXVector4& right)
{
	m_value[0] -= right.m_value[0];
	m_value[1] -= right.m_value[1];
	m_value[2] -= right.m_value[2];
	m_value[3] -= right.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Subtract(const IFXVector4& left,
										   const IFXVector4& right)
{
	m_value[0] = left.m_value[0] - right.m_value[0];
	m_value[1] = left.m_value[1] - right.m_value[1];
	m_value[2] = left.m_value[2] - right.m_value[2];
	m_value[3] = left.m_value[3] - right.m_value[3];

	return *this;
}

IFXINLINE IFXVector4 &IFXVector4::Scale3(const F32 fScale)
{
	m_value[0] *= fScale;
	m_value[1] *= fScale;
	m_value[2] *= fScale;

	return *this;
}

IFXINLINE F32 IFXVector4::DotProduct3(const IFXVector4 &operand) const
{
	IFXVector3 left=RawConst(),right=operand.RawConst();
	return left.DotProduct(right);
}

IFXINLINE F32 IFXVector4::CalcDistanceFrom(const IFXVector4 &operand) const
{
	IFXVector3 left=RawConst(),right=operand.RawConst();
	return left.CalcDistanceFrom(right);
}

IFXINLINE IFXVector4 &IFXVector4::CrossProduct3(const IFXVector4 &left,
												const IFXVector4 &right)
{
	IFXVector3 result,left3=left.RawConst(),right3=right.RawConst();
	result.CrossProduct(left3,right3);
	operator=(result.RawConst());
	return *this;
}

IFXINLINE F32 IFXVector4::CalcMagnitude3(void) const
{
	IFXVector3 vector=m_value;
	return vector.CalcMagnitude();
}

IFXINLINE F32 IFXVector4::CalcMagnitudeSquared3(void) const
{
	IFXVector3 vector=m_value;
	return vector.CalcMagnitudeSquared();
}

IFXINLINE IFXVector4 &IFXVector4::Normalize3(void)
{
	IFXVector3 vector=m_value;
	if(vector.IsNonZero())
		return Scale3(1.0f/vector.CalcMagnitude());

	m_value[0]=0.0f;
	m_value[1]=0.0f;
	m_value[2]=0.0f;
	return *this;
}

IFXINLINE F32 IFXVector4::Value(U32 index) const
{
	IFXASSERT(index < 4);
	return m_value[index];
}

IFXINLINE U32 IFXVector4::GetRGBA() const
{
	F32 v0 = m_value[0];
	F32 v1 = m_value[1];
	F32 v2 = m_value[2];
	F32 v3 = m_value[3];

	v0 = IFXMAX( v0, 0.0f );
	v0 = IFXMIN( v0, 1.0f );
	v1 = IFXMAX( v1, 0.0f );
	v1 = IFXMIN( v1, 1.0f );
	v2 = IFXMAX( v2, 0.0f );
	v2 = IFXMIN( v2, 1.0f );
	v3 = IFXMAX( v3, 0.0f );
	v3 = IFXMIN( v3, 1.0f );

	return SET_ENDIAN32(((U32)(v3*255) << 24) | ((U32)(v2*255) << 16) |
						((U32)(v1*255) <<  8) | ((U32)(v0*255) ) );
}

IFXINLINE U32 IFXVector4::GetBGRA() const
{
	F32 v0 = m_value[0];
	F32 v1 = m_value[1];
	F32 v2 = m_value[2];
	F32 v3 = m_value[3];

	v0 = IFXMAX( v0, 0.0f );
	v0 = IFXMIN( v0, 1.0f );
	v1 = IFXMAX( v1, 0.0f );
	v1 = IFXMIN( v1, 1.0f );
	v2 = IFXMAX( v2, 0.0f );
	v2 = IFXMIN( v2, 1.0f );
	v3 = IFXMAX( v3, 0.0f );
	v3 = IFXMIN( v3, 1.0f );

	return SET_ENDIAN32(((U32)(v3*255) << 24) | ((U32)(v0*255) << 16) |
						((U32)(v1*255) <<  8) | ((U32)(v2*255) ) );
}

IFXINLINE void IFXVector4::BGR()
{
	F32 temp = m_value[0];
	m_value[0] = m_value[2];
	m_value[2] = temp;
}

IFXINLINE IFXVector4 &IFXVector4::Scale(F32 scalar)
{
	m_value[0]*=scalar;
	m_value[1]*=scalar;
	m_value[2]*=scalar;
	m_value[3]*=scalar;

	return *this;
}

#endif

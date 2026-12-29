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

#ifndef __IFXMatrix4x4_h__
#define __IFXMatrix4x4_h__

#include "IFXDataTypes.h"
#include "IFXResult.h"
#include "IFXVector4.h"
#include <memory.h>

enum IFXAxisID {IFX_X_AXIS,IFX_Y_AXIS,IFX_Z_AXIS};

class IFXQuaternion;

#define IFXNEARZERO (1e-36f)

class IFXMatrix4x4
{
public:

	IFXMatrix4x4(void)
	{   }

	IFXMatrix4x4(const F32 *pFloats) { operator=(pFloats); }

	IFXMatrix4x4(const IFXMatrix4x4 &operand) { operator=(operand); }

	IFXMatrix4x4(const IFXQuaternion &quat) { ResetNonRotation(); operator=(quat); }

	IFXMatrix4x4(const IFXVector3 &x,const IFXVector3 &y, const IFXVector3 &z,const IFXVector3 &t) { ResetNonRotation(); Set(x,y,z,t); }

	IFXMatrix4x4  &Set(const IFXVector3 &x,const IFXVector3 &y, const IFXVector3 &z,const IFXVector3 &t);

	IFXMatrix4x4  &operator=(const F32 *pFloats);

	IFXMatrix4x4  &operator=(const IFXMatrix4x4 &operand);

	IFXMatrix4x4  &operator=(const IFXQuaternion &quat);

	IFXMatrix4x4  &CopyMatrix(const F32 ppFloats[4][4]);

	BOOL      operator==(const IFXMatrix4x4 &operand) const;

	void      Reset(void)         { MakeIdentity(); }

	IFXMatrix4x4  &MakeIdentity(void);

	IFXMatrix4x4  &MakeTensor(const IFXVector3 &left, const IFXVector3 &right);

	void      ResetNonRotation(void) { ResetTranslation(); ResetBottom(); }

	void      ResetTranslation(void);

	void      ResetBottom(void);

	F32       *Raw(void)          { return m_data; };

	const F32       *RawConst(void) const   { return m_data; };

	F32       &operator[](int n)      { return m_data[n]; };

	void      SetTranslation(const IFXVector3 &vector)
	{
		const F32 *v=vector.RawConst();
		m_data[12]=v[0];
		m_data[13]=v[1];
		m_data[14]=v[2];
	}

	const IFXVector3    &TranslationConst(void) const { return (const IFXVector3&)m_data[12]; }

	IFXMatrix4x4  &Translate3x4(const IFXVector3 &vector);

	IFXMatrix4x4  &Rotate3x4(F32 radians,IFXAxisID axis);

	IFXMatrix4x4  &Scale3x4(const IFXVector3 &vector);

	IFXMatrix4x4  &Scale(const IFXVector3 &vector);
	BOOL            NegativelyScaled();

	IFXMatrix4x4  &Multiply3x4(const IFXMatrix4x4 &left, const IFXMatrix4x4 &right);

	IFXMatrix4x4  &Multiply(const IFXMatrix4x4 &left, const IFXMatrix4x4 &right);

	IFXRESULT   Invert3x4(const IFXMatrix4x4 &operand);

	IFXRESULT   Invert(const IFXMatrix4x4 &operand);

	F32       CalcDeterminant(void) const;

	F32       CalcDeterminant3x3(void) const;

	static  F32       CalcDeterminant3x3(F32 a1,F32 a2,F32 a3,F32 b1,F32 b2,F32 b3,F32 c1,F32 c2,F32 c3);

	void      TransformVector(const IFXVector3 &source, IFXVector3 &result) const;

	void      RotateVector(const IFXVector3 &source, IFXVector3 &result) const;

	void      ProjectVector(const IFXVector3 &source, IFXVector3 &result) const;

#if FALSE

	void      ExtractScale(IFXVector3 &scale, IFXQuaternion &pResult) const;
#endif

	IFXRESULT   Decompose(IFXVector3 &translation, IFXMatrix4x4 &rotation, IFXVector3 &scale) const;

	IFXRESULT   CalcTRS(IFXVector3 *pTranslation, IFXQuaternion *pRotation,IFXVector3 *pScale) const;

	void      CalcAxisScale(IFXVector3 &scale) const;

	void      Transpose();

	void            RotateAxis(const IFXVector4& axis, const F32 angle);

	const           IFXVector4 operator*( IFXVector4& v4 ) const
	{
		IFXVector4 res;
		F32 x = v4.X();
		F32 y = v4.Y();
		F32 z = v4.Z();
		F32 h = v4.H();

		res[0] = m_data[0]*x + m_data[4]*y + m_data[8]*z + m_data[12]*h;
		res[1] = m_data[1]*x + m_data[5]*y + m_data[9]*z + m_data[13]*h;
		res[2] = m_data[2]*x + m_data[6]*y + m_data[10]*z + m_data[14]*h;
		res[3] = m_data[3]*x + m_data[7]*y + m_data[11]*z + m_data[15]*h;

		return res;
	}

protected:
	F32       m_data[16];
};

IFXINLINE void IFXMatrix4x4::ResetTranslation(void)
{
	m_data[12]=0.0f;
	m_data[13]=0.0f;
	m_data[14]=0.0f;
}

IFXINLINE void IFXMatrix4x4::ResetBottom(void)
{
	m_data[3]=0.0f;
	m_data[7]=0.0f;
	m_data[11]=0.0f;
	m_data[15]=1.0f;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::MakeTensor(const IFXVector3 &left,
												 const IFXVector3 &right)
{

	const F32 *v1=left.RawConst();
	const F32 *v2=right.RawConst();

	m_data[0]=  v1[0]*v2[0];
	m_data[1]=  v1[1]*v2[0];
	m_data[2]=  v1[2]*v2[0];
	m_data[4]=  v1[0]*v2[1];
	m_data[5]=  v1[1]*v2[1];
	m_data[6]=  v1[2]*v2[1];
	m_data[8]=  v1[0]*v2[2];
	m_data[9]=  v1[1]*v2[2];
	m_data[10]= v1[2]*v2[2];
	ResetNonRotation();
	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::operator=(const F32 *pFloats)
{
	memcpy(m_data, pFloats, 16*sizeof(F32));
	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::CopyMatrix(const F32 ppFloats[4][4])
{
	memcpy(m_data, ppFloats, 16*sizeof(F32));
	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::operator=(const IFXMatrix4x4 &operand)
{
	memcpy(m_data, operand.m_data, 16*sizeof(F32));
	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::Set(const IFXVector3 &x, const IFXVector3 &y, const IFXVector3 &z, const IFXVector3 &t)
{
	const F32 *v=x.RawConst();
	m_data[0 ]=v[0];
	m_data[1 ]=v[1];
	m_data[2 ]=v[2];

	v=y.RawConst();
	m_data[4 ]=v[0];
	m_data[5 ]=v[1];
	m_data[6 ]=v[2];

	v=z.RawConst();
	m_data[8 ]=v[0];
	m_data[9 ]=v[1];
	m_data[10]=v[2];

	v=t.RawConst();
	m_data[12]=v[0];
	m_data[13]=v[1];
	m_data[14]=v[2];

	return *this;
}

IFXINLINE BOOL IFXMatrix4x4::operator==(const IFXMatrix4x4 &operand) const
{

	U32 i;
	for (i=0; i<16; i++)
		if (m_data[i] != operand.m_data[i])
			return false;
	return true;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::Translate3x4(const IFXVector3 &vector)
{
	IFXVector3 result;
	const F32 *v=result.RawConst();

	RotateVector(vector,result);

	m_data[12]+=v[0];
	m_data[13]+=v[1];
	m_data[14]+=v[2];

	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::Rotate3x4(F32 radians,IFXAxisID axis)
{

	F32 sina=IFXSIN(radians);
	F32 cosa=IFXCOS(radians);
	F32 b,c;

	static const int index[3][2]={{4,8},{8,0},{0,4}};
#if TRUE

	const int &x1=index[axis][0];
	const int &x2=index[axis][1];

	int y;
	for(y=0;y<3;y++)
	{
		b=m_data[y+x1];
		c=m_data[y+x2];

		m_data[y+x1]=c*sina+b*cosa;
		m_data[y+x2]=c*cosa-b*sina;
	}
#else

	U32 x1=index[axis][0];
	U32 x2=index[axis][1];

	b=m_data[x1];
	c=m_data[x2];
	m_data[x1++]=c*sina+b*cosa;
	m_data[x2++]=c*cosa-b*sina;

	b=m_data[x1];
	c=m_data[x2];
	m_data[x1++]=c*sina+b*cosa;
	m_data[x2++]=c*cosa-b*sina;

	b=m_data[x1];
	c=m_data[x2];
	m_data[x1++]=c*sina+b*cosa;
	m_data[x2++]=c*cosa-b*sina;

	b=m_data[x1];
	c=m_data[x2];
	m_data[x1++]=c*sina+b*cosa;
	m_data[x2++]=c*cosa-b*sina;
#endif

	return *this;
}

IFXINLINE IFXMatrix4x4 &IFXMatrix4x4::Scale3x4(const IFXVector3 &vector)
{
	const F32 *v=vector.RawConst();

	m_data[0]*=v[0];
	m_data[1]*=v[0];
	m_data[2]*=v[0];

	m_data[4]*=v[1];
	m_data[5]*=v[1];
	m_data[6]*=v[1];

	m_data[8]*=v[2];
	m_data[9]*=v[2];
	m_data[10]*=v[2];

	return *this;
}

IFXINLINE BOOL IFXMatrix4x4::NegativelyScaled()
{

	return (((m_data[1]*m_data[6]-m_data[2]*m_data[5])*m_data[8]
	+(m_data[2]*m_data[4]-m_data[0]*m_data[6])*m_data[9]
	+(m_data[0]*m_data[5]-m_data[1]*m_data[4])*m_data[10]) < 0.0);
}

IFXINLINE void IFXMatrix4x4::TransformVector(const IFXVector3 &source,
											 IFXVector3 &result) const
{
	const F32 *in=source.RawConst();
	F32 *out=result.Raw();
	IFXASSERT(in!=out);

	out[0]=in[0]*m_data[0]+in[1]*m_data[4]+in[2]*m_data[8]+m_data[12];
	out[1]=in[0]*m_data[1]+in[1]*m_data[5]+in[2]*m_data[9]+m_data[13];
	out[2]=in[0]*m_data[2]+in[1]*m_data[6]+in[2]*m_data[10]+m_data[14];
}

IFXINLINE void IFXMatrix4x4::ProjectVector(const IFXVector3 &source,
										   IFXVector3 &result) const
{
	const F32 *in=source.RawConst();
	F32 *out=result.Raw();
	F32 w;
	IFXASSERT(in!=out);

	w=1.0f/(in[0]*m_data[3]+in[1]*m_data[7]+in[2]*m_data[11]+m_data[15] );
	out[0]=in[0]*m_data[0]+in[1]*m_data[4]+in[2]*m_data[8]+m_data[12];
	out[1]=in[0]*m_data[1]+in[1]*m_data[5]+in[2]*m_data[9]+m_data[13];
	out[2]=in[0]*m_data[2]+in[1]*m_data[6]+in[2]*m_data[10]+m_data[14];

	out[0]*=w;
	out[1]*=w;
	out[2]*=w;

}

IFXINLINE void IFXMatrix4x4::RotateVector(const IFXVector3 &source,
										  IFXVector3 &result) const
{
	const F32 *in=source.RawConst();
	F32 *out=result.Raw();
	IFXASSERT(in!=out);

	out[0]=in[0]*m_data[0]+in[1]*m_data[4]+in[2]*m_data[8];
	out[1]=in[0]*m_data[1]+in[1]*m_data[5]+in[2]*m_data[9];
	out[2]=in[0]*m_data[2]+in[1]*m_data[6]+in[2]*m_data[10];
}

#endif

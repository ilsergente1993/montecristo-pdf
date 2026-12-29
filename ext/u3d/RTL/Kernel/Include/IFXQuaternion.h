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

#ifndef __IFXQuaternion_h__
#define __IFXQuaternion_h__

#include "IFXMatrix4x4.h"
#include "IFXVector4.h"
#include "IFXDebug.h"

#define IFXUSE_SLERP	TRUE
#define IFXSLERP_DELTA	(1e-6f)
#define IFXDELTA		(1e-4f)
#define IFXALMOST1		(0.999999f)

class IFXQuaternion
{
	public:

						IFXQuaternion(void)
												{ m_data[0]=0; m_data[1]=0;
												  m_data[2]=0; m_data[3]=0; }

						IFXQuaternion(const IFXQuaternion &operand)
												{ operator=(operand); }

						IFXQuaternion(F32 radians,const IFXVector3 &axis)
												{ MakeRotation(radians,axis); }

						IFXQuaternion(F32 w,F32 x,F32 y,F32 z)
												{ Set(w,x,y,z); }

						IFXQuaternion(const F32 *F32s)
												{ operator=(F32s); }

						IFXQuaternion(const IFXVector3 &operand)
												{ operator=(operand); }

						IFXQuaternion(const IFXVector4 &operand)
												{ operator=(operand); }

						IFXQuaternion(const IFXMatrix4x4 &matrix)
												{ operator=(matrix); }

		IFXQuaternion	&operator=(const IFXQuaternion &operand);

		IFXQuaternion	&operator=(const F32 *F32s);

		IFXQuaternion	&operator=(const IFXVector3 &operand);

		IFXQuaternion	&operator=(const IFXVector4 &operand);

		IFXQuaternion	&operator=(const IFXMatrix4x4 &operand);

		BOOL			operator==(const IFXQuaternion &operand) const;

		void			Set(F32 w,F32 x,F32 y,F32 z);

		void			MakeIdentity(void);

		void			MakeRotation(F32 radians,IFXAxisID axis);

		void			MakeRotation(F32 radians,const IFXVector3 &axis);

		void			MakeRotation(const IFXVector3 &from,
												const IFXVector3 &to);

		BOOL			IsApproximately(const IFXQuaternion &operand,
													F32 margin) const;

static
const	IFXQuaternion	&Identity(void);

		F32				*Raw(void)					{ return m_data; }

const	F32				*RawConst(void) const		{ return m_data; }

		F32				&operator[](const int x)	{ return m_data[x]; }

		void			ComputeAngleAxis(F32 &radians,IFXVector3 &axis) const;

		IFXQuaternion	&Invert(void);

		IFXQuaternion	&Invert(const IFXQuaternion &operand);

		F32				CalcMagnitudeSquared(void);

		BOOL			IsValid(void);

		void			Normalize(void);

		IFXQuaternion	&Multiply(const IFXQuaternion &left,
												const IFXQuaternion &right);

		void			Multiply(const IFXQuaternion &operand)
													{ Rotate(operand); };

		void			Rotate(const IFXQuaternion &operand);

		void			Rotate(F32 radians,IFXAxisID axis);

		void			RotateVector(const IFXVector3 &input,
														IFXVector3 &output);

		void			RotateVector(const F32 *input,F32 *output);

		void			ScaleAngle(F32 scale);

		void			ForcePositiveW(void);

		void			Interpolate(F32 t,const IFXQuaternion &from,
											const IFXQuaternion &to);

		F32				ExtractEulerZ(void);

	private:
		F32				m_data[4];
};

IFXINLINE void IFXQuaternion::Set(F32 w,F32 x,F32 y,F32 z)
{
	m_data[0]=w;
	m_data[1]=x;
	m_data[2]=y;
	m_data[3]=z;
}

IFXINLINE void IFXQuaternion::MakeIdentity(void)
{
	m_data[0]=1.0f;
	m_data[1]=0.0f;
	m_data[2]=0.0f;
	m_data[3]=0.0f;
}

IFXINLINE const IFXQuaternion &IFXQuaternion::Identity(void)
{
	static const IFXQuaternion identity(1.0f,0.0f,0.0f,0.0f);
	return identity;
}

IFXINLINE BOOL IFXQuaternion::IsApproximately(const IFXQuaternion &operand,
													F32 margin) const
{
	if( fabs(m_data[0]-operand.m_data[0])<margin &&
		fabs(m_data[1]-operand.m_data[1])<margin &&
		fabs(m_data[2]-operand.m_data[2])<margin &&
		fabs(m_data[3]-operand.m_data[3])<margin )
			return true;

	return false;
}

IFXINLINE IFXQuaternion &IFXQuaternion::operator=(const IFXQuaternion &operand)
{
	m_data[0]=operand.m_data[0];
	m_data[1]=operand.m_data[1];
	m_data[2]=operand.m_data[2];
	m_data[3]=operand.m_data[3];

	return *this;
}

IFXINLINE IFXQuaternion &IFXQuaternion::operator=(const F32 *F32s)
{
	m_data[0]=F32s[0];
	m_data[1]=F32s[1];
	m_data[2]=F32s[2];
	m_data[3]=F32s[3];

	return *this;
}

IFXINLINE IFXQuaternion &IFXQuaternion::operator=(const IFXVector3 &operand)
{
	const F32 *v=operand.RawConst();

	m_data[0]=0.0f;
	m_data[1]=v[0];
	m_data[2]=v[1];
	m_data[3]=v[2];

	return *this;
}

IFXINLINE IFXQuaternion &IFXQuaternion::operator=(const IFXVector4 &operand)
{
	const F32 *v=operand.RawConst();

	m_data[0]=v[0];
	m_data[1]=v[1];
	m_data[2]=v[2];
	m_data[3]=v[3];

	return *this;
}

IFXINLINE BOOL IFXQuaternion::operator==(const IFXQuaternion &operand) const
{
	return (	(m_data[0]-operand.m_data[0]<IFXDELTA)	&&
				(m_data[1]-operand.m_data[1]<IFXDELTA)	&&
				(m_data[2]-operand.m_data[2]<IFXDELTA)	&&
				(m_data[3]-operand.m_data[3]<IFXDELTA)	);
}

IFXINLINE void IFXQuaternion::Rotate(const IFXQuaternion &operand)
{
	IFXQuaternion temp=*this;

	Multiply(temp,operand);
}

IFXINLINE void IFXQuaternion::Rotate(F32 radians,IFXAxisID axis)
{
	IFXQuaternion rot;
	rot.MakeRotation(radians,axis);

	Rotate(rot);
}

IFXINLINE void IFXQuaternion::ScaleAngle(F32 scale)
{
	F32 angle;
	IFXVector3 axis;

	ComputeAngleAxis(angle,axis);
	MakeRotation(angle*scale,axis);
}

IFXINLINE IFXQuaternion &IFXQuaternion::Invert(const IFXQuaternion &operand)
{
	IFXASSERT(this!=&operand);
	const F32 *q=operand.RawConst();

#if FALSE
	F32 norm,invNorm;

	norm=q[0]*q[0]+q[1]*q[1]+q[2]*q[2]+q[3]*q[3];
	invNorm= 1.0f/norm;

	m_data[0]=  q[0]*invNorm;
	m_data[1]= -q[1]*invNorm;
	m_data[2]= -q[2]*invNorm;
	m_data[3]= -q[3]*invNorm;
#else
	m_data[0]=  q[0];
	m_data[1]= -q[1];
	m_data[2]= -q[2];
	m_data[3]= -q[3];
#endif
	return *this;
}

IFXINLINE IFXQuaternion &IFXQuaternion::Invert(void)
{
	m_data[1]= -m_data[1];
	m_data[2]= -m_data[2];
	m_data[3]= -m_data[3];
	return *this;
}

IFXINLINE F32 IFXQuaternion::CalcMagnitudeSquared(void)
{
	return m_data[0]*m_data[0]+m_data[1]*m_data[1]+
			m_data[2]*m_data[2]+m_data[3]*m_data[3];
}

IFXINLINE BOOL IFXQuaternion::IsValid(void)
{
	F32 mag2=CalcMagnitudeSquared();
	return (mag2>0.99f && mag2<1.01f);
}

IFXINLINE void IFXQuaternion::Normalize(void)
{
	F32 invDist,square=CalcMagnitudeSquared();
	if(square==0.0f)
	{
		MakeIdentity();
		return;
	}

	invDist= 1.0f/IFXSQRT(square);

	m_data[0]*=invDist;
	m_data[1]*=invDist;
	m_data[2]*=invDist;
	m_data[3]*=invDist;
}

IFXINLINE void IFXQuaternion::RotateVector(
								const IFXVector3 &input,IFXVector3 &output)
{
	RotateVector(input.RawConst(),output.Raw());
}
IFXINLINE void IFXQuaternion::RotateVector(const F32 *in,F32 *out)
{
	F32 mid[4];

	mid[0]= -m_data[1]*in[0]-m_data[2]*in[1]-m_data[3]*in[2];
	mid[1]=  m_data[0]*in[0]+m_data[2]*in[2]-m_data[3]*in[1];
	mid[2]=  m_data[0]*in[1]+m_data[3]*in[0]-m_data[1]*in[2];
	mid[3]=  m_data[0]*in[2]+m_data[1]*in[1]-m_data[2]*in[0];

#if FALSE
	IFXQuaternion inverse;
	inverse.Invert(*this);

	const F32 *inv=inverse.RawConst();

	out[0]=mid[0]*inv[1]+mid[1]*inv[0]+mid[2]*inv[3]-mid[3]*inv[2];
	out[1]=mid[0]*inv[2]+mid[2]*inv[0]+mid[3]*inv[1]-mid[1]*inv[3];
	out[2]=mid[0]*inv[3]+mid[3]*inv[0]+mid[1]*inv[2]-mid[2]*inv[1];
#else
	out[0]=-mid[0]*m_data[1]+mid[1]*m_data[0]-mid[2]*m_data[3]+mid[3]*m_data[2];
	out[1]=-mid[0]*m_data[2]+mid[2]*m_data[0]-mid[3]*m_data[1]+mid[1]*m_data[3];
	out[2]=-mid[0]*m_data[3]+mid[3]*m_data[0]-mid[1]*m_data[2]+mid[2]*m_data[1];
#endif
}

IFXINLINE IFXQuaternion &IFXQuaternion::Multiply(const IFXQuaternion &left,
												const IFXQuaternion &right)
{
	IFXASSERT(this!=&left);
	IFXASSERT(this!=&right);
	const F32 *a=left.RawConst();
	const F32 *b=right.RawConst();

#if TRUE

	m_data[1]=a[0]*b[1]+a[1]*b[0]+a[2]*b[3]-a[3]*b[2];
	m_data[2]=a[0]*b[2]+a[2]*b[0]+a[3]*b[1]-a[1]*b[3];
	m_data[3]=a[0]*b[3]+a[3]*b[0]+a[1]*b[2]-a[2]*b[1];
	m_data[0]=a[0]*b[0]-a[1]*b[1]-a[2]*b[2]-a[3]*b[3];
#else

	F32 A=(a[0]+a[1])*(b[0]+b[1]);
	F32 B=(a[3]-a[2])*(b[2]-b[3]);
	F32 C=(a[1]-a[0])*(b[2]-b[3]);
	F32 D=(a[2]+a[3])*(b[1]-b[0]);
	F32 E=(a[1]+a[3])*(b[1]+b[2]);
	F32 F=(a[1]-a[3])*(b[1]-b[2]);
	F32 G=(a[0]+a[2])*(b[0]-b[3]);
	F32 H=(a[0]-a[2])*(b[0]+b[3]);

	m_data[0]=B+(-E-F+G+H)*0.5f;
	m_data[1]=A-(E+F+G+H)*0.5f;
	m_data[2]= -C+(E-F+G-H)*0.5f;
	m_data[3]= -D+(E-F-G+H)*0.5f;
#endif

	return *this;
}

#endif

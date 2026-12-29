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

#ifndef IFXTRANSFORM_H
#define IFXTRANSFORM_H

#include "IFXMatrix4x4.h"
#include "IFXQuaternion.h"

#define IFXROTATE_BY_QUAT TRUE
#define IFXXFORM_BY_QUAT  FALSE

enum IFXReadWrite {READONLY,WRITEONLY,READWRITE};

class IFXTransform
{
public:

	IFXTransform(void)  { Reset(); }

	void      Reset(void)
	{
		m_matrixValid=TRUE;
		m_matinverseValid=FALSE;
		m_quaternionValid=FALSE;
		m_matrix.Reset();
		m_matrixInverse.Reset();
	}

	IFXTransform(const IFXTransform& rOperand)
	{
		Reset();
		operator=(rOperand);
	}

	IFXTransform(const IFXMatrix4x4& rOperand)
	{
		Reset();
		operator=(rOperand);
	}

	IFXTransform(const IFXQuaternion& rOperand)
	{
		Reset();
		operator=(rOperand);
	}

	IFXTransform& operator=(const IFXTransform&  rOperand);
	IFXTransform& operator=(const IFXMatrix4x4&  rOperand);
	IFXTransform& operator=(const IFXQuaternion& rOperand);

	BOOL	operator==(const IFXMatrix4x4& rOperand)
	{
		UpdateMatrix();
		return (m_matrix==rOperand);
	}

	IFXTransform& Multiply(const IFXMatrix4x4& rOperand);

	IFXTransform& Multiply(IFXTransform& rOperand)
	{
		return Multiply(rOperand.MatrixConst());
	}

	BOOL      Interpolate(F32 t, IFXTransform& rFrom, IFXTransform& rTo);

	void      MakeIdentity(void);

	void      MakeTRS(	const IFXVector3& rTranslation,
						const IFXQuaternion& rRotation,
						const IFXVector3& rScale);

	IFXRESULT   CalcTRS(IFXVector3* pTranslation,
						IFXQuaternion* pRotation,
						IFXVector3* pScale);

	void      Translate(F32 x, F32 y, F32 z);

	void      Translate(const IFXVector3& rVector);

	void      Scale(F32 x, F32 y, F32 z);

	void      Scale(const IFXVector3& rVector);

	void      Rotate(const IFXQuaternion& rOperand);

	void      Rotate(F32 radians, IFXAxisID axis);

	void      Rotate(F32 radians, const IFXVector3& rAxis);

	void      RotateAbout(	const IFXVector3& rPivot,
							F32 radians, const IFXVector3& rAxis);

	void      TransformVector(	const IFXVector3& rSource,
								IFXVector3& rResult);

	void      TransformVector(const F32* pSource, IFXVector3& rResult);

	void      ReverseTransformVector(	const IFXVector3& rSource,
										IFXVector3& rResult);

	void      ReverseTransformVector(	const F32* pSource,
										IFXVector3& rResult);

	void      RotateVector(	const IFXVector3& rSource,
							IFXVector3& rResult);

	void      RotateVector(const F32* pSource, IFXVector3& rResult);

	void      ReverseRotateVector(	const F32* pSource,
									IFXVector3& rResult);

	void      ReverseRotateVector(	const IFXVector3& rSource,
									IFXVector3& rResult);

	const IFXMatrix4x4& MatrixConst(void)
	{

		UpdateMatrix();
		return m_matrix;
	}

	F32* GetMatrixData(IFXReadWrite mode);

	const F32* GetMatrixDataConst(void)
	{

		UpdateMatrix();
		return m_matrix.RawConst();
	}

	const IFXMatrix4x4& MatrixInverseConst(void)
	{

		UpdateMatrixInverse();
		return m_matrixInverse;
	}

	const F32* GetMatrixInverseDataConst(void)
	{

		UpdateMatrixInverse();
		return m_matrixInverse.RawConst();
	}

	IFXQuaternion& Quaternion(IFXReadWrite mode);

	const IFXQuaternion& QuaternionConst(void)
	{

		UpdateQuaternion();
		return m_quaternion;
	}

	void      SetScale(const IFXVector3& rSet);

	const IFXVector3& ScaleConst(void)
	{

		UpdateQuaternion();
		return m_scale;
	}

	void      RemoveScale(void)
	{
		SetScale(IFXVector3(1.0f,1.0f,1.0f));
	}

	void      SetTranslation(const IFXVector3& rVector)
	{
		m_matrix.SetTranslation(rVector);
	}

	const IFXVector3& TranslationConst(void) const
	{
		return m_matrix.TranslationConst();
	}

	BOOL      QuaternionIsValid(void)
	{
		return m_quaternionValid;
	}

	BOOL      MatrixIsValid(void)
	{
		return m_matrixValid;
	}

	BOOL      IsValid(void)
	{
		return m_matrixValid || m_quaternionValid;
	}

#if FALSE

	void      LimitToEulerZ(void);
	F32       ExtractEulerZ(void);
#endif

	void      UpdateMatrix(void);

private:

	void      UpdateMatrixInverse(void);

	void      UpdateQuaternion(void);

	static  void	RotateVectorBy(	const IFXMatrix4x4& rMat,
									const F32* pSource, IFXVector3& rResult);

	void	RotateVectorByQuat(	const F32* pSource,
								IFXVector3& rResult);

	void	ReverseRotateVectorByQuat(	const F32* pSource,
										IFXVector3& rResult);

	IFXMatrix4x4  m_matrix;
	IFXMatrix4x4  m_matrixInverse;

	IFXQuaternion m_quaternion;
	IFXVector3    m_scale;

	BOOL      m_matrixValid;
	BOOL      m_matinverseValid;
	BOOL      m_quaternionValid;
};

IFXINLINE IFXTransform& IFXTransform::operator=(const IFXMatrix4x4& rOperand)
{
	m_matrix=rOperand;

	m_matrixValid=TRUE;
	m_matinverseValid=FALSE;
	m_quaternionValid=FALSE;

	return *this;
}

IFXINLINE IFXTransform& IFXTransform::operator=(const IFXQuaternion& rOperand)
{
	m_quaternion=rOperand;
	m_scale.Set(1.0f,1.0f,1.0f);
	m_matrix.ResetNonRotation();

	m_matrixValid=FALSE;
	m_matinverseValid=FALSE;
	m_quaternionValid=TRUE;

	return *this;
}

IFXINLINE void IFXTransform::TransformVector(const IFXVector3& rSource,
											 IFXVector3& rResult)
{
	TransformVector(rSource.RawConst(),rResult);
}

IFXINLINE void IFXTransform::TransformVector(const F32* pSource,
											 IFXVector3& rResult)
{
	F32 *pV=rResult.Raw();
	const F32 *pMat=m_matrix.RawConst();

	RotateVector(pSource,rResult);

	pV[0]+=pMat[12];
	pV[1]+=pMat[13];
	pV[2]+=pMat[14];
}

IFXINLINE void IFXTransform::ReverseTransformVector(const IFXVector3& rSource,
													IFXVector3& rResult)
{
	ReverseTransformVector(rSource.RawConst(),rResult);
}

IFXINLINE void IFXTransform::ReverseTransformVector(const F32* pSource,
													IFXVector3& rResult)
{
	IFXVector3 temp;
	const F32 *pMat=m_matrix.RawConst();
	F32 *pT=temp.Raw();

	pT[0]=pSource[0]-pMat[12];
	pT[1]=pSource[1]-pMat[13];
	pT[2]=pSource[2]-pMat[14];

	ReverseRotateVector(temp,rResult);
}

IFXINLINE void IFXTransform::RotateVector(const F32* pSource,
										  IFXVector3& rResult)
{
#if IFXXFORM_BY_QUAT
	RotateVectorByQuat(pSource,rResult);
	rResult.Multiply(m_scale);
#else
	UpdateMatrix();
	RotateVectorBy(m_matrix,pSource,rResult);
#endif
}

IFXINLINE void IFXTransform::RotateVector(const IFXVector3& rSource,
										  IFXVector3& rResult)
{
#if IFXXFORM_BY_QUAT
	RotateVectorByQuat(rSource.RawConst(),rResult);
	rResult.Multiply(m_scale);
#else
	UpdateMatrix();
	RotateVectorBy(m_matrix,rSource.RawConst(),rResult);
#endif
}

IFXINLINE void IFXTransform::ReverseRotateVector(const F32* pSource,
												 IFXVector3& rResult)
{
#if IFXXFORM_BY_QUAT
	IFXVector3 temp(pSource);
	temp.Divide(m_scale);
	ReverseRotateVectorByQuat(temp,rResult);
#else
	UpdateMatrixInverse();
	RotateVectorBy(m_matrixInverse,pSource,rResult);
#endif
}

IFXINLINE void IFXTransform::ReverseRotateVector(const IFXVector3& rSource,
												 IFXVector3& rResult)
{
#if IFXXFORM_BY_QUAT
	IFXVector3 temp(rSource);
	temp.Divide(m_scale);
	ReverseRotateVectorByQuat(temp.RawConst(),rResult);
#else
	UpdateMatrixInverse();
	RotateVectorBy(m_matrixInverse,rSource.RawConst(),rResult);
#endif
}

IFXINLINE void IFXTransform::Translate(F32 x,F32 y,F32 z)
{
	IFXVector3 vector(x,y,z);
	Translate(vector);
}

IFXINLINE void IFXTransform::Translate(const IFXVector3& rVector)
{
#if IFXROTATE_BY_QUAT

	IFXVector3 rotated;
	RotateVectorByQuat(rVector.RawConst(),rotated);
	rotated.Multiply(m_scale);
	m_matrix[12]+=rotated[0];
	m_matrix[13]+=rotated[1];
	m_matrix[14]+=rotated[2];
	m_matrixValid=FALSE;
#else

	UpdateMatrix();
	m_matrix.Translate3x4(rVector);
	m_quaternionValid=FALSE;
#endif
	m_matinverseValid=FALSE;
}

IFXINLINE void IFXTransform::Scale(F32 x,F32 y,F32 z)
{
	IFXVector3 vector(x,y,z);
	Scale(vector);
}
IFXINLINE void IFXTransform::Scale(const IFXVector3& rVector)
{
#if IFXROTATE_BY_QUAT

	UpdateQuaternion();
	m_scale.Multiply(rVector);
	m_matrixValid=FALSE;
#else

	UpdateMatrix();
	m_matrix.Scale3x4(rVector);
	m_quaternionValid=FALSE;
#endif
	m_matinverseValid=FALSE;
}

IFXINLINE void IFXTransform::Rotate(const IFXQuaternion& rOperand)
{
#if IFXROTATE_BY_QUAT

	UpdateQuaternion();
	m_quaternion.Rotate(rOperand);
	m_matrixValid=FALSE;
#else

	UpdateMatrix();
	IFXMatrix4x4 copy=m_matrix;
	m_matrix.Multiply(copy,IFXMatrix4x4(rOperand));
	m_quaternionValid=FALSE;
#endif
	m_matinverseValid=FALSE;
}

IFXINLINE void IFXTransform::Rotate(F32 radians, IFXAxisID axis)
{
#if IFXROTATE_BY_QUAT

	UpdateQuaternion();
	m_quaternion.Rotate(radians,axis);
	m_matrixValid=FALSE;
#else

	UpdateMatrix();
	m_matrix.Rotate3x4(radians,axis);
	m_quaternionValid=FALSE;
#endif
	m_matinverseValid=FALSE;
}

IFXINLINE void IFXTransform::Rotate(F32 radians, const IFXVector3& rAxis)
{
	IFXQuaternion rotation(radians,rAxis);
	Rotate(rotation);
}

IFXINLINE void IFXTransform::RotateAbout(const IFXVector3& rPivot,
										 F32 radians, const IFXVector3& rAxis)
{
	const F32 *pV=rPivot.RawConst();
	IFXQuaternion rotation(radians,rAxis);

	Translate(-pV[0],-pV[1],-pV[2]);
	Rotate(rotation);
	Translate(rPivot);
}

IFXINLINE void IFXTransform::RotateVectorBy(const IFXMatrix4x4& rMat,
											const F32* pSource,
											IFXVector3& rResult)
{
	const F32 *pM=rMat.RawConst();

	rResult[0]=pSource[0]*pM[0]+pSource[1]*pM[4]+pSource[2]*pM[8];
	rResult[1]=pSource[0]*pM[1]+pSource[1]*pM[5]+pSource[2]*pM[9];
	rResult[2]=pSource[0]*pM[2]+pSource[1]*pM[6]+pSource[2]*pM[10];
}

IFXINLINE void IFXTransform::RotateVectorByQuat(const F32* pSource,
												IFXVector3& rResult)
{

	UpdateQuaternion();
	m_quaternion.RotateVector(pSource,rResult.Raw());
	rResult.Multiply(m_scale);
}

#endif

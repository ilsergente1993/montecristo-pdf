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

#include <math.h>
#include "IFXMatrix4x4.h"
#include "IFXScreenSpaceMetric.h"
#include "IFXTQTBaseTriangle.h"

#define SLIGHT_BACKFACE 0.2f
#define VERY_BACKFACE 0.5f

#define SCREENSPACE_THRESHOLD 0.9f

#define MIN_PIXTOL 0.1f

#define RADIANS 0.01745329f

IFXScreenSpaceMetric::IFXScreenSpaceMetric()
{

	m_eye.Set(0.0f, 0.0f, 0.0f);

	m_xdir.Reset();
	m_ydir.Reset();
	m_zdir.Reset();

	m_fPixelTolerance = 1.0f;
	m_fModelSize = 500;

	SetFieldofView(30);
	SetPixelTolerance(1000);

	m_fModelCenter.Reset();
	m_bLockViewpoint = FALSE;

}

void IFXScreenSpaceMetric::EvaluateTriangle (IFXTQTTriangle *pTriangle, Action *pAction)
{

	IFXTQTVertex *ppVertex[3];
	pTriangle->GetVertices (&ppVertex[IFXTQTAddress::Left],
		&ppVertex[IFXTQTAddress::Base],
		&ppVertex[IFXTQTAddress::Right]);

	bool visible = true;
	int tight_visibility[3] = {0,0,0};

	int j;
	for( j=0;j<4;j++) {
		int count = 0;
		IFXVector3 *plane = &m_frustum[j];

		int i;
		for( i=0; i<3; i++){

			F32 dotprod = ppVertex[i]->m_position.DotProduct(*plane);
			if (dotprod >= m_frustumdist[j]) {
				count++;

				if (0.95 * dotprod >= m_frustumdist[j]) tight_visibility[i]++;
			}
		}

		if (count==0) {
			visible = false;
			break;
		}
	}

	if (visible) {
		*pAction = ScreenSpace(pTriangle,ppVertex);

		if ((*pAction == IFXAdaptiveMetric::Subdivide) &&
			((tight_visibility[0] < 4) && (tight_visibility[1] < 4) &&
			(tight_visibility[2] < 4)))
			*pAction = IFXAdaptiveMetric::Sustain;
	}
	else
		*pAction = IFXAdaptiveMetric::Consolidate;
}

bool IFXScreenSpaceMetric::GetFaceNormal(IFXTQTTriangle *pTriangle, IFXTQTVertex **ppVertex,
										 IFXVector3 &faceNormal)
{

	IFXVector3 u, v;
	v.Subtract(ppVertex[IFXTQTAddress::Right]->m_position,
		ppVertex[IFXTQTAddress::Base]->m_position);
	u.Subtract(ppVertex[IFXTQTAddress::Left]->m_position,
		ppVertex[IFXTQTAddress::Base]->m_position);

	if (pTriangle->GetSametOrientation() == IFXTQTTriangle::TipUp)
		faceNormal.CrossProduct(v,u);
	else
		faceNormal.CrossProduct(u,v);

	if (faceNormal.X() == 0.0 && faceNormal.Y() == 0.0 && faceNormal.Z() == 0.0) {
		return false;
	}
	faceNormal.Normalize();
	return true;
}

void IFXScreenSpaceMetric::FindTriangleCenter(IFXVector3 &center, IFXTQTVertex **ppVertex) {
	center.X() = (ppVertex[IFXTQTAddress::Left]->m_position.X() +
		ppVertex[IFXTQTAddress::Base]->m_position.X() +
		ppVertex[IFXTQTAddress::Right]->m_position.X()) * 0.333333333f;
	center.Y() = (ppVertex[IFXTQTAddress::Left]->m_position.Y() +
		ppVertex[IFXTQTAddress::Base]->m_position.Y() +
		ppVertex[IFXTQTAddress::Right]->m_position.Y()) * 0.333333333f;
	center.Z() = (ppVertex[IFXTQTAddress::Left]->m_position.Z() +
		ppVertex[IFXTQTAddress::Base]->m_position.Z() +
		ppVertex[IFXTQTAddress::Right]->m_position.Z()) * 0.333333333f;
}

void IFXScreenSpaceMetric::EvaluateGeometricError(IFXTQTTriangle *pTriangle,
												  IFXTQTVertex **ppVertex,
												  IFXVector3 &faceNormal, F32 delsquared,
												  F32 *pLeftmetric, F32 *pRightmetric)
{

	IFXVector3 center;
	FindTriangleCenter(center,ppVertex);

	IFXVector3 vecMinusEye;
	vecMinusEye.Subtract(center, m_eye);

	F32 distcmpnt = vecMinusEye.CalcMagnitudeSquared();

	IFXTQTAddress address, nbraddress;
	pTriangle->GetAddress(&address);

	IFXTQTAddress::Direction meshBoundary = IFXTQTAddress::UnDefined;

	IFXTQTAddress::Direction direction, orientation;
	IFXTQTBaseTriangle *pBaseNeighbor = 0;

	for (I32 i = 0; i < 3; i++) {
		direction = IFXTQTAddress::Direction(i);
		if ((IFXTQTAddress::UnDefined == meshBoundary) &&
			(address.LocalNeighbor(direction,&nbraddress))) {
				pTriangle->GetBaseTriangle()->GetBaseNeighbor(direction,&pBaseNeighbor,&orientation);
				if (!pBaseNeighbor) meshBoundary = direction;
			}
	}

	if (IFXTQTAddress::UnDefined != meshBoundary) {
		IFXVector3 edge;
		IFXTQTAddress::Direction endpoint1 = (IFXTQTAddress::Right==meshBoundary)?IFXTQTAddress::Base:IFXTQTAddress::Right;
		IFXTQTAddress::Direction endpoint2 = (IFXTQTAddress::Left==meshBoundary)?IFXTQTAddress::Base:IFXTQTAddress::Left;
		edge.Subtract(
			ppVertex[endpoint1]->m_position,
			ppVertex[endpoint2]->m_position);
		*pLeftmetric = edge.CalcMagnitude();
		*pLeftmetric *= *pLeftmetric / m_fModelSize;

		*pRightmetric = m_fConstant * distcmpnt;
		return;
	}

	F32 normcmpnt = vecMinusEye.DotProduct(faceNormal);
	normcmpnt *= normcmpnt;

	*pLeftmetric  = delsquared * (distcmpnt - normcmpnt);
	*pRightmetric = m_fConstant * distcmpnt * distcmpnt;
}

IFXAdaptiveMetric::Action IFXScreenSpaceMetric::ScreenSpace(IFXTQTTriangle *pTriangle,
															IFXTQTVertex **ppVertex)
{

	IFXVector3 faceNormal;
	if (!GetFaceNormal(pTriangle,ppVertex,faceNormal))
		return IFXAdaptiveMetric::Sustain;

	F32 backface = -m_zdir.DotProduct(faceNormal);
	IFXASSERT( (backface > -1.001) && (backface < 1.001));
	IFXAdaptiveMetric::Action returnvalue = IFXAdaptiveMetric::Subdivide;

	if (backface > SLIGHT_BACKFACE) {
		if (backface > VERY_BACKFACE) {
			IFXTQTTriangle *pParent = pTriangle->GetParentTriangle();
			if (pParent) {

				pParent->GetVertices (&ppVertex[IFXTQTAddress::Left],
					&ppVertex[IFXTQTAddress::Base],
					&ppVertex[IFXTQTAddress::Right]);
				if (!GetFaceNormal(pParent,ppVertex,faceNormal))
					return IFXAdaptiveMetric::Sustain;

				backface = -m_zdir.DotProduct(faceNormal);

				if (backface > SLIGHT_BACKFACE)
					return IFXAdaptiveMetric::Consolidate;

			}
		}

		returnvalue = IFXAdaptiveMetric::Sustain;
	}

	F32 delsquared = pTriangle->GetErrorMeasure();

	if (delsquared < 0) {
		delsquared = 0;

		ppVertex[IFXTQTAddress::Left]->m_normal.Normalize();
		ppVertex[IFXTQTAddress::Right]->m_normal.Normalize();
		ppVertex[IFXTQTAddress::Base]->m_normal.Normalize();

		IFXVector3 center;
		FindTriangleCenter(center,ppVertex);

		IFXVector3 crnrvect;
		F32 hypotenuse, cosangle;

		for (I32 i = 0; i < 3; i++) {
			IFXTQTVertex *pVertex = ppVertex[IFXTQTAddress::Direction(i)];

			cosangle = faceNormal.DotProduct(pVertex->m_normal);
			if (cosangle > 0) {
				crnrvect.Subtract(pVertex->m_position,center);
				hypotenuse = crnrvect.CalcMagnitude() / cosangle;
				crnrvect.CrossProduct(faceNormal,pVertex->m_normal);
				delsquared += hypotenuse * crnrvect.CalcMagnitude();
			}
		}

		delsquared *= 0.33333333333f;

		pTriangle->SetErrorMeasure(delsquared);
	}

	F32 leftmetric = 0, rightmetric = 0;
	EvaluateGeometricError(pTriangle,ppVertex,faceNormal,delsquared,&leftmetric,&rightmetric);

	if (leftmetric >= rightmetric)

		return returnvalue;

	else if (leftmetric >= (SCREENSPACE_THRESHOLD * rightmetric))
		return IFXAdaptiveMetric::Sustain;

	else {

		IFXTQTTriangle *pParent = pTriangle->GetParentTriangle();
		if (pParent) {
			delsquared = pParent->GetErrorMeasure();

			pParent->GetVertices (&ppVertex[IFXTQTAddress::Left],
				&ppVertex[IFXTQTAddress::Base], &ppVertex[IFXTQTAddress::Right]);
			if (!GetFaceNormal(pParent,ppVertex,faceNormal))
				return IFXAdaptiveMetric::Sustain;

			EvaluateGeometricError(pParent,ppVertex,faceNormal,delsquared,&leftmetric,&rightmetric);

			if (leftmetric < rightmetric) {
				return IFXAdaptiveMetric::Consolidate;
			}
		}
		return IFXAdaptiveMetric::Sustain;
	}
}

void IFXScreenSpaceMetric::UpdateViewpoint (IFXVector3 &pCameraX, IFXVector3 &pCameraY,
											IFXVector3 &pCameraZ, IFXVector3 &pCameraPos, F32 fAspect, F32 fFieldOfView)
{

	if (!m_bLockViewpoint) {
		m_xdir = pCameraX;
		m_ydir = pCameraY;
		m_zdir = pCameraZ;
		m_eye  = pCameraPos;

		m_xdir.Normalize();
		m_ydir.Normalize();
		m_zdir.Normalize();
	}

	IFXMatrix4x4 rotation;
	F32 hfovy;
	F32 hfovx;

	hfovy = fFieldOfView * RADIANS * 0.5f;
	hfovx = hfovy * fAspect;

	IFXVector4 fn[4];
	IFXVector4 x,y,z;

	x.X() = m_xdir.Value(0);
	x.Y() = m_xdir.Value(1);
	x.Z() = m_xdir.Value(2);
	y.X() = m_ydir.Value(0);
	y.Y() = m_ydir.Value(1);
	y.Z() = m_ydir.Value(2);
	z.X() = m_zdir.Value(0);
	z.Y() = m_zdir.Value(1);
	z.Z() = m_zdir.Value(2);

	rotation.RotateAxis(x, hfovy);
	fn[0] = rotation * y;

	rotation.Reset();
	rotation.RotateAxis(x, -hfovy);
	fn[1] = rotation * y;
	fn[1] = fn[1].Scale(-1);

	rotation.Reset();
	rotation.RotateAxis(y, -hfovx);
	fn[2] = rotation * x;

	rotation.Reset();
	rotation.RotateAxis(y, hfovx);
	fn[3] = rotation * x;
	fn[3] = fn[3].Scale(-1);

	m_fFOV = fFieldOfView * RADIANS;

	int i;
	for (i = 0; i<4; i++) {
		m_frustum[i].Value(0) = -fn[i].X();
		m_frustum[i].Value(1) = -fn[i].Y();
		m_frustum[i].Value(2) = -fn[i].Z();
	}

	for (i =0; i<4; i++) {
		m_frustumdist[i] = m_eye.DotProduct(m_frustum[i]);
	}
}

void IFXScreenSpaceMetric::SetPixelTolerance(F32 factor) {
	if (0 == factor) factor = 1;
	m_fPixelTolerance = MIN_PIXTOL / factor;

	F32 fDLambda = (float) tan((double)(m_fFOV * 0.5f));
	if (0 == fDLambda) fDLambda = 1;
	m_fConstant  = 4.0f * (m_fPixelTolerance * m_fPixelTolerance) /
		(fDLambda * fDLambda);
}

F32 IFXScreenSpaceMetric::GetPixelTolerance() {
	if (m_fPixelTolerance)
		return ((MIN_PIXTOL/m_fPixelTolerance));
	else
		return 1;
}

void IFXScreenSpaceMetric::SetFieldofView(F32 degrees) {
	m_fFOV = degrees * RADIANS;

	SetPixelTolerance(GetPixelTolerance());
}

F32 IFXScreenSpaceMetric::GetFieldofView() {
	return m_fFOV / RADIANS;
}

void IFXScreenSpaceMetric::SetViewpointLock(BOOL state) {
	m_bLockViewpoint = state;
}

BOOL IFXScreenSpaceMetric::GetViewpointLock() {
	return m_bLockViewpoint;
}

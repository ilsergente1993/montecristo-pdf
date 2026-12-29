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

#include "IFXVector4.h"

IFXString IFXVector4::Out(BOOL verbose) const
{
	IFXString result;
    char mstr[40];

	if(verbose)
		result = L"Vector4 {";
	sprintf( mstr, "%G", m_value[0]);
	result += ( (U8*)mstr );
	result += ( L" " );
	sprintf( mstr, "%G", m_value[1]);
	result += ( (U8*)mstr );
	result += ( L" " );
	sprintf( mstr, "%G", m_value[2]);
	result += ( (U8*)mstr );
	result += ( L" " );
	sprintf( mstr, "%G", m_value[3]);
	result += ( (U8*)mstr );
	if( verbose )
		result += L"}";

	return result;
}

void IFXVector4::IncorporateSphere(const IFXVector4 &bound)
{

	if(bound.Radius() >= 0.0)
	{

		if(Radius()<0.0f)
		{
			*this=bound;
		}
		else
		{

			IFXVector4 vectorBetweenCenters;
			vectorBetweenCenters.Subtract(*this,bound);

			F32 distanceBetweenCenters=vectorBetweenCenters.CalcMagnitude3();

			if(Radius() < bound.Radius()+distanceBetweenCenters)
			{

				if(bound.Radius() > Radius()+distanceBetweenCenters)
				{
					*this=bound;
				}

				else if(distanceBetweenCenters != 0.0f)
				{

					F32 d=1.0f/distanceBetweenCenters;
					d*=Radius()-bound.Radius();
					vectorBetweenCenters.Scale3(0.5f+0.5f*d);
					this->Add(bound,vectorBetweenCenters);
					m_value[3]=0.5f*
							(Radius()+bound.Radius()+distanceBetweenCenters);
				}
			}
		}
	}
}

void IFXVector4::IncorporateSphere(const IFXVector4 * pBound)
{

	if(pBound->Radius() >= 0.0)
	{

		if(Radius()<0.0f)
		{
			*this=*pBound;
		}
		else
		{

			IFXVector4 vectorBetweenCenters;
			vectorBetweenCenters.Subtract(*this,*pBound);

			F32 distanceBetweenCenters=vectorBetweenCenters.CalcMagnitude3();

			if(Radius() < pBound->Radius()+distanceBetweenCenters)
			{

				if(pBound->Radius() > Radius()+distanceBetweenCenters)
				{
					*this=*pBound;
				}

				else if(distanceBetweenCenters != 0.0f)
				{

					F32 d=1.0f/distanceBetweenCenters;
					d*=Radius()-pBound->Radius();
					vectorBetweenCenters.Scale3(0.5f+0.5f*d);
					this->Add(*pBound,vectorBetweenCenters);
					m_value[3]=0.5f*
							(Radius()+pBound->Radius()+distanceBetweenCenters);
				}
			}
		}
	}
}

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

#ifndef IFXEULER_H
#define IFXEULER_H

#include "IFXDataTypes.h"
#include "IFXQuaternion.h"

class IFXEuler
{
	public:

						IFXEuler(void)					{ }

						IFXEuler(const IFXEuler& rOperand)
													{ operator=(rOperand); }

						IFXEuler(const IFXQuaternion& rOperand)
													{ operator=(rOperand); }

		void			Reset(void);

		void			Set(F32 x,F32 y,F32 z);

		IFXEuler&		operator=(const IFXEuler& rOperand);

		IFXEuler&		operator=(const IFXQuaternion& rOperand);

		bool			operator==(const IFXEuler& rOperand) const;

		void			ConvertToQuaternion(IFXQuaternion& rOperand) const;

		F32&			operator[](const int x)		{ return m_data[x]; }

		F32*			Raw(void)						{ return m_data; }

const	F32*			RawConst(void) const			{ return m_data; }

	private:
		F32				m_data[3];
};

IFXINLINE void IFXEuler::Set(F32 x,F32 y,F32 z)
{
	m_data[0]=x;
	m_data[1]=y;
	m_data[2]=z;
}

IFXINLINE void IFXEuler::Reset(void)
{
	m_data[0]=0.0f;
	m_data[1]=0.0f;
	m_data[2]=0.0f;
}

IFXINLINE IFXEuler& IFXEuler::operator=(const IFXEuler& rOperand)
{
	if (this != &rOperand)
	{
		m_data[0]=rOperand.m_data[0];
		m_data[1]=rOperand.m_data[1];
		m_data[2]=rOperand.m_data[2];
	}

	return *this;
}

IFXINLINE bool IFXEuler::operator==(const IFXEuler& rOperand) const
{
	return (	m_data[0]==rOperand.m_data[0]	&&
				m_data[1]==rOperand.m_data[1]	&&
				m_data[2]==rOperand.m_data[2]	);
}

#endif

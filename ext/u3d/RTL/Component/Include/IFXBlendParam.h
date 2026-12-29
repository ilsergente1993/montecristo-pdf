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

#ifndef __IFXBlendParam_h__
#define __IFXBlendParam_h__

class IFXBlendParam
	{
	public:
				IFXBlendParam(void)
					{
					m_stoplast=true;
					m_incremental=true;
					m_starttime=0.0f;
					m_realignment=0.0f;
					m_blendtime=0.5f;
					m_exponent=1.0f;
					};

		void	operator=(const IFXBlendParam &other)
					{
					m_stoplast=other.m_stoplast;
					m_incremental=other.m_incremental;
					m_starttime=other.m_starttime;
					m_realignment=other.m_realignment;
					m_blendtime=other.m_blendtime;
					m_exponent=other.m_exponent;
					};

		bool	GetStopLastConst(void) const	{ return m_stoplast; };

		void	SetStopLast(bool set)			{ m_stoplast=set; };

		bool	GetIncrementalConst(void) const	{ return m_incremental; };

		void	SetIncremental(bool set)		{ m_incremental=set; };

		F32		GetStartTimeConst(void) const	{ return m_starttime; };

		void	SetStartTime(F32 set)			{ m_starttime=set; };

		F32		GetRealignmentConst(void) const	{ return m_realignment; };

		void	SetRealignment(F32 set)			{ m_realignment=set; };

		F32		GetBlendTimeConst(void) const	{ return m_blendtime; };

		void	SetBlendTime(F32 set)			{ m_blendtime=set; };

		F32		GetExponentConst(void) const	{ return m_exponent; };

		void	SetExponent(F32 set)			{ m_exponent=set; };

	private:
		bool	m_stoplast;
		bool	m_incremental;
		F32		m_starttime;
		F32		m_realignment;
		F32		m_blendtime;
		F32		m_exponent;
	};

#endif
